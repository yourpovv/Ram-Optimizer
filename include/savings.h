#pragma once

#include "optimizer.h"
#include <string>
#include <vector>

namespace optimizer {

struct AppSaving {
    std::string appName;
    unsigned long long beforeBytes = 0;
    unsigned long long afterBytes = 0;
};

std::vector<AppSaving> collectSavings(const std::vector<ProcessEntry>& before,
                                      const std::vector<ProcessEntry>& after);
unsigned long long totalSavingsOf(const std::vector<AppSaving>& savings);

}
