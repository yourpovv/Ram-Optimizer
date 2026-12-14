#include "memory_tasks.h"
#include "auto_clean.h"
#include "cleaning.h"
#include "optimizer.h"
#include "savings.h"
#include "terminal.h"
#include "theme.h"
#include <algorithm>
#include <chrono>
#include <cstddef>
#include <iostream>
#include <vector>

namespace optimizer {

namespace {

constexpr std::size_t topProcessCount = 10;
constexpr std::size_t maxSavingsShown = 5;

constexpr unsigned long long freeCleanThresholdBytes = 2 * bytesPerGigabyte;
constexpr std::chrono::seconds watchCheckInterval{5};

void showSavings(const std::vector<AppSaving>& savings) {
    if (savings.empty()) {
        std::cout << WARN << "Memory use stayed about the same. Your apps needed what they hold." << RESET
                  << "\n";
        return;
    }

    std::cout << OK << "Freed about " << formatBytes(totalSavingsOf(savings)) << " across your apps" << RESET
              << "\n\n";
    std::cout << SECONDARY << "Where most of it came from:" << RESET << "\n";
    const std::size_t shownCount = std::min(maxSavingsShown, savings.size());
    for (std::size_t savingIndex = 0; savingIndex < shownCount; ++savingIndex) {
        const AppSaving& saving = savings[savingIndex];
        std::cout << DEFAULT << saving.appName << ": " << formatBytes(saving.beforeBytes) << " -> "
                  << formatBytes(saving.afterBytes) << RESET << "\n";
    }
}

void showBreakdown(const char* moment, const MemoryBreakdown& breakdown) {
    std::cout << DEFAULT << moment << ": " << formatBytes(breakdown.standbyBytes) << " leftover, "
              << formatBytes(breakdown.freeBytes) << " free, " << formatBytes(breakdown.cacheBytes)
              << " file cache" << RESET << "\n";
}

void showDeepCleanResults(const MemoryBreakdown& before, const MemoryBreakdown& after) {
    if (after.standbyBytes < before.standbyBytes) {
        std::cout << OK << "Cleared " << formatBytes(before.standbyBytes - after.standbyBytes)
                  << " of leftover memory" << RESET << "\n";
    } else {
        std::cout << WARN << "The leftover list was already small. Nothing needed clearing :)" << RESET
                  << "\n";
    }
    if (after.cacheBytes < before.cacheBytes) {
        std::cout << OK << "File cache down by " << formatBytes(before.cacheBytes - after.cacheBytes) << RESET
                  << "\n";
    }
}

void cleanWatchedMemory(const MemoryBreakdown& before) {
    emptyAllWorkingSets();
    purgeStandbyList();

    const MemoryBreakdown after = currentMemoryBreakdown();
    if (after.standbyBytes < before.standbyBytes) {
        std::cout << OK << "Auto clean: cleared " << formatBytes(before.standbyBytes - after.standbyBytes)
                  << " of leftover memory" << RESET << "\n";
    }
}

}

void showMemory() {
    const MemorySnapshot snapshot = currentMemory();
    const unsigned long long usedBytes = snapshot.totalBytes - snapshot.availableBytes;
    const unsigned long long usedPercent = usedBytes * 100 / snapshot.totalBytes;

    std::cout << OK << "Your PC has " << formatBytes(snapshot.totalBytes) << " of memory." << RESET << "\n";
    std::cout << DEFAULT << "In use:    " << formatBytes(usedBytes) << " (" << usedPercent << "%)" << RESET
              << "\n";
    std::cout << DEFAULT << "Available: " << formatBytes(snapshot.availableBytes) << RESET << "\n";
}

void showTopProcesses() {
    std::cout << SECONDARY << "These apps use the most memory right now:" << RESET << "\n\n";
    int rank = 1;
    for (const ProcessEntry& process : topProcessesByWorkingSet(topProcessCount)) {
        std::cout << DEFAULT << rank << ". " << process.processName << " uses "
                  << formatBytes(process.workingSetBytes) << RESET << "\n";
        ++rank;
    }
}

void freeUpMemory() {
    std::cout << DEFAULT << "Checking memory..." << RESET << "\n";
    const std::vector<ProcessEntry> processesBefore = runningProcesses();
    std::cout << DEFAULT << "Before: " << formatBytes(currentMemory().availableBytes) << " available" << RESET
              << "\n\n";

    std::cout << DEFAULT << "Freeing unused memory from your running apps..." << RESET << "\n";
    emptyAllWorkingSets();
    purgeLowPriorityStandby();

    const std::vector<ProcessEntry> processesAfter = runningProcesses();
    std::cout << DEFAULT << "After: " << formatBytes(currentMemory().availableBytes) << " available" << RESET
              << "\n";
    showSavings(collectSavings(processesBefore, processesAfter));
    std::cout << HINT << "Windows reloads anything it still needs automatically." << RESET << "\n";
}

void deepCleanMemory() {
    std::cout << DEFAULT << "Checking memory..." << RESET << "\n";
    const MemoryBreakdown before = currentMemoryBreakdown();
    showBreakdown("Before", before);
    std::cout << "\n";

    for (const CleaningStage& stage : deepCleanStages) {
        std::cout << DEFAULT << stage.label << "..." << RESET << "\n";
        stage.run();
    }

    const MemoryBreakdown after = currentMemoryBreakdown();
    showBreakdown("After", after);
    showDeepCleanResults(before, after);
}

void watchMemory() {
    std::cout << DEFAULT << "Watching memory. I will clean when leftover passes "
              << formatBytes(leftoverWorthCleaningBytes) << " and free drops below "
              << formatBytes(freeCleanThresholdBytes) << RESET << "\n";
    std::cout << DEFAULT << "Press any key to stop" << RESET << "\n\n";

    std::chrono::seconds pause{0};
    while (!keyPressedWithin(pause)) {
        pause = watchCheckInterval;
        const MemoryBreakdown breakdown = currentMemoryBreakdown();
        if (needsCleaning(breakdown, freeCleanThresholdBytes)) {
            cleanWatchedMemory(breakdown);
            // Cleaning makes apps reload what they need. Back-to-back cleans would stall the PC.
            pause = autoCleanCooldown;
        }
    }

    discardPendingKeys();
    std::cout << DEFAULT << "Stopped watching" << RESET << "\n";
}

}
