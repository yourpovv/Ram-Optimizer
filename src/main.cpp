#include "banner.h"
#include "elevation.h"
#include "failures.h"
#include "memory_tasks.h"
#include "running_parts.h"
#include "settings.h"
#include "terminal.h"
#include "theme.h"
#include "tray_app.h"
#include <algorithm>
#include <chrono>
#include <cstddef>
#include <cstdlib>
#include <functional>
#include <iostream>
#include <iterator>
#include <optional>
#include <string>
#include <thread>
#include <vector>

namespace {

constexpr std::chrono::seconds goodbyePause{2};

constexpr const char* exitKey = "0";
constexpr std::size_t menuColumnWidth = 28;
constexpr std::size_t menuColumnGap = 4;
constexpr int menuLeftShift = 3;
constexpr int promptIndent = 2;

struct Task {
    const char* menuKey;
    const char* name;
    bool needsAdministrator;
    const wchar_t* administratorFlag;
    void (*run)();
};

constexpr Task tasks[] = {
    {"1", "Check memory", false, L"", optimizer::showMemory},
    {"2", "Biggest processes", false, L"", optimizer::showTopProcesses},
    {"3", "Free up memory", true, L"--free-memory", optimizer::freeUpMemory},
    {"4", "Deep clean", true, L"--deep-clean", optimizer::deepCleanMemory},
    {"5", "Watch memory", true, L"--watch", optimizer::watchMemory},
};

std::optional<Task> findTaskByMenuKey(const std::string& menuKey) {
    const auto match = std::find_if(std::begin(tasks), std::end(tasks),
                                    [&](const Task& task) { return menuKey == task.menuKey; });
    return match == std::end(tasks) ? std::nullopt : std::optional<Task>(*match);
}

std::optional<Task> findAdministratorTask(const std::wstring& flag) {
    const auto match = std::find_if(std::begin(tasks), std::end(tasks), [&](const Task& task) {
        return task.needsAdministrator && flag == task.administratorFlag;
    });
    return match == std::end(tasks) ? std::nullopt : std::optional<Task>(*match);
}

enum class TaskResult { succeeded, failed };

TaskResult runReportingFailure(const char* actionName, const std::function<void()>& action) {
    try {
        action();
        return TaskResult::succeeded;
    } catch (const optimizer::OptimizerFailure& failure) {
        std::cout << COL_ERROR << "\"" << actionName << "\" could not finish. "
                  << optimizer::adviceFor(failure) << RESET << "\n";
        std::cout << HINT << "Details: " << failure.what() << RESET << "\n";
    }
    return TaskResult::failed;
}

void runElevated(const Task& task) {
    if (optimizer::runSelfAsAdministrator(task.administratorFlag) == optimizer::ElevatedRun::declinedByUser) {
        std::cout << WARN << "\"" << task.name << "\" was cancelled. It needs your permission to run. "
                  << "Choose it again and press Yes." << RESET << "\n";
    }
}

void runWithNeededRights(const Task& task) {
    if (task.needsAdministrator && !optimizer::runningAsAdministrator()) {
        runElevated(task);
    } else {
        task.run();
    }
}

void runChosenTask(const std::string& menuKey) {
    if (menuKey.empty()) {
        std::cout << WARN << "Please choose an option.\n" << RESET;
        return;
    }
    const std::optional<Task> task = findTaskByMenuKey(menuKey);
    if (!task) {
        std::cout << COL_ERROR << "Invalid option.\n" << RESET;
        return;
    }
    runReportingFailure(task->name, [&] { runWithNeededRights(*task); });
}

std::string menuLabel(const std::string& menuKey, const std::string& name) {
    std::string label = "[" + menuKey + "] " + name;
    label.resize(std::max(label.size(), menuColumnWidth), ' ');
    return label;
}

std::vector<std::string> menuLabels() {
    std::vector<std::string> labels;
    for (const Task& task : tasks) {
        labels.push_back(
            menuLabel(task.menuKey, std::string(task.name) + (task.needsAdministrator ? " (admin)" : "")));
    }
    labels.push_back(menuLabel(exitKey, "Exit"));
    return labels;
}

void showMenu() {
    const int menuWidth = static_cast<int>(2 * menuColumnWidth + menuColumnGap);
    const int leftPadding = std::max(0, (optimizer::getTerminalWidth() - menuWidth) / 2 - menuLeftShift);
    const std::string margin(static_cast<std::size_t>(leftPadding), ' ');
    const std::string columnGap(menuColumnGap, ' ');

    std::cout << "\n";
    const std::vector<std::string> labels = menuLabels();
    for (std::size_t labelIndex = 0; labelIndex < labels.size(); ++labelIndex) {
        const bool leftColumn = labelIndex % 2 == 0;
        if (leftColumn) {
            std::cout << margin << SECONDARY << labels[labelIndex] << RESET << columnGap;
        } else {
            std::cout << DEFAULT << labels[labelIndex] << RESET << "\n";
        }
    }

    std::cout << "\n\n"
              << margin << std::string(promptIndent, ' ') << SECONDARY << "What do you want to do? " << RESET;
}

void waitForEnter(const char* prompt) {
    std::cout << "\n\n" << prompt;
    std::string ignored;
    std::getline(std::cin, ignored);
}

void showGoodbye() {
    optimizer::clearScreen();
    std::cout << "\ngood Baii~ ♡\n";
    if (optimizer::isTrayRunning() && optimizer::userSettings().load().keepRunningWhenClosed) {
        std::cout << SECONDARY << "\nStill running beside the clock. Right-click the icon to quit." << RESET
                  << "\n";
    }
    std::cout << std::flush;
    std::this_thread::sleep_for(goodbyePause);
}

void startTray() {
    const TaskResult result = runReportingFailure("Tray icon", optimizer::startTrayIfMissing);
    if (result == TaskResult::failed) {
        waitForEnter("Press Enter to go on without it");
    }
}

void runMenu() {
    const optimizer::OpenWindowMarker openWindowMarker;
    startTray();
    for (;;) {
        optimizer::clearScreen();
        optimizer::showBanner();
        showMenu();

        std::string menuKey;
        if (!std::getline(std::cin, menuKey)) {
            return;
        }
        std::cout << "\n";
        if (menuKey == exitKey) {
            showGoodbye();
            return;
        }
        runChosenTask(menuKey);
        waitForEnter("Press Enter to go back");
    }
}

int runFromCommandLine(const Task& task) {
    const TaskResult result = runReportingFailure(task.name, task.run);
    waitForEnter("Press Enter to close");
    return result == TaskResult::succeeded ? EXIT_SUCCESS : EXIT_FAILURE;
}

}

int wmain(int argumentCount, wchar_t* arguments[]) {
    if (argumentCount > 1 && std::wstring(arguments[1]) == optimizer::trayFlag) {
        return optimizer::runTray(argumentCount > 2 ? optimizer::commandForFlag(arguments[2])
                                                    : optimizer::TrayCommand::none);
    }

    optimizer::openConsoleIfMissing();
    optimizer::configureConsole();
    optimizer::showApplicationIdentity();

    for (int argumentIndex = 1; argumentIndex < argumentCount; ++argumentIndex) {
        if (const std::optional<Task> task = findAdministratorTask(arguments[argumentIndex])) {
            return runFromCommandLine(*task);
        }
    }

    runMenu();
    return EXIT_SUCCESS;
}
