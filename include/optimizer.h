#pragma once

#include <cstddef>
#include <string>
#include <vector>

namespace optimizer {

constexpr unsigned long long bytesPerMegabyte = 1024ULL * 1024ULL;
constexpr unsigned long long bytesPerGigabyte = 1024ULL * bytesPerMegabyte;

struct MemorySnapshot {
    unsigned long long totalBytes = 0;
    unsigned long long availableBytes = 0;
};

struct ProcessEntry {
    unsigned long processId = 0;
    std::string processName;
    unsigned long long workingSetBytes = 0;
};

struct MemoryBreakdown {
    unsigned long long standbyBytes = 0;
    unsigned long long freeBytes = 0;
    unsigned long long cacheBytes = 0;
};

MemorySnapshot currentMemory();
MemoryBreakdown currentMemoryBreakdown();
std::vector<ProcessEntry> runningProcesses();
std::vector<ProcessEntry> topProcessesByWorkingSet(std::size_t maxCount);
void emptyAllWorkingSets();
void flushModifiedList();
void flushFileCache();
void purgeLowPriorityStandby();
void purgeStandbyList();
std::string formatBytes(unsigned long long byteCount);

}
