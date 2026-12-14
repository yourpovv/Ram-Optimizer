#include "tray_menu.h"
#include "support/test_case.h"
#include <set>
#include <stdexcept>
#include <string>
#include <vector>

using optimizer::bytesPerGigabyte;
using optimizer::bytesPerMegabyte;
using optimizer::MenuRow;
using optimizer::RowKind;
using optimizer::TrayCommand;
using optimizer::TrayState;
using test_support::expectEqual;

namespace {

TrayState busyComputer() {
    TrayState state;
    state.memory = {16 * bytesPerGigabyte, 4 * bytesPerGigabyte};
    state.breakdown = {3 * bytesPerGigabyte, bytesPerGigabyte, 0};
    state.startsWithWindows = false;
    state.biggestApps = {{"Game", 5 * bytesPerGigabyte}};
    return state;
}

void collectRows(const std::vector<MenuRow>& rows, std::vector<MenuRow>& collected) {
    for (const MenuRow& row : rows) {
        collected.push_back(row);
        collectRows(row.children, collected);
    }
}

std::vector<MenuRow> allRowsFor(const TrayState& state) {
    std::vector<MenuRow> rows;
    collectRows(optimizer::trayMenuRows(state), rows);
    return rows;
}

MenuRow rowFor(const TrayState& state, TrayCommand command) {
    for (const MenuRow& row : allRowsFor(state)) {
        if (row.command == command) {
            return row;
        }
    }
    throw std::runtime_error("the menu has no row for that command");
}

bool isWide(const std::wstring& actual, const std::wstring& expected) {
    return actual == expected;
}

}

TEST("usedPercentOf", "counts memory that is not available") {
    expectEqual(optimizer::usedPercentOf(busyComputer().memory), 75U);
}

TEST("memoryUseOf", "splits all memory into in use, leftover and free") {
    const TrayState state = busyComputer();

    const optimizer::MemoryUse use = optimizer::memoryUseOf(state.memory, state.breakdown);

    expectEqual(use.usedBytes + use.leftoverBytes + use.freeBytes, state.memory.totalBytes);
}

TEST("memoryUseOf", "never shows less than zero free when the readings disagree") {
    const optimizer::MemorySnapshot memory{16 * bytesPerGigabyte, 2 * bytesPerGigabyte};
    optimizer::MemoryBreakdown newerReading;
    newerReading.standbyBytes = 3 * bytesPerGigabyte;

    expectEqual(optimizer::memoryUseOf(memory, newerReading).freeBytes, 0ULL);
}

TEST("memoryUseOf", "does not guess at leftover memory when Windows cannot report it") {
    const optimizer::MemoryUse use = optimizer::memoryUseOf(busyComputer().memory, std::nullopt);

    expectEqual(use.leftoverKnown, false);
    expectEqual(use.freeBytes, 4 * bytesPerGigabyte);
}

TEST("trayMenuRows", "still offers quit when Windows reports nothing") {
    TrayState state = busyComputer();
    state.breakdown = std::nullopt;
    state.startsWithWindows = std::nullopt;

    expectEqual(rowFor(state, TrayCommand::quit).enabled, true);
    expectEqual(rowFor(state, TrayCommand::turnStartupOn).enabled, false);
}

TEST("rowStartingWith", "moves on to the next match when the letter is pressed again") {
    const std::vector<MenuRow> rows = optimizer::trayMenuRows(busyComputer());

    const std::optional<std::size_t> first = optimizer::rowStartingWith(rows, L'o', rows.size() - 1);
    const std::optional<std::size_t> second = optimizer::rowStartingWith(rows, L'o', first.value());

    expectEqual(isWide(rows[first.value()].label, L"Open Ram Optimizer"), true);
    expectEqual(isWide(rows[second.value()].label, L"Options"), true);
}

TEST("rowStartingWith", "finds nothing for a letter no row uses") {
    const std::vector<MenuRow> rows = optimizer::trayMenuRows(busyComputer());

    expectEqual(optimizer::rowStartingWith(rows, L'z', 0).has_value(), false);
}

TEST("commandForFlag", "brings back the command that was sent through the permission prompt") {
    for (const MenuRow& row : allRowsFor(busyComputer())) {
        if (optimizer::needsAdministrator(row.command)) {
            expectEqual(optimizer::commandForFlag(optimizer::flagFor(row.command)) == row.command, true);
        }
    }
}

TEST("shortBytes", "keeps one decimal for gigabytes") {
    expectEqual(isWide(optimizer::shortBytes(14 * bytesPerGigabyte + 700 * bytesPerMegabyte), L"14.7 GB"),
                true);
}

TEST("shortBytes", "drops decimals for megabytes") {
    expectEqual(isWide(optimizer::shortBytes(864 * bytesPerMegabyte), L"864 MB"), true);
}

TEST("trayMenuRows", "marks cleaning as needing permission without administrator rights") {
    expectEqual(rowFor(busyComputer(), TrayCommand::deepClean).asksPermission, true);
}

TEST("trayMenuRows", "asks for nothing once it has administrator rights") {
    TrayState state = busyComputer();
    state.elevated = true;

    for (const MenuRow& row : allRowsFor(state)) {
        expectEqual(row.asksPermission, false);
    }
}

TEST("trayMenuRows", "blocks a second clean while one is running") {
    TrayState state = busyComputer();
    state.cleaning = true;

    expectEqual(rowFor(state, TrayCommand::freeUpMemory).enabled, false);
    expectEqual(rowFor(state, TrayCommand::deepClean).enabled, false);
}

TEST("trayMenuRows", "checks only the chosen auto clean amount") {
    TrayState state = busyComputer();
    state.settings.autoCleanBelowGigabytes = 2;

    expectEqual(rowFor(state, TrayCommand::autoCleanBelowTwoGigabytes).checked, true);
    expectEqual(rowFor(state, TrayCommand::autoCleanBelowFourGigabytes).checked, false);
    expectEqual(rowFor(state, TrayCommand::turnAutoCleanOff).checked, false);
}

TEST("trayMenuRows", "offers to turn startup off once it is on") {
    TrayState state = busyComputer();
    state.startsWithWindows = true;

    expectEqual(rowFor(state, TrayCommand::turnStartupOff).checked, true);
}

TEST("trayMenuRows", "uses a command only once") {
    std::set<TrayCommand> seen;
    for (const MenuRow& row : allRowsFor(busyComputer())) {
        if (row.command != TrayCommand::none) {
            expectEqual(seen.insert(row.command).second, true);
        }
    }
}

TEST("spokenText", "reads out the state of an option") {
    TrayState state = busyComputer();
    state.settings.keepRunningWhenClosed = true;

    const std::wstring spoken = optimizer::spokenText(rowFor(state, TrayCommand::toggleKeepRunning));

    expectEqual(spoken.find(L"on") != std::wstring::npos, true);
}

TEST("spokenText", "reads out the memory numbers") {
    const std::wstring spoken = optimizer::spokenText(optimizer::trayMenuRows(busyComputer()).front());

    expectEqual(spoken.find(L"75%") != std::wstring::npos, true);
}
