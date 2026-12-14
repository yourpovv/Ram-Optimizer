#include "startup_task.h"
#include "support/test_case.h"
#include <string>

using test_support::expectEqual;

namespace {

bool taskContains(const std::wstring& text) {
    const std::wstring xml =
        optimizer::startupTaskXml(L"C:\\Program Files\\Ram Optimizer\\optimizer.exe", L"S-1-5-21-1-2-3-1001");
    return xml.find(text) != std::wstring::npos;
}

}

TEST("startupTaskXml", "starts the installed copy in the tray") {
    expectEqual(taskContains(L"<Command>C:\\Program Files\\Ram Optimizer\\optimizer.exe</Command>"), true);
    expectEqual(taskContains(L"<Arguments>--tray</Arguments>"), true);
}

TEST("startupTaskXml", "never times out") {
    expectEqual(taskContains(L"<ExecutionTimeLimit>PT0S</ExecutionTimeLimit>"), true);
}

TEST("startupTaskXml", "runs on battery power") {
    expectEqual(taskContains(L"<DisallowStartIfOnBatteries>false</DisallowStartIfOnBatteries>"), true);
    expectEqual(taskContains(L"<StopIfGoingOnBatteries>false</StopIfGoingOnBatteries>"), true);
}
