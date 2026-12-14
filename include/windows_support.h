#pragma once

#include "failures.h"

#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <cstddef>
#include <cstring>
#include <string>

namespace optimizer {

constexpr std::size_t maxPathCharacters = 32768;

class ScopedHandle {
public:
    explicit ScopedHandle(HANDLE handle) : handle_(handle) {}
    ~ScopedHandle() {
        if (isOpen()) {
            CloseHandle(handle_);
        }
    }
    ScopedHandle(const ScopedHandle&) = delete;
    ScopedHandle& operator=(const ScopedHandle&) = delete;

    bool isOpen() const { return handle_ != nullptr; }
    HANDLE get() const { return handle_; }

private:
    HANDLE handle_;
};

std::wstring wideText(const std::string& utf8Text);
std::string windowsErrorText(const std::string& operation, unsigned long errorCode);

template <typename Function>
Function findFunction(HMODULE library, const char* functionName) {
    const FARPROC address = GetProcAddress(library, functionName);

    // Copied byte by byte because casting FARPROC to another function type is flagged by GCC.
    Function function = nullptr;
    static_assert(sizeof(function) == sizeof(address));
    std::memcpy(&function, &address, sizeof(function));
    return function;
}

template <typename Function>
Function requireFunction(HMODULE library, const char* functionName) {
    const Function function = findFunction<Function>(library, functionName);
    if (function == nullptr) {
        const DWORD errorCode = GetLastError();
        throw OptimizerFailure(windowsErrorText(std::string("could not find ") + functionName, errorCode));
    }
    return function;
}

}
