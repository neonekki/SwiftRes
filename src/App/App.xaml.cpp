#include "pch.h"
#include "MainWindow.xaml.h"
#include "App.xaml.h"
#include <cstdlib>

namespace winrt::SwiftRes::implementation {

static bool IsNoActivateTest() {
    wchar_t buf[8] = {};
    DWORD n = GetEnvironmentVariableW(L"SWIFTRES_NO_ACTIVATE", buf, 8);
    return n > 0 && wcscmp(buf, L"1") == 0;
}

App::App() {
    InitializeComponent();
}

void App::OnLaunched(Microsoft::UI::Xaml::LaunchActivatedEventArgs const&) {
    window = winrt::make<MainWindow>();
    if (IsNoActivateTest()) {
        window.AppWindow().Show(false);
    } else {
        window.Activate();
    }
}

} // namespace winrt::SwiftRes::implementation
