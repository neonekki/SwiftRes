#pragma once
#include "App.xaml.g.h"
#include "pch.h"

namespace winrt::SwiftRes::implementation {

struct App : AppT<App> {
    App();
    void OnLaunched(Microsoft::UI::Xaml::LaunchActivatedEventArgs const&);
private:
    Microsoft::UI::Xaml::Window window{ nullptr };
};

} // namespace winrt::SwiftRes::implementation