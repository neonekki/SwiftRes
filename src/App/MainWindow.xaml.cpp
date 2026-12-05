#include "pch.h"
#include "MainWindow.xaml.h"
#if __has_include("MainWindow.g.cpp")
#include "MainWindow.g.cpp"
#endif
#include "../Core/Config.h"
#include "../Core/ConsoleMode.h"
#include "../Core/Display.h"
#include "../Core/Menu.h"
#include "../Core/Monitors.h"
#include "../Core/Util.h"
#include <commdlg.h>
#include <dwmapi.h>
#include <shellapi.h>
#include <algorithm>

#pragma comment(lib, "comdlg32.lib")
#pragma comment(lib, "shell32.lib")
#pragma comment(lib, "dwmapi.lib")

using namespace winrt;
using namespace winrt::Microsoft::UI::Xaml;
using namespace winrt::Microsoft::UI::Xaml::Controls;

namespace winrt::SwiftRes::implementation {

static std::wstring W(hstring const& h) { return std::wstring(h.c_str()); }
static hstring H(const std::wstring& s) { return hstring(s); }

static bool PickFile(bool save, std::wstring& path, const wchar_t* filter, const wchar_t* ext) {
    wchar_t buf[MAX_PATH] = {};
    OPENFILENAMEW ofn{};
    ofn.lStructSize = sizeof(ofn);
    ofn.hwndOwner = GetActiveWindow();
    ofn.lpstrFilter = filter;
    ofn.lpstrFile = buf;
    ofn.nMaxFile = MAX_PATH;
    ofn.lpstrDefExt = ext;
    ofn.Flags = OFN_EXPLORER | OFN_NOCHANGEDIR |
                (save ? (OFN_OVERWRITEPROMPT | OFN_PATHMUSTEXIST) : (OFN_FILEMUSTEXIST | OFN_PATHMUSTEXIST));
    BOOL ok = save ? GetSaveFileNameW(&ofn) : GetOpenFileNameW(&ofn);
    if (!ok) return false;
    path = buf;
    return true;
}

static int RunCliElevated(const std::wstring& cli, const std::wstring& args) {
    SHELLEXECUTEINFOW info{};
    info.cbSize = sizeof(info);
    info.fMask = SEE_MASK_NOCLOSEPROCESS | SEE_MASK_FLAG_NO_UI;
    info.lpVerb = L"runas";
    info.lpFile = cli.c_str();
    info.lpParameters = args.c_str();
    info.nShow = SW_HIDE;
    if (!ShellExecuteExW(&info)) return (int)GetLastError();
    if (!info.hProcess) return 0;
    DWORD wait = WaitForSingleObject(info.hProcess, 300000);
    DWORD code = 1;
    if (wait == WAIT_OBJECT_0) GetExitCodeProcess(info.hProcess, &code);
    CloseHandle(info.hProcess);
    return (int)code;
}

MainWindow::MainWindow() {
    InitializeComponent();
    Title(L"SwiftRes");
    try {
        AppWindow().Resize(winrt::Windows::Graphics::SizeInt32{ 1120, 800 });
    } catch (...) {
    }
    try {
        HWND hwnd = winrt::Microsoft::UI::GetWindowFromWindowId(AppWindow().Id());
        BOOL dark = TRUE;
        DwmSetWindowAttribute(hwnd, 20, &dark, sizeof(dark)); // DWMWA_USE_IMMERSIVE_DARK_MODE
    } catch (...) {
    }
    LoadAll();
}

int MainWindow::SelectedGroup() const {
    if (groupIndex_ < 0 || groupIndex_ >= (int)config_.groups.size()) return -1;
    return groupIndex_;
}

int MainWindow::SelectedItem() const {
    int g = SelectedGroup();
    if (g < 0 || itemIndex_ < 0 || itemIndex_ >= (int)config_.groups[g].items.size()) return -1;
    return itemIndex_;
}

void MainWindow::LoadAll() {
    loading_ = true;
    std::wstring error;
    if (!swiftres::LoadConfig(config_, &error)) {
        config_ = swiftres::DefaultConfig();
        ModulesStatusText().Text(H(error));
    }
    if (config_.cliPath.empty() || !swiftres::FileExists(config_.cliPath))
        config_.cliPath = swiftres::DefaultCliPath();
    if (config_.groups.empty()) {
        config_ = swiftres::DefaultConfig();
        config_.cliPath = swiftres::DefaultCliPath();
    }

    ConfigPathBox().Text(H(swiftres::ConfigPath()));
    CliPathBox().Text(H(config_.cliPath));
    MenuKeyText().Text(H(L"Registry key: HKCU\\" + swiftres::MenuKeyPath() +
                         L"\nSet SWIFTRES_TEST_KEY in the environment to install under a different leaf name."));
    ReloadDisplays();
    loading_ = false;

    RefreshModules();
    RefreshGroupList();
    RefreshDisplayList();
    RefreshLogList();
}

void MainWindow::ReloadDisplays() {
    displays_ = swiftres::ActiveDisplays();
    if (groupIndex_ < 0 && !config_.groups.empty()) groupIndex_ = 0;
}

void MainWindow::UpdateMenuSummary() {
    std::wstring text;
    text += swiftres::MenuInstalled() ? L"Menu: installed" : L"Menu: not installed";
    text += L"   |   Method: " + config_.method;
    text += L"\nMenu key: HKCU\\" + swiftres::MenuKeyPath();
    std::wstring cli = config_.cliPath.empty() ? swiftres::DefaultCliPath() : config_.cliPath;
    text += L"\nCLI: " + cli;
    if (dirty_) text += L"\nUnsaved changes.";
    ModulesStatusText().Text(H(text));
}

void MainWindow::RefreshModules() {
    loading_ = true;
    ShowMonitorsSwitch().IsOn(config_.showMonitors);
    ShowConsoleSwitch().IsOn(config_.showConsole);
    ShowHzSwitch().IsOn(config_.showHz);
    PerMonitorSwitch().IsOn(config_.perMonitor);
    MethodCombo().SelectedIndex(config_.method == L"legacy" ? 1 : 0);
    loading_ = false;
    dirty_ = false;
    UpdateMenuSummary();
}

void MainWindow::RefreshGroupList() {
    loading_ = true;
    GroupList().Items().Clear();
    for (auto& g : config_.groups) {
        std::wstring label = g.label + L"  (" + std::to_wstring(g.items.size()) + L")";
        if (g.submenu) label += L"  >";
        if (!g.enabled) label += L"  [off]";
        GroupList().Items().Append(box_value(H(label)));
    }
    if (config_.groups.empty()) groupIndex_ = -1;
    if (groupIndex_ >= (int)config_.groups.size()) groupIndex_ = (int)config_.groups.size() - 1;
    if (groupIndex_ >= 0) GroupList().SelectedIndex(groupIndex_);
    loading_ = false;
    RefreshGroupFields();
    RefreshItemList();
}

void MainWindow::RefreshGroupFields() {
    loading_ = true;
    int g = SelectedGroup();
    bool valid = g >= 0;
    GroupLabelBox().IsEnabled(valid);
    GroupIconBox().IsEnabled(valid);
    GroupSubmenuSwitch().IsEnabled(valid);
    if (valid) {
        GroupLabelBox().Text(H(config_.groups[g].label));
        GroupIconBox().Text(H(config_.groups[g].icon));
        GroupSubmenuSwitch().IsOn(config_.groups[g].submenu);
    } else {
        GroupLabelBox().Text(L"");
        GroupIconBox().Text(L"");
        GroupSubmenuSwitch().IsOn(false);
    }
    loading_ = false;
}

void MainWindow::RefreshItemList() {
    loading_ = true;
    ItemList().Items().Clear();
    int g = SelectedGroup();
    if (g >= 0) {
        for (auto& item : config_.groups[g].items) {
            std::wstring label = item.label.empty() ? (std::to_wstring(item.width) + L"x" + std::to_wstring(item.height))
                                                    : item.label;
            if (!item.monitor.empty()) {
                std::wstring name = item.monitor;
                for (auto& d : displays_)
                    if (swiftres::EqualsIgnoreCase(d.id, item.monitor)) name = d.name;
                label += L"   [" + name + L"]";
            } else {
                label += L"   [primary]";
            }
            if (!item.enabled) label += L"  [off]";
            ItemList().Items().Append(box_value(H(label)));
        }
    }
    if (g < 0 || config_.groups[g].items.empty()) itemIndex_ = -1;
    if (g >= 0 && !config_.groups[g].items.empty() && itemIndex_ < 0) itemIndex_ = 0;
    if (itemIndex_ >= (int)(g >= 0 ? config_.groups[g].items.size() : 0))
        itemIndex_ = (int)config_.groups[g].items.size() - 1;
    if (itemIndex_ >= 0) ItemList().SelectedIndex(itemIndex_);
    loading_ = false;
    RefreshItemFields();
}

void MainWindow::RefreshItemFields() {
    loading_ = true;
    int g = SelectedGroup();
    int i = SelectedItem();
    bool valid = g >= 0 && i >= 0;
    ItemLabelBox().IsEnabled(valid);
    ItemWidthBox().IsEnabled(valid);
    ItemHeightBox().IsEnabled(valid);
    ItemMonitorCombo().IsEnabled(valid);
    ItemShowHzSwitch().IsEnabled(valid);
    ItemEnabledSwitch().IsEnabled(valid);

    monitorIds_.clear();
    ItemMonitorCombo().Items().Clear();
    monitorIds_.push_back(L"");
    ItemMonitorCombo().Items().Append(box_value(H(L"Primary display")));
    for (auto& d : displays_) {
        std::wstring label = d.name + L"  (" + d.gdi + L")";
        if (d.primary) label += L"  [primary]";
        monitorIds_.push_back(d.id);
        ItemMonitorCombo().Items().Append(box_value(H(label)));
    }

    int select = 0;
    if (valid) {
        auto& item = config_.groups[g].items[i];
        if (!item.monitor.empty()) {
            select = -1;
            for (size_t k = 0; k < monitorIds_.size(); k++)
                if (!monitorIds_[k].empty() && swiftres::EqualsIgnoreCase(monitorIds_[k], item.monitor)) { select = (int)k; break; }
            if (select < 0) {
                monitorIds_.push_back(item.monitor);
                ItemMonitorCombo().Items().Append(box_value(H(L"Not connected  (" + item.monitor + L")")));
                select = (int)monitorIds_.size() - 1;
            }
        }
        ItemLabelBox().Text(H(item.label));
        ItemWidthBox().Text(H(std::to_wstring(item.width)));
        ItemHeightBox().Text(H(std::to_wstring(item.height)));
        ItemShowHzSwitch().IsOn(item.showHz);
        ItemEnabledSwitch().IsOn(item.enabled);
    } else {
        ItemLabelBox().Text(L"");
        ItemWidthBox().Text(L"");
        ItemHeightBox().Text(L"");
        ItemShowHzSwitch().IsOn(true);
        ItemEnabledSwitch().IsOn(true);
    }
    ItemMonitorCombo().SelectedIndex(select);
    loading_ = false;
}

void MainWindow::CommitGroupFields() {
    if (loading_) return;
    int g = SelectedGroup();
    if (g < 0) return;
    auto& group = config_.groups[g];
    group.label = swiftres::Trim(W(GroupLabelBox().Text()));
    group.icon = swiftres::Trim(W(GroupIconBox().Text()));
    group.submenu = GroupSubmenuSwitch().IsOn();
    MarkDirty();
}

void MainWindow::CommitItemFields() {
    if (loading_) return;
    int g = SelectedGroup();
    int i = SelectedItem();
    if (g < 0 || i < 0) return;
    auto& item = config_.groups[g].items[i];
    item.label = swiftres::Trim(W(ItemLabelBox().Text()));
    int w = _wtoi(W(ItemWidthBox().Text()).c_str());
    int h = _wtoi(W(ItemHeightBox().Text()).c_str());
    if (w >= 320 && w <= 16384) item.width = w;
    if (h >= 200 && h <= 16384) item.height = h;
    item.showHz = ItemShowHzSwitch().IsOn();
    item.enabled = ItemEnabledSwitch().IsOn();
    MarkDirty();
}

void MainWindow::MarkDirty() {
    dirty_ = true;
    BuilderStatusText().Text(L"Unsaved changes.");
    UpdateMenuSummary();
}

void MainWindow::Persist(bool install) {
    CommitGroupFields();
    CommitItemFields();
    swiftres::NormalizeConfig(config_);
    std::wstring error;
    if (!swiftres::SaveConfig(config_, &error)) {
        BuilderStatusText().Text(H(error));
        return;
    }
    dirty_ = false;
    if (install) {
        std::wstring cli = config_.cliPath;
        if (cli.empty() || !swiftres::FileExists(cli)) {
            BuilderStatusText().Text(H(L"SwiftResCli.exe was not found. Set its path in Settings first."));
            return;
        }
        if (!swiftres::InstallMenu(config_, &error)) {
            BuilderStatusText().Text(H(error));
            ModulesStatusText().Text(H(error));
            return;
        }
        std::wstring message = L"Menu installed with " + swiftres::MenuCountText() + L" resolution items.";
        BuilderStatusText().Text(H(message));
        ModulesStatusText().Text(H(message));
        RefreshGroupList();
    } else {
        std::wstring refreshError;
        swiftres::RefreshMenuLabels(config_, &refreshError);
        std::wstring message = L"Saved to " + swiftres::ConfigPath();
        BuilderStatusText().Text(H(message));
    }
    UpdateMenuSummary();
}

void MainWindow::Nav_SelectionChanged(NavigationView const&, NavigationViewSelectionChangedEventArgs const&) {
    auto selected = Nav().SelectedItem();
    if (!selected) return;
    auto item = selected.try_as<NavigationViewItem>();
    if (!item) return;
    hstring tag = unbox_value<hstring>(item.Tag());
    std::wstring t = W(tag);
    ModulesPanel().Visibility(t == L"modules" ? Visibility::Visible : Visibility::Collapsed);
    BuilderPanel().Visibility(t == L"builder" ? Visibility::Visible : Visibility::Collapsed);
    DisplaysPanel().Visibility(t == L"displays" ? Visibility::Visible : Visibility::Collapsed);
    SettingsPanel().Visibility(t == L"settings" ? Visibility::Visible : Visibility::Collapsed);
    if (t == L"displays") {
        ReloadDisplays();
        RefreshDisplayList();
        RefreshLog();
    } else if (t == L"builder") {
        RefreshGroupList();
    }
}

void MainWindow::ModuleToggle_Toggled(IInspectable const&, RoutedEventArgs const&) {
    if (loading_) return;
    config_.showMonitors = ShowMonitorsSwitch().IsOn();
    config_.showConsole = ShowConsoleSwitch().IsOn();
    config_.showHz = ShowHzSwitch().IsOn();
    config_.perMonitor = PerMonitorSwitch().IsOn();
    dirty_ = true;
    UpdateMenuSummary();
    ModulesStatusText().Text(H(L"Module settings changed. Install the menu to apply them."));
}

void MainWindow::MethodCombo_SelectionChanged(IInspectable const&, SelectionChangedEventArgs const&) {
    if (loading_) return;
    config_.method = MethodCombo().SelectedIndex() == 1 ? L"legacy" : L"fast";
    dirty_ = true;
    ModulesStatusText().Text(H(L"Switching method set to " + config_.method +
                               L". The next resolution change uses it."));
    UpdateMenuSummary();
}

void MainWindow::InstallButton_Click(IInspectable const&, RoutedEventArgs const&) {
    ReloadDisplays();
    Persist(true);
    RefreshModules();
}

void MainWindow::RemoveButton_Click(IInspectable const&, RoutedEventArgs const&) {
    std::wstring error;
    swiftres::UninstallMenu(&error);
    ModulesStatusText().Text(H(L"Menu removed."));
    UpdateMenuSummary();
}

void MainWindow::RefreshButton_Click(IInspectable const&, RoutedEventArgs const&) {
    CommitGroupFields();
    CommitItemFields();
    std::wstring error;
    swiftres::SaveConfig(config_, &error);
    if (!swiftres::RefreshMenuLabels(config_, &error)) {
        ModulesStatusText().Text(H(error));
        return;
    }
    ModulesStatusText().Text(H(L"Menu labels refreshed."));
    UpdateMenuSummary();
}

void MainWindow::GroupList_SelectionChanged(IInspectable const&, SelectionChangedEventArgs const&) {
    if (loading_) return;
    groupIndex_ = GroupList().SelectedIndex();
    itemIndex_ = -1;
    RefreshGroupFields();
    RefreshItemList();
}

void MainWindow::AddGroup_Click(IInspectable const&, RoutedEventArgs const&) {
    CommitGroupFields();
    swiftres::MenuGroupConfig group;
    group.id = L"group-" + std::to_wstring(GetTickCount64());
    group.label = L"New group";
    group.submenu = true;
    config_.groups.push_back(group);
    groupIndex_ = (int)config_.groups.size() - 1;
    itemIndex_ = -1;
    RefreshGroupList();
    MarkDirty();
}

void MainWindow::RemoveGroup_Click(IInspectable const&, RoutedEventArgs const&) {
    int g = SelectedGroup();
    if (g < 0) return;
    config_.groups.erase(config_.groups.begin() + g);
    if (groupIndex_ >= (int)config_.groups.size()) groupIndex_ = (int)config_.groups.size() - 1;
    itemIndex_ = -1;
    RefreshGroupList();
    MarkDirty();
}

void MainWindow::GroupUp_Click(IInspectable const&, RoutedEventArgs const&) {
    int g = SelectedGroup();
    if (g <= 0) return;
    std::swap(config_.groups[g], config_.groups[g - 1]);
    groupIndex_ = g - 1;
    RefreshGroupList();
    MarkDirty();
}

void MainWindow::GroupDown_Click(IInspectable const&, RoutedEventArgs const&) {
    int g = SelectedGroup();
    if (g < 0 || g + 1 >= (int)config_.groups.size()) return;
    std::swap(config_.groups[g], config_.groups[g + 1]);
    groupIndex_ = g + 1;
    RefreshGroupList();
    MarkDirty();
}

void MainWindow::GroupText_Changed(IInspectable const&, TextChangedEventArgs const&) { CommitGroupFields(); }
void MainWindow::GroupSubmenu_Toggled(IInspectable const&, RoutedEventArgs const&) { CommitGroupFields(); }

void MainWindow::ItemList_SelectionChanged(IInspectable const&, SelectionChangedEventArgs const&) {
    if (loading_) return;
    itemIndex_ = ItemList().SelectedIndex();
    RefreshItemFields();
}

void MainWindow::AddItem_Click(IInspectable const&, RoutedEventArgs const&) {
    int g = SelectedGroup();
    if (g < 0) return;
    CommitItemFields();
    swiftres::MenuItemConfig item;
    item.id = config_.groups[g].id + L"-item-" + std::to_wstring(GetTickCount64());
    item.width = 1920;
    item.height = 1080;
    config_.groups[g].items.push_back(item);
    itemIndex_ = (int)config_.groups[g].items.size() - 1;
    RefreshItemList();
    MarkDirty();
}

void MainWindow::RemoveItem_Click(IInspectable const&, RoutedEventArgs const&) {
    int g = SelectedGroup();
    int i = SelectedItem();
    if (g < 0 || i < 0) return;
    config_.groups[g].items.erase(config_.groups[g].items.begin() + i);
    if (itemIndex_ >= (int)config_.groups[g].items.size()) itemIndex_ = (int)config_.groups[g].items.size() - 1;
    RefreshItemList();
    MarkDirty();
}

void MainWindow::ItemUp_Click(IInspectable const&, RoutedEventArgs const&) {
    int g = SelectedGroup();
    int i = SelectedItem();
    if (g < 0 || i <= 0) return;
    std::swap(config_.groups[g].items[i], config_.groups[g].items[i - 1]);
    itemIndex_ = i - 1;
    RefreshItemList();
    MarkDirty();
}

void MainWindow::ItemDown_Click(IInspectable const&, RoutedEventArgs const&) {
    int g = SelectedGroup();
    int i = SelectedItem();
    if (g < 0 || i < 0 || i + 1 >= (int)config_.groups[g].items.size()) return;
    std::swap(config_.groups[g].items[i], config_.groups[g].items[i + 1]);
    itemIndex_ = i + 1;
    RefreshItemList();
    MarkDirty();
}

void MainWindow::ItemText_Changed(IInspectable const&, TextChangedEventArgs const&) { CommitItemFields(); }
void MainWindow::ItemToggle_Toggled(IInspectable const&, RoutedEventArgs const&) { CommitItemFields(); }

void MainWindow::ItemMonitor_SelectionChanged(IInspectable const&, SelectionChangedEventArgs const&) {
    if (loading_) return;
    int g = SelectedGroup();
    int i = SelectedItem();
    if (g < 0 || i < 0) return;
    int index = ItemMonitorCombo().SelectedIndex();
    if (index < 0 || index >= (int)monitorIds_.size()) return;
    config_.groups[g].items[i].monitor = monitorIds_[index];
    MarkDirty();
}

void MainWindow::SaveBuilder_Click(IInspectable const&, RoutedEventArgs const&) { Persist(false); }

void MainWindow::ShowDisplaysStatus(const std::wstring& text) {
    DisplaysStatusText().Text(H(text));
}

void MainWindow::RefreshDisplayList() {
    loading_ = true;
    DisplayList().Items().Clear();
    for (auto& d : displays_) {
        std::wstring label = d.name + L"   " + std::to_wstring(d.width) + L"x" + std::to_wstring(d.height) +
                             L" @ " + std::to_wstring((int)(d.hz + 0.5)) + L"Hz   " + d.gdi;
        if (d.primary) label += L"   [primary]";
        DisplayList().Items().Append(box_value(H(label)));
    }
    if (!displays_.empty()) DisplayList().SelectedIndex(0);
    loading_ = false;
    if (!displays_.empty()) {
        ResolutionCombo().Items().Clear();
        std::vector<std::pair<int, int>> resolutions;
        for (auto& item : swiftres::AllCatalogItems(config_)) {
            std::pair<int, int> r{ item.width, item.height };
            if (std::find(resolutions.begin(), resolutions.end(), r) == resolutions.end()) resolutions.push_back(r);
        }
        std::pair<int, int> current{ displays_[0].width, displays_[0].height };
        if (std::find(resolutions.begin(), resolutions.end(), current) == resolutions.end())
            resolutions.insert(resolutions.begin(), current);
        int currentIndex = 0;
        for (size_t k = 0; k < resolutions.size(); k++) {
            if (resolutions[k] == current) currentIndex = (int)k;
            ResolutionCombo().Items().Append(box_value(H(std::to_wstring(resolutions[k].first) + L"x" +
                                                         std::to_wstring(resolutions[k].second))));
        }
        ResolutionCombo().SelectedIndex(currentIndex);
        ResolutionCombo().Text(H(std::to_wstring(displays_[0].width) + L"x" + std::to_wstring(displays_[0].height)));
        DisplayDetailsText().Text(H(L"Select a display to see its details."));
        ShowDisplaysStatus(L"");
    } else {
        DisplayDetailsText().Text(L"No active displays were found.");
        ShowDisplaysStatus(L"QueryDisplayConfig returned no active paths.");
    }
}

void MainWindow::DisplayList_SelectionChanged(IInspectable const&, SelectionChangedEventArgs const&) {
    if (loading_) return;
    int index = DisplayList().SelectedIndex();
    if (index < 0 || index >= (int)displays_.size()) return;
    auto& d = displays_[index];
    std::wstring detail;
    detail += d.name + (d.primary ? L" (primary)" : L"") + L"\n";
    detail += L"Current: " + std::to_wstring(d.width) + L"x" + std::to_wstring(d.height) +
              L"   Target: " + std::to_wstring(d.targetWidth) + L"x" + std::to_wstring(d.targetHeight) +
              L" @ " + std::to_wstring((int)(d.hz + 0.5)) + L"Hz\n";
    detail += L"GDI: " + d.gdi + L"\nID: " + d.id;
    DisplayDetailsText().Text(H(detail));
    ResolutionCombo().Text(H(std::to_wstring(d.width) + L"x" + std::to_wstring(d.height)));
}

void MainWindow::ApplyResolution_Click(IInspectable const&, RoutedEventArgs const&) {
    int index = DisplayList().SelectedIndex();
    if (index < 0 || index >= (int)displays_.size()) {
        ShowDisplaysStatus(L"Select a display first.");
        return;
    }
    std::wstring text = W(ResolutionCombo().Text());
    size_t x = text.find_first_of(L"xX");
    if (x == std::wstring::npos) {
        ShowDisplaysStatus(L"Enter a resolution as WIDTHxHEIGHT, for example 1920x1080.");
        return;
    }
    int w = _wtoi(text.substr(0, x).c_str());
    int h = _wtoi(text.substr(x + 1).c_str());
    if (w < 320 || h < 200) {
        ShowDisplaysStatus(L"Enter a valid resolution as WIDTHxHEIGHT.");
        return;
    }
    auto& d = displays_[index];
    bool consoleActive = swiftres::ConsoleStatus() == 1;
    auto result = swiftres::SetResolution(w, h, d.id, -1, config_.method == L"legacy", !consoleActive);
    std::wstring message = result.message;
    for (auto& c : message) if (c == L'\r' || c == L'\n') c = L' ';
    ShowDisplaysStatus(message);
    ReloadDisplays();
    RefreshDisplayList();
    RefreshItemList();
    swiftres::RefreshMenuLabels(config_, nullptr);
}

void MainWindow::DoMonitors(bool enable) {
    if (swiftres::MonitorsEnabled() == enable) {
        ShowDisplaysStatus(enable ? L"Monitors are already on." : L"Monitors are already off.");
        return;
    }
    std::wstring cli = config_.cliPath.empty() ? swiftres::DefaultCliPath() : config_.cliPath;
    if (!swiftres::IsAdmin()) {
        int rc = RunCliElevated(cli, enable ? L"mon on" : L"mon off");
        if (rc != 0) {
            ShowDisplaysStatus(L"Could not change monitor power (exit code " + std::to_wstring(rc) + L").");
            return;
        }
    } else {
        int changed = 0, failed = 0;
        swiftres::SetMonitorDevices(enable, changed, failed);
        Sleep(700);
        if (failed > 0)
            ShowDisplaysStatus(L"Changed " + std::to_wstring(changed) + L" monitor(s), " +
                               std::to_wstring(failed) + L" failed.");
    }
    ReloadDisplays();
    RefreshDisplayList();
    swiftres::RefreshMenuLabels(config_, nullptr);
    ShowDisplaysStatus(enable ? L"Monitors are on." : L"Monitors are off.");
}

void MainWindow::MonitorsOn_Click(IInspectable const&, RoutedEventArgs const&) { DoMonitors(true); }
void MainWindow::MonitorsOff_Click(IInspectable const&, RoutedEventArgs const&) { DoMonitors(false); }

void MainWindow::ConsoleOn_Click(IInspectable const&, RoutedEventArgs const&) {
    auto result = swiftres::ConsoleOn();
    ShowDisplaysStatus(result.message);
    ReloadDisplays();
    RefreshDisplayList();
    swiftres::RefreshMenuLabels(config_, nullptr);
}

void MainWindow::ConsoleOff_Click(IInspectable const&, RoutedEventArgs const&) {
    auto result = swiftres::ConsoleOff();
    ShowDisplaysStatus(result.message);
    ReloadDisplays();
    RefreshDisplayList();
    swiftres::RefreshMenuLabels(config_, nullptr);
}

void MainWindow::ConsoleRecover_Click(IInspectable const&, RoutedEventArgs const&) {
    auto result = swiftres::ConsoleRecover();
    ShowDisplaysStatus(result.message);
    ReloadDisplays();
    RefreshDisplayList();
    swiftres::RefreshMenuLabels(config_, nullptr);
}

void MainWindow::RefreshLogList() {
    loading_ = true;
    LogFileCombo().Items().Clear();
    for (auto name : { L"last.log", L"console.log", L"mon.log", L"install.log", L"info.txt", L"selftest.txt" })
        LogFileCombo().Items().Append(box_value(H(name)));
    LogFileCombo().SelectedIndex(0);
    loading_ = false;
    RefreshLog();
}

void MainWindow::RefreshLog() {
    int index = LogFileCombo().SelectedIndex();
    if (index < 0) return;
    auto item = LogFileCombo().Items().GetAt(index);
    std::wstring name = W(unbox_value<hstring>(item));
    std::wstring text = swiftres::ReadTextFileUtf8(swiftres::LogPath(name));
    if (text.empty()) text = L"(no entries yet)";
    LogText().Text(H(text));
}

void MainWindow::LogFile_SelectionChanged(IInspectable const&, SelectionChangedEventArgs const&) {
    if (loading_) return;
    RefreshLog();
}

void MainWindow::RefreshLog_Click(IInspectable const&, RoutedEventArgs const&) { RefreshLog(); }
void MainWindow::OpenLogs_Click(IInspectable const&, RoutedEventArgs const&) {
    swiftres::OpenFolder(swiftres::BaseDir());
}

void MainWindow::ExportConfig_Click(IInspectable const&, RoutedEventArgs const&) {
    CommitGroupFields();
    CommitItemFields();
    std::wstring path;
    if (!PickFile(true, path, L"SwiftRes config (*.json)\0*.json\0All files (*.*)\0*.*\0", L"json")) return;
    if (!swiftres::WriteTextFileUtf8(path, swiftres::JsonOfConfig(config_))) {
        MenuKeyText().Text(H(L"Could not write " + path));
        return;
    }
    MenuKeyText().Text(H(L"Exported to " + path));
}

void MainWindow::ImportConfig_Click(IInspectable const&, RoutedEventArgs const&) {
    std::wstring path;
    if (!PickFile(false, path, L"SwiftRes config (*.json)\0*.json\0All files (*.*)\0*.*\0", L"json")) return;
    std::wstring text = swiftres::ReadTextFileUtf8(path);
    swiftres::Config imported;
    std::wstring error;
    if (!swiftres::ParseConfigJson(text, imported, &error)) {
        MenuKeyText().Text(H(error));
        return;
    }
    if (!swiftres::SaveConfig(imported, &error)) {
        MenuKeyText().Text(H(error));
        return;
    }
    LoadAll();
    ModulesStatusText().Text(H(L"Imported " + path + L". Install the menu to apply it."));
}

void MainWindow::OpenDataFolder_Click(IInspectable const&, RoutedEventArgs const&) {
    swiftres::OpenFolder(swiftres::BaseDir());
}

void MainWindow::BrowseCli_Click(IInspectable const&, RoutedEventArgs const&) {
    std::wstring path;
    if (!PickFile(false, path, L"SwiftRes CLI (SwiftResCli.exe)\0SwiftResCli.exe\0Executables (*.exe)\0*.exe\0", L"exe")) return;
    CliPathBox().Text(H(path));
}

void MainWindow::SaveSettings_Click(IInspectable const&, RoutedEventArgs const&) {
    config_.cliPath = swiftres::Trim(W(CliPathBox().Text()));
    if (config_.cliPath.empty()) config_.cliPath = swiftres::DefaultCliPath();
    std::wstring error;
    if (!swiftres::SaveConfig(config_, &error)) {
        MenuKeyText().Text(H(error));
        return;
    }
    MenuKeyText().Text(H(L"Settings saved. CLI: " + config_.cliPath));
    UpdateMenuSummary();
}

} // namespace winrt::SwiftRes::implementation