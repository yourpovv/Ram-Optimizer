#include "startup_task.h"
#include "elevation.h"
#include "windows_support.h"
#include <oleauto.h>
#include <sddl.h>
#include <shlobj.h>
#include <taskschd.h>
#include <vector>

namespace optimizer {

namespace {

constexpr const wchar_t* taskName = L"Ram Optimizer";
constexpr const wchar_t* installFolderName = L"\\Ram Optimizer";
constexpr const wchar_t* installedFileName = L"\\optimizer.exe";

void requireSuccess(HRESULT result, const char* operation) {
    if (FAILED(result)) {
        throw OptimizerFailure(windowsErrorText(operation, static_cast<unsigned long>(result)));
    }
}

class ComSession {
public:
    ComSession() {
        requireSuccess(CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED), "could not start Windows COM");
    }
    ~ComSession() { CoUninitialize(); }
    ComSession(const ComSession&) = delete;
    ComSession& operator=(const ComSession&) = delete;
};

template <typename Interface>
class ComPointer {
public:
    ComPointer() = default;
    ~ComPointer() {
        if (pointer_ != nullptr) {
            pointer_->Release();
        }
    }
    ComPointer(const ComPointer&) = delete;
    ComPointer& operator=(const ComPointer&) = delete;

    Interface** receive() { return &pointer_; }
    Interface* operator->() const { return pointer_; }

private:
    Interface* pointer_ = nullptr;
};

class ComString {
public:
    explicit ComString(const std::wstring& text) : text_(SysAllocString(text.c_str())) {}
    ~ComString() { SysFreeString(text_); }
    ComString(const ComString&) = delete;
    ComString& operator=(const ComString&) = delete;

    BSTR get() const { return text_; }

private:
    BSTR text_;
};

class TaskFolder {
public:
    TaskFolder() {
        requireSuccess(CoCreateInstance(CLSID_TaskScheduler, nullptr, CLSCTX_INPROC_SERVER, IID_ITaskService,
                                        reinterpret_cast<void**>(service_.receive())),
                       "could not reach Task Scheduler");
        requireSuccess(service_->Connect(VARIANT{}, VARIANT{}, VARIANT{}, VARIANT{}),
                       "could not connect to Task Scheduler");
        requireSuccess(service_->GetFolder(ComString(L"\\").get(), folder_.receive()),
                       "could not open the task folder");
    }

    bool hasTask() const {
        ComPointer<IRegisteredTask> task;
        return SUCCEEDED(folder_->GetTask(ComString(taskName).get(), task.receive()));
    }

    void registerTask(const std::wstring& xml) const {
        ComPointer<IRegisteredTask> task;
        requireSuccess(folder_->RegisterTask(ComString(taskName).get(), ComString(xml).get(),
                                             TASK_CREATE_OR_UPDATE, VARIANT{}, VARIANT{},
                                             TASK_LOGON_INTERACTIVE_TOKEN, VARIANT{}, task.receive()),
                       "could not add the startup task");
    }

    void deleteTask() const {
        requireSuccess(folder_->DeleteTask(ComString(taskName).get(), 0),
                       "could not remove the startup task");
    }

private:
    ComSession session_;
    ComPointer<ITaskService> service_;
    ComPointer<ITaskFolder> folder_;
};

std::wstring currentUserSid() {
    HANDLE rawToken = nullptr;
    if (!OpenProcessToken(GetCurrentProcess(), TOKEN_QUERY, &rawToken)) {
        const DWORD errorCode = GetLastError();
        throw OptimizerFailure(windowsErrorText("could not open the process token", errorCode));
    }
    const ScopedHandle token(rawToken);

    std::vector<unsigned char> buffer(sizeof(TOKEN_USER) + SECURITY_MAX_SID_SIZE);
    DWORD returnedBytes = 0;
    LPWSTR sidText = nullptr;
    if (!GetTokenInformation(token.get(), TokenUser, buffer.data(), static_cast<DWORD>(buffer.size()),
                             &returnedBytes)
        || !ConvertSidToStringSidW(reinterpret_cast<const TOKEN_USER*>(buffer.data())->User.Sid, &sidText)) {
        const DWORD errorCode = GetLastError();
        throw OptimizerFailure(windowsErrorText("could not read your Windows account", errorCode));
    }
    const std::wstring userSid = sidText;
    LocalFree(sidText);
    return userSid;
}

std::wstring installFolder() {
    PWSTR programFiles = nullptr;
    const HRESULT result = SHGetKnownFolderPath(FOLDERID_ProgramFiles, 0, nullptr, &programFiles);
    const std::wstring folder = SUCCEEDED(result) ? programFiles + std::wstring(installFolderName) : L"";
    CoTaskMemFree(programFiles);
    requireSuccess(result, "could not find Program Files");
    return folder;
}

// The startup task runs as administrator without asking. Running it from Program Files means no
// other program can swap the file and gain those rights.
std::wstring installForStartup() {
    const std::wstring folder = installFolder();
    const std::wstring installedPath = folder + installedFileName;
    const std::wstring ownPath = ownExecutablePath();
    if (_wcsicmp(ownPath.c_str(), installedPath.c_str()) == 0) {
        return installedPath;
    }

    const bool folderReady =
        CreateDirectoryW(folder.c_str(), nullptr) != 0 || GetLastError() == ERROR_ALREADY_EXISTS;
    if (!folderReady || !CopyFileW(ownPath.c_str(), installedPath.c_str(), FALSE)) {
        const DWORD errorCode = GetLastError();
        throw OptimizerFailure(windowsErrorText("could not copy the app to Program Files", errorCode));
    }
    return installedPath;
}

}

std::wstring startupTaskXml(const std::wstring& executablePath, const std::wstring& userSid) {
    return LR"(<?xml version="1.0" encoding="UTF-16"?>
<Task version="1.2" xmlns="http://schemas.microsoft.com/windows/2004/02/mit/task">
  <RegistrationInfo>
    <Description>Starts Ram Optimizer in the tray when you sign in.</Description>
  </RegistrationInfo>
  <Triggers>
    <LogonTrigger>
      <UserId>)"
           + userSid + LR"(</UserId>
    </LogonTrigger>
  </Triggers>
  <Principals>
    <Principal id="Author">
      <UserId>)"
           + userSid + LR"(</UserId>
      <LogonType>InteractiveToken</LogonType>
      <RunLevel>HighestAvailable</RunLevel>
    </Principal>
  </Principals>
  <Settings>
    <MultipleInstancesPolicy>IgnoreNew</MultipleInstancesPolicy>
    <DisallowStartIfOnBatteries>false</DisallowStartIfOnBatteries>
    <StopIfGoingOnBatteries>false</StopIfGoingOnBatteries>
    <ExecutionTimeLimit>PT0S</ExecutionTimeLimit>
  </Settings>
  <Actions Context="Author">
    <Exec>
      <Command>)"
           + executablePath + LR"(</Command>
      <Arguments>--tray</Arguments>
    </Exec>
  </Actions>
</Task>)";
}

bool startsWithWindows() {
    return TaskFolder().hasTask();
}

void turnStartupOn() {
    TaskFolder().registerTask(startupTaskXml(installForStartup(), currentUserSid()));
}

void turnStartupOff() {
    TaskFolder().deleteTask();
}

}
