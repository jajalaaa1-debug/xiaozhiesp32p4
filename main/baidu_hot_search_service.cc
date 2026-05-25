#include "baidu_hot_search_service.h"
#include "board.h"
#include "display.h"

#include <cJSON.h>
#include <esp_log.h>
#include <freertos/FreeRTOS.h>
#include <freertos/task.h>

#include <algorithm>

#define TAG "BaiduHotSearch"

namespace {

void CollectWords(cJSON* node, std::vector<std::string>& headlines, size_t max_items) {
    if (node == nullptr || headlines.size() >= max_items) {
        return;
    }

    if (cJSON_IsObject(node)) {
        cJSON* word = cJSON_GetObjectItem(node, "word");
        if (cJSON_IsString(word) && word->valuestring != nullptr && word->valuestring[0] != '\0') {
            std::string headline = word->valuestring;
            if (std::find(headlines.begin(), headlines.end(), headline) == headlines.end()) {
                headlines.push_back(std::move(headline));
                if (headlines.size() >= max_items) {
                    return;
                }
            }
        }
    }

    cJSON* child = nullptr;
    cJSON_ArrayForEach(child, node) {
        CollectWords(child, headlines, max_items);
        if (headlines.size() >= max_items) {
            return;
        }
    }
}

}  // namespace

BaiduHotSearchService& BaiduHotSearchService::GetInstance() {
    static BaiduHotSearchService instance;
    return instance;
}

void BaiduHotSearchService::Start() {
    bool expected = false;
    if (!started_.compare_exchange_strong(expected, true)) {
        return;
    }

    xTaskCreate(TaskEntry, "baidu_hot_search", 4096 * 2, this, 2, nullptr);
}

void BaiduHotSearchService::TaskEntry(void* arg) {
    auto* service = static_cast<BaiduHotSearchService*>(arg);
    service->TaskLoop();
    vTaskDelete(nullptr);
}

void BaiduHotSearchService::TaskLoop() {
    while (true) {
        RefreshOnce();
        vTaskDelay(pdMS_TO_TICKS(CONFIG_XIAOZHI_BAIDU_HOT_SEARCH_REFRESH_INTERVAL_MS));
    }
}

bool BaiduHotSearchService::RefreshOnce() {
    std::vector<std::string> headlines;
    if (!FetchHotSearch(headlines)) {
        return false;
    }

    auto display = Board::GetInstance().GetDisplay();
    if (display != nullptr) {
        display->SetBaiduHotSearch(headlines);
    }
    return true;
}

bool BaiduHotSearchService::FetchHotSearch(std::vector<std::string>& headlines) {
    auto network = Board::GetInstance().GetNetwork();
    if (network == nullptr) {
        ESP_LOGW(TAG, "Network is not ready");
        return false;
    }

    auto http = network->CreateHttp(3);
    http->SetTimeout(10000);
    http->SetHeader("User-Agent", "Mozilla/5.0 Xiaozhi ESP32");
    http->SetHeader("Accept", "application/json");
    http->SetHeader("Connection", "close");

    ESP_LOGI(TAG, "Fetching Baidu hot search");
    if (!http->Open("GET", CONFIG_XIAOZHI_BAIDU_HOT_SEARCH_URL)) {
        ESP_LOGW(TAG, "Failed to open hot search URL, code=0x%x", http->GetLastError());
        return false;
    }

    int status_code = http->GetStatusCode();
    ESP_LOGI(TAG, "Baidu hot search status=%d", status_code);
    if (status_code != 200) {
        ESP_LOGW(TAG, "Hot search request failed, status=%d", status_code);
        http->Close();
        return false;
    }

    std::string body;
    char buffer[1024];
    while (true) {
        int ret = http->Read(buffer, sizeof(buffer));
        if (ret < 0) {
            ESP_LOGW(TAG, "Failed to read hot search response");
            http->Close();
            return false;
        }
        if (ret == 0) {
            break;
        }
        body.append(buffer, ret);
    }
    http->Close();
    ESP_LOGI(TAG, "Baidu hot search response bytes=%u", static_cast<unsigned>(body.size()));

    cJSON* root = cJSON_Parse(body.c_str());
    if (root == nullptr) {
        ESP_LOGW(TAG, "Failed to parse hot search JSON");
        return false;
    }

    CollectWords(root, headlines, CONFIG_XIAOZHI_BAIDU_HOT_SEARCH_MAX_ITEMS);
    cJSON_Delete(root);

    if (headlines.empty()) {
        ESP_LOGW(TAG, "Hot search response has no headline");
        return false;
    }

    ESP_LOGI(TAG, "Loaded %u Baidu hot search headlines", static_cast<unsigned>(headlines.size()));
    return true;
}
