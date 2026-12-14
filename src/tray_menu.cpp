#include "tray_menu.h"
#include "windows_support.h"
#include <algorithm>
#include <cwctype>
#include <iomanip>
#include <iterator>
#include <sstream>

namespace optimizer {

namespace {

constexpr unsigned highUsagePercent = 85;
constexpr unsigned fullUsagePercent = 95;

// Code points in the Segoe Fluent Icons font, which Windows 10 calls Segoe MDL2 Assets.
constexpr wchar_t openWindowIcon = 0xE8A7;
constexpr wchar_t lightningIcon = 0xE945;
constexpr wchar_t broomIcon = 0xEA99;
constexpr wchar_t repeatIcon = 0xE895;
constexpr wchar_t chartIcon = 0xE9D9;
constexpr wchar_t gearIcon = 0xE713;
constexpr wchar_t powerIcon = 0xE7E8;

struct AdministratorCommand {
    TrayCommand command;
    const wchar_t* flag;
};

constexpr AdministratorCommand administratorCommands[] = {
    {TrayCommand::freeUpMemory, L"--free-memory"},
    {TrayCommand::deepClean, L"--deep-clean"},
    {TrayCommand::autoCleanBelowOneGigabyte, L"--auto-clean-1"},
    {TrayCommand::autoCleanBelowTwoGigabytes, L"--auto-clean-2"},
    {TrayCommand::autoCleanBelowFourGigabytes, L"--auto-clean-4"},
    {TrayCommand::turnStartupOn, L"--startup-on"},
    {TrayCommand::turnStartupOff, L"--startup-off"},
};

struct AutoCleanCommand {
    TrayCommand command;
    unsigned long gigabytes;
};

constexpr AutoCleanCommand autoCleanCommands[] = {
    {TrayCommand::turnAutoCleanOff, autoCleanOff},
    {TrayCommand::autoCleanBelowOneGigabyte, 1},
    {TrayCommand::autoCleanBelowTwoGigabytes, 2},
    {TrayCommand::autoCleanBelowFourGigabytes, 4},
};

MenuRow divider() {
    return {};
}

MenuRow note(const std::wstring& label) {
    MenuRow row;
    row.kind = RowKind::note;
    row.label = label;
    row.enabled = false;
    return row;
}

MenuRow action(TrayCommand command, wchar_t icon, const std::wstring& label) {
    MenuRow row;
    row.kind = RowKind::action;
    row.command = command;
    row.icon = icon;
    row.label = label;
    return row;
}

MenuRow toggle(TrayCommand command, const std::wstring& label, bool checked) {
    MenuRow row;
    row.kind = RowKind::toggle;
    row.command = command;
    row.label = label;
    row.checked = checked;
    return row;
}

MenuRow submenu(wchar_t icon, const std::wstring& label, std::vector<MenuRow> children) {
    MenuRow row;
    row.kind = RowKind::submenu;
    row.icon = icon;
    row.label = label;
    row.children = std::move(children);
    return row;
}

std::wstring usageSentence(const MemorySnapshot& memory) {
    return std::to_wstring(usedPercentOf(memory)) + L"% in use, " + shortBytes(memory.availableBytes)
           + L" available";
}

MenuRow cleaningAction(TrayCommand command, wchar_t icon, const std::wstring& label, const TrayState& state) {
    MenuRow row = action(command, icon, label);
    row.asksPermission = !state.elevated && needsAdministrator(command);
    row.enabled = !state.cleaning;
    return row;
}

MenuRow autoCleanChoice(TrayCommand command, const TrayState& state) {
    const unsigned long gigabytes = autoCleanGigabytesFor(command);
    MenuRow row;
    row.kind = RowKind::choice;
    row.command = command;
    row.checked = state.settings.autoCleanBelowGigabytes == gigabytes;
    row.asksPermission = !state.elevated && needsAdministrator(command);
    row.label = gigabytes == autoCleanOff
                    ? L"Off"
                    : L"When free memory drops below " + std::to_wstring(gigabytes) + L" GB";
    return row;
}

std::wstring autoCleanSummary(const TrayState& state) {
    if (state.settings.autoCleanBelowGigabytes == autoCleanOff) {
        return L"Off";
    }
    return state.elevated ? L"Below " + std::to_wstring(state.settings.autoCleanBelowGigabytes) + L" GB"
                          : L"Needs permission";
}

MenuRow autoCleanSubmenu(const TrayState& state) {
    MenuRow row =
        submenu(repeatIcon, L"Auto clean",
                {
                    autoCleanChoice(TrayCommand::turnAutoCleanOff, state),
                    autoCleanChoice(TrayCommand::autoCleanBelowOneGigabyte, state),
                    autoCleanChoice(TrayCommand::autoCleanBelowTwoGigabytes, state),
                    autoCleanChoice(TrayCommand::autoCleanBelowFourGigabytes, state),
                    divider(),
                    toggle(TrayCommand::toggleWaitForFullScreenApps, L"Wait while a game is full screen",
                           state.settings.waitForFullScreenApps),
                    toggle(TrayCommand::toggleNotifyAfterAutoClean, L"Tell me after each auto clean",
                           state.settings.notifyAfterAutoClean),
                    divider(),
                    note(L"Clears leftover memory only. Open apps keep theirs."),
                });
    row.detail = autoCleanSummary(state);
    return row;
}

MenuRow biggestAppsSubmenu(const TrayState& state) {
    std::vector<MenuRow> apps;
    for (const AppUsage& app : state.biggestApps) {
        MenuRow row;
        row.kind = RowKind::app;
        row.label = wideText(app.appName);
        row.detail = shortBytes(app.bytes);
        row.enabled = false;
        apps.push_back(row);
    }
    return submenu(chartIcon, L"Biggest apps", std::move(apps));
}

MenuRow startupToggle(const TrayState& state) {
    const bool startsNow = state.startsWithWindows.value_or(false);
    MenuRow row = toggle(startsNow ? TrayCommand::turnStartupOff : TrayCommand::turnStartupOn,
                         L"Start with Windows", startsNow);
    row.asksPermission = !state.elevated && needsAdministrator(row.command);
    row.enabled = state.startsWithWindows.has_value();
    return row;
}

MenuRow optionsSubmenu(const TrayState& state) {
    return submenu(gearIcon, L"Options",
                   {
                       startupToggle(state),
                       toggle(TrayCommand::toggleKeepRunning, L"Keep running when I close the window",
                              state.settings.keepRunningWhenClosed),
                       toggle(TrayCommand::toggleUsageOnIcon, L"Show memory use on the icon",
                              state.settings.showUsageOnIcon),
                   });
}

bool isSwitch(const MenuRow& row) {
    return row.kind == RowKind::toggle || row.kind == RowKind::choice;
}

}

bool needsAdministrator(TrayCommand command) {
    return !flagFor(command).empty();
}

std::wstring flagFor(TrayCommand command) {
    const auto match =
        std::find_if(std::begin(administratorCommands), std::end(administratorCommands),
                     [&](const AdministratorCommand& entry) { return entry.command == command; });
    return match == std::end(administratorCommands) ? L"" : match->flag;
}

TrayCommand commandForFlag(const std::wstring& flag) {
    const auto match = std::find_if(std::begin(administratorCommands), std::end(administratorCommands),
                                    [&](const AdministratorCommand& entry) { return entry.flag == flag; });
    return match == std::end(administratorCommands) ? TrayCommand::none : match->command;
}

unsigned long autoCleanGigabytesFor(TrayCommand command) {
    const auto match = std::find_if(std::begin(autoCleanCommands), std::end(autoCleanCommands),
                                    [&](const AutoCleanCommand& entry) { return entry.command == command; });
    return match == std::end(autoCleanCommands) ? autoCleanOff : match->gigabytes;
}

TrayCommand autoCleanCommandFor(unsigned long gigabytes) {
    const auto match =
        std::find_if(std::begin(autoCleanCommands), std::end(autoCleanCommands),
                     [&](const AutoCleanCommand& entry) { return entry.gigabytes == gigabytes; });
    return match == std::end(autoCleanCommands) ? TrayCommand::turnAutoCleanOff : match->command;
}

unsigned usedPercentOf(const MemorySnapshot& memory) {
    return static_cast<unsigned>((memory.totalBytes - memory.availableBytes) * 100 / memory.totalBytes);
}

MemoryLevel memoryLevelAt(unsigned usedPercent) {
    if (usedPercent >= fullUsagePercent) {
        return MemoryLevel::full;
    }
    return usedPercent >= highUsagePercent ? MemoryLevel::high : MemoryLevel::calm;
}

std::wstring shortBytes(unsigned long long byteCount) {
    std::wostringstream text;
    if (byteCount >= bytesPerGigabyte) {
        text << std::fixed << std::setprecision(1)
             << static_cast<double>(byteCount) / static_cast<double>(bytesPerGigabyte) << L" GB";
    } else {
        text << byteCount / bytesPerMegabyte << L" MB";
    }
    return text.str();
}

MemoryUse memoryUseOf(const MemorySnapshot& memory, const std::optional<MemoryBreakdown>& breakdown) {
    MemoryUse use;
    use.leftoverKnown = breakdown.has_value();
    use.leftoverBytes = breakdown ? std::min(breakdown->standbyBytes, memory.availableBytes) : 0;
    use.freeBytes = memory.availableBytes - use.leftoverBytes;
    use.usedBytes = memory.totalBytes - memory.availableBytes;
    use.usedPercent = usedPercentOf(memory);
    return use;
}

std::wstring trayTooltip(const TrayState& state) {
    const std::wstring activity =
        state.cleaning ? L"\nCleaning now" : L"\nAuto clean: " + autoCleanSummary(state);
    return L"Ram Optimizer\n" + usageSentence(state.memory) + activity;
}

MenuRow usageRow(const TrayState& state) {
    MenuRow row;
    row.kind = RowKind::usage;
    row.label = L"Memory in use";
    row.detail = usageSentence(state.memory);
    row.enabled = false;
    row.memoryUse = memoryUseOf(state.memory, state.breakdown);
    return row;
}

std::vector<MenuRow> trayMenuRows(const TrayState& state) {
    return {
        usageRow(state),
        divider(),
        action(TrayCommand::openWindow, openWindowIcon, L"Open Ram Optimizer"),
        divider(),
        cleaningAction(TrayCommand::freeUpMemory, lightningIcon, L"Free up memory", state),
        cleaningAction(TrayCommand::deepClean, broomIcon, L"Deep clean", state),
        autoCleanSubmenu(state),
        divider(),
        biggestAppsSubmenu(state),
        optionsSubmenu(state),
        divider(),
        action(TrayCommand::quit, powerIcon, L"Quit"),
    };
}

std::optional<std::size_t> rowStartingWith(const std::vector<MenuRow>& rows, wchar_t letter,
                                           std::size_t searchAfter) {
    for (std::size_t step = 1; step <= rows.size(); ++step) {
        const std::size_t position = (searchAfter + step) % rows.size();
        const MenuRow& row = rows[position];
        if (row.enabled && !row.label.empty() && std::towlower(row.label.front()) == std::towlower(letter)) {
            return position;
        }
    }
    return std::nullopt;
}

std::wstring spokenText(const MenuRow& row) {
    std::wstring spoken = row.label;
    if (!row.detail.empty()) {
        spoken += L", " + row.detail;
    }
    if (isSwitch(row)) {
        spoken += row.checked ? L", on" : L", off";
    }
    if (row.asksPermission) {
        spoken += L", asks for permission";
    }
    return spoken;
}

}
