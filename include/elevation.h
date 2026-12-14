#pragma once

#include <string>

namespace optimizer {

enum class ElevatedRun { finished, declinedByUser };
enum class ElevatedStart { started, declinedByUser };

std::wstring ownExecutablePath();
bool runningAsAdministrator();
ElevatedRun runSelfAsAdministrator(const std::wstring& arguments);
ElevatedStart startSelfHiddenAsAdministrator(const std::wstring& arguments);

}
