#pragma once
#include "MainWindow.g.h"
#include "pch.h"
#include "../Core/Config.h"
#include "../Core/Display.h"
#include <vector>
#include <string>

namespace winrt::SwiftRes::implementation {

struct WebNode {
    double x = 0;
    double y = 0;
    double vx = 0;
    double vy = 0;
    double radius = 2.0;
    double baseOpacity = 0.45;
    bool accent = false;
    winrt::Microsoft::UI::Xaml::Shapes::Ellipse shape{ nullptr };
    winrt::Microsoft::UI::Xaml::Media::TranslateTransform transform{ nullptr };
};

struct MainWindow : MainWindowT<MainWindow> {
    MainWindow();

    void RootGrid_PointerMoved(winrt::Windows::Foundation::IInspectable const&,
                               winrt::Microsoft::UI::Xaml::Input::PointerRoutedEventArgs const&);
    void RootGrid_PointerExited(winrt::Windows::Foundation::IInspectable const&,
                                winrt::Microsoft::UI::Xaml::Input::PointerRoutedEventArgs const&);
    void RootGrid_SizeChanged(winrt::Windows::Foundation::IInspectable const&,
                              winrt::Microsoft::UI::Xaml::SizeChangedEventArgs const&);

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
    void ConfigureWindowAndTitleBar();
    void InitSpiderWeb();
    void StepSpiderWeb();
    void SelectTabByTag(const std::wstring& tag);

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

    std::vector<WebNode> webNodes_;
    std::vector<winrt::Microsoft::UI::Xaml::Shapes::Line> webLines_;
    std::vector<winrt::Microsoft::UI::Xaml::Shapes::Line> pointerLines_;
    double webWidth_ = 1160.0;
    double webHeight_ = 820.0;
    double pointerX_ = 0.0;
    double pointerY_ = 0.0;
    bool pointerActive_ = false;
    LARGE_INTEGER qpcFreq_{};
    LARGE_INTEGER lastTick_{};
    winrt::event_token renderingToken_{};
    winrt::event_token closedToken_{};
};

} // namespace winrt::SwiftRes::implementation

namespace winrt::SwiftRes::factory_implementation {
struct MainWindow : MainWindowT<MainWindow, implementation::MainWindow> {};
}
