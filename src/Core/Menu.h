#pragma once
#include "Config.h"
#include <string>

namespace swiftres {

bool MenuInstalled();
bool InstallMenu(const Config& config, std::wstring* error = nullptr);
bool UninstallMenu(std::wstring* error = nullptr);
bool RefreshMenuLabels(const Config& config, std::wstring* error = nullptr);
std::wstring MenuCountText();

} // namespace swiftres