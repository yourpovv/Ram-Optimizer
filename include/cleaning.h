#pragma once

#include "optimizer.h"

namespace optimizer {

struct CleaningStage {
    const char* label;
    void (*run)();
};

constexpr CleaningStage deepCleanStages[] = {
    {"Freeing app memory", emptyAllWorkingSets},
    {"Flushing pending writes", flushModifiedList},
    {"Clearing file cache", flushFileCache},
    {"Clearing leftover memory", purgeStandbyList},
};

enum class CleanKind { freeUp, deepClean, leftoverOnly };

struct CleanOutcome {
    unsigned long long bytesBefore = 0;
    unsigned long long bytesAfter = 0;

    unsigned long long gainedBytes() const { return bytesAfter > bytesBefore ? bytesAfter - bytesBefore : 0; }
};

CleanOutcome runClean(CleanKind kind);

}
