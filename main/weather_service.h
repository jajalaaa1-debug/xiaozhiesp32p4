#ifndef WEATHER_SERVICE_H
#define WEATHER_SERVICE_H

#include <atomic>
#include <string>
#include <vector>

class WeatherService {
public:
    static WeatherService& GetInstance();

    void Start();
    bool RefreshOnce();

private:
    WeatherService() = default;
    WeatherService(const WeatherService&) = delete;
    WeatherService& operator=(const WeatherService&) = delete;

    static void TaskEntry(void* arg);
    void TaskLoop();
    bool FetchWeather(std::vector<std::string>& lines);

    std::atomic<bool> started_{false};
};

#endif
