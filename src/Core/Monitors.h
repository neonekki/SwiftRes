#pragma once
#include <string>

namespace swiftres {

bool MonitorsEnabled();
int SetMonitorDevices(bool enable, int& changed, int& failed);

} // namespace swiftres