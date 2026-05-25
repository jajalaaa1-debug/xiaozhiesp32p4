#include "weather_service.h"
#include "board.h"
#include "display.h"

#include <cJSON.h>
#include <esp_log.h>
#include <freertos/FreeRTOS.h>
#include <freertos/task.h>

#include <cstdio>

#define TAG "WeatherService"

namespace {

const char* WeatherCodeToText(int code) {
    switch (code) {
        case 0:
            return "晴";
        case 1:
        case 2:
        case 3:
            return "多云";
        case 45:
        case 48:
            return "雾";
        case 51:
        case 53:
        case 55:
        case 56:
        case 57:
            return "毛毛雨";
        case 61:
        case 63:
        case 65:
        case 66:
        case 67:
        case 80:
        case 81:
        case 82:
            return "雨";
        case 71:
        case 73:
        case 75:
        case 77:
        case 85:
        case 86:
            return "雪";
        case 95:
        case 96:
        case 99:
            return "雷雨";
        default:
            return "未知";
    }
}

}  // namespace

WeatherService& WeatherService::GetInstance() {
    static WeatherService instance;
    return instance;
}

void WeatherService::Start() {
    bool expected = false;
    if (!started_.compare_exchange_strong(expected, true)) {
        return;
    }

    xTaskCreate(TaskEntry, "weather", 4096 * 2, this, 2, nullptr);
}

void WeatherService::TaskEntry(void* arg) {
    auto* service = static_cast<WeatherService*>(arg);
    service->TaskLoop();
    vTaskDelete(nullptr);
}

void WeatherService::TaskLoop() {
    while (true) {
        RefreshOnce();
        vTaskDelay(pdMS_TO_TICKS(CONFIG_XIAOZHI_WEATHER_REFRESH_INTERVAL_MS));
    }
}

bool WeatherService::RefreshOnce() {
    std::vector<std::string> lines;
    if (!FetchWeather(lines)) {
        return false;
    }

    auto display = Board::GetInstance().GetDisplay();
    if (display != nullptr) {
        display->SetWeather(lines);
    }
    return true;
}

bool WeatherService::FetchWeather(std::vector<std::string>& lines) {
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

    ESP_LOGI(TAG, "Fetching weather");
    if (!http->Open("GET", CONFIG_XIAOZHI_WEATHER_URL)) {
        ESP_LOGW(TAG, "Failed to open weather URL, code=0x%x", http->GetLastError());
        return false;
    }

    int status_code = http->GetStatusCode();
    ESP_LOGI(TAG, "Weather status=%d", status_code);
    if (status_code != 200) {
        ESP_LOGW(TAG, "Weather request failed, status=%d", status_code);
        http->Close();
        return false;
    }

    std::string body;
    char read_buffer[1024];
    while (true) {
        int ret = http->Read(read_buffer, sizeof(read_buffer));
        if (ret < 0) {
            ESP_LOGW(TAG, "Failed to read weather response");
            http->Close();
            return false;
        }
        if (ret == 0) {
            break;
        }
        body.append(read_buffer, ret);
    }
    http->Close();

    cJSON* root = cJSON_Parse(body.c_str());
    if (root == nullptr) {
        ESP_LOGW(TAG, "Failed to parse weather JSON");
        return false;
    }

    cJSON* current = cJSON_GetObjectItem(root, "current");
    if (!cJSON_IsObject(current)) {
        ESP_LOGW(TAG, "Weather response has no current object");
        cJSON_Delete(root);
        return false;
    }

    cJSON* temp = cJSON_GetObjectItem(current, "temperature_2m");
    cJSON* code = cJSON_GetObjectItem(current, "weather_code");
    if (cJSON_IsNumber(temp) && cJSON_IsNumber(code)) {
        char line[64];
        snprintf(line, sizeof(line), "%s %.0fC", CONFIG_XIAOZHI_WEATHER_CITY_NAME, temp->valuedouble);
        lines.emplace_back(line);
        lines.emplace_back(WeatherCodeToText(code->valueint));
    }

    char line[64];
    cJSON* humidity = cJSON_GetObjectItem(current, "relative_humidity_2m");
    if (cJSON_IsNumber(humidity)) {
        snprintf(line, sizeof(line), "湿度 %.0f%%", humidity->valuedouble);
        lines.emplace_back(line);
    }
    cJSON* wind = cJSON_GetObjectItem(current, "wind_speed_10m");
    if (cJSON_IsNumber(wind)) {
        snprintf(line, sizeof(line), "风 %.0fkm/h", wind->valuedouble);
        lines.emplace_back(line);
    }

    cJSON_Delete(root);

    if (lines.empty()) {
        ESP_LOGW(TAG, "Weather response has no displayable data");
        return false;
    }

    return true;
}
