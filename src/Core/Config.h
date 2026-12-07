#pragma once
#include <string>
#include <vector>

namespace swiftres {

struct MenuItemConfig {
    std::wstring id;
    std::wstring label;
    std::wstring icon;
    int width = 1920;
    int height = 1080;
    std::wstring monitor;
    bool showHz = true;
    bool enabled = true;
};

struct MenuGroupConfig {
    std::wstring id;
    std::wstring label;
    std::wstring icon;
    bool submenu = true;
    bool enabled = true;
    std::vector<MenuItemConfig> items;
};

struct Config {
    int version = 1;
    std::wstring method = L"fast";
    bool showMonitors = true;
    bool showConsole = false;
    bool showHz = true;
    bool perMonitor = false;
    std::wstring consoleDisableMonitor;
    std::wstring cliPath;
    std::wstring displayIcon;
    std::wstring monitorIcon;
    std::wstring monitorOffIcon;
    std::wstring perMonitorIcon;
    std::wstring consoleIcon;
    std::wstring consoleOffIcon;
    std::wstring uiTitleIcon;
    std::wstring uiModulesIcon;
    std::wstring uiBuilderIcon;
    std::wstring uiIconsIcon;
    std::wstring uiDisplaysIcon;
    std::wstring uiSettingsIcon;
    std::vector<MenuGroupConfig> groups;
    std::vector<MenuItemConfig> monitorCatalog;
};

std::wstring ConfigPath();
std::wstring DefaultCliPath();
Config DefaultConfig();
bool LoadConfig(Config& config, std::wstring* error = nullptr);
bool SaveConfig(const Config& config, std::wstring* error = nullptr);
std::wstring JsonOfConfig(const Config& config);
bool ParseConfigJson(const std::wstring& text, Config& config, std::wstring* error = nullptr);
void NormalizeConfig(Config& config);
std::vector<MenuItemConfig> AllCatalogItems(const Config& config);
std::wstring ItemCaption(const Config& config, const MenuItemConfig& item, int hz, bool checked);
std::wstring MenuKeyPath();
std::wstring MenuLeafName();

} // namespace swiftres