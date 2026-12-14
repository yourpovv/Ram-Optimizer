#include "optimizer.h"
#include "memory_counters.h"
#include "windows_support.h"
#include <windows.h>
#include <winternl.h>
#include <algorithm>
#include <cstdint>
#include <iomanip>
#include <iterator>
#include <sstream>
#include <string_view>

namespace optimizer {

namespace {

constexpr std::size_t initialProcessListBytes = 512 * 1024;
constexpr std::size_t processListGrowthBytes = 64 * 1024;
constexpr LONG processListTooSmall = static_cast<LONG>(0xC0000004);

// The start of what Windows calls SYSTEM_PROCESS_INFORMATION. The Microsoft and MinGW headers name
// its fields differently, so neither version compiles with both.
struct ProcessRecord {
    ULONG nextRecordOffset;
    ULONG threadCount;
    BYTE times[48];
    UNICODE_STRING imageName;
    LONG basePriority;
    HANDLE processId;
    HANDLE parentProcessId;
    ULONG handleCount;
    ULONG sessionId;
    ULONG_PTR processKey;
    SIZE_T peakVirtualBytes;
    SIZE_T virtualBytes;
    ULONG pageFaultCount;
    SIZE_T peakWorkingSetBytes;
    SIZE_T workingSetBytes;
};

// These belong to Windows itself. They are not apps anyone can close.
constexpr std::wstring_view windowsInternalProcesses[] = {L"Memory Compression", L"Registry",
                                                          L"Secure System", L"System"};

// Microsoft does not document these numbers, so a Windows update may change what they do.
constexpr INT systemMemoryListInformation = 80;
enum class MemoryListCommand : INT {
    emptyWorkingSets = 2,
    flushModifiedList = 3,
    purgeStandbyList = 4,
    purgeLowPriorityStandbyList = 5,
};

constexpr wchar_t memoryListPrivilege[] = L"SeProfileSingleProcessPrivilege";
constexpr wchar_t fileCachePrivilege[] = L"SeIncreaseQuotaPrivilege";

std::vector<BYTE> readProcessList() {
    const auto querySystemInformation = requireFunction<decltype(&NtQuerySystemInformation)>(
        GetModuleHandleW(L"ntdll.dll"), "NtQuerySystemInformation");
    std::vector<BYTE> list(initialProcessListBytes);
    for (;;) {
        ULONG neededBytes = 0;
        const LONG status = querySystemInformation(SystemProcessInformation, list.data(),
                                                   static_cast<ULONG>(list.size()), &neededBytes);
        if (status == 0) {
            return list;
        }
        if (status != processListTooSmall) {
            throw OptimizerFailure(
                windowsErrorText("could not list processes", static_cast<unsigned long>(status)));
        }
        list.resize(neededBytes + processListGrowthBytes);
    }
}

std::wstring_view nameOf(const ProcessRecord& process) {
    return {process.imageName.Buffer, process.imageName.Length / sizeof(wchar_t)};
}

bool isApp(std::wstring_view processName) {
    return !processName.empty()
           && std::find(std::begin(windowsInternalProcesses), std::end(windowsInternalProcesses), processName)
                  == std::end(windowsInternalProcesses);
}

std::string toUtf8(std::wstring_view text) {
    const int textLength = static_cast<int>(text.size());
    const int utf8Length =
        WideCharToMultiByte(CP_UTF8, 0, text.data(), textLength, nullptr, 0, nullptr, nullptr);
    std::string utf8Text(static_cast<std::size_t>(utf8Length), '\0');
    WideCharToMultiByte(CP_UTF8, 0, text.data(), textLength, utf8Text.data(), utf8Length, nullptr, nullptr);
    return utf8Text;
}

void enablePrivilege(const wchar_t* privilegeName, const std::string& operation) {
    HANDLE rawToken = nullptr;
    if (!OpenProcessToken(GetCurrentProcess(), TOKEN_ADJUST_PRIVILEGES | TOKEN_QUERY, &rawToken)) {
        const DWORD errorCode = GetLastError();
        throw OptimizerFailure(windowsErrorText(operation + " (open process token)", errorCode));
    }
    const ScopedHandle token(rawToken);

    TOKEN_PRIVILEGES privileges{};
    privileges.PrivilegeCount = 1;
    privileges.Privileges[0].Attributes = SE_PRIVILEGE_ENABLED;
    if (!LookupPrivilegeValueW(nullptr, privilegeName, &privileges.Privileges[0].Luid)) {
        const DWORD errorCode = GetLastError();
        throw OptimizerFailure(windowsErrorText(operation + " (look up privilege)", errorCode));
    }

    const BOOL adjusted = AdjustTokenPrivileges(token.get(), FALSE, &privileges, 0, nullptr, nullptr);
    const DWORD adjustError = GetLastError();
    if (!adjusted) {
        throw OptimizerFailure(windowsErrorText(operation + " (enable privilege)", adjustError));
    }
    // AdjustTokenPrivileges succeeds even when it grants nothing. Only the error code tells.
    if (adjustError == ERROR_NOT_ALL_ASSIGNED) {
        throw PrivilegeFailure(windowsErrorText(operation + " (privilege not held)", adjustError));
    }
}

void runMemoryListCommand(MemoryListCommand command, const std::string& operation) {
    enablePrivilege(memoryListPrivilege, operation);

    using SetSystemInformation = LONG(WINAPI*)(INT, PVOID, ULONG);
    const auto setSystemInformation =
        requireFunction<SetSystemInformation>(GetModuleHandleW(L"ntdll.dll"), "NtSetSystemInformation");
    const LONG status = setSystemInformation(systemMemoryListInformation, &command, sizeof(command));
    if (status != 0) {
        throw OptimizerFailure(windowsErrorText(operation, static_cast<unsigned long>(status)));
    }
}

}

MemorySnapshot currentMemory() {
    MEMORYSTATUSEX status{};
    status.dwLength = sizeof(status);
    if (!GlobalMemoryStatusEx(&status)) {
        const DWORD errorCode = GetLastError();
        throw OptimizerFailure(windowsErrorText("could not read memory status", errorCode));
    }
    return {status.ullTotalPhys, status.ullAvailPhys};
}

MemoryBreakdown currentMemoryBreakdown() {
    const MemoryCounters counters = readMemoryCounters();
    const unsigned long long availableBytes = currentMemory().availableBytes;
    const unsigned long long freeBytes =
        availableBytes > counters.standbyBytes ? availableBytes - counters.standbyBytes : 0;
    return {counters.standbyBytes, freeBytes, counters.fileCacheBytes};
}

std::vector<ProcessEntry> runningProcesses() {
    const std::vector<BYTE> list = readProcessList();
    std::vector<ProcessEntry> processes;
    std::size_t offset = 0;
    for (;;) {
        const auto& process = *reinterpret_cast<const ProcessRecord*>(list.data() + offset);
        const std::wstring_view processName = nameOf(process);
        if (isApp(processName)) {
            const auto processId = reinterpret_cast<std::uintptr_t>(process.processId);
            processes.push_back(
                {static_cast<unsigned long>(processId), toUtf8(processName), process.workingSetBytes});
        }
        if (process.nextRecordOffset == 0) {
            return processes;
        }
        offset += process.nextRecordOffset;
    }
}

std::vector<ProcessEntry> topProcessesByWorkingSet(std::size_t maxCount) {
    std::vector<ProcessEntry> processes = runningProcesses();
    std::sort(processes.begin(), processes.end(), [](const ProcessEntry& left, const ProcessEntry& right) {
        return left.workingSetBytes > right.workingSetBytes;
    });
    processes.resize(std::min(maxCount, processes.size()));
    return processes;
}

void emptyAllWorkingSets() {
    runMemoryListCommand(MemoryListCommand::emptyWorkingSets, "could not free app memory");
}

void flushModifiedList() {
    runMemoryListCommand(MemoryListCommand::flushModifiedList, "could not flush pending writes");
}

void purgeLowPriorityStandby() {
    runMemoryListCommand(MemoryListCommand::purgeLowPriorityStandbyList,
                         "could not clear low priority leftover memory");
}

void purgeStandbyList() {
    runMemoryListCommand(MemoryListCommand::purgeStandbyList, "could not clear leftover memory");
}

void flushFileCache() {
    const std::string operation = "could not flush file cache";
    enablePrivilege(fileCachePrivilege, operation);

    // Windows reads the largest SIZE_T for both limits as "empty the cache now", not as a size.
    constexpr SIZE_T emptyCacheNow = static_cast<SIZE_T>(-1);
    if (!SetSystemFileCacheSize(emptyCacheNow, emptyCacheNow, 0)) {
        const DWORD errorCode = GetLastError();
        throw OptimizerFailure(windowsErrorText(operation, errorCode));
    }
}

std::string formatBytes(unsigned long long byteCount) {
    const bool showGigabytes = byteCount >= bytesPerGigabyte;
    const double bytesPerUnit = static_cast<double>(showGigabytes ? bytesPerGigabyte : bytesPerMegabyte);

    std::ostringstream text;
    text << std::fixed << std::setprecision(2) << static_cast<double>(byteCount) / bytesPerUnit
         << (showGigabytes ? " GB" : " MB");
    return text.str();
}

}
