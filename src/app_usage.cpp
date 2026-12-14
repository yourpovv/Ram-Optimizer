#include "app_usage.h"
#include <algorithm>
#include <string_view>
#include <unordered_map>

namespace optimizer {

namespace {

std::string withoutExtension(const std::string& processName) {
    constexpr std::string_view extension = ".exe";
    const bool hasExtension =
        processName.size() > extension.size()
        && processName.compare(processName.size() - extension.size(), extension.size(), extension) == 0;
    return hasExtension ? processName.substr(0, processName.size() - extension.size()) : processName;
}

}

std::vector<AppUsage> biggestApps(const std::vector<ProcessEntry>& processes, std::size_t maxCount) {
    std::unordered_map<std::string, unsigned long long> bytesByApp;
    for (const ProcessEntry& process : processes) {
        bytesByApp[withoutExtension(process.processName)] += process.workingSetBytes;
    }

    std::vector<AppUsage> apps;
    for (const auto& [appName, bytes] : bytesByApp) {
        apps.push_back({appName, bytes});
    }
    std::sort(apps.begin(), apps.end(),
              [](const AppUsage& left, const AppUsage& right) { return left.bytes > right.bytes; });
    apps.resize(std::min(apps.size(), maxCount));
    return apps;
}

}
