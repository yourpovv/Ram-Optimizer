#include "windows_support.h"
#include <sstream>

namespace optimizer {

std::wstring wideText(const std::string& utf8Text) {
    const int byteCount = static_cast<int>(utf8Text.size());
    const int characterCount = MultiByteToWideChar(CP_UTF8, 0, utf8Text.data(), byteCount, nullptr, 0);
    std::wstring wide(static_cast<std::size_t>(characterCount), L'\0');
    MultiByteToWideChar(CP_UTF8, 0, utf8Text.data(), byteCount, wide.data(), characterCount);
    return wide;
}

std::string windowsErrorText(const std::string& operation, unsigned long errorCode) {
    std::ostringstream text;
    text << operation << ": Windows error 0x" << std::hex << std::uppercase << errorCode;
    return text.str();
}

}
