#ifndef OFFLINE_FACE_SERVICE_H
#define OFFLINE_FACE_SERVICE_H

#include "sdkconfig.h"

#include <atomic>
#include <mutex>
#include <string>
#include <vector>

#include <freertos/FreeRTOS.h>
#include <freertos/task.h>

#include "boards/common/camera.h"

#if CONFIG_XIAOZHI_ENABLE_OFFLINE_FACE_OWNER
#include "dl_image_define.hpp"
class HumanFaceDetect;
class HumanFaceFeat;
#endif

class OfflineFaceService {
public:
    static OfflineFaceService& GetInstance();

    static bool IsRememberFaceCommand(const std::string& wake_word);

    void Initialize();
    void StartOwnerEnrollment();
    bool HasOwnerFace() const { return owner_feature_loaded_; }

private:
    OfflineFaceService() = default;
    OfflineFaceService(const OfflineFaceService&) = delete;
    OfflineFaceService& operator=(const OfflineFaceService&) = delete;

#if CONFIG_XIAOZHI_ENABLE_OFFLINE_FACE_OWNER
    bool EnsureModels();
    bool LoadOwnerFeature();
    bool SaveOwnerFeature(const float* feature, size_t feature_len);
    bool CaptureImage(dl::image::img_t& image);
    void ReleaseCapturedImage(dl::image::img_t& image);
    bool DetectPersonOnce(size_t* face_count = nullptr);
    bool ExtractSingleFaceFeature(dl::image::img_t& image, const char* context, std::vector<float>& feature);
    bool RecognizeOwnerOnce(float* similarity);
    void EnrollmentTask();
    void MonitorTask();
    void StartMonitorTask();
    void NotifyStatus(const char* message);

    mutable std::mutex mutex_;
    std::mutex camera_mutex_;
    bool initialized_ = false;
    bool owner_feature_loaded_ = false;
    bool models_ready_ = false;
    std::vector<float> owner_feature_;
    HumanFaceDetect* detector_ = nullptr;
    HumanFaceFeat* feature_model_ = nullptr;
    TaskHandle_t monitor_task_ = nullptr;
    std::atomic<bool> enrolling_{false};
    int64_t last_greeting_us_ = 0;
#else
    bool owner_feature_loaded_ = false;
#endif
};

#endif
