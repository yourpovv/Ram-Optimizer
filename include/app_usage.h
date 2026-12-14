#pragma once

#include "optimizer.h"
#include <cstddef>
#include <string>
#include <vector>

namespace optimizer {

struct AppUsage {
    std::string appName;
    unsigned long long bytes = 0;
};

std::vector<AppUsage> biggestApps(const std::vector<ProcessEntry>& processes, std::size_t maxCount);

}
