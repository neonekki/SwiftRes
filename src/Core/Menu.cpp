#include "Menu.h"
#include "Display.h"
#include "Monitors.h"
#include "ConsoleMode.h"
#include "Util.h"
#include <shlobj.h>
#include <vector>
#include <algorithm>

namespace swiftres {

struct IconSet {
    std::wstring display;
    std::wstring monitor;
    std::wstring monitorOff;
    std::wstring perMonitor;
    std::wstring console;
    std::wstring consoleOff;
};

static std::wstring NormalizeIcon(const std::wstring& value, const std::wstring& fallback) {
    std::wstring v = Trim(value);
    if (!v.empty() && v.front() == L'"' && v.back() == L'"') v = v.substr(1, v.size() - 2);
    if (!v.empty() && v.front() == L'@') v = v.substr(1);
    size_t z = v.find(L'\0');
    if (z != std::wstring::npos) v = v.substr(0, z);
    size_t pipe = v.find(L'|');
    if (pipe != std::wstring::npos) v = v.substr(0, pipe);
    v = Trim(v);
    if (v.empty()) return fallback.empty() ? L"" : NormalizeIcon(fallback, L"");

    size_t comma = v.find_last_of(L',');
    std::wstring file = comma != std::wstring::npos && comma > 0 ? Trim(v.substr(0, comma)) : Trim(v);
    std::wstring indexText = comma != std::wstring::npos && comma > 0 ? Trim(v.substr(comma + 1)) : L"0";
    int index = 0;
    try { index = std::stoi(indexText); } catch (...) { index = 0; }
    file = ExpandEnv(file);
    if (!file.empty() && file[0] != L'\\' && !(file.size() > 1 && file[1] == L':')) {
        std::wstring local = PathJoin(ExeDir(), file);
        file = FileExists(local) ? local : PathJoin(SysDir(), file);
    }
    if (!FileExists(file)) {
        if (!fallback.empty() && !EqualsIgnoreCase(v, fallback)) return NormalizeIcon(fallback, L"");
        return L"";
    }
    return file + L"," + std::to_wstring(index);
}

static std::wstring ReadMonitorClassIcon() {
    std::wstring value;
    std::wstring cls = L"SYSTEM\\CurrentControlSet\\Control\\Class\\{4d36e96e-e325-11ce-bfc1-08002be10318}";
    HKEY key = nullptr;
    if (RegOpenKeyExW(HKEY_LOCAL_MACHINE, cls.c_str(), 0, KEY_READ, &key) == ERROR_SUCCESS) {
        DWORD type = 0, size = 0;
        if (RegQueryValueExW(key, L"IconPath", nullptr, &type, nullptr, &size) == ERROR_SUCCESS &&
            (type == REG_MULTI_SZ || type == REG_SZ) && size > 2) {
            std::vector<wchar_t> buf(size / sizeof(wchar_t) + 2, L'\0');
            if (RegQueryValueExW(key, L"IconPath", nullptr, &type, (LPBYTE)buf.data(), &size) == ERROR_SUCCESS) {
                std::wstring multi(buf.data());
                if (!multi.empty()) value = multi;
            }
        }
        if (value.empty()) RegReadString(HKEY_LOCAL_MACHINE, cls.c_str(), L"Icon", value);
        RegCloseKey(key);
    }
    if (!value.empty() && value[0] == L'-')
        value = L"%SystemRoot%\\System32\\setupapi.dll," + value.substr(1);
    return value;
}

static IconSet GetIcons(const Config& config) {
    IconSet icons;
    std::wstring display = config.displayIcon;
    if (display.empty()) {
        RegReadString(HKEY_LOCAL_MACHINE, L"SOFTWARE\\Classes\\DesktopBackground\\Shell\\Display", L"Icon", display);
    }
    icons.display = NormalizeIcon(display, L"%SystemRoot%\\System32\\display.dll,-1");
    if (icons.display.empty()) icons.display = L"%SystemRoot%\\System32\\display.dll,-1";

    icons.monitor = NormalizeIcon(config.monitorIcon.empty() ? ReadMonitorClassIcon() : config.monitorIcon,
                                  L"%SystemRoot%\\System32\\imageres.dll,-109");
    if (icons.monitor.empty()) icons.monitor = L"%SystemRoot%\\System32\\imageres.dll,-109";

    icons.monitorOff = config.monitorOffIcon.empty() ? icons.monitor : NormalizeIcon(config.monitorOffIcon, icons.monitor);
    if (icons.monitorOff.empty()) icons.monitorOff = icons.monitor;

    icons.perMonitor = config.perMonitorIcon.empty() ? icons.monitor : NormalizeIcon(config.perMonitorIcon, icons.monitor);
    if (icons.perMonitor.empty()) icons.perMonitor = icons.monitor;

    std::wstring console = NormalizeIcon(config.consoleIcon, L"%SystemRoot%\\System32\\joy.cpl,0");
    icons.console = console.empty() ? icons.monitor : console;

    icons.consoleOff = config.consoleOffIcon.empty() ? icons.console : NormalizeIcon(config.consoleOffIcon, icons.console);
    if (icons.consoleOff.empty()) icons.consoleOff = icons.console;
    return icons;
}

static void SetVerb(HKEY shell, const std::wstring& name, const std::wstring& caption,
                    const std::wstring& icon, const std::wstring& command) {
    HKEY verb = nullptr;
    if (RegCreateKeyExW(shell, name.c_str(), 0, nullptr, 0, KEY_WRITE, nullptr, &verb, nullptr) != ERROR_SUCCESS)
        return;
    RegSetValueExW(verb, nullptr, 0, REG_SZ, (const BYTE*)caption.c_str(),
                   (DWORD)((caption.size() + 1) * sizeof(wchar_t)));
    RegSetValueExW(verb, L"MUIVerb", 0, REG_SZ, (const BYTE*)caption.c_str(),
                   (DWORD)((caption.size() + 1) * sizeof(wchar_t)));
    if (!icon.empty())
        RegSetValueExW(verb, L"Icon", 0, REG_EXPAND_SZ, (const BYTE*)icon.c_str(),
                       (DWORD)((icon.size() + 1) * sizeof(wchar_t)));
    if (!command.empty()) {
        HKEY cmd = nullptr;
        if (RegCreateKeyExW(verb, L"command", 0, nullptr, 0, KEY_WRITE, nullptr, &cmd, nullptr) == ERROR_SUCCESS) {
            RegSetValueExW(cmd, nullptr, 0, REG_SZ, (const BYTE*)command.c_str(),
                           (DWORD)((command.size() + 1) * sizeof(wchar_t)));
            RegCloseKey(cmd);
        }
    }
    RegCloseKey(verb);
}

static void SetVerbValue(HKEY shell, const std::wstring& name, const wchar_t* value, const std::wstring& data) {
    if (data.empty()) return;
    HKEY verb = nullptr;
    if (RegOpenKeyExW(shell, name.c_str(), 0, KEY_SET_VALUE, &verb) != ERROR_SUCCESS) return;
    RegSetValueExW(verb, value, 0, REG_SZ, (const BYTE*)data.c_str(),
                   (DWORD)((data.size() + 1) * sizeof(wchar_t)));
    RegCloseKey(verb);
}

static void SeparatorAfter(HKEY shell, const std::wstring& name) {
    if (name.empty()) return;
    HKEY verb = nullptr;
    if (RegOpenKeyExW(shell, name.c_str(), 0, KEY_SET_VALUE, &verb) != ERROR_SUCCESS)
        return;
    DWORD flags = 0x40; // ECF_SEPARATORAFTER
    RegSetValueExW(verb, L"CommandFlags", 0, REG_DWORD, (const BYTE*)&flags, sizeof(flags));
    RegCloseKey(verb);
}

static std::wstring Quote(const std::wstring& s) { return L"\"" + s + L"\""; }

static std::wstring CommandFor(const Config& config, const MenuItemConfig& item) {
    std::wstring cli = config.cliPath.empty() ? DefaultCliPath() : config.cliPath;
    std::wstring cmd = Quote(cli) + Format(L" apply %d %d", item.width, item.height);
    if (!item.monitor.empty()) cmd += L" --monitor " + Quote(item.monitor);
    return cmd;
}

static bool ItemChecked(const std::vector<DisplayInfo>& displays, const MenuItemConfig& item) {
    for (auto& d : displays) {
        bool idMatch = item.monitor.empty() ? d.primary : EqualsIgnoreCase(d.id, item.monitor);
        if (idMatch && d.width == item.width && d.height == item.height) return true;
    }
    return false;
}

static int HzForItem(const Config& config, const std::vector<DisplayInfo>& displays, const MenuItemConfig& item) {
    for (auto& d : displays) {
        bool idMatch = item.monitor.empty() ? d.primary : EqualsIgnoreCase(d.id, item.monitor);
        if (idMatch) return ExpectedHz(d, item.width, item.height, EqualsIgnoreCase(config.method, L"legacy"));
    }
    return 0;
}

static void AddItemVerbs(HKEY shell, const Config& config, const std::vector<MenuItemConfig>& items,
                         const std::vector<DisplayInfo>& displays, int& nextId, bool addSeparatorAfter) {
    int added = 0;
    for (auto& item : items) {
        if (!item.enabled) continue;
        int hz = HzForItem(config, displays, item);
        std::wstring caption = ItemCaption(config, item, hz, ItemChecked(displays, item));
        std::wstring name = Format(L"%03d", ++nextId);
        std::wstring itemIcon = item.icon.empty() ? L"" : NormalizeIcon(item.icon, L"");
        SetVerb(shell, name, caption, itemIcon, CommandFor(config, item));
        SetVerbValue(shell, name, L"Res", Format(L"%dx%d", item.width, item.height));
        SetVerbValue(shell, name, L"Label", item.label);
        SetVerbValue(shell, name, L"ShowHz", item.showHz ? L"1" : L"0");
        if (!item.monitor.empty()) SetVerbValue(shell, name, L"Mon", item.monitor);
        added++;
    }
    if (addSeparatorAfter && added > 0) SeparatorAfter(shell, Format(L"%03d", nextId));
}

static int InstallCount = 0;

static bool BuildTree(const Config& config, const std::wstring& keyPath, std::wstring* error) {
    HKEY root = nullptr;
    if (RegCreateKeyExW(HKEY_CURRENT_USER, keyPath.c_str(), 0, nullptr, 0, KEY_WRITE, nullptr, &root, nullptr) != ERROR_SUCCESS) {
        if (error) *error = L"Could not create " + keyPath + L" (Windows error " + std::to_wstring(GetLastError()) + L").";
        return false;
    }
    IconSet icons = GetIcons(config);
    auto setStr = [&](const wchar_t* name, const std::wstring& value, DWORD type) {
        RegSetValueExW(root, name, 0, type, (const BYTE*)value.c_str(),
                       (DWORD)((value.size() + 1) * sizeof(wchar_t)));
    };
    setStr(L"MUIVerb", L"Resolution", REG_SZ);
    setStr(L"SubCommands", L"", REG_SZ);
    setStr(L"Icon", icons.display, REG_EXPAND_SZ);

    HKEY shell = nullptr;
    if (RegCreateKeyExW(root, L"shell", 0, nullptr, 0, KEY_WRITE, nullptr, &shell, nullptr) != ERROR_SUCCESS) {
        RegCloseKey(root);
        if (error) *error = L"Could not create the menu shell key.";
        return false;
    }

    std::vector<DisplayInfo> displays = ActiveDisplays();
    bool monitorOn = MonitorsEnabled();
    bool consoleOn = ConsoleStatus() == 1;
    int nextId = 0;
    int totalItems = 0;

    if (config.showMonitors) {
        SetVerb(shell, L"001", L"Monitors On" + std::wstring(monitorOn ? L" ●" : L""), icons.monitor,
                Quote(config.cliPath.empty() ? DefaultCliPath() : config.cliPath) + L" mon on");
        SetVerb(shell, L"002", L"Monitors Off" + std::wstring(!monitorOn ? L" ●" : L""), icons.monitorOff,
                Quote(config.cliPath.empty() ? DefaultCliPath() : config.cliPath) + L" mon off");
        SetVerbValue(shell, L"001", L"Action", L"monon");
        SetVerbValue(shell, L"002", L"Action", L"monoff");
        SeparatorAfter(shell, L"002");
        nextId = 2;
    }

    std::vector<const MenuGroupConfig*> groups;
    for (auto& g : config.groups)
        if (g.enabled && !g.items.empty()) groups.push_back(&g);
    bool perMonitorActive = config.perMonitor && !displays.empty();

    for (size_t gi = 0; gi < groups.size(); gi++) {
        const MenuGroupConfig& group = *groups[gi];
        std::wstring groupIcon = group.icon.empty() ? icons.display : NormalizeIcon(group.icon, icons.display);
        bool hasNext = gi + 1 < groups.size() || perMonitorActive || config.showConsole;

        if (group.submenu) {
            std::wstring name = Format(L"%03d", ++nextId);
            SetVerb(shell, name, group.label, groupIcon, L"");
            HKEY verb = nullptr;
            if (RegOpenKeyExW(shell, name.c_str(), 0, KEY_SET_VALUE, &verb) == ERROR_SUCCESS) {
                std::wstring empty;
                RegSetValueExW(verb, L"SubCommands", 0, REG_SZ, (const BYTE*)empty.c_str(), sizeof(wchar_t));
                RegCloseKey(verb);
            }
            HKEY sub = nullptr;
            if (RegCreateKeyExW(shell, (name + L"\\shell").c_str(), 0, nullptr, 0, KEY_WRITE, nullptr, &sub, nullptr) == ERROR_SUCCESS) {
                int subId = 0;
                AddItemVerbs(sub, config, group.items, displays, subId, false);
                totalItems += (int)group.items.size();
                RegCloseKey(sub);
            }
            if (hasNext) SeparatorAfter(shell, name);
        } else {
            int beforeItems = nextId;
            AddItemVerbs(shell, config, group.items, displays, nextId, false);
            if (hasNext && nextId > beforeItems) SeparatorAfter(shell, Format(L"%03d", nextId));
            totalItems += (int)group.items.size();
        }
    }

    if (perMonitorActive) {
        std::vector<MenuItemConfig> catalog;
        for (auto& item : config.monitorCatalog.empty() ? AllCatalogItems(config) : config.monitorCatalog) {
            bool dup = false;
            for (auto& existing : catalog)
                if (existing.width == item.width && existing.height == item.height) { dup = true; break; }
            if (!dup) catalog.push_back(item);
        }
        int monitorCount = 0;
        for (auto& display : displays) {
            if (monitorCount >= 6) break;
            std::wstring name = Format(L"%03d", ++nextId);
            std::wstring label = display.name;
            if (display.primary) label += L" (primary)";
            SetVerb(shell, name, label, icons.perMonitor, L"");
            HKEY verb = nullptr;
            if (RegOpenKeyExW(shell, name.c_str(), 0, KEY_SET_VALUE, &verb) == ERROR_SUCCESS) {
                std::wstring empty;
                RegSetValueExW(verb, L"SubCommands", 0, REG_SZ, (const BYTE*)empty.c_str(), sizeof(wchar_t));
                RegCloseKey(verb);
            }
            HKEY sub = nullptr;
            if (RegCreateKeyExW(shell, (name + L"\\shell").c_str(), 0, nullptr, 0, KEY_WRITE, nullptr, &sub, nullptr) == ERROR_SUCCESS) {
                int subId = 0;
                for (auto& item : catalog) {
                    MenuItemConfig targeted = item;
                    targeted.monitor = display.id;
                    int hz = ExpectedHz(display, item.width, item.height,
                                        EqualsIgnoreCase(config.method, L"legacy"));
                    std::wstring caption = ItemCaption(config, targeted, hz,
                        display.width == item.width && display.height == item.height);
                    std::wstring subName = Format(L"%03d", ++subId);
                    SetVerb(sub, subName, caption, L"", CommandFor(config, targeted));
                    SetVerbValue(sub, subName, L"Res", Format(L"%dx%d", item.width, item.height));
                    SetVerbValue(sub, subName, L"Label", item.label);
                    SetVerbValue(sub, subName, L"ShowHz", item.showHz ? L"1" : L"0");
                    SetVerbValue(sub, subName, L"Mon", display.id);
                }
                totalItems += (int)catalog.size();
                RegCloseKey(sub);
            }
            monitorCount++;
            int monitorTotal = (int)std::min<size_t>(displays.size(), 6);
            if (monitorCount < monitorTotal || config.showConsole) SeparatorAfter(shell, name);
        }
    }

    if (config.showConsole) {
        std::wstring cli = Quote(config.cliPath.empty() ? DefaultCliPath() : config.cliPath);
        SetVerb(shell, L"901", L"Console Mode On" + std::wstring(consoleOn ? L" ●" : L""), icons.console, cli + L" console on");
        SetVerb(shell, L"902", L"Console Mode Off" + std::wstring(!consoleOn ? L" ●" : L""), icons.consoleOff, cli + L" console off");
        SetVerbValue(shell, L"901", L"Action", L"consoleon");
        SetVerbValue(shell, L"902", L"Action", L"consoleoff");
    }

    RegCloseKey(shell);
    RegCloseKey(root);
    InstallCount = totalItems;
    return true;
}

bool MenuInstalled() { return RegKeyExists(HKEY_CURRENT_USER, MenuKeyPath().c_str()); }

std::wstring MenuCountText() { return std::to_wstring(InstallCount); }

bool InstallMenu(const Config& config, std::wstring* error) {
    std::wstring cli = config.cliPath.empty() ? DefaultCliPath() : config.cliPath;
    if (!FileExists(cli)) {
        if (error) *error = L"SwiftResCli.exe was not found:\r\n" + cli +
                            L"\r\n\r\nBuild the CLI or set its path in Settings.";
        return false;
    }

    if (GetEnv(L"SWIFTRES_TEST_KEY").empty() && MenuLeafName() == L"Resolution") {
        std::wstring legacy = L"Software\\Classes\\Directory\\Background\\shell\\SwiftRes";
        if (RegKeyExists(HKEY_CURRENT_USER, legacy.c_str()))
            RegDeleteKeyTree(HKEY_CURRENT_USER, legacy.c_str());
    }

    std::wstring key = MenuKeyPath();
    std::wstring leaf = MenuLeafName();
    std::wstring tempKey = key + L"New";
    std::wstring tempLeaf = leaf + L"New";

    RegDeleteKeyTree(HKEY_CURRENT_USER, tempKey.c_str());
    if (!BuildTree(config, tempKey, error)) {
        RegDeleteKeyTree(HKEY_CURRENT_USER, tempKey.c_str());
        return false;
    }

    RegDeleteKeyTree(HKEY_CURRENT_USER, key.c_str());
    bool swapped = RegRename(HKEY_CURRENT_USER, L"Software\\Classes\\Directory\\Background\\shell",
                             tempLeaf, leaf);
    if (!swapped) {
        swapped = RegCopyTree(HKEY_CURRENT_USER, tempKey, key);
        RegDeleteKeyTree(HKEY_CURRENT_USER, tempKey.c_str());
    }
    if (!swapped) {
        if (error) *error = L"Could not replace the old menu with the new one. Run Install again.";
        return false;
    }

    SHChangeNotify(SHCNE_ASSOCCHANGED, SHCNF_IDLIST, nullptr, nullptr);
    LogLine(L"install.log", Format(L"menu installed: %d items; console=%d perMonitor=%d method=%s",
                                   InstallCount, config.showConsole ? 1 : 0, config.perMonitor ? 1 : 0,
                                   config.method.c_str()));
    return true;
}

bool UninstallMenu(std::wstring* error) {
    RegDeleteKeyTree(HKEY_CURRENT_USER, MenuKeyPath().c_str());
    SHChangeNotify(SHCNE_ASSOCCHANGED, SHCNF_IDLIST, nullptr, nullptr);
    LogLine(L"install.log", L"menu removed");
    (void)error;
    return true;
}

static std::wstring ReadAt(const std::wstring& parent, const std::wstring& leaf, const wchar_t* name) {
    std::wstring value;
    RegReadString(HKEY_CURRENT_USER, (parent + L"\\" + leaf).c_str(), name, value);
    return value;
}

static void WriteAt(const std::wstring& parent, const std::wstring& leaf, const wchar_t* name, const std::wstring& value) {
    RegWriteString(HKEY_CURRENT_USER, (parent + L"\\" + leaf).c_str(), name, value);
}

struct LiveState {
    std::vector<DisplayInfo> displays;
    bool monitorsOn = true;
    bool consoleOn = false;
};

static void RefreshShell(const std::wstring& path, const Config& config, const LiveState& live, int depth) {
    const auto& displays = live.displays;
    if (depth > 3) return;
    for (auto& leaf : RegSubKeys(HKEY_CURRENT_USER, path.c_str())) {
        std::wstring sub = path + L"\\" + leaf;
        std::wstring action = ReadAt(path, leaf, L"Action");
        std::wstring res = ReadAt(path, leaf, L"Res");
        if (action == L"monon" || action == L"monoff") {
            bool on = action == L"monon";
            bool current = live.monitorsOn;
            std::wstring caption = std::wstring(on ? L"Monitors On" : L"Monitors Off") +
                                   (on == current ? L" ●" : L"");
            WriteAt(path, leaf, L"", caption);
            WriteAt(path, leaf, L"MUIVerb", caption);
        } else if (action == L"consoleon" || action == L"consoleoff") {
            bool on = action == L"consoleon";
            bool current = live.consoleOn;
            std::wstring caption = std::wstring(on ? L"Console Mode On" : L"Console Mode Off") +
                                   (on == current ? L" ●" : L"");
            WriteAt(path, leaf, L"", caption);
            WriteAt(path, leaf, L"MUIVerb", caption);
        } else if (!res.empty()) {
            std::wstring label = ReadAt(path, leaf, L"Label");
            std::wstring mon = ReadAt(path, leaf, L"Mon");
            std::wstring hzFlag = ReadAt(path, leaf, L"ShowHz");
            int w = 0, h = 0;
            size_t x = res.find_first_of(L"xX");
            if (x != std::wstring::npos) {
                w = _wtoi(res.substr(0, x).c_str());
                h = _wtoi(res.substr(x + 1).c_str());
            }
            if (w >= 320 && h >= 200) {
                MenuItemConfig item;
                item.width = w;
                item.height = h;
                item.label = label;
                item.monitor = mon;
                if (!hzFlag.empty()) item.showHz = hzFlag != L"0";
                int hz = HzForItem(config, displays, item);
                std::wstring caption = ItemCaption(config, item, hz, ItemChecked(displays, item));
                WriteAt(path, leaf, L"", caption);
                WriteAt(path, leaf, L"MUIVerb", caption);
            }
        }
        RefreshShell(sub + L"\\shell", config, live, depth + 1);
    }
}

bool RefreshMenuLabels(const Config& config, std::wstring* error) {
    if (!MenuInstalled()) {
        if (error) *error = L"The SwiftRes menu is not installed.";
        return false;
    }
    LiveState live{ ActiveDisplays(), MonitorsEnabled(), ConsoleStatus() == 1 };
    RefreshShell(MenuKeyPath() + L"\\shell", config, live, 0);
    SHChangeNotify(SHCNE_ASSOCCHANGED, SHCNF_IDLIST, nullptr, nullptr);
    return true;
}

} // namespace swiftres