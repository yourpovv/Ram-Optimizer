#include "tray_app.h"
#include "auto_clean.h"
#include "clean_notice.h"
#include "cleaning.h"
#include "elevation.h"
#include "resource.h"
#include "running_parts.h"
#include "settings.h"
#include "startup_task.h"
#include "tray_icon.h"
#include "tray_popup.h"
#include "usage_icon.h"
#include <shellapi.h>
#include <windowsx.h>
#include <chrono>
#include <cstdlib>
#include <memory>
#include <optional>
#include <string>
#include <thread>

namespace optimizer {

namespace {

using Clock = std::chrono::steady_clock;

constexpr UINT trayIconMessage = WM_APP + 1;
constexpr UINT cleanFinishedMessage = WM_APP + 2;
constexpr UINT performCommandMessage = WM_APP + 3;
constexpr UINT_PTR updateTimer = 1;
constexpr UINT watchedIntervalMilliseconds = 2000;
constexpr UINT idleIntervalMilliseconds = 5000;
constexpr ULONG wakeTogetherMilliseconds = 1000;

constexpr std::chrono::seconds previousTrayPatience{5};
constexpr std::chrono::milliseconds previousTrayCheckInterval{50};

constexpr std::size_t biggestAppCount = 5;

struct CleanReport {
    CleanKind kind;
    CleanOutcome outcome;
    std::string failureAdvice;
};

struct IconLook {
    unsigned usedPercent;
    int size;
    Theme theme;
    bool showsUsage;

    bool operator==(const IconLook& other) const {
        return usedPercent == other.usedPercent && size == other.size && theme == other.theme
               && showsUsage == other.showsUsage;
    }
};

CleanReport cleanAndReport(CleanKind kind) {
    CleanReport report{kind, {}, {}};
    try {
        report.outcome = runClean(kind);
    } catch (const OptimizerFailure& failure) {
        report.failureAdvice = adviceFor(failure);
    }
    return report;
}

template <typename Reading>
std::optional<Reading> readIfPossible(Reading (*read)()) {
    try {
        return read();
    } catch (const OptimizerFailure&) {
        // The menu shows this reading as missing. It must still open, because Quit is in it.
        return std::nullopt;
    }
}

bool isFullScreenAppRunning() {
    QUERY_USER_NOTIFICATION_STATE state = QUNS_ACCEPTS_NOTIFICATIONS;
    SHQueryUserNotificationState(&state);
    return state == QUNS_BUSY || state == QUNS_RUNNING_D3D_FULL_SCREEN || state == QUNS_PRESENTATION_MODE;
}

// Windows has no documented way to darken the thin frame around a classic menu. This is the
// uxtheme entry File Explorer uses. Without it the menu still works, with a light frame.
void allowDarkMenuFrame() {
    constexpr WORD setPreferredAppModeOrdinal = 135;
    constexpr int followSystemTheme = 1;
    using SetPreferredAppMode = int(WINAPI*)(int);

    const HMODULE themeLibrary = LoadLibraryExW(L"uxtheme.dll", nullptr, LOAD_LIBRARY_SEARCH_SYSTEM32);
    if (themeLibrary != nullptr) {
        if (const auto setMode = findFunction<SetPreferredAppMode>(
                themeLibrary, MAKEINTRESOURCEA(setPreferredAppModeOrdinal))) {
            setMode(followSystemTheme);
        }
    }
}

bool previousTrayClosedInTime() {
    const Clock::time_point deadline = Clock::now() + previousTrayPatience;
    while (isTrayRunning()) {
        if (Clock::now() >= deadline) {
            return false;
        }
        std::this_thread::sleep_for(previousTrayCheckInterval);
    }
    return true;
}

class TrayApp {
public:
    TrayApp();
    ~TrayApp();
    TrayApp(const TrayApp&) = delete;
    TrayApp& operator=(const TrayApp&) = delete;

    int run(TrayCommand firstCommand);

private:
    static LRESULT CALLBACK receive(HWND window, UINT message, WPARAM wordValue, LPARAM longValue);
    LRESULT handle(UINT message, WPARAM wordValue, LPARAM longValue);
    void handleIconEvent(UINT event, POINT anchor);

    void update();
    void scheduleUpdates();
    void refreshIcon();
    void autoCleanIfNeeded();
    void followWindow();

    void showMenu(POINT anchor);
    TrayState memoryState() const;
    TrayState fullState() const;

    void perform(TrayCommand command);
    void performHere(TrayCommand command);
    void continueAsAdministrator(TrayCommand command);
    void setAutoClean(unsigned long freeBelowGigabytes);
    void toggle(bool Settings::* option);
    void startClean(CleanKind kind);
    void finishClean(const CleanReport& report);
    void reportCleanFailure(const CleanReport& report);

    void notify(const std::wstring& title, const std::wstring& text,
                NoticeTiming timing = NoticeTiming::always, TrayCommand commandOnClick = TrayCommand::none);

    const bool elevated_ = runningAsAdministrator();
    const SettingsStore store_ = userSettings();
    Settings settings_ = store_.load();
    const UINT taskbarCreatedMessage_ = RegisterWindowMessageW(L"TaskbarCreated");

    HWND window_ = nullptr;
    std::optional<TrayIcon> icon_;
    std::optional<IconLook> shownLook_;
    std::unique_ptr<TrayPopup> popup_;
    TrayCommand commandOnNoticeClick_ = TrayCommand::none;

    std::thread cleaner_;
    bool cleaning_ = false;
    Clock::time_point lastClean_ = Clock::now() - autoCleanCooldown;
    bool windowWasOpen_ = isWindowOpen();
    UINT updateInterval_ = 0;
    Theme theme_ = currentTheme();
};

TrayApp::TrayApp() {
    WNDCLASSW windowClass{};
    windowClass.lpfnWndProc = receive;
    windowClass.hInstance = GetModuleHandleW(nullptr);
    windowClass.lpszClassName = trayWindowClass;
    RegisterClassW(&windowClass);
    window_ = CreateWindowExW(WS_EX_TOOLWINDOW, trayWindowClass, L"Ram Optimizer Tray", WS_POPUP, 0, 0, 0, 0,
                              nullptr, nullptr, windowClass.hInstance, this);
    if (window_ == nullptr) {
        const DWORD errorCode = GetLastError();
        throw OptimizerFailure(windowsErrorText("could not create the tray window", errorCode));
    }
    // Explorer runs without administrator rights, so Windows would block these messages otherwise.
    for (const UINT message : {taskbarCreatedMessage_, UINT{WM_SETTINGCHANGE}, UINT{WM_SYSCOLORCHANGE}}) {
        ChangeWindowMessageFilterEx(window_, message, MSGFLT_ALLOW, nullptr);
    }
    icon_.emplace(window_, trayIconMessage);
}

TrayApp::~TrayApp() {
    if (cleaner_.joinable()) {
        cleaner_.join();
    }
}

int TrayApp::run(TrayCommand firstCommand) {
    refreshIcon();
    scheduleUpdates();

    const bool autoCleanPaused = settings_.autoCleanBelowGigabytes != autoCleanOff && !elevated_;
    if (firstCommand != TrayCommand::none) {
        PostMessageW(window_, performCommandMessage, static_cast<WPARAM>(firstCommand), 0);
    } else if (autoCleanPaused) {
        notify(L"Auto clean is paused", L"It needs your permission. Click here to turn it back on.",
               NoticeTiming::unlessBusy, autoCleanCommandFor(settings_.autoCleanBelowGigabytes));
    }

    MSG message{};
    while (GetMessageW(&message, nullptr, 0, 0) > 0) {
        TranslateMessage(&message);
        DispatchMessageW(&message);
    }
    return static_cast<int>(message.wParam);
}

LRESULT CALLBACK TrayApp::receive(HWND window, UINT message, WPARAM wordValue, LPARAM longValue) {
    if (message == WM_NCCREATE) {
        const auto* creation = reinterpret_cast<const CREATESTRUCTW*>(longValue);
        SetWindowLongPtrW(window, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(creation->lpCreateParams));
        static_cast<TrayApp*>(creation->lpCreateParams)->window_ = window;
    }
    auto* app = reinterpret_cast<TrayApp*>(GetWindowLongPtrW(window, GWLP_USERDATA));
    if (app == nullptr) {
        return DefWindowProcW(window, message, wordValue, longValue);
    }

    try {
        return app->handle(message, wordValue, longValue);
    } catch (const OptimizerFailure& failure) {
        app->notify(L"That did not work", wideText(adviceFor(failure)));
        return 0;
    }
}

LRESULT TrayApp::handle(UINT message, WPARAM wordValue, LPARAM longValue) {
    if (message == taskbarCreatedMessage_) {
        icon_->addAgain();
        return 0;
    }

    switch (message) {
        case trayIconMessage:
            handleIconEvent(LOWORD(longValue), {GET_X_LPARAM(wordValue), GET_Y_LPARAM(wordValue)});
            return 0;
        case cleanFinishedMessage:
            finishClean(*std::unique_ptr<CleanReport>(reinterpret_cast<CleanReport*>(longValue)));
            return 0;
        case performCommandMessage:
            performHere(static_cast<TrayCommand>(wordValue));
            return 0;
        case WM_SETTINGCHANGE:
        case WM_SYSCOLORCHANGE:
            theme_ = currentTheme();
            refreshIcon();
            return 0;
        case WM_TIMER:
            update();
            return 0;
        case WM_MEASUREITEM:
            popup_->measure(*reinterpret_cast<MEASUREITEMSTRUCT*>(longValue));
            return TRUE;
        case WM_DRAWITEM:
            popup_->paint(*reinterpret_cast<const DRAWITEMSTRUCT*>(longValue));
            return TRUE;
        case WM_MENUCHAR:
            return popup_->findByFirstLetter(reinterpret_cast<HMENU>(longValue), LOWORD(wordValue));
        case WM_ENTERIDLE:
            if (wordValue == MSGF_MENU && popup_) {
                popup_->rememberMenuWindow(reinterpret_cast<HWND>(longValue));
            }
            return 0;
        case WM_DESTROY:
            icon_.reset();
            PostQuitMessage(EXIT_SUCCESS);
            return 0;
        default:
            return DefWindowProcW(window_, message, wordValue, longValue);
    }
}

void TrayApp::handleIconEvent(UINT event, POINT anchor) {
    switch (event) {
        case NIN_SELECT:
        case NIN_KEYSELECT:
            perform(TrayCommand::openWindow);
            break;
        case WM_CONTEXTMENU:
            showMenu(anchor);
            break;
        case NIN_BALLOONUSERCLICK:
            perform(commandOnNoticeClick_);
            break;
        default:
            break;
    }
}

void TrayApp::update() {
    icon_->addIfMissing();
    refreshIcon();
    if (popup_) {
        popup_->updateUsage(usageRow(memoryState()));
    }
    followWindow();
    autoCleanIfNeeded();
    scheduleUpdates();
}

void TrayApp::scheduleUpdates() {
    const UINT interval = popup_ || windowWasOpen_ ? watchedIntervalMilliseconds : idleIntervalMilliseconds;
    if (interval != updateInterval_) {
        // The slack lets Windows wake the processor once for several programs instead of once for each.
        SetCoalescableTimer(window_, updateTimer, interval, nullptr, wakeTogetherMilliseconds);
        updateInterval_ = interval;
    }
}

void TrayApp::refreshIcon() {
    TrayState state;
    state.memory = currentMemory();
    state.settings = settings_;
    state.elevated = elevated_;
    state.cleaning = cleaning_;

    const int size = GetSystemMetricsForDpi(SM_CXSMICON, GetDpiForWindow(window_));
    const IconLook look{usedPercentOf(state.memory), size, theme_, settings_.showUsageOnIcon};
    if (shownLook_ && *shownLook_ == look) {
        icon_->updateTooltip(trayTooltip(state));
        return;
    }

    const HICON newIcon =
        look.showsUsage
            ? createUsageIcon(look.usedPercent, size, usageColor(paletteFor(look.theme), look.usedPercent))
            : static_cast<HICON>(LoadImageW(GetModuleHandleW(nullptr), MAKEINTRESOURCEW(APPLICATION_ICON_ID),
                                            IMAGE_ICON, size, size, LR_DEFAULTCOLOR));
    icon_->show(newIcon, trayTooltip(state));
    shownLook_ = look;
}

void TrayApp::autoCleanIfNeeded() {
    const bool ready = settings_.autoCleanBelowGigabytes != autoCleanOff && elevated_ && !cleaning_;
    if (!ready) {
        return;
    }

    AutoCleanMoment moment;
    moment.memory = currentMemoryBreakdown();
    moment.sinceLastClean = std::chrono::duration_cast<std::chrono::seconds>(Clock::now() - lastClean_);
    moment.fullScreenAppRunning = isFullScreenAppRunning();
    if (isTimeToAutoClean(moment, settings_.autoCleanBelowGigabytes * bytesPerGigabyte,
                          settings_.waitForFullScreenApps)) {
        startClean(CleanKind::leftoverOnly);
    }
}

void TrayApp::followWindow() {
    const bool open = isWindowOpen();
    const bool justClosed = windowWasOpen_ && !open;
    windowWasOpen_ = open;
    if (!justClosed) {
        return;
    }

    if (!settings_.keepRunningWhenClosed) {
        DestroyWindow(window_);
    } else if (!settings_.trayExplained) {
        notify(L"Still running beside the clock", L"Right-click the icon for options, or to quit.");
        toggle(&Settings::trayExplained);
    }
}

void TrayApp::showMenu(POINT anchor) {
    if (popup_) {
        return;
    }
    // Windows reports the scale of the screen a window is on, so move there before asking.
    SetWindowPos(window_, nullptr, anchor.x, anchor.y, 0, 0, SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE);
    popup_ = std::make_unique<TrayPopup>(window_, trayMenuRows(fullState()), paletteFor(theme_),
                                         GetDpiForWindow(window_));
    scheduleUpdates();
    const TrayCommand chosen = popup_->choose(anchor);
    popup_.reset();
    scheduleUpdates();
    perform(chosen);
}

TrayState TrayApp::memoryState() const {
    TrayState state;
    state.memory = currentMemory();
    state.breakdown = readIfPossible(currentMemoryBreakdown);
    return state;
}

TrayState TrayApp::fullState() const {
    TrayState state = memoryState();
    state.settings = settings_;
    state.biggestApps = biggestApps(runningProcesses(), biggestAppCount);
    state.elevated = elevated_;
    state.cleaning = cleaning_;
    state.startsWithWindows = readIfPossible(optimizer::startsWithWindows);
    return state;
}

void TrayApp::perform(TrayCommand command) {
    if (needsAdministrator(command) && !elevated_) {
        continueAsAdministrator(command);
    } else {
        performHere(command);
    }
}

void TrayApp::performHere(TrayCommand command) {
    switch (command) {
        case TrayCommand::none:
            break;
        case TrayCommand::openWindow:
            showOrOpenWindow();
            break;
        case TrayCommand::freeUpMemory:
            startClean(CleanKind::freeUp);
            break;
        case TrayCommand::deepClean:
            startClean(CleanKind::deepClean);
            break;
        case TrayCommand::turnAutoCleanOff:
        case TrayCommand::autoCleanBelowOneGigabyte:
        case TrayCommand::autoCleanBelowTwoGigabytes:
        case TrayCommand::autoCleanBelowFourGigabytes:
            setAutoClean(autoCleanGigabytesFor(command));
            break;
        case TrayCommand::toggleWaitForFullScreenApps:
            toggle(&Settings::waitForFullScreenApps);
            break;
        case TrayCommand::toggleNotifyAfterAutoClean:
            toggle(&Settings::notifyAfterAutoClean);
            break;
        case TrayCommand::turnStartupOn:
            turnStartupOn();
            notify(L"Starts with Windows", L"Ram Optimizer will be beside the clock when you sign in.");
            break;
        case TrayCommand::turnStartupOff:
            turnStartupOff();
            break;
        case TrayCommand::toggleKeepRunning:
            toggle(&Settings::keepRunningWhenClosed);
            break;
        case TrayCommand::toggleUsageOnIcon:
            toggle(&Settings::showUsageOnIcon);
            refreshIcon();
            break;
        case TrayCommand::quit:
            DestroyWindow(window_);
            break;
    }
}

void TrayApp::continueAsAdministrator(TrayCommand command) {
    const std::wstring arguments = std::wstring(trayFlag) + L" " + flagFor(command);
    if (startSelfHiddenAsAdministrator(arguments) == ElevatedStart::started) {
        DestroyWindow(window_);
    }
}

void TrayApp::setAutoClean(unsigned long freeBelowGigabytes) {
    settings_.autoCleanBelowGigabytes = freeBelowGigabytes;
    store_.save(settings_);
    refreshIcon();
}

void TrayApp::toggle(bool Settings::* option) {
    settings_.*option = !(settings_.*option);
    store_.save(settings_);
}

void TrayApp::startClean(CleanKind kind) {
    if (cleaning_) {
        return;
    }
    if (cleaner_.joinable()) {
        cleaner_.join();
    }
    cleaning_ = true;
    refreshIcon();
    cleaner_ = std::thread([window = window_, kind] {
        auto report = std::make_unique<CleanReport>(cleanAndReport(kind));
        if (PostMessageW(window, cleanFinishedMessage, 0, reinterpret_cast<LPARAM>(report.get()))) {
            static_cast<void>(report.release());
        }
    });
}

void TrayApp::finishClean(const CleanReport& report) {
    cleaning_ = false;
    lastClean_ = Clock::now();
    refreshIcon();

    const bool automatic = report.kind == CleanKind::leftoverOnly;
    if (!report.failureAdvice.empty()) {
        reportCleanFailure(report);
    } else if (!automatic || settings_.notifyAfterAutoClean) {
        const CleanNotice notice = cleanNotice(report.outcome, report.kind);
        notify(notice.title, notice.text, automatic ? NoticeTiming::unlessBusy : NoticeTiming::always);
    }
}

void TrayApp::reportCleanFailure(const CleanReport& report) {
    const std::wstring advice = wideText(report.failureAdvice);
    if (report.kind == CleanKind::leftoverOnly) {
        setAutoClean(autoCleanOff);
        notify(L"Auto clean is now off", advice);
    } else {
        notify(L"Could not clean memory", advice);
    }
}

void TrayApp::notify(const std::wstring& title, const std::wstring& text, NoticeTiming timing,
                     TrayCommand commandOnClick) {
    commandOnNoticeClick_ = commandOnClick;
    if (icon_) {
        icon_->notify(title, text, timing);
    }
}

}

int runTray(TrayCommand firstCommand) {
    FreeConsole();
    if (!previousTrayClosedInTime()) {
        return EXIT_SUCCESS;
    }
    allowDarkMenuFrame();
    return TrayApp().run(firstCommand);
}

}
