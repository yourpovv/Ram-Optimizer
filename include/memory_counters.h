#pragma once

namespace optimizer {

struct MemoryCounters {
    unsigned long long standbyBytes = 0;
    unsigned long long fileCacheBytes = 0;
};

// Windows has built-in numbers for its own counters. Finding them by name takes half a second and 3 MB.
struct CounterNumber {
    const wchar_t* englishName;
    unsigned long number;
};

constexpr CounterNumber memoryObject{L"Memory", 4};
constexpr CounterNumber standbyCounters[] = {
    {L"Standby Cache Reserve Bytes", 1680},
    {L"Standby Cache Normal Priority Bytes", 1682},
    {L"Standby Cache Core Bytes", 1684},
};
constexpr CounterNumber fileCacheCounter{L"System Cache Resident Bytes", 76};

MemoryCounters readMemoryCounters();

}
