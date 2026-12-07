#include "Config.h"
#include "Json.h"
#include "Util.h"
#include <algorithm>

namespace swiftres {

std::wstring ConfigPath() { return PathJoin(BaseDir(), L"config.json"); }

std::wstring DefaultCliPath() {
    std::wstring dir = ExeDir();
    std::wstring local = PathJoin(dir, L"SwiftResCli.exe");
    if (FileExists(local)) return local;
    return PathJoin(BaseDir(), L"SwiftResCli.exe");
}

static MenuItemConfig MakeItem(const std::wstring& id, int w, int h) {
    MenuItemConfig item;
    item.id = id;
    item.width = w;
    item.height = h;
    return item;
}

static MenuGroupConfig MakeGroup(const std::wstring& id, const std::wstring& label,
                                 std::vector<std::pair<int, int>> list) {
    MenuGroupConfig group;
    group.id = id;
    group.label = label;
    group.submenu = false;
    int n = 0;
    for (auto& r : list)
        group.items.push_back(MakeItem(id + L"-" + std::to_wstring(++n), r.first, r.second));
    return group;
}

Config DefaultConfig() {
    Config c;
    c.version = 1;
    c.method = L"fast";
    c.showMonitors = true;
    c.showConsole = true;
    c.showHz = true;
    c.perMonitor = false;
    c.cliPath = DefaultCliPath();

    c.groups.push_back(MakeGroup(L"quick", L"Resolution", {
        {1920, 1080}, {1728, 1080}, {1440, 1080}, {1280, 960}
    }));

    c.monitorCatalog = AllCatalogItems(c);
    return c;
}

void NormalizeConfig(Config& c) {
    if (c.version <= 0) c.version = 1;
    if (!EqualsIgnoreCase(c.method, L"legacy")) c.method = L"fast";
    if (c.cliPath.empty()) c.cliPath = DefaultCliPath();
    for (auto& g : c.groups) {
        if (g.id.empty()) g.id = L"group";
        if (g.label.empty()) g.label = L"Resolutions";
        for (auto& i : g.items) {
            if (i.id.empty()) i.id = g.id + L"-item";
            i.width = std::clamp(i.width, 320, 16384);
            i.height = std::clamp(i.height, 200, 16384);
        }
    }
    if (c.monitorCatalog.empty()) c.monitorCatalog = AllCatalogItems(c);
}

std::vector<MenuItemConfig> AllCatalogItems(const Config& c) {
    std::vector<MenuItemConfig> out;
    for (auto& g : c.groups) {
        for (auto& i : g.items) {
            bool dup = false;
            for (auto& existing : out) {
                if (existing.width == i.width && existing.height == i.height && existing.monitor == i.monitor) {
                    dup = true;
                    break;
                }
            }
            if (!dup) out.push_back(i);
        }
    }
    return out;
}

static Json ItemToJson(const MenuItemConfig& i) {
    Json j = Json::Obj();
    j.Set(L"id", Json::Str(i.id));
    j.Set(L"label", Json::Str(i.label));
    j.Set(L"icon", Json::Str(i.icon));
    j.Set(L"width", Json::Num(i.width));
    j.Set(L"height", Json::Num(i.height));
    j.Set(L"monitor", Json::Str(i.monitor));
    j.Set(L"showHz", Json::Bool(i.showHz));
    j.Set(L"enabled", Json::Bool(i.enabled));
    return j;
}

static MenuItemConfig ItemFromJson(const Json& j) {
    MenuItemConfig i;
    i.id = j.GetStr(L"id");
    i.label = j.GetStr(L"label");
    i.icon = j.GetStr(L"icon");
    i.width = j.GetInt(L"width", 1920);
    i.height = j.GetInt(L"height", 1080);
    i.monitor = j.GetStr(L"monitor");
    i.showHz = j.GetBool(L"showHz", true);
    i.enabled = j.GetBool(L"enabled", true);
    return i;
}

std::wstring JsonOfConfig(const Config& c) {
    Json j = Json::Obj();
    j.Set(L"version", Json::Num(c.version));
    j.Set(L"method", Json::Str(c.method));
    j.Set(L"showMonitors", Json::Bool(c.showMonitors));
    j.Set(L"showConsole", Json::Bool(c.showConsole));
    j.Set(L"showHz", Json::Bool(c.showHz));
    j.Set(L"perMonitor", Json::Bool(c.perMonitor));
    j.Set(L"consoleDisableMonitor", Json::Str(c.consoleDisableMonitor));
    j.Set(L"cliPath", Json::Str(c.cliPath));
    j.Set(L"displayIcon", Json::Str(c.displayIcon));
    j.Set(L"monitorIcon", Json::Str(c.monitorIcon));
    j.Set(L"monitorOffIcon", Json::Str(c.monitorOffIcon));
    j.Set(L"perMonitorIcon", Json::Str(c.perMonitorIcon));
    j.Set(L"consoleIcon", Json::Str(c.consoleIcon));
    j.Set(L"consoleOffIcon", Json::Str(c.consoleOffIcon));
    j.Set(L"uiTitleIcon", Json::Str(c.uiTitleIcon));
    j.Set(L"uiModulesIcon", Json::Str(c.uiModulesIcon));
    j.Set(L"uiBuilderIcon", Json::Str(c.uiBuilderIcon));
    j.Set(L"uiIconsIcon", Json::Str(c.uiIconsIcon));
    j.Set(L"uiDisplaysIcon", Json::Str(c.uiDisplaysIcon));
    j.Set(L"uiSettingsIcon", Json::Str(c.uiSettingsIcon));

    Json groups = Json::Arr();
    for (auto& g : c.groups) {
        Json gj = Json::Obj();
        gj.Set(L"id", Json::Str(g.id));
        gj.Set(L"label", Json::Str(g.label));
        gj.Set(L"icon", Json::Str(g.icon));
        gj.Set(L"submenu", Json::Bool(g.submenu));
        gj.Set(L"enabled", Json::Bool(g.enabled));
        Json items = Json::Arr();
        for (auto& i : g.items) items.Push(ItemToJson(i));
        gj.Set(L"items", items);
        groups.Push(gj);
    }
    j.Set(L"groups", groups);

    Json catalog = Json::Arr();
    for (auto& i : c.monitorCatalog) catalog.Push(ItemToJson(i));
    j.Set(L"monitorCatalog", catalog);
    return JsonWrite(j);
}

static Config ConfigFromJson(const Json& j) {
    Config c;
    c.version = j.GetInt(L"version", 1);
    c.method = j.GetStr(L"method", L"fast");
    c.showMonitors = j.GetBool(L"showMonitors", true);
    c.showConsole = j.GetBool(L"showConsole", false);
    c.showHz = j.GetBool(L"showHz", true);
    c.perMonitor = j.GetBool(L"perMonitor", false);
    c.consoleDisableMonitor = j.GetStr(L"consoleDisableMonitor");
    c.cliPath = j.GetStr(L"cliPath");
    c.displayIcon = j.GetStr(L"displayIcon");
    c.monitorIcon = j.GetStr(L"monitorIcon");
    c.monitorOffIcon = j.GetStr(L"monitorOffIcon");
    c.perMonitorIcon = j.GetStr(L"perMonitorIcon");
    c.consoleIcon = j.GetStr(L"consoleIcon");
    c.consoleOffIcon = j.GetStr(L"consoleOffIcon");
    c.uiTitleIcon = j.GetStr(L"uiTitleIcon");
    c.uiModulesIcon = j.GetStr(L"uiModulesIcon");
    c.uiBuilderIcon = j.GetStr(L"uiBuilderIcon");
    c.uiIconsIcon = j.GetStr(L"uiIconsIcon");
    c.uiDisplaysIcon = j.GetStr(L"uiDisplaysIcon");
    c.uiSettingsIcon = j.GetStr(L"uiSettingsIcon");

    const Json* groups = j.Find(L"groups");
    if (groups && groups->IsArray()) {
        for (auto& gj : groups->array) {
            MenuGroupConfig g;
            g.id = gj.GetStr(L"id");
            g.label = gj.GetStr(L"label");
            g.icon = gj.GetStr(L"icon");
            g.submenu = gj.GetBool(L"submenu", true);
            g.enabled = gj.GetBool(L"enabled", true);
            const Json* items = gj.Find(L"items");
            if (items && items->IsArray())
                for (auto& ij : items->array) g.items.push_back(ItemFromJson(ij));
            c.groups.push_back(std::move(g));
        }
    }
    const Json* catalog = j.Find(L"monitorCatalog");
    if (catalog && catalog->IsArray())
        for (auto& ij : catalog->array) c.monitorCatalog.push_back(ItemFromJson(ij));
    return c;
}

bool LoadConfig(Config& config, std::wstring* error) {
    std::wstring path = ConfigPath();
    if (!FileExists(path)) {
        config = DefaultConfig();
        std::wstring err;
        if (!SaveConfig(config, &err)) {
            if (error) *error = err;
            return false;
        }
        return true;
    }
    std::wstring text = ReadTextFileUtf8(path);
    if (text.empty()) {
        if (error) *error = L"Config file is empty: " + path;
        return false;
    }
    Json j;
    std::wstring parseError;
    if (!JsonParse(text, j, parseError)) {
        if (error) *error = L"Config is not valid JSON: " + parseError;
        return false;
    }
    config = ConfigFromJson(j);
    NormalizeConfig(config);
    return true;
}

bool ParseConfigJson(const std::wstring& text, Config& config, std::wstring* error) {
    if (text.empty()) {
        if (error) *error = L"Config is empty.";
        return false;
    }
    Json j;
    std::wstring parseError;
    if (!JsonParse(text, j, parseError)) {
        if (error) *error = L"Config is not valid JSON: " + parseError;
        return false;
    }
    config = ConfigFromJson(j);
    NormalizeConfig(config);
    return true;
}

bool SaveConfig(const Config& config, std::wstring* error) {
    std::wstring dir = BaseDir();
    if (!EnsureDir(dir)) {
        if (error) *error = L"Could not create " + dir + L" (Windows error " +
                            std::to_wstring(GetLastError()) + L").";
        return false;
    }
    std::wstring text = JsonOfConfig(config);
    if (!WriteTextFileUtf8(ConfigPath(), text)) {
        if (error) *error = L"Could not write " + ConfigPath() + L".";
        return false;
    }
    return true;
}

std::wstring ItemCaption(const Config& config, const MenuItemConfig& item, int hz, bool checked) {
    std::wstring caption = Trim(item.label);
    if (caption.empty()) caption = Format(L"%dx%d", item.width, item.height);
    if (config.showHz && item.showHz && hz > 0) caption += Format(L" @ %dHz", hz);
    if (checked) caption += L" ●";
    return caption;
}

std::wstring MenuLeafName() {
    std::wstring test = GetEnv(L"SWIFTRES_TEST_KEY");
    return test.empty() ? L"Resolution" : test;
}

std::wstring MenuKeyPath() {
    return L"Software\\Classes\\Directory\\Background\\shell\\" + MenuLeafName();
}

} // namespace swiftres