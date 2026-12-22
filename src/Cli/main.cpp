#include "../Core/Config.h"
#include "../Core/ConsoleMode.h"
#include "../Core/Display.h"
#include "../Core/Menu.h"
#include "../Core/Monitors.h"
#include "../Core/Util.h"
#include <windows.h>
#include <shellapi.h>
#include <vector>
#include <string>

using namespace swiftres;

static const wchar_t* kVersion = L"1.3.0";

static bool g_consoleTried = false;
static bool g_console = false;

static bool EnsureConsole() {
    if (!g_consoleTried) {
        g_consoleTried = true;
        if (GetConsoleWindow() != nullptr) g_console = true;
        else if (AttachConsole(ATTACH_PARENT_PROCESS)) g_console = true;
    }
    return g_console;
}

static void Out(const std::wstring& text) {
    std::wstring line = text + L"\r\n";
    std::string utf8 = WideToUtf8(line);
    HANDLE std = GetStdHandle(STD_OUTPUT_HANDLE);
    if (std != nullptr && std != INVALID_HANDLE_VALUE && GetFileType(std) != FILE_TYPE_UNKNOWN) {
        DWORD written = 0;
        WriteFile(std, utf8.data(), (DWORD)utf8.size(), &written, nullptr);
        return;
    }
    if (!EnsureConsole()) return;
    HANDLE h = CreateFileW(L"CONOUT$", GENERIC_WRITE, FILE_SHARE_WRITE | FILE_SHARE_READ,
                           nullptr, OPEN_EXISTING, 0, nullptr);
    if (h == INVALID_HANDLE_VALUE) return;
    DWORD written = 0;
    WriteFile(h, utf8.data(), (DWORD)utf8.size(), &written, nullptr);
    CloseHandle(h);
}

static int Fail(const std::wstring& message, int code = 1) {
    LogLine(L"last.log", L"error: " + message);
    if (EnsureConsole()) {
        Out(L"error: " + message);
    } else {
        ShowErrorBox(message);
    }
    return code ? code : 1;
}

static int Usage() {
    std::wstring text =
        L"SwiftRes command line\r\n"
        L"\r\n"
        L"  swiftres <width> <height> [displayIndex]\r\n"
        L"  swiftres apply <width> <height> [--monitor <id|index>]\r\n"
        L"  swiftres cycle <WxH> <WxH> [...] [--monitor <id|index>]\r\n"
        L"  swiftres modes [--monitor <id|index>]\r\n"
        L"  swiftres install [--cli <path>] [--default \"list\"]\r\n"
        L"  swiftres uninstall-menu\r\n"
        L"  swiftres refresh-labels\r\n"
        L"  swiftres mon on|off|status\r\n"
        L"  swiftres console on|off|status|recover\r\n"
        L"  swiftres method fast|legacy|status\r\n"
        L"  swiftres info\r\n"
        L"  swiftres selftest [file]\r\n"
        L"  swiftres config path|show|export <file>|import <file>\r\n"
        L"  swiftres version";
    if (EnsureConsole()) Out(text);
    else MessageBoxW(nullptr, text.c_str(), L"SwiftRes", MB_ICONINFORMATION | MB_OK);
    return 2;
}

static bool LoadOrReport(Config& config) {
    std::wstring error;
    if (!LoadConfig(config, &error)) {
        Fail(error);
        return false;
    }
    return true;
}

static std::wstring PrimaryGdi() {
    std::wstring gdi = PrimaryGdiName();
    if (!gdi.empty()) return gdi;
    std::vector<DISPLAYCONFIG_PATH_INFO> paths;
    std::vector<DISPLAYCONFIG_MODE_INFO> modes;
    if (QueryActive(paths, modes) == 0 && !paths.empty()) return SourceName(paths[0]);
    return L"";
}

static int InstallCommand(const std::vector<std::wstring>& args) {
    Config config;
    if (!LoadOrReport(config)) return 1;

    std::wstring defaultList;
    std::wstring cliOverride;
    for (size_t i = 1; i < args.size(); i++) {
        if (EqualsIgnoreCase(args[i], L"--cli") && i + 1 < args.size()) {
            cliOverride = args[++i];
        } else if (EqualsIgnoreCase(args[i], L"--default") && i + 1 < args.size()) {
            defaultList = args[++i];
        }
    }

    if (!defaultList.empty()) {
        std::vector<MenuItemConfig> items;
        int n = 0;
        for (auto& token : SplitWs(defaultList)) {
            size_t x = token.find_first_of(L"xX");
            if (x == std::wstring::npos) continue;
            int w = _wtoi(token.substr(0, x).c_str());
            int h = _wtoi(token.substr(x + 1).c_str());
            if (w < 320 || h < 200 || w > 16384 || h > 16384) continue;
            MenuItemConfig item;
            item.id = L"quick-" + std::to_wstring(++n);
            item.width = w;
            item.height = h;
            items.push_back(item);
        }
        if (items.empty()) return Fail(L"The --default list contains no valid resolutions.");
        bool replaced = false;
        for (auto& group : config.groups) {
            if (EqualsIgnoreCase(group.id, L"quick")) {
                group.items = items;
                replaced = true;
                break;
            }
        }
        if (!replaced) {
            MenuGroupConfig group;
            group.id = L"quick";
            group.label = L"Quick";
            group.items = items;
            config.groups.insert(config.groups.begin(), group);
        }
    }

    if (!cliOverride.empty()) config.cliPath = cliOverride;
    if (config.cliPath.empty() || !FileExists(config.cliPath)) {
        std::wstring own = ExePath();
        if (EqualsIgnoreCase(FileName(own), L"SwiftResCli.exe")) config.cliPath = own;
        else config.cliPath = DefaultCliPath();
    }

    std::wstring error;
    if (!SaveConfig(config, &error)) return Fail(error);
    if (!InstallMenu(config, &error)) return Fail(error);

    Out(Format(L"Menu installed: %s items.", MenuCountText().c_str()));
    Out(L"Commands: " + config.cliPath);
    Out(L"Config:   " + ConfigPath());
    LogLine(L"install.log", L"installed " + MenuCountText() + L" items");
    return 0;
}

static int MonCommand(const std::vector<std::wstring>& args) {
    if (args.size() < 2) return Fail(L"Usage: swiftres mon on|off|status");
    std::wstring action = ToLower(args[1]);
    if (action == L"status") {
        int state = MonitorsEnabled() ? 1 : 0;
        WriteTextFileUtf8(LogPath(L"monitor-status.txt"), std::to_wstring(state));
        Out(std::to_wstring(state));
        return 0;
    }
    if (action != L"on" && action != L"off") return Fail(L"Unknown monitor action: " + action);

    Config config;
    if (!LoadOrReport(config)) return 1;

    if (action == L"on") {
        if (!MonitorsEnabled()) {
            if (!IsAdmin()) return RunElevatedSelf(L"mon on");
            int changed = 0, failed = 0;
            int err = SetMonitorDevices(true, changed, failed);
            Sleep(700);
            LogLine(L"mon.log", Format(L"on  enabled=%d failed=%d err=%d", changed, failed, err));
            if (!MonitorsEnabled())
                return Fail(L"Could not turn the monitors back on.\r\n\r\n"
                            L"Open Device Manager and enable the monitors under Monitors, or reboot.");
        }
        std::wstring error;
        RefreshMenuLabels(config, &error);
        Out(L"Monitors are on.");
        return 0;
    }

    if (!MonitorsEnabled()) {
        Out(L"Monitors are already off.");
        return 1;
    }
    if (!IsAdmin()) return RunElevatedSelf(L"mon off");
    int changed = 0, failed = 0;
    int err = SetMonitorDevices(false, changed, failed);
    Sleep(500);
    LogLine(L"mon.log", Format(L"off  disabled=%d failed=%d err=%d", changed, failed, err));
    if (!MonitorsEnabled()) {
        std::wstring error;
        RefreshMenuLabels(config, &error);
        Out(L"Monitors are off.");
        return 0;
    }
    return Fail(Format(L"Windows did not turn off all monitors.\r\n\r\nDisabled: %d, failed: %d%s",
                       changed, failed, err ? (L" (Windows error " + std::to_wstring(err) + L")").c_str() : L""));
}

static int ConsoleCommandLine(const std::vector<std::wstring>& args) {
    if (args.size() < 2) return Fail(L"Usage: swiftres console on|off|status|recover");
    std::wstring action = ToLower(args[1]);
    if (action == L"status") {
        int state = ConsoleStatus();
        WriteTextFileUtf8(LogPath(L"console-status.txt"), std::to_wstring(state));
        Out(std::to_wstring(state));
        return 0;
    }

    Config config;
    if (!LoadOrReport(config)) return 1;

    ConsoleResult result;
    if (action == L"on") result = ConsoleOn(config.consoleDisableMonitor);
    else if (action == L"off") result = ConsoleOff();
    else if (action == L"recover") result = ConsoleRecover();
    else return Fail(L"Unknown console action: " + action);

    LogLine(L"console.log", action + L"  " + result.message);
    RefreshMenuLabels(config, nullptr);

    if (result.code == 0 || result.code == 1) {
        Out(result.message);
        return result.code;
    }
    return Fail(result.message, result.code);
}

static int MethodCommand(const std::vector<std::wstring>& args) {
    Config config;
    if (!LoadOrReport(config)) return 1;
    std::wstring action = args.size() >= 2 ? ToLower(args[1]) : L"status";
    if (action == L"status") {
        WriteTextFileUtf8(LogPath(L"method.txt"), config.method);
        Out(config.method);
        return 0;
    }
    if (action != L"fast" && action != L"legacy")
        return Fail(L"Usage: swiftres method fast|legacy|status");
    config.method = action;
    std::wstring error;
    if (!SaveConfig(config, &error)) return Fail(error);
    LogLine(L"install.log", L"switching method set to " + action);
    std::wstring refreshError;
    RefreshMenuLabels(config, &refreshError);
    Out(L"Switching method: " + action);
    return 0;
}

static int ApplyCommand(int width, int height, const std::wstring& monitor, int displayIndex) {
    Config config;
    if (!LoadOrReport(config)) return 1;

    bool consoleActive = ConsoleStatus() == 1;
    SwitchResult result = SetResolution(width, height, monitor, displayIndex,
                                        EqualsIgnoreCase(config.method, L"legacy"),
                                        !consoleActive);
    LogLine(L"last.log", result.message);
    if (!result.ok()) return Fail(result.message, result.code);
    Out(result.message);
    std::wstring error;
    RefreshMenuLabels(config, &error);
    return 0;
}

// Pulls "--monitor <id|index>" out of args[1..]; returns the remaining positional args.
static std::vector<std::wstring> SplitMonitorArg(const std::vector<std::wstring>& args,
                                                 std::wstring& monitor, int& displayIndex) {
    std::vector<std::wstring> rest;
    for (size_t i = 1; i < args.size(); i++) {
        if (EqualsIgnoreCase(args[i], L"--monitor") && i + 1 < args.size()) {
            std::wstring value = args[++i];
            bool numeric = !value.empty();
            for (wchar_t c : value) if (c < L'0' || c > L'9') numeric = false;
            if (numeric) displayIndex = _wtoi(value.c_str());
            else monitor = value;
        } else {
            rest.push_back(args[i]);
        }
    }
    return rest;
}

static const DisplayInfo* PickDisplay(const std::vector<DisplayInfo>& displays,
                                      const std::wstring& monitor, int displayIndex) {
    for (auto& d : displays) {
        if (displayIndex >= 0 ? d.index == displayIndex
                              : monitor.empty() ? d.primary : EqualsIgnoreCase(d.id, monitor))
            return &d;
    }
    if (displayIndex < 0 && monitor.empty() && !displays.empty()) return &displays[0];
    return nullptr;
}

static bool ParseRes(const std::wstring& token, int& w, int& h) {
    size_t x = token.find_first_of(L"xX");
    if (x == std::wstring::npos) return false;
    w = _wtoi(token.substr(0, x).c_str());
    h = _wtoi(token.substr(x + 1).c_str());
    return w >= 320 && h >= 200 && w <= 16384 && h <= 16384;
}

static int ModesCommand(const std::vector<std::wstring>& args) {
    std::wstring monitor;
    int displayIndex = -1;
    SplitMonitorArg(args, monitor, displayIndex);
    auto displays = ActiveDisplays();
    const DisplayInfo* d = PickDisplay(displays, monitor, displayIndex);
    if (!d) return Fail(L"That monitor is not active.");
    std::wstring text = Format(L"%s (%s) supports:\r\n", d->name.c_str(), d->gdi.c_str());
    for (auto& m : SupportedModes(d->gdi)) {
        bool current = m.width == d->width && m.height == d->height;
        text += Format(L"  %dx%d @ %dHz%s\r\n", m.width, m.height, m.hz, current ? L"  (current)" : L"");
    }
    if (EnsureConsole()) {
        for (auto& line : Split(text, L'\n'))
            if (!Trim(line).empty()) Out(line.substr(0, line.find_last_not_of(L"\r") + 1));
    } else {
        MessageBoxW(nullptr, text.c_str(), L"SwiftRes modes", MB_ICONINFORMATION | MB_OK);
    }
    return 0;
}

// Switches to the entry after the current resolution, so one hotkey can toggle between presets.
static int CycleCommand(const std::vector<std::wstring>& args) {
    std::wstring monitor;
    int displayIndex = -1;
    std::vector<std::pair<int, int>> list;
    for (auto& token : SplitMonitorArg(args, monitor, displayIndex)) {
        for (auto& part : SplitWs(token)) {
            int w = 0, h = 0;
            if (ParseRes(part, w, h)) list.push_back({ w, h });
        }
    }
    if (list.size() < 2) return Fail(L"Usage: swiftres cycle <WxH> <WxH> [...] [--monitor <id|index>]");
    auto displays = ActiveDisplays();
    const DisplayInfo* d = PickDisplay(displays, monitor, displayIndex);
    if (!d) return Fail(L"That monitor is not active. Check the connection or run Monitors On.");
    size_t next = 0;
    for (size_t i = 0; i < list.size(); i++)
        if (list[i].first == d->width && list[i].second == d->height) { next = (i + 1) % list.size(); break; }
    return ApplyCommand(list[next].first, list[next].second, d->id, -1);
}

static int InfoCommand() {
    Config config;
    std::wstring configError;
    bool configOk = LoadConfig(config, &configError);

    std::wstring text;
    text += L"SwiftRes " + std::wstring(kVersion) + L"\r\n";
    text += L"exe=" + ExePath() + L"\r\n";
    text += L"config=" + ConfigPath() + L"\r\n";
    text += L"admin=" + std::wstring(IsAdmin() ? L"1" : L"0") + L"\r\n";
    text += L"menu=" + std::wstring(MenuInstalled() ? L"installed" : L"absent") + L"\r\n";
    text += L"monitors=" + std::wstring(MonitorsEnabled() ? L"on" : L"off") + L"\r\n";
    text += L"console=" + std::to_wstring(ConsoleStatus()) + L"\r\n";
    text += L"method=" + (configOk ? config.method : L"(config error)") + L"\r\n";
    text += L"primary=" + PrimaryGdi() + L"\r\n";
    if (!configOk) text += L"configError=" + configError + L"\r\n";

    std::vector<DISPLAYCONFIG_PATH_INFO> paths;
    std::vector<DISPLAYCONFIG_MODE_INFO> modes;
    int err = QueryActive(paths, modes);
    text += L"query=" + std::to_wstring(err) + L"\r\n";
    if (err == 0) {
        for (auto& d : ActiveDisplays()) {
            text += Format(L"display[%d]=%s %dx%d target=%dx%d@%.2f gdi=%s id=%s%s\r\n",
                           d.index, d.name.c_str(), d.width, d.height, d.targetWidth, d.targetHeight,
                           d.hz, d.gdi.c_str(), d.id.c_str(), d.primary ? L" primary" : L"");
        }
    }
    WriteTextFileUtf8(LogPath(L"info.txt"), text);
    if (EnsureConsole()) {
        for (auto& line : Split(text, L'\n')) Out(Trim(line));
    } else {
        MessageBoxW(nullptr, text.c_str(), L"SwiftRes info", MB_ICONINFORMATION | MB_OK);
    }
    return 0;
}

static int SelfTest(const std::vector<std::wstring>& args) {
    std::wstring outPath = args.size() >= 2 ? args[1] : LogPath(L"selftest.txt");
    Config config;
    LoadConfig(config, nullptr);
    std::wstring text;
    text += L"version=" + std::wstring(kVersion) + L"\r\n";
    text += L"exe=" + ExePath() + L"\r\n";
    text += L"admin=" + std::wstring(IsAdmin() ? L"1" : L"0") + L"\r\n";
    text += L"monitorsOn=" + std::wstring(MonitorsEnabled() ? L"1" : L"0") + L"\r\n";
    text += L"consoleMode=" + std::to_wstring(ConsoleStatus()) + L"\r\n";
    text += L"method=" + config.method + L"\r\n";
    text += L"primaryGdi=" + PrimaryGdi() + L"\r\n";

    std::vector<DISPLAYCONFIG_PATH_INFO> paths;
    std::vector<DISPLAYCONFIG_MODE_INFO> modes;
    int err = QueryActive(paths, modes);
    text += Format(L"query=%d paths=%d modes=%d\r\n", err, (int)paths.size(), (int)modes.size());
    if (err == 0) {
        for (auto& d : ActiveDisplays()) {
            text += Format(L"display[%d] gdi=%s name=%s id=%s\r\n", d.index, d.gdi.c_str(),
                           d.name.c_str(), d.id.c_str());
            text += Format(L"  state=1 %dx%d target=%dx%d@%.2f\r\n", d.width, d.height,
                           d.targetWidth, d.targetHeight, d.hz);
            DEVMODEW dm{};
            if (TryCurrentMode(d.gdi, dm)) {
                text += Format(L"  devmode=%dx%d@%d pos=%d,%d bpp=%d\r\n",
                               (int)dm.dmPelsWidth, (int)dm.dmPelsHeight, (int)dm.dmDisplayFrequency,
                               dm.dmPosition.x, dm.dmPosition.y, (int)dm.dmBitsPerPel);
            }
            const wchar_t* test[] = { L"1920x1080", L"1728x1080", L"1440x1080", L"1280x960",
                                      L"2560x1440", L"3840x2160" };
            for (auto t : test) {
                std::wstring s = t;
                size_t x = s.find(L'x');
                int w = _wtoi(s.substr(0, x).c_str());
                int h = _wtoi(s.substr(x + 1).c_str());
                text += Format(L"  maxHz %s=%d\r\n", t, MaxHz(d.gdi, w, h));
            }
        }
    }
    EnsureDir(BaseDir());
    WriteTextFileUtf8(outPath, text);
    Out(L"Self test written to " + outPath);
    return 0;
}

static int ConfigCommand(const std::vector<std::wstring>& args) {
    std::wstring action = args.size() >= 2 ? ToLower(args[1]) : L"path";
    if (action == L"path") {
        Out(ConfigPath());
        return 0;
    }
    if (action == L"show") {
        Out(ReadTextFileUtf8(ConfigPath()));
        return 0;
    }
    if (action == L"export") {
        if (args.size() < 3) return Fail(L"Usage: swiftres config export <file>");
        Config config;
        std::wstring error;
        if (!LoadConfig(config, &error)) return Fail(error);
        if (!WriteTextFileUtf8(args[2], JsonOfConfig(config))) return Fail(L"Could not write " + args[2]);
        Out(L"Exported to " + args[2]);
        return 0;
    }
    if (action == L"import") {
        if (args.size() < 3) return Fail(L"Usage: swiftres config import <file>");
        std::wstring text = ReadTextFileUtf8(args[2]);
        if (text.empty()) return Fail(L"Could not read " + args[2]);
        Config config;
        std::wstring error;
        if (!ParseConfigJson(text, config, &error)) return Fail(error);
        if (!SaveConfig(config, &error)) return Fail(error);
        RefreshMenuLabels(config, nullptr);
        Out(L"Imported " + args[2]);
        return 0;
    }
    return Fail(L"Usage: swiftres config path|show|export|import");
}

static int Run(const std::vector<std::wstring>& args) {
    if (args.empty()) return Usage();
    std::wstring cmd = ToLower(args[0]);

    if (cmd == L"install") return InstallCommand(args);
    if (cmd == L"uninstall-menu") return UninstallMenu(nullptr) ? 0 : 1;
    if (cmd == L"refresh-labels") {
        Config config;
        if (!LoadOrReport(config)) return 1;
        std::wstring error;
        if (!RefreshMenuLabels(config, &error)) return Fail(error);
        Out(L"Labels refreshed.");
        return 0;
    }
    if (cmd == L"mon") return MonCommand(args);
    if (cmd == L"console") return ConsoleCommandLine(args);
    if (cmd == L"method") return MethodCommand(args);
    if (cmd == L"info") return InfoCommand();
    if (cmd == L"selftest") return SelfTest(args);
    if (cmd == L"config") return ConfigCommand(args);
    if (cmd == L"version") {
        WriteTextFileUtf8(LogPath(L"version.txt"), kVersion);
        Out(L"SwiftRes " + std::wstring(kVersion));
        return 0;
    }

    if (cmd == L"modes") return ModesCommand(args);
    if (cmd == L"cycle") return CycleCommand(args);

    if (cmd == L"apply" || cmd == L"set") {
        std::wstring monitor;
        int displayIndex = -1;
        std::vector<std::wstring> nums = SplitMonitorArg(args, monitor, displayIndex);
        if (nums.size() < 2) return Fail(L"Usage: swiftres apply <width> <height> [--monitor <id|index>]");
        int w = _wtoi(nums[0].c_str());
        int h = _wtoi(nums[1].c_str());
        if (nums.size() >= 3) displayIndex = _wtoi(nums[2].c_str());
        return ApplyCommand(w, h, monitor, displayIndex);
    }

    // V2 style: swiftres <width> <height> [displayIndex]
    if (args.size() >= 2) {
        int w = _wtoi(args[0].c_str());
        int h = _wtoi(args[1].c_str());
        if (w > 0 && h > 0) {
            int index = args.size() >= 3 ? _wtoi(args[2].c_str()) : -1;
            return ApplyCommand(w, h, L"", index);
        }
    }

    return Usage();
}

int WINAPI wWinMain(HINSTANCE, HINSTANCE, LPWSTR, int) {
    int argc = 0;
    LPWSTR* argv = CommandLineToArgvW(GetCommandLineW(), &argc);
    std::vector<std::wstring> args;
    for (int i = 1; i < argc; i++) args.emplace_back(argv[i]);
    LocalFree(argv);

    int rc = Run(args);
    if (rc != 0 && rc != 1 && rc != 2) {
        LogLine(L"last.log", L"exit code " + std::to_wstring(rc));
    }
    return rc;
}