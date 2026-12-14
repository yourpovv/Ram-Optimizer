#pragma once

#include <string>

namespace optimizer {

std::wstring startupTaskXml(const std::wstring& executablePath, const std::wstring& userSid);
bool startsWithWindows();
void turnStartupOn();
void turnStartupOff();

}
