#pragma once
#include "MainWindow.g.h"
#include "pch.h"
#include "../Core/Config.h"
#include "../Core/Display.h"
#include <vector>
#include <string>

namespace winrt::SwiftRes::implementation {

struct MainWindow : MainWindowT<MainWindow> {
    MainWindow();

    void Nav_SelectionChanged(winrt::Microsoft::UI::Xaml::Controls::NavigationView const&,
                              winrt::Microsoft::UI::Xaml::Controls::NavigationViewSelectionChangedEventArgs const&);
    void ModuleToggle_Toggled(winrt::Windows::Foundation::IInspectable const&,
                              winrt::Microsoft::UI::Xaml::RoutedEventArgs const&);
    void MethodCombo_SelectionChanged(winrt::Windows::Foundation::IInspectable const&,
                                      winrt::Microsoft::UI::Xaml::Controls::SelectionChangedEventArgs const&);
    void InstallButton_Click(winrt::Windows::Foundation::IInspectable const&,
                             winrt::Microsoft::UI::Xaml::RoutedEventArgs const&);
    void RemoveButton_Click(winrt::Windows::Foundation::IInspectable const&,
                            winrt::Microsoft::UI::Xaml::RoutedEventArgs const&);
    void RefreshButton_Click(winrt::Windows::Foundation::IInspectable const&,
                             winrt::Microsoft::UI::Xaml::RoutedEventArgs const&);

    void GroupList_SelectionChanged(winrt::Windows::Foundation::IInspectable const&,
                                    winrt::Microsoft::UI::Xaml::Controls::SelectionChangedEventArgs const&);
    void AddGroup_Click(winrt::Windows::Foundation::IInspectable const&,
                        winrt::Microsoft::UI::Xaml::RoutedEventArgs const&);
    void RemoveGroup_Click(winrt::Windows::Foundation::IInspectable const&,
                           winrt::Microsoft::UI::Xaml::RoutedEventArgs const&);
    void GroupUp_Click(winrt::Windows::Foundation::IInspectable const&,
                       winrt::Microsoft::UI::Xaml::RoutedEventArgs const&);
    void GroupDown_Click(winrt::Windows::Foundation::IInspectable const&,
                         winrt::Microsoft::UI::Xaml::RoutedEventArgs const&);
    void GroupText_Changed(winrt::Windows::Foundation::IInspectable const&,
                           winrt::Microsoft::UI::Xaml::Controls::TextChangedEventArgs const&);
    void GroupSubmenu_Toggled(winrt::Windows::Foundation::IInspectable const&,
                              winrt::Microsoft::UI::Xaml::RoutedEventArgs const&);
    void ItemList_SelectionChanged(winrt::Windows::Foundation::IInspectable const&,
                                   winrt::Microsoft::UI::Xaml::Controls::SelectionChangedEventArgs const&);
    void AddItem_Click(winrt::Windows::Foundation::IInspectable const&,
                       winrt::Microsoft::UI::Xaml::RoutedEventArgs const&);
    void RemoveItem_Click(winrt::Windows::Foundation::IInspectable const&,
                          winrt::Microsoft::UI::Xaml::RoutedEventArgs const&);
    void ItemUp_Click(winrt::Windows::Foundation::IInspectable const&,
                      winrt::Microsoft::UI::Xaml::RoutedEventArgs const&);
    void ItemDown_Click(winrt::Windows::Foundation::IInspectable const&,
                        winrt::Microsoft::UI::Xaml::RoutedEventArgs const&);
    void ItemText_Changed(winrt::Windows::Foundation::IInspectable const&,
                          winrt::Microsoft::UI::Xaml::Controls::TextChangedEventArgs const&);
    void ItemToggle_Toggled(winrt::Windows::Foundation::IInspectable const&,
                            winrt::Microsoft::UI::Xaml::RoutedEventArgs const&);
    void ItemMonitor_SelectionChanged(winrt::Windows::Foundation::IInspectable const&,
                                      winrt::Microsoft::UI::Xaml::Controls::SelectionChangedEventArgs const&);
    void SaveBuilder_Click(winrt::Windows::Foundation::IInspectable const&,
                           winrt::Microsoft::UI::Xaml::RoutedEventArgs const&);

    void DisplayList_SelectionChanged(winrt::Windows::Foundation::IInspectable const&,
                                      winrt::Microsoft::UI::Xaml::Controls::SelectionChangedEventArgs const&);
    void ApplyResolution_Click(winrt::Windows::Foundation::IInspectable const&,
                               winrt::Microsoft::UI::Xaml::RoutedEventArgs const&);
    void MonitorsOn_Click(winrt::Windows::Foundation::IInspectable const&,
                          winrt::Microsoft::UI::Xaml::RoutedEventArgs const&);
    void MonitorsOff_Click(winrt::Windows::Foundation::IInspectable const&,
                           winrt::Microsoft::UI::Xaml::RoutedEventArgs const&);
    void ConsoleOn_Click(winrt::Windows::Foundation::IInspectable const&,
                         winrt::Microsoft::UI::Xaml::RoutedEventArgs const&);
    void ConsoleOff_Click(winrt::Windows::Foundation::IInspectable const&,
                          winrt::Microsoft::UI::Xaml::RoutedEventArgs const&);
    void ConsoleRecover_Click(winrt::Windows::Foundation::IInspectable const&,
                              winrt::Microsoft::UI::Xaml::RoutedEventArgs const&);
    void LogFile_SelectionChanged(winrt::Windows::Foundation::IInspectable const&,
                                  winrt::Microsoft::UI::Xaml::Controls::SelectionChangedEventArgs const&);
    void RefreshLog_Click(winrt::Windows::Foundation::IInspectable const&,
                          winrt::Microsoft::UI::Xaml::RoutedEventArgs const&);
    void OpenLogs_Click(winrt::Windows::Foundation::IInspectable const&,
                        winrt::Microsoft::UI::Xaml::RoutedEventArgs const&);

    void ExportConfig_Click(winrt::Windows::Foundation::IInspectable const&,
                            winrt::Microsoft::UI::Xaml::RoutedEventArgs const&);
    void ImportConfig_Click(winrt::Windows::Foundation::IInspectable const&,
                            winrt::Microsoft::UI::Xaml::RoutedEventArgs const&);
    void OpenDataFolder_Click(winrt::Windows::Foundation::IInspectable const&,
                              winrt::Microsoft::UI::Xaml::RoutedEventArgs const&);
    void BrowseCli_Click(winrt::Windows::Foundation::IInspectable const&,
                         winrt::Microsoft::UI::Xaml::RoutedEventArgs const&);
    void SaveSettings_Click(winrt::Windows::Foundation::IInspectable const&,
                            winrt::Microsoft::UI::Xaml::RoutedEventArgs const&);

private:
    void LoadAll();
    void ReloadDisplays();
    void RefreshModules();
    void RefreshGroupList();
    void RefreshGroupFields();
    void RefreshItemList();
    void RefreshItemFields();
    void RefreshDisplayList();
    void RefreshLogList();
    void RefreshLog();
    void CommitGroupFields();
    void CommitItemFields();
    void Persist(bool install);
    void UpdateMenuSummary();
    void MarkDirty();
    void DoMonitors(bool enable);
    void ShowDisplaysStatus(const std::wstring& text);
    int SelectedGroup() const;
    int SelectedItem() const;

    swiftres::Config config_;
    std::vector<swiftres::DisplayInfo> displays_;
    std::vector<std::wstring> monitorIds_;
    int groupIndex_ = -1;
    int itemIndex_ = -1;
    bool loading_ = false;
    bool dirty_ = false;
};

} // namespace winrt::SwiftRes::implementation

namespace winrt::SwiftRes::factory_implementation {
struct MainWindow : MainWindowT<MainWindow, implementation::MainWindow> {};
}