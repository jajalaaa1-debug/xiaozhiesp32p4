#ifndef BAIDU_HOT_SEARCH_SERVICE_H
#define BAIDU_HOT_SEARCH_SERVICE_H

#include <atomic>
#include <string>
#include <vector>

class BaiduHotSearchService {
public:
    static BaiduHotSearchService& GetInstance();

    void Start();
    bool RefreshOnce();

private:
    BaiduHotSearchService() = default;
    BaiduHotSearchService(const BaiduHotSearchService&) = delete;
    BaiduHotSearchService& operator=(const BaiduHotSearchService&) = delete;

    static void TaskEntry(void* arg);
    void TaskLoop();
    bool FetchHotSearch(std::vector<std::string>& headlines);

    std::atomic<bool> started_{false};
};

#endif
