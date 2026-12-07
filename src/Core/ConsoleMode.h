#pragma once
#include <string>

namespace swiftres {

struct ConsoleResult {
    int code = 0;
    std::wstring message;
    bool ok() const { return code == 0; }
};

int ConsoleStatus();
ConsoleResult ConsoleOn(const std::wstring& monitorId = L"");
ConsoleResult ConsoleOff();
ConsoleResult ConsoleRecover();
void SetConsoleRunOnce();
void RemoveConsoleRunOnce();

} // namespace swiftres