#include "offline_face_service.h"

#include "application.h"
#include "assets/lang_config.h"
#include "board.h"
#include "display.h"

#include <cstring>
#include <esp_heap_caps.h>
#include <esp_log.h>
#include <esp_timer.h>
#include <nvs.h>
#include <nvs_flash.h>

#if CONFIG_XIAOZHI_ENABLE_OFFLINE_FACE_OWNER
#include "dl_tensor_base.hpp"
#include "human_face_detect.hpp"
#include "human_face_recognition.hpp"
#endif

#define TAG "OfflineFace"

namespace {
constexpr const char* kOwnerFaceNamespace = "owner_face";
constexpr const char* kOwnerFeatureKey = "feat";
constexpr const char* kOwnerFeatureLengthKey = "len";
constexpr float kOwnerFaceSimilarityThreshold = 0.50f;
constexpr int kEnrollmentStableFrames = 3;
constexpr int kPersonLeftStableFrames = 3;

uint8_t ClipRgb(int value) {
    if (value < 0) {
        return 0;
    }
    if (value > 255) {
        return 255;
    }
    return static_cast<uint8_t>(value);
}

void YuvToRgb(uint8_t y, uint8_t u, uint8_t v, uint8_t* rgb) {
    int c = static_cast<int>(y) - 16;
    int d = static_cast<int>(u) - 128;
    int e = static_cast<int>(v) - 128;
    rgb[0] = ClipRgb((298 * c + 409 * e + 128) >> 8);
    rgb[1] = ClipRgb((298 * c - 100 * d - 208 * e + 128) >> 8);
    rgb[2] = ClipRgb((298 * c + 516 * d + 128) >> 8);
}

uint16_t YuvToRgb565(uint8_t y, uint8_t u, uint8_t v) {
    uint8_t rgb[3];
    YuvToRgb(y, u, v, rgb);
    return static_cast<uint16_t>(((rgb[0] & 0xF8) << 8) | ((rgb[1] & 0xFC) << 3) | (rgb[2] >> 3));
}
}

OfflineFaceService& OfflineFaceService::GetInstance() {
    static OfflineFaceService service;
    return service;
}

bool OfflineFaceService::IsRememberFaceCommand(const std::string& wake_word) {
    return wake_word == "记住我的脸" || wake_word == "ji zhu wo de lian";
}

void OfflineFaceService::Initialize() {
#if CONFIG_XIAOZHI_ENABLE_OFFLINE_FACE_OWNER
    {
        std::lock_guard<std::mutex> lock(mutex_);
        if (initialized_) {
            return;
        }
        initialized_ = true;
        owner_feature_loaded_ = LoadOwnerFeature();
        ESP_LOGI(TAG, "Offline face service initialized, owner=%s, idle scan enabled",
                 owner_feature_loaded_ ? "yes" : "no");
    }
    StartMonitorTask();
#endif
}

void OfflineFaceService::StartOwnerEnrollment() {
#if CONFIG_XIAOZHI_ENABLE_OFFLINE_FACE_OWNER
    bool expected = false;
    if (!enrolling_.compare_exchange_strong(expected, true)) {
        ESP_LOGW(TAG, "Owner face enrollment is already running");
        return;
    }

    xTaskCreate([](void* arg) {
        auto* service = static_cast<OfflineFaceService*>(arg);
        service->EnrollmentTask();
        service->enrolling_ = false;
        vTaskDelete(nullptr);
    }, "owner_face_enroll", 8192, this, 3, nullptr);
#else
    ESP_LOGW(TAG, "Offline owner face service is disabled");
#endif
}

#if CONFIG_XIAOZHI_ENABLE_OFFLINE_FACE_OWNER
bool OfflineFaceService::EnsureModels() {
    std::lock_guard<std::mutex> lock(mutex_);
    if (models_ready_) {
        return true;
    }

    detector_ = new HumanFaceDetect(HumanFaceDetect::ESPDET_PICO_416_416_FACE);
    models_ready_ = detector_ != nullptr;
    if (!models_ready_) {
        ESP_LOGE(TAG, "Failed to create esp-dl face detect model");
    } else {
        detector_->set_score_thr(0.35f);
    }
    return models_ready_;
}

bool OfflineFaceService::LoadOwnerFeature() {
    nvs_handle_t nvs = 0;
    esp_err_t err = nvs_open(kOwnerFaceNamespace, NVS_READWRITE, &nvs);
    if (err != ESP_OK) {
        ESP_LOGW(TAG, "Failed to open owner face NVS: %s", esp_err_to_name(err));
        return false;
    }

    uint16_t feature_len = 0;
    size_t blob_size = 0;
    err = nvs_get_u16(nvs, kOwnerFeatureLengthKey, &feature_len);
    if (err == ESP_OK) {
        err = nvs_get_blob(nvs, kOwnerFeatureKey, nullptr, &blob_size);
    }
    if (err != ESP_OK || feature_len == 0 || blob_size != feature_len * sizeof(float)) {
        nvs_close(nvs);
        return false;
    }

    owner_feature_.resize(feature_len);
    err = nvs_get_blob(nvs, kOwnerFeatureKey, owner_feature_.data(), &blob_size);
    nvs_close(nvs);
    if (err != ESP_OK) {
        owner_feature_.clear();
        ESP_LOGW(TAG, "Failed to read owner face feature: %s", esp_err_to_name(err));
        return false;
    }
    return true;
}

bool OfflineFaceService::SaveOwnerFeature(const float* feature, size_t feature_len) {
    nvs_handle_t nvs = 0;
    esp_err_t err = nvs_open(kOwnerFaceNamespace, NVS_READWRITE, &nvs);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "Failed to open owner face NVS: %s", esp_err_to_name(err));
        return false;
    }

    err = nvs_set_u16(nvs, kOwnerFeatureLengthKey, static_cast<uint16_t>(feature_len));
    if (err == ESP_OK) {
        err = nvs_set_blob(nvs, kOwnerFeatureKey, feature, feature_len * sizeof(float));
    }
    if (err == ESP_OK) {
        err = nvs_commit(nvs);
    }
    nvs_close(nvs);

    if (err != ESP_OK) {
        ESP_LOGE(TAG, "Failed to save owner face feature: %s", esp_err_to_name(err));
        return false;
    }

    owner_feature_.assign(feature, feature + feature_len);
    owner_feature_loaded_ = true;
    return true;
}

bool OfflineFaceService::CaptureImage(dl::image::img_t& image) {
    Camera* camera = Board::GetInstance().GetCamera();
    if (camera == nullptr) {
        ESP_LOGW(TAG, "No camera available for offline face recognition");
        return false;
    }

    std::lock_guard<std::mutex> camera_lock(camera_mutex_);
    if (!camera->Capture()) {
        ESP_LOGW(TAG, "Camera capture failed");
        return false;
    }

    CameraFrame frame;
    if (!camera->GetLastFrame(frame) || frame.data == nullptr) {
        ESP_LOGW(TAG, "Camera frame is not available");
        return false;
    }

    dl::image::pix_type_t pix_type;
    size_t copy_len = frame.len;
    switch (frame.format) {
        case CameraPixelFormat::kRgb565:
            pix_type = dl::image::DL_IMAGE_PIX_TYPE_RGB565LE;
            break;
        case CameraPixelFormat::kRgb888:
            pix_type = dl::image::DL_IMAGE_PIX_TYPE_RGB888;
            break;
        case CameraPixelFormat::kYuyv:
            pix_type = dl::image::DL_IMAGE_PIX_TYPE_RGB565LE;
            copy_len = static_cast<size_t>(frame.width) * frame.height * 2;
            break;
        case CameraPixelFormat::kGray:
            pix_type = dl::image::DL_IMAGE_PIX_TYPE_GRAY;
            break;
        default:
            ESP_LOGW(TAG, "Unsupported camera frame format");
            return false;
    }

    uint8_t* copy = static_cast<uint8_t*>(heap_caps_malloc(copy_len, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT));
    if (copy == nullptr) {
        ESP_LOGE(TAG, "Failed to allocate face image copy");
        return false;
    }

    if (frame.format == CameraPixelFormat::kYuyv) {
        const uint8_t* src = frame.data;
        auto* dst = reinterpret_cast<uint16_t*>(copy);
        const size_t pixel_count = static_cast<size_t>(frame.width) * frame.height;
        for (size_t i = 0; i + 1 < pixel_count; i += 2, src += 4) {
            const uint8_t y0 = src[0];
            const uint8_t u = src[1];
            const uint8_t y1 = src[2];
            const uint8_t v = src[3];
            dst[i] = YuvToRgb565(y0, u, v);
            dst[i + 1] = YuvToRgb565(y1, u, v);
        }
    } else {
        memcpy(copy, frame.data, frame.len);
    }

    image = {
        .data = copy,
        .width = frame.width,
        .height = frame.height,
        .pix_type = pix_type,
    };
    return true;
}

void OfflineFaceService::ReleaseCapturedImage(dl::image::img_t& image) {
    if (image.data != nullptr) {
        heap_caps_free(image.data);
        image.data = nullptr;
    }
}

bool OfflineFaceService::DetectPersonOnce(size_t* face_count) {
    if (!EnsureModels()) {
        return false;
    }

    dl::image::img_t image = {};
    if (!CaptureImage(image)) {
        return false;
    }

    auto faces = detector_->run(image);
    ReleaseCapturedImage(image);

    if (face_count != nullptr) {
        *face_count = faces.size();
    }
    return !faces.empty();
}

bool OfflineFaceService::ExtractSingleFaceFeature(dl::image::img_t& image, const char* context, std::vector<float>& feature) {
    if (!EnsureModels()) {
        return false;
    }
    if (feature_model_ == nullptr) {
        feature_model_ = new HumanFaceFeat();
        if (feature_model_ == nullptr) {
            ESP_LOGW(TAG, "Face feature model is not available");
            return false;
        }
    }

    auto faces = detector_->run(image);
    if (faces.size() != 1) {
        ESP_LOGI(TAG, "%s requires exactly one face, detected=%u", context, static_cast<unsigned>(faces.size()));
        return false;
    }

    dl::TensorBase* tensor = feature_model_->run(image, faces.back().keypoint);
    if (tensor == nullptr || tensor->dtype != dl::DATA_TYPE_FLOAT || tensor->size == 0) {
        ESP_LOGW(TAG, "Failed to extract %s face feature", context);
        return false;
    }

    const float* data = static_cast<const float*>(tensor->data);
    feature.assign(data, data + tensor->size);
    return true;
}

bool OfflineFaceService::RecognizeOwnerOnce(float* similarity) {
    if (!owner_feature_loaded_ || owner_feature_.empty()) {
        return false;
    }

    dl::image::img_t image = {};
    if (!CaptureImage(image)) {
        return false;
    }

    std::vector<float> current_feature;
    bool ok = ExtractSingleFaceFeature(image, "recognition", current_feature);
    ReleaseCapturedImage(image);
    if (!ok || current_feature.size() != owner_feature_.size()) {
        return false;
    }

    float sim = 0.0f;
    for (size_t i = 0; i < owner_feature_.size(); ++i) {
        sim += owner_feature_[i] * current_feature[i];
    }
    if (similarity != nullptr) {
        *similarity = sim;
    }
    return sim >= kOwnerFaceSimilarityThreshold;
}

void OfflineFaceService::EnrollmentTask() {
    auto& app = Application::GetInstance();
    app.Schedule([]() {
        auto display = Board::GetInstance().GetDisplay();
        display->ShowNotification("请正对摄像头，开始本地录脸");
    });

    std::vector<float> feature;
    int stable_count = 0;
    const int max_attempts = 20;
    for (int attempt = 0; attempt < max_attempts; ++attempt) {
        dl::image::img_t image = {};
        if (CaptureImage(image) && ExtractSingleFaceFeature(image, "enrollment", feature)) {
            stable_count++;
        } else {
            stable_count = 0;
        }
        ReleaseCapturedImage(image);

        if (stable_count >= kEnrollmentStableFrames) {
            break;
        }
        vTaskDelay(pdMS_TO_TICKS(300));
    }

    if (stable_count < kEnrollmentStableFrames || feature.empty()) {
        app.Schedule([]() {
            auto display = Board::GetInstance().GetDisplay();
            display->ShowNotification("录脸失败，请保持画面中只有一张清晰人脸");
        });
        return;
    }

    if (!SaveOwnerFeature(feature.data(), feature.size())) {
        app.Schedule([]() {
            auto display = Board::GetInstance().GetDisplay();
            display->ShowNotification("录脸失败，无法保存人脸特征");
        });
        return;
    }

    app.Schedule([]() {
        auto& app = Application::GetInstance();
        auto display = Board::GetInstance().GetDisplay();
        display->ShowNotification("已记住你的脸");
        app.PlaySound(Lang::Sounds::OGG_SUCCESS);
    });
}

void OfflineFaceService::MonitorTask() {
    bool person_present = false;
    int person_left_count = 0;

    while (true) {
        vTaskDelay(pdMS_TO_TICKS(CONFIG_XIAOZHI_OWNER_FACE_SCAN_INTERVAL_MS));

        auto& app = Application::GetInstance();
        if (app.GetDeviceState() != kDeviceStateIdle || enrolling_) {
            continue;
        }

        size_t face_count = 0;
        if (!DetectPersonOnce(&face_count)) {
            if (person_present) {
                person_left_count++;
                if (person_left_count >= kPersonLeftStableFrames) {
                    person_present = false;
                    person_left_count = 0;
                    ESP_LOGI(TAG, "Person left camera view, greeting reset");
                }
            }
            continue;
        }

        person_left_count = 0;
        if (person_present) {
            continue;
        }

        person_present = true;
        last_greeting_us_ = esp_timer_get_time();
        ESP_LOGI(TAG, "Person detected by camera, invoking wake word, faces=%u", static_cast<unsigned>(face_count));
        app.Schedule([]() {
            auto& app = Application::GetInstance();
            app.WakeWordInvoke("你好小智");
        });
    }
}

void OfflineFaceService::StartMonitorTask() {
    if (monitor_task_ != nullptr || Board::GetInstance().GetCamera() == nullptr) {
        return;
    }

    xTaskCreate([](void* arg) {
        static_cast<OfflineFaceService*>(arg)->MonitorTask();
    }, "owner_face_scan", 8192, this, 2, &monitor_task_);
}
#endif
