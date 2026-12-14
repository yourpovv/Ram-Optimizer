#include "cleaning.h"

namespace optimizer {

namespace {

// Windows counts leftover memory as available, so only a clean that empties apps moves that number.
unsigned long long bytesThatShouldGrow(CleanKind kind) {
    return kind == CleanKind::freeUp ? currentMemory().availableBytes : currentMemoryBreakdown().freeBytes;
}

void runStages(CleanKind kind) {
    switch (kind) {
        case CleanKind::freeUp:
            emptyAllWorkingSets();
            purgeLowPriorityStandby();
            break;
        case CleanKind::deepClean:
            for (const CleaningStage& stage : deepCleanStages) {
                stage.run();
            }
            break;
        case CleanKind::leftoverOnly:
            purgeStandbyList();
            break;
    }
}

}

CleanOutcome runClean(CleanKind kind) {
    CleanOutcome outcome;
    outcome.bytesBefore = bytesThatShouldGrow(kind);
    runStages(kind);
    outcome.bytesAfter = bytesThatShouldGrow(kind);
    return outcome;
}

}
