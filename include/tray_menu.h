#pragma once

#include "app_usage.h"
#include "optimizer.h"
#include "settings.h"
#include <cstddef>
#include <optional>
#include <string>
#include <vector>

namespace optimizer {

enum class TrayCommand : unsigned {
    none,
    openWindow,
    freeUpMemory,
    deepClean,
    turnAutoCleanOff,
    autoCleanBelowOneGigabyte,
    autoCleanBelowTwoGigabytes,
    autoCleanBelowFourGigabytes,
    toggleWaitForFullScreenApps,
    toggleNotifyAfterAutoClean,
    turnStartupOn,
    turnStartupOff,
    toggleKeepRunning,
    toggleUsageOnIcon,
    quit,
};

enum class MemoryLevel { calm, high, full };

struct TrayState {
    MemorySnapshot memory;
    std::optional<MemoryBreakdown> breakdown;
    Settings settings;
    std::vector<AppUsage> biggestApps;
    bool elevated = false;
    bool cleaning = false;
    std::optional<bool> startsWithWindows;
};

struct MemoryUse {
    unsigned long long usedBytes = 0;
    unsigned long long leftoverBytes = 0;
    unsigned long long freeBytes = 0;
    unsigned usedPercent = 0;
    bool leftoverKnown = false;
};

enum class RowKind { usage, action, choice, toggle, submenu, app, note, divider };

struct MenuRow {
    RowKind kind = RowKind::divider;
    TrayCommand command = TrayCommand::none;
    std::wstring label;
    std::wstring detail;
    wchar_t icon = 0;
    bool checked = false;
    bool enabled = true;
    bool asksPermission = false;
    MemoryUse memoryUse;
    std::vector<MenuRow> children;
};

bool needsAdministrator(TrayCommand command);
std::wstring flagFor(TrayCommand command);
TrayCommand commandForFlag(const std::wstring& flag);

unsigned long autoCleanGigabytesFor(TrayCommand command);
TrayCommand autoCleanCommandFor(unsigned long gigabytes);

unsigned usedPercentOf(const MemorySnapshot& memory);
MemoryLevel memoryLevelAt(unsigned usedPercent);
std::wstring shortBytes(unsigned long long byteCount);
MemoryUse memoryUseOf(const MemorySnapshot& memory, const std::optional<MemoryBreakdown>& breakdown);
std::wstring trayTooltip(const TrayState& state);
MenuRow usageRow(const TrayState& state);
std::vector<MenuRow> trayMenuRows(const TrayState& state);
std::optional<std::size_t> rowStartingWith(const std::vector<MenuRow>& rows, wchar_t letter,
                                           std::size_t searchAfter);
std::wstring spokenText(const MenuRow& row);

}
