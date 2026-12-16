#include "pch.h"
#include "MainWindow.xaml.h"
#include "resource.h"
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
#include <cmath>
#include <cstdint>

#pragma comment(lib, "comdlg32.lib")
#pragma comment(lib, "shell32.lib")
#pragma comment(lib, "dwmapi.lib")

using namespace winrt;
using namespace winrt::Microsoft::UI::Xaml;
using namespace winrt::Microsoft::UI::Xaml::Controls;
using namespace winrt::Microsoft::UI::Xaml::Input;
using namespace winrt::Microsoft::UI::Xaml::Media;
using namespace winrt::Microsoft::UI::Xaml::Media::Imaging;
using namespace winrt::Microsoft::UI::Xaml::Shapes;

namespace winrt::SwiftRes::implementation {

static std::wstring W(hstring const& h) { return std::wstring(h.c_str()); }
static hstring H(const std::wstring& s) { return hstring(s); }

static bool ParseGlyphSpec(const std::wstring& spec, wchar_t& outGlyph) {
    std::wstring s = swiftres::Trim(spec);
    if (s.size() > 6 && swiftres::EqualsIgnoreCase(s.substr(0, 6), L"glyph:")) {
        std::wstring hex = swiftres::Trim(s.substr(6));
        if (!hex.empty()) {
            unsigned long code = std::wcstoul(hex.c_str(), nullptr, 16);
            if (code > 0 && code <= 0xFFFF) {
                outGlyph = static_cast<wchar_t>(code);
                return true;
            }
        }
    }
    return false;
}

static std::wstring ResolveIconFile(const std::wstring& spec) {
    std::wstring v = swiftres::Trim(spec);
    if (v.empty()) return L"";
    if (!v.empty() && v.front() == L'"' && v.back() == L'"') v = v.substr(1, v.size() - 2);
    if (!v.empty() && v.front() == L'@') v = v.substr(1);
    size_t comma = v.find_last_of(L',');
    std::wstring file = (comma != std::wstring::npos && comma > 0) ? swiftres::Trim(v.substr(0, comma)) : v;
    file = swiftres::ExpandEnv(file);
    if (file.empty()) return L"";
    if (file[0] != L'\\' && !(file.size() > 1 && file[1] == L':')) {
        std::wstring local = swiftres::PathJoin(swiftres::ExeDir(), file);
        if (swiftres::FileExists(local)) file = local;
        else file = swiftres::PathJoin(swiftres::SysDir(), file);
    }
    if (!swiftres::FileExists(file)) return L"";
    size_t dot = file.find_last_of(L'.');
    if (dot == std::wstring::npos) return L"";
    std::wstring ext = file.substr(dot);
    if (swiftres::EqualsIgnoreCase(ext, L".ico") || swiftres::EqualsIgnoreCase(ext, L".png")) return file;
    return L"";
}

static winrt::Windows::Foundation::Uri ToFileUri(const std::wstring& fullPath) {
    std::wstring u = L"file:///";
    for (wchar_t c : fullPath) {
        if (c == L'\\') u += L'/';
        else if (c == L' ') u += L"%20";
        else u += c;
    }
    return winrt::Windows::Foundation::Uri(H(u));
}

static FrameworkElement MakeIconPreview(const std::wstring& spec, const std::wstring& fallbackGlyph, double size,
                                        winrt::Windows::UI::Color tint = winrt::Windows::UI::Color{ 255, 244, 244, 248 }) {
    wchar_t g = 0;
    if (ParseGlyphSpec(spec, g)) {
        FontIcon fi;
        fi.FontFamily(FontFamily(L"Segoe Fluent Icons"));
        fi.Glyph(hstring(std::wstring(1, g)));
        fi.FontSize(size);
        fi.Foreground(SolidColorBrush(tint));
        fi.HorizontalAlignment(HorizontalAlignment::Center);
        fi.VerticalAlignment(VerticalAlignment::Center);
        return fi;
    }
    std::wstring imgFile = ResolveIconFile(spec);
    if (!imgFile.empty()) {
        Image img;
        BitmapImage bmp;
        bmp.UriSource(ToFileUri(imgFile));
        img.Source(bmp);
        img.Width(size);
        img.Height(size);
        img.Stretch(Stretch::Uniform);
        img.HorizontalAlignment(HorizontalAlignment::Center);
        img.VerticalAlignment(VerticalAlignment::Center);
        return img;
    }
    FontIcon fi;
    fi.FontFamily(FontFamily(L"Segoe Fluent Icons"));
    fi.Glyph(H(fallbackGlyph));
    fi.FontSize(size);
    fi.Foreground(SolidColorBrush(tint));
    fi.HorizontalAlignment(HorizontalAlignment::Center);
    fi.VerticalAlignment(VerticalAlignment::Center);
    return fi;
}

static IconElement MakeNavIconElement(const std::wstring& spec, const std::wstring& fallbackGlyph) {
    wchar_t g = 0;
    if (ParseGlyphSpec(spec, g)) {
        FontIcon fi;
        fi.FontFamily(FontFamily(L"Segoe Fluent Icons"));
        fi.Glyph(hstring(std::wstring(1, g)));
        return fi;
    }
    std::wstring imgFile = ResolveIconFile(spec);
    if (!imgFile.empty()) {
        BitmapIcon bi;
        bi.UriSource(ToFileUri(imgFile));
        bi.ShowAsMonochrome(false);
        return bi;
    }
    FontIcon fi;
    fi.FontFamily(FontFamily(L"Segoe Fluent Icons"));
    fi.Glyph(H(fallbackGlyph));
    return fi;
}

static std::wstring FriendlyIconName(const std::wstring& spec) {
    std::wstring s = swiftres::Trim(spec);
    if (s.empty()) return L"Default";
    if (s.size() > 6 && swiftres::EqualsIgnoreCase(s.substr(0, 6), L"glyph:"))
        return L"Glyph " + s.substr(6);
    if (s.size() > 6 && swiftres::EqualsIgnoreCase(s.substr(0, 6), L"icons\\")) {
        size_t dot = s.find_last_of(L'.');
        std::wstring stem = (dot != std::wstring::npos && dot > 6) ? s.substr(6, dot - 6) : s.substr(6);
        return L"White: " + stem;
    }
    return s;
}

static std::wstring GetEnvVar(const wchar_t* name) {
    wchar_t buf[256] = {};
    DWORD n = GetEnvironmentVariableW(name, buf, 256);
    if (n == 0 || n >= 256) return L"";
    return std::wstring(buf, n);
}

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

// Fills the picker with the modes the monitor's driver offers, falling back to the preset catalog.
static void FillResolutionCombo(ComboBox const& combo, const swiftres::DisplayInfo& d,
                                const swiftres::Config& config) {
    std::vector<std::pair<int, int>> resolutions;
    for (auto& m : swiftres::SupportedModes(d.gdi)) resolutions.push_back({ m.width, m.height });
    if (resolutions.empty())
        for (auto& item : swiftres::AllCatalogItems(config)) {
            std::pair<int, int> r{ item.width, item.height };
            if (std::find(resolutions.begin(), resolutions.end(), r) == resolutions.end()) resolutions.push_back(r);
        }
    std::pair<int, int> current{ d.width, d.height };
    if (std::find(resolutions.begin(), resolutions.end(), current) == resolutions.end())
        resolutions.insert(resolutions.begin(), current);
    combo.Items().Clear();
    int currentIndex = 0;
    for (size_t k = 0; k < resolutions.size(); k++) {
        if (resolutions[k] == current) currentIndex = (int)k;
        combo.Items().Append(box_value(H(std::to_wstring(resolutions[k].first) + L"x" +
                                         std::to_wstring(resolutions[k].second))));
    }
    combo.SelectedIndex(currentIndex);
    combo.Text(H(std::to_wstring(d.width) + L"x" + std::to_wstring(d.height)));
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
    ConfigureWindowAndTitleBar();
    InitSpiderWeb();
    LoadAll();

    std::wstring startTab = GetEnvVar(L"SWIFTRES_TEST_TAB");
    if (!startTab.empty()) {
        SelectTabByTag(startTab);
    }
}

void MainWindow::ConfigureWindowAndTitleBar() {
    try {
        AppWindow().Resize(winrt::Windows::Graphics::SizeInt32{ 1160, 820 });
        std::wstring testPos = GetEnvVar(L"SWIFTRES_TEST_POS");
        if (!testPos.empty()) {
            size_t comma = testPos.find(L',');
            if (comma != std::wstring::npos) {
                int x = _wtoi(testPos.substr(0, comma).c_str());
                int y = _wtoi(testPos.substr(comma + 1).c_str());
                AppWindow().Move(winrt::Windows::Graphics::PointInt32{ x, y });
            }
        }
    } catch (...) {
    }

    try {
        HWND hwnd = winrt::Microsoft::UI::GetWindowFromWindowId(AppWindow().Id());
        BOOL dark = TRUE;
        DwmSetWindowAttribute(hwnd, 20, &dark, sizeof(dark)); // DWMWA_USE_IMMERSIVE_DARK_MODE
        COLORREF border = RGB(29, 29, 38);
        DwmSetWindowAttribute(hwnd, 34, &border, sizeof(border)); // DWMWA_BORDER_COLOR
        COLORREF caption = RGB(0, 0, 0);
        DwmSetWindowAttribute(hwnd, 35, &caption, sizeof(caption)); // DWMWA_CAPTION_COLOR
        DWORD corner = 2; // DWMWCP_ROUND
        DwmSetWindowAttribute(hwnd, 33, &corner, sizeof(corner)); // DWMWA_WINDOW_CORNER_PREFERENCE
    } catch (...) {
    }

    try {
        HWND iconWnd = winrt::Microsoft::UI::GetWindowFromWindowId(AppWindow().Id());
        HICON iconLarge = static_cast<HICON>(LoadImageW(GetModuleHandleW(nullptr), MAKEINTRESOURCEW(IDI_APPICON),
            IMAGE_ICON, GetSystemMetrics(SM_CXICON), GetSystemMetrics(SM_CYICON), 0));
        HICON iconSmall = static_cast<HICON>(LoadImageW(GetModuleHandleW(nullptr), MAKEINTRESOURCEW(IDI_APPICON),
            IMAGE_ICON, GetSystemMetrics(SM_CXSMICON), GetSystemMetrics(SM_CYSMICON), 0));
        if (iconLarge) SendMessageW(iconWnd, WM_SETICON, ICON_BIG, reinterpret_cast<LPARAM>(iconLarge));
        if (iconSmall) SendMessageW(iconWnd, WM_SETICON, ICON_SMALL, reinterpret_cast<LPARAM>(iconSmall));
    } catch (...) {
    }

    try {
        ExtendsContentIntoTitleBar(true);
        SetTitleBar(AppTitleBar());

        if (winrt::Microsoft::UI::Windowing::AppWindowTitleBar::IsCustomizationSupported()) {
            auto tb = AppWindow().TitleBar();
            tb.ExtendsContentIntoTitleBar(true);
            tb.PreferredHeightOption(winrt::Microsoft::UI::Windowing::TitleBarHeightOption::Tall);
            tb.ButtonBackgroundColor(winrt::Microsoft::UI::Colors::Transparent());
            tb.ButtonInactiveBackgroundColor(winrt::Microsoft::UI::Colors::Transparent());
            tb.ButtonForegroundColor(winrt::Windows::UI::Color{ 255, 224, 224, 236 });
            tb.ButtonInactiveForegroundColor(winrt::Windows::UI::Color{ 255, 104, 104, 122 });
            tb.ButtonHoverBackgroundColor(winrt::Windows::UI::Color{ 28, 255, 255, 255 });
            tb.ButtonHoverForegroundColor(winrt::Microsoft::UI::Colors::White());
            tb.ButtonPressedBackgroundColor(winrt::Windows::UI::Color{ 48, 255, 255, 255 });
            tb.ButtonPressedForegroundColor(winrt::Microsoft::UI::Colors::White());

            int rightInset = tb.RightInset();
            if (rightInset > 0) {
                HWND hwnd = winrt::Microsoft::UI::GetWindowFromWindowId(AppWindow().Id());
                UINT dpi = GetDpiForWindow(hwnd);
                double scale = dpi > 0 ? static_cast<double>(dpi) / 96.0 : 1.0;
                TitleBarRightPadding().Width(GridLengthHelper::FromPixels(static_cast<double>(rightInset) / scale));
            }
        }
    } catch (...) {
    }
}

void MainWindow::InitSpiderWeb() {
    constexpr size_t kNodeCount = 46;
    constexpr size_t kAmbientLinePool = 340;
    constexpr size_t kPointerLinePool = 28;

    SolidColorBrush ambientLineBrush(winrt::Windows::UI::Color{ 255, 175, 195, 222 });
    SolidColorBrush pointerLineBrush(winrt::Windows::UI::Color{ 255, 56, 189, 248 });
    SolidColorBrush neutralNodeBrush(winrt::Windows::UI::Color{ 255, 210, 220, 234 });
    SolidColorBrush accentNodeBrush(winrt::Windows::UI::Color{ 255, 56, 189, 248 });

    auto children = SpiderWebCanvas().Children();
    webLines_.reserve(kAmbientLinePool);
    for (size_t i = 0; i < kAmbientLinePool; i++) {
        Line line;
        line.Stroke(ambientLineBrush);
        line.StrokeThickness(1.0);
        line.Visibility(Visibility::Collapsed);
        children.Append(line);
        webLines_.push_back(line);
    }

    pointerLines_.reserve(kPointerLinePool);
    for (size_t i = 0; i < kPointerLinePool; i++) {
        Line line;
        line.Stroke(pointerLineBrush);
        line.StrokeThickness(1.15);
        line.Visibility(Visibility::Collapsed);
        children.Append(line);
        pointerLines_.push_back(line);
    }

    // Deterministic PRNG for organic spider-web node distribution
    uint32_t rng = 0x5A17C0DEu;
    auto nextUnit = [&rng]() -> double {
        rng = rng * 1664525u + 1013904223u;
        return static_cast<double>((rng >> 8) & 0xFFFFFF) / static_cast<double>(0x1000000);
    };

    webNodes_.reserve(kNodeCount);
    double cx = webWidth_ * 0.5;
    double cy = webHeight_ * 0.5;
    for (size_t i = 0; i < kNodeCount; i++) {
        WebNode node;
        // Mix radial spider-web rings with full-canvas nodes for a web-like lattice from frame 0
        if (i < 24) {
            double ring = (i < 8) ? 0.22 : (i < 16 ? 0.44 : 0.68);
            double angle = (static_cast<double>(i % 8) / 8.0) * 6.28318530718 + (nextUnit() - 0.5) * 0.35;
            double rx = cx * ring * (0.85 + nextUnit() * 0.35);
            double ry = cy * ring * (0.85 + nextUnit() * 0.35);
            node.x = std::clamp(cx + std::cos(angle) * rx, 20.0, webWidth_ - 20.0);
            node.y = std::clamp(cy + std::sin(angle) * ry, 20.0, webHeight_ - 20.0);
        } else {
            node.x = 24.0 + nextUnit() * (webWidth_ - 48.0);
            node.y = 24.0 + nextUnit() * (webHeight_ - 48.0);
        }

        double dir = nextUnit() * 6.28318530718;
        double speed = 10.0 + nextUnit() * 14.0;
        node.vx = std::cos(dir) * speed;
        node.vy = std::sin(dir) * speed;
        node.accent = (i % 4 == 0);
        node.radius = node.accent ? 2.6 : (1.5 + nextUnit() * 1.1);
        node.baseOpacity = node.accent ? 0.62 : (0.28 + nextUnit() * 0.22);

        winrt::Microsoft::UI::Xaml::Shapes::Ellipse dot;
        dot.Width(node.radius * 2.0);
        dot.Height(node.radius * 2.0);
        dot.Fill(node.accent ? accentNodeBrush : neutralNodeBrush);
        dot.Opacity(node.baseOpacity);

        TranslateTransform tt;
        tt.X(node.x - node.radius);
        tt.Y(node.y - node.radius);
        dot.RenderTransform(tt);

        children.Append(dot);
        node.shape = dot;
        node.transform = tt;
        webNodes_.push_back(node);
    }

    QueryPerformanceFrequency(&qpcFreq_);
    QueryPerformanceCounter(&lastTick_);

    StepSpiderWeb();

    renderingToken_ = CompositionTarget::Rendering(
        [weak = get_weak()](IInspectable const&, IInspectable const&) {
            if (auto self = weak.get()) {
                self->StepSpiderWeb();
            }
        });

    closedToken_ = this->Closed(
        [this](IInspectable const&, WindowEventArgs const&) {
            if (renderingToken_.value != 0) {
                CompositionTarget::Rendering(renderingToken_);
                renderingToken_.value = 0;
            }
        });
}

void MainWindow::StepSpiderWeb() {
    if (webNodes_.empty() || webWidth_ < 32.0 || webHeight_ < 32.0) return;

    try {
        if (auto presenter = AppWindow().Presenter().try_as<winrt::Microsoft::UI::Windowing::OverlappedPresenter>()) {
            if (presenter.State() == winrt::Microsoft::UI::Windowing::OverlappedPresenterState::Minimized) {
                return;
            }
        }
    } catch (...) {
    }

    LARGE_INTEGER now{};
    QueryPerformanceCounter(&now);
    double dt = 0.016;
    if (qpcFreq_.QuadPart > 0) {
        dt = static_cast<double>(now.QuadPart - lastTick_.QuadPart) / static_cast<double>(qpcFreq_.QuadPart);
    }
    lastTick_ = now;
    dt = std::clamp(dt, 0.001, 0.045);

    for (auto& node : webNodes_) {
        node.x += node.vx * dt;
        node.y += node.vy * dt;

        if (node.x < 8.0) {
            node.x = 8.0;
            node.vx = std::abs(node.vx);
        } else if (node.x > webWidth_ - 8.0) {
            node.x = webWidth_ - 8.0;
            node.vx = -std::abs(node.vx);
        }

        if (node.y < 8.0) {
            node.y = 8.0;
            node.vy = std::abs(node.vy);
        } else if (node.y > webHeight_ - 8.0) {
            node.y = webHeight_ - 8.0;
            node.vy = -std::abs(node.vy);
        }

        if (pointerActive_) {
            double dx = pointerX_ - node.x;
            double dy = pointerY_ - node.y;
            double d2 = dx * dx + dy * dy;
            if (d2 > 900.0 && d2 < 48400.0) {
                double inv = 1.0 / std::sqrt(d2);
                node.x += dx * inv * 6.0 * dt;
                node.y += dy * inv * 6.0 * dt;
            }
        }

        node.transform.X(node.x - node.radius);
        node.transform.Y(node.y - node.radius);
    }

    constexpr double kMaxDist = 188.0;
    constexpr double kMaxDistSq = kMaxDist * kMaxDist;
    size_t lineIdx = 0;

    for (size_t i = 0; i < webNodes_.size() && lineIdx < webLines_.size(); i++) {
        const auto& a = webNodes_[i];
        for (size_t j = i + 1; j < webNodes_.size() && lineIdx < webLines_.size(); j++) {
            const auto& b = webNodes_[j];
            double dx = a.x - b.x;
            double dy = a.y - b.y;
            double d2 = dx * dx + dy * dy;
            if (d2 < kMaxDistSq) {
                double dist = std::sqrt(d2);
                double t = 1.0 - (dist / kMaxDist);
                double opacity = std::pow(t, 1.25) * ((a.accent || b.accent) ? 0.38 : 0.28);
                auto& line = webLines_[lineIdx++];
                line.X1(a.x);
                line.Y1(a.y);
                line.X2(b.x);
                line.Y2(b.y);
                line.Opacity(opacity);
                if (line.Visibility() != Visibility::Visible) {
                    line.Visibility(Visibility::Visible);
                }
            }
        }
    }

    for (size_t k = lineIdx; k < webLines_.size(); k++) {
        if (webLines_[k].Visibility() != Visibility::Collapsed) {
            webLines_[k].Visibility(Visibility::Collapsed);
        }
    }

    size_t pIdx = 0;
    if (pointerActive_) {
        constexpr double kPtrDist = 220.0;
        constexpr double kPtrDistSq = kPtrDist * kPtrDist;
        for (size_t i = 0; i < webNodes_.size() && pIdx < pointerLines_.size(); i++) {
            const auto& n = webNodes_[i];
            double dx = pointerX_ - n.x;
            double dy = pointerY_ - n.y;
            double d2 = dx * dx + dy * dy;
            if (d2 < kPtrDistSq) {
                double dist = std::sqrt(d2);
                double t = 1.0 - (dist / kPtrDist);
                auto& line = pointerLines_[pIdx++];
                line.X1(pointerX_);
                line.Y1(pointerY_);
                line.X2(n.x);
                line.Y2(n.y);
                line.Opacity(std::pow(t, 1.2) * 0.42);
                if (line.Visibility() != Visibility::Visible) {
                    line.Visibility(Visibility::Visible);
                }
            }
        }
    }

    for (size_t k = pIdx; k < pointerLines_.size(); k++) {
        if (pointerLines_[k].Visibility() != Visibility::Collapsed) {
            pointerLines_[k].Visibility(Visibility::Collapsed);
        }
    }
}

void MainWindow::RootGrid_PointerMoved(IInspectable const&, PointerRoutedEventArgs const& e) {
    auto pt = e.GetCurrentPoint(RootGrid()).Position();
    pointerX_ = static_cast<double>(pt.X);
    pointerY_ = static_cast<double>(pt.Y);
    pointerActive_ = true;
}

void MainWindow::RootGrid_PointerExited(IInspectable const&, PointerRoutedEventArgs const&) {
    pointerActive_ = false;
}

void MainWindow::RootGrid_SizeChanged(IInspectable const&, SizeChangedEventArgs const& e) {
    auto sz = e.NewSize();
    if (sz.Width > 32.0f && sz.Height > 32.0f) {
        double oldW = webWidth_;
        double oldH = webHeight_;
        webWidth_ = static_cast<double>(sz.Width);
        webHeight_ = static_cast<double>(sz.Height);
        if (oldW > 0.0 && oldH > 0.0) {
            double sx = webWidth_ / oldW;
            double sy = webHeight_ / oldH;
            for (auto& node : webNodes_) {
                node.x = std::clamp(node.x * sx, 8.0, webWidth_ - 8.0);
                node.y = std::clamp(node.y * sy, 8.0, webHeight_ - 8.0);
            }
        }
    }
}

void MainWindow::SelectTabByTag(const std::wstring& tag) {
    for (auto obj : Nav().MenuItems()) {
        if (auto item = obj.try_as<NavigationViewItem>()) {
            if (W(unbox_value<hstring>(item.Tag())) == tag) {
                Nav().SelectedItem(item);
                break;
            }
        }
    }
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
    InitIconPalettes();
    ApplyUiIcons();
    RefreshIconSlots();
}

void MainWindow::ReloadDisplays() {
    displays_ = swiftres::ActiveDisplays();
    if (groupIndex_ < 0 && !config_.groups.empty()) groupIndex_ = 0;
}

void MainWindow::UpdateMenuSummary() {
    bool installed = swiftres::MenuInstalled();
    std::wstring text;
    text += installed ? L"Menu: installed" : L"Menu: not installed";
    text += L"   |   Method: " + config_.method;
    text += L"\nMenu key: HKCU\\" + swiftres::MenuKeyPath();
    std::wstring cli = config_.cliPath.empty() ? swiftres::DefaultCliPath() : config_.cliPath;
    text += L"\nCLI: " + cli;
    if (dirty_) text += L"\nUnsaved changes.";
    ModulesStatusText().Text(H(text));

    SolidColorBrush greenDot(winrt::Windows::UI::Color{ 255, 34, 197, 94 });
    SolidColorBrush mutedDot(winrt::Windows::UI::Color{ 255, 104, 104, 120 });
    SolidColorBrush greenText(winrt::Windows::UI::Color{ 255, 134, 239, 172 });
    SolidColorBrush mutedText(winrt::Windows::UI::Color{ 255, 161, 161, 178 });

    TitleStatusDot().Fill(installed ? greenDot : mutedDot);
    TitleStatusText().Text(installed ? L"Menu active" : L"Menu inactive");
    TitleStatusText().Foreground(installed ? greenText : mutedText);

    ModulesStateDot().Fill(installed ? greenDot : mutedDot);
    ModulesStateLabel().Text(installed ? L"Installed" : L"Not Installed");

    UnsavedBadge().Visibility(dirty_ ? Visibility::Visible : Visibility::Collapsed);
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
    PickGroupIconButton().IsEnabled(valid);
    GroupSubmenuSwitch().IsEnabled(valid);
    GroupEnabledSwitch().IsEnabled(valid);
    if (valid) {
        GroupLabelBox().Text(H(config_.groups[g].label));
        GroupIconBox().Text(H(config_.groups[g].icon));
        GroupIconPreviewHost().Child(MakeIconPreview(config_.groups[g].icon, L"\uE8FD", 16));
        GroupSubmenuSwitch().IsOn(config_.groups[g].submenu);
        GroupEnabledSwitch().IsOn(config_.groups[g].enabled);
    } else {
        GroupLabelBox().Text(L"");
        GroupIconBox().Text(L"");
        GroupIconPreviewHost().Child(MakeIconPreview(L"", L"\uE8FD", 16));
        GroupSubmenuSwitch().IsOn(false);
        GroupEnabledSwitch().IsOn(false);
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
    ItemIconBox().IsEnabled(valid);
    PickItemIconButton().IsEnabled(valid);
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
        ItemIconBox().Text(H(item.icon));
        ItemIconPreviewHost().Child(MakeIconPreview(item.icon, L"\uE7F4", 16));
        ItemWidthBox().Text(H(std::to_wstring(item.width)));
        ItemHeightBox().Text(H(std::to_wstring(item.height)));
        ItemShowHzSwitch().IsOn(item.showHz);
        ItemEnabledSwitch().IsOn(item.enabled);
    } else {
        ItemLabelBox().Text(L"");
        ItemIconBox().Text(L"");
        ItemIconPreviewHost().Child(MakeIconPreview(L"", L"\uE7F4", 16));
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
    GroupIconPreviewHost().Child(MakeIconPreview(group.icon, L"\uE8FD", 16));
    group.submenu = GroupSubmenuSwitch().IsOn();
    group.enabled = GroupEnabledSwitch().IsOn();
    MarkDirty();
}

void MainWindow::CommitItemFields() {
    if (loading_) return;
    int g = SelectedGroup();
    int i = SelectedItem();
    if (g < 0 || i < 0) return;
    auto& item = config_.groups[g].items[i];
    item.label = swiftres::Trim(W(ItemLabelBox().Text()));
    item.icon = swiftres::Trim(W(ItemIconBox().Text()));
    ItemIconPreviewHost().Child(MakeIconPreview(item.icon, L"\uE7F4", 16));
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
    IconsPanel().Visibility(t == L"icons" ? Visibility::Visible : Visibility::Collapsed);
    DisplaysPanel().Visibility(t == L"displays" ? Visibility::Visible : Visibility::Collapsed);
    SettingsPanel().Visibility(t == L"settings" ? Visibility::Visible : Visibility::Collapsed);
    if (t == L"displays") {
        ReloadDisplays();
        RefreshDisplayList();
        RefreshLog();
    } else if (t == L"builder") {
        RefreshGroupList();
    } else if (t == L"icons") {
        RefreshIconSlots();
        RefreshMenuPreview();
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
        FillResolutionCombo(ResolutionCombo(), displays_[0], config_);
        auto& d0 = displays_[0];
        std::wstring detail = d0.name + (d0.primary ? L" (primary)" : L"") + L"\n";
        detail += L"Current: " + std::to_wstring(d0.width) + L"x" + std::to_wstring(d0.height) +
                  L"   Target: " + std::to_wstring(d0.targetWidth) + L"x" + std::to_wstring(d0.targetHeight) +
                  L" @ " + std::to_wstring((int)(d0.hz + 0.5)) + L"Hz\n";
        detail += L"GDI: " + d0.gdi + L"\nID: " + d0.id;
        DisplayDetailsText().Text(H(detail));
        ShowDisplaysStatus(L"");
    } else {
        DisplayDetailsText().Text(L"No active displays were found.");
        ShowDisplaysStatus(L"QueryDisplayConfig returned no active paths.");
    }
    RefreshConsoleMonitorCombo();
}

void MainWindow::RefreshConsoleMonitorCombo() {
    loading_ = true;
    ConsoleMonitorCombo().Items().Clear();
    consoleMonitorIds_.clear();
    ConsoleMonitorCombo().Items().Append(box_value(H(L"Primary display (default)")));
    consoleMonitorIds_.push_back(L"");
    int selected = -1;
    for (auto& d : displays_) {
        std::wstring label = d.name + L"   " + std::to_wstring(d.width) + L"x" +
                             std::to_wstring(d.height) + (d.primary ? L"   [primary]" : L"");
        ConsoleMonitorCombo().Items().Append(box_value(H(label)));
        consoleMonitorIds_.push_back(d.id);
        if (!config_.consoleDisableMonitor.empty() && swiftres::EqualsIgnoreCase(config_.consoleDisableMonitor, d.id))
            selected = (int)consoleMonitorIds_.size() - 1;
    }
    if (selected < 0) {
        selected = 0;
        if (!config_.consoleDisableMonitor.empty()) {
            ConsoleMonitorCombo().Items().Append(box_value(H(L"Saved display (not connected)")));
            consoleMonitorIds_.push_back(config_.consoleDisableMonitor);
            selected = (int)consoleMonitorIds_.size() - 1;
        }
    }
    ConsoleMonitorCombo().SelectedIndex(selected);
    loading_ = false;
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
    FillResolutionCombo(ResolutionCombo(), d, config_);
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
    auto result = swiftres::ConsoleOn(config_.consoleDisableMonitor);
    ShowDisplaysStatus(result.message);
    ReloadDisplays();
    RefreshDisplayList();
    swiftres::RefreshMenuLabels(config_, nullptr);
}

void MainWindow::ConsoleMonitor_SelectionChanged(IInspectable const&, SelectionChangedEventArgs const&) {
    if (loading_) return;
    int index = ConsoleMonitorCombo().SelectedIndex();
    if (index < 0 || index >= (int)consoleMonitorIds_.size()) return;
    std::wstring id = consoleMonitorIds_[index];
    config_.consoleDisableMonitor = id;
    std::wstring error;
    if (!swiftres::SaveConfig(config_, &error)) {
        ShowDisplaysStatus(error);
        return;
    }
    dirty_ = false;
    UpdateMenuSummary();
    std::wstring message = L"Console Mode will turn off the primary display.";
    if (!id.empty()) {
        std::wstring name = L"the selected display";
        for (auto& d : displays_)
            if (swiftres::EqualsIgnoreCase(d.id, id)) name = d.name;
        message = L"Console Mode will turn off " + name + L".";
    }
    if (swiftres::ConsoleStatus() == 1)
        message += L" Turn Console Mode off and on again to apply it.";
    ShowDisplaysStatus(message);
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

void MainWindow::GroupEnabled_Toggled(IInspectable const&, RoutedEventArgs const&) {
    CommitGroupFields();
}

void MainWindow::QuickResPreset_Click(IInspectable const& sender, RoutedEventArgs const&) {
    if (SelectedGroup() < 0 || SelectedItem() < 0) return;
    auto btn = sender.try_as<Button>();
    if (!btn) return;
    std::wstring tag = W(unbox_value<hstring>(btn.Tag()));
    size_t x = tag.find(L'x');
    if (x == std::wstring::npos) return;
    loading_ = true;
    ItemWidthBox().Text(H(tag.substr(0, x)));
    ItemHeightBox().Text(H(tag.substr(x + 1)));
    loading_ = false;
    CommitItemFields();
    RefreshItemList();
}

void MainWindow::RefreshDisplays_Click(IInspectable const&, RoutedEventArgs const&) {
    ReloadDisplays();
    RefreshDisplayList();
    ShowDisplaysStatus(L"Display list refreshed.");
}

void MainWindow::ApplyUiIcons() {
    auto sky = winrt::Windows::UI::Color{ 255, 125, 211, 252 };
    TitleBarIconHost().Child(MakeIconPreview(config_.uiTitleIcon, L"\uE7F4", 14, sky));
    NavModulesItem().Icon(MakeNavIconElement(config_.uiModulesIcon, L"\uE71D"));
    NavBuilderItem().Icon(MakeNavIconElement(config_.uiBuilderIcon, L"\uE8FD"));
    NavIconsItem().Icon(MakeNavIconElement(config_.uiIconsIcon, L"\uE91B"));
    NavDisplaysItem().Icon(MakeNavIconElement(config_.uiDisplaysIcon, L"\uE7F4"));
    NavSettingsItem().Icon(MakeNavIconElement(config_.uiSettingsIcon, L"\uE713"));
}

void MainWindow::InitIconPalettes() {
    if (!whiteIconPaths_.empty()) return;
    static const wchar_t* kNames[] = {
        L"aspect", L"bolt", L"console", L"eye", L"grid", L"layers",
        L"monitor", L"monitor-off", L"power", L"refresh", L"resolution",
        L"shield", L"sliders", L"spark", L"star", L"terminal"
    };
    WhiteIconPalette().Items().Clear();
    for (const wchar_t* name : kNames) {
        std::wstring spec = std::wstring(L"icons\\") + name + L".ico,0";
        whiteIconPaths_.push_back(spec);

        Border tile;
        tile.Width(42);
        tile.Height(42);
        tile.CornerRadius(CornerRadius{ 8, 8, 8, 8 });
        tile.Background(SolidColorBrush(winrt::Windows::UI::Color{ 255, 14, 14, 20 }));
        tile.BorderBrush(SolidColorBrush(winrt::Windows::UI::Color{ 255, 36, 36, 48 }));
        tile.BorderThickness(Thickness{ 1, 1, 1, 1 });
        tile.Tag(box_value(H(spec)));
        tile.Child(MakeIconPreview(spec, L"\uE7F4", 20));
        ToolTipService::SetToolTip(tile, box_value(H(name)));
        WhiteIconPalette().Items().Append(tile);
    }

    systemIconPresets_ = {
        { L"Win Display", L"%SystemRoot%\\System32\\display.dll,-1" },
        { L"Win Monitor", L"%SystemRoot%\\System32\\imageres.dll,-109" },
        { L"Win Console", L"%SystemRoot%\\System32\\joy.cpl,0" },
        { L"Glyph Monitor", L"glyph:E7F4" },
        { L"Glyph Modules", L"glyph:E71D" },
        { L"Glyph Menu", L"glyph:E8FD" },
        { L"Glyph Palette", L"glyph:E91B" },
        { L"Glyph Gear", L"glyph:E713" },
        { L"Glyph Power", L"glyph:E7E8" },
        { L"Glyph Bolt", L"glyph:E945" }
    };
    SystemIconPalette().Items().Clear();
    for (auto& p : systemIconPresets_) {
        StackPanel sp;
        sp.Orientation(Orientation::Horizontal);
        sp.Spacing(6);
        sp.Padding(Thickness{ 8, 5, 8, 5 });
        std::wstring fallback = L"\uE7F4";
        if (p.first == L"Win Monitor") fallback = L"\uE7E8";
        else if (p.first == L"Win Console") fallback = L"\uE7FC";
        sp.Children().Append(MakeIconPreview(p.second, fallback, 14));
        TextBlock tb;
        tb.Text(H(p.first));
        tb.FontSize(11.5);
        tb.Foreground(SolidColorBrush(winrt::Windows::UI::Color{ 255, 220, 220, 232 }));
        tb.VerticalAlignment(VerticalAlignment::Center);
        sp.Children().Append(tb);

        Border chip;
        chip.CornerRadius(CornerRadius{ 6, 6, 6, 6 });
        chip.Background(SolidColorBrush(winrt::Windows::UI::Color{ 255, 16, 16, 24 }));
        chip.BorderBrush(SolidColorBrush(winrt::Windows::UI::Color{ 255, 36, 36, 48 }));
        chip.BorderThickness(Thickness{ 1, 1, 1, 1 });
        chip.Tag(box_value(H(p.second)));
        chip.Child(sp);
        SystemIconPalette().Items().Append(chip);
    }
}

std::wstring MainWindow::GetSlotValue(const std::wstring& key) const {
    if (key == L"menu.display") return config_.displayIcon;
    if (key == L"menu.monitor") return config_.monitorIcon;
    if (key == L"menu.monitorOff") return config_.monitorOffIcon;
    if (key == L"menu.perMonitor") return config_.perMonitorIcon;
    if (key == L"menu.console") return config_.consoleIcon;
    if (key == L"menu.consoleOff") return config_.consoleOffIcon;
    if (key == L"ui.title") return config_.uiTitleIcon;
    if (key == L"ui.modules") return config_.uiModulesIcon;
    if (key == L"ui.builder") return config_.uiBuilderIcon;
    if (key == L"ui.icons") return config_.uiIconsIcon;
    if (key == L"ui.displays") return config_.uiDisplaysIcon;
    if (key == L"ui.settings") return config_.uiSettingsIcon;
    if (key.rfind(L"group.", 0) == 0) {
        size_t idx = (size_t)_wtoi(key.substr(6).c_str());
        if (idx < config_.groups.size()) return config_.groups[idx].icon;
    }
    return L"";
}

void MainWindow::SetSlotValue(const std::wstring& key, const std::wstring& value) {
    if (key == L"menu.display") config_.displayIcon = value;
    else if (key == L"menu.monitor") config_.monitorIcon = value;
    else if (key == L"menu.monitorOff") config_.monitorOffIcon = value;
    else if (key == L"menu.perMonitor") config_.perMonitorIcon = value;
    else if (key == L"menu.console") config_.consoleIcon = value;
    else if (key == L"menu.consoleOff") config_.consoleOffIcon = value;
    else if (key == L"ui.title") config_.uiTitleIcon = value;
    else if (key == L"ui.modules") config_.uiModulesIcon = value;
    else if (key == L"ui.builder") config_.uiBuilderIcon = value;
    else if (key == L"ui.icons") config_.uiIconsIcon = value;
    else if (key == L"ui.displays") config_.uiDisplaysIcon = value;
    else if (key == L"ui.settings") config_.uiSettingsIcon = value;
    else if (key.rfind(L"group.", 0) == 0) {
        size_t idx = (size_t)_wtoi(key.substr(6).c_str());
        if (idx < config_.groups.size()) config_.groups[idx].icon = value;
    }
}

void MainWindow::RefreshIconSlots() {
    iconSlots_.clear();
    iconSlots_.push_back({ L"menu.display", L"Root \"Resolution\" menu", L"Desktop Menu", L"\uE7F4", false });
    iconSlots_.push_back({ L"menu.monitor", L"Monitors On", L"Desktop Menu", L"\uE7F4", false });
    iconSlots_.push_back({ L"menu.monitorOff", L"Monitors Off", L"Desktop Menu", L"\uE7E8", false });
    iconSlots_.push_back({ L"menu.perMonitor", L"Per-monitor submenus", L"Desktop Menu", L"\uE7F4", false });
    iconSlots_.push_back({ L"menu.console", L"Console Mode On", L"Desktop Menu", L"\uE7FC", false });
    iconSlots_.push_back({ L"menu.consoleOff", L"Console Mode Off", L"Desktop Menu", L"\uE7FC", false });
    for (size_t i = 0; i < config_.groups.size(); i++) {
        iconSlots_.push_back({
            L"group." + std::to_wstring(i),
            L"Group: " + config_.groups[i].label,
            L"Menu Group",
            L"\uE8FD",
            false
        });
    }
    iconSlots_.push_back({ L"ui.title", L"Titlebar app badge", L"App UI", L"\uE7F4", true });
    iconSlots_.push_back({ L"ui.modules", L"Nav: Modules", L"App UI", L"\uE71D", true });
    iconSlots_.push_back({ L"ui.builder", L"Nav: Menu builder", L"App UI", L"\uE8FD", true });
    iconSlots_.push_back({ L"ui.icons", L"Nav: Icons", L"App UI", L"\uE91B", true });
    iconSlots_.push_back({ L"ui.displays", L"Nav: Displays", L"App UI", L"\uE7F4", true });
    iconSlots_.push_back({ L"ui.settings", L"Nav: Settings", L"App UI", L"\uE713", true });

    loading_ = true;
    IconSlotList().Items().Clear();
    for (auto& slot : iconSlots_) {
        std::wstring val = GetSlotValue(slot.key);
        Grid row;
        row.ColumnSpacing(12);
        row.Padding(Thickness{ 4, 4, 4, 4 });
        ColumnDefinition c0, c1, c2;
        c0.Width(GridLengthHelper::Auto());
        c1.Width(GridLengthHelper::FromValueAndType(1, GridUnitType::Star));
        c2.Width(GridLengthHelper::Auto());
        row.ColumnDefinitions().Append(c0);
        row.ColumnDefinitions().Append(c1);
        row.ColumnDefinitions().Append(c2);

        Border preview;
        preview.Width(30);
        preview.Height(30);
        preview.CornerRadius(CornerRadius{ 6, 6, 6, 6 });
        preview.Background(SolidColorBrush(winrt::Windows::UI::Color{ 255, 13, 13, 19 }));
        preview.BorderBrush(SolidColorBrush(winrt::Windows::UI::Color{ 255, 34, 34, 46 }));
        preview.BorderThickness(Thickness{ 1, 1, 1, 1 });
        preview.Child(MakeIconPreview(val, slot.fallbackGlyph, 15));
        Grid::SetColumn(preview, 0);
        row.Children().Append(preview);

        StackPanel labels;
        labels.VerticalAlignment(VerticalAlignment::Center);
        TextBlock t1;
        t1.Text(H(slot.title));
        t1.FontSize(13);
        t1.FontWeight(winrt::Windows::UI::Text::FontWeight{ 500 });
        t1.Foreground(SolidColorBrush(winrt::Windows::UI::Color{ 255, 240, 240, 248 }));
        TextBlock t2;
        t2.Text(H(slot.category + L"  •  " + FriendlyIconName(val)));
        t2.FontSize(11);
        t2.Foreground(SolidColorBrush(winrt::Windows::UI::Color{ 255, 133, 133, 150 }));
        labels.Children().Append(t1);
        labels.Children().Append(t2);
        Grid::SetColumn(labels, 1);
        row.Children().Append(labels);

        IconSlotList().Items().Append(row);
    }
    if (iconSlotIndex_ < 0 || iconSlotIndex_ >= (int)iconSlots_.size()) iconSlotIndex_ = 0;
    if (!iconSlots_.empty()) IconSlotList().SelectedIndex(iconSlotIndex_);
    loading_ = false;
    RefreshSelectedIconSlot();
}

void MainWindow::RefreshSelectedIconSlot() {
    if (iconSlotIndex_ < 0 || iconSlotIndex_ >= (int)iconSlots_.size()) return;
    auto& slot = iconSlots_[iconSlotIndex_];
    std::wstring val = GetSlotValue(slot.key);
    loading_ = true;
    SelectedSlotTitle().Text(H(slot.title));
    SelectedSlotSubtitle().Text(H(slot.category + L" — " + FriendlyIconName(val)));
    SelectedSlotPreviewHost().Child(MakeIconPreview(val, slot.fallbackGlyph, 20));
    SlotIconPathBox().Text(H(val));
    loading_ = false;
}

void MainWindow::RefreshMenuPreview() {
    auto host = MenuPreviewHost().Children();
    host.Clear();

    auto addRow = [&](const std::wstring& iconSpec, const std::wstring& fallback, const std::wstring& label,
                      bool hasArrow, bool indent = false) {
        Grid g;
        g.ColumnSpacing(10);
        g.Padding(Thickness{ indent ? 24.0 : 8.0, 5.0, 8.0, 5.0 });
        ColumnDefinition c0, c1, c2;
        c0.Width(GridLengthHelper::FromPixels(18));
        c1.Width(GridLengthHelper::FromValueAndType(1, GridUnitType::Star));
        c2.Width(GridLengthHelper::Auto());
        g.ColumnDefinitions().Append(c0);
        g.ColumnDefinitions().Append(c1);
        g.ColumnDefinitions().Append(c2);

        FrameworkElement ico = MakeIconPreview(iconSpec, fallback, 14);
        Grid::SetColumn(ico, 0);
        g.Children().Append(ico);

        TextBlock tb;
        tb.Text(H(label));
        tb.FontSize(12.5);
        tb.Foreground(SolidColorBrush(winrt::Windows::UI::Color{ 255, 240, 240, 246 }));
        tb.VerticalAlignment(VerticalAlignment::Center);
        Grid::SetColumn(tb, 1);
        g.Children().Append(tb);

        if (hasArrow) {
            TextBlock arr;
            arr.Text(L">");
            arr.FontSize(11);
            arr.Foreground(SolidColorBrush(winrt::Windows::UI::Color{ 255, 140, 140, 158 }));
            arr.VerticalAlignment(VerticalAlignment::Center);
            Grid::SetColumn(arr, 2);
            g.Children().Append(arr);
        }
        host.Append(g);
    };

    auto addSep = [&]() {
        Border sep;
        sep.Height(1);
        sep.Margin(Thickness{ 6, 3, 6, 3 });
        sep.Background(SolidColorBrush(winrt::Windows::UI::Color{ 255, 45, 45, 56 }));
        host.Append(sep);
    };

    addRow(config_.displayIcon, L"\uE7F4", L"Resolution", true, false);
    addSep();

    if (config_.showMonitors) {
        addRow(config_.monitorIcon, L"\uE7F4", L"Monitors On ●", false, true);
        std::wstring offIco = config_.monitorOffIcon.empty() ? config_.monitorIcon : config_.monitorOffIcon;
        addRow(offIco, L"\uE7E8", L"Monitors Off", false, true);
        addSep();
    }

    for (auto& g : config_.groups) {
        if (!g.enabled || g.items.empty()) continue;
        if (g.submenu) {
            std::wstring gIco = g.icon.empty() ? config_.displayIcon : g.icon;
            addRow(gIco, L"\uE8FD", g.label, true, true);
        } else {
            int shown = 0;
            for (auto& item : g.items) {
                if (!item.enabled) continue;
                std::wstring cap = item.label.empty()
                    ? (std::to_wstring(item.width) + L"x" + std::to_wstring(item.height))
                    : item.label;
                if (shown == 0) cap += L" ●";
                addRow(item.icon, L"\uE7F4", cap, false, true);
                if (++shown >= 4) break;
            }
        }
        addSep();
    }

    if (config_.perMonitor && !displays_.empty()) {
        std::wstring pmIco = config_.perMonitorIcon.empty() ? config_.monitorIcon : config_.perMonitorIcon;
        addRow(pmIco, L"\uE7F4", displays_[0].name + L" (primary)", true, true);
        addSep();
    }

    if (config_.showConsole) {
        addRow(config_.consoleIcon, L"\uE7FC", L"Console Mode On", false, true);
        std::wstring coffIco = config_.consoleOffIcon.empty() ? config_.consoleIcon : config_.consoleOffIcon;
        addRow(coffIco, L"\uE7FC", L"Console Mode Off ●", false, true);
    }
}

void MainWindow::IconSlotList_SelectionChanged(IInspectable const&, SelectionChangedEventArgs const&) {
    if (loading_) return;
    int idx = IconSlotList().SelectedIndex();
    if (idx < 0 || idx >= (int)iconSlots_.size()) return;
    iconSlotIndex_ = idx;
    RefreshSelectedIconSlot();
}

void MainWindow::WhiteIconPalette_ItemClick(IInspectable const&, ItemClickEventArgs const& e) {
    if (iconSlotIndex_ < 0 || iconSlotIndex_ >= (int)iconSlots_.size()) return;
    auto fe = e.ClickedItem().try_as<FrameworkElement>();
    if (!fe) return;
    std::wstring spec = W(unbox_value<hstring>(fe.Tag()));
    SetSlotValue(iconSlots_[iconSlotIndex_].key, spec);
    dirty_ = true;
    ApplyUiIcons();
    RefreshIconSlots();
    RefreshMenuPreview();
    UpdateMenuSummary();
    IconsStatusText().Text(H(L"Assigned " + FriendlyIconName(spec) + L"."));
}

void MainWindow::SystemIconPalette_ItemClick(IInspectable const&, ItemClickEventArgs const& e) {
    if (iconSlotIndex_ < 0 || iconSlotIndex_ >= (int)iconSlots_.size()) return;
    auto fe = e.ClickedItem().try_as<FrameworkElement>();
    if (!fe) return;
    std::wstring spec = W(unbox_value<hstring>(fe.Tag()));
    SetSlotValue(iconSlots_[iconSlotIndex_].key, spec);
    dirty_ = true;
    ApplyUiIcons();
    RefreshIconSlots();
    RefreshMenuPreview();
    UpdateMenuSummary();
    IconsStatusText().Text(H(L"Assigned " + FriendlyIconName(spec) + L"."));
}

void MainWindow::SlotIconPathBox_TextChanged(IInspectable const&, TextChangedEventArgs const&) {
    if (loading_ || iconSlotIndex_ < 0 || iconSlotIndex_ >= (int)iconSlots_.size()) return;
    std::wstring spec = swiftres::Trim(W(SlotIconPathBox().Text()));
    SetSlotValue(iconSlots_[iconSlotIndex_].key, spec);
    dirty_ = true;
    SelectedSlotPreviewHost().Child(MakeIconPreview(spec, iconSlots_[iconSlotIndex_].fallbackGlyph, 20));
    SelectedSlotSubtitle().Text(H(iconSlots_[iconSlotIndex_].category + L" — " + FriendlyIconName(spec)));
    ApplyUiIcons();
    RefreshMenuPreview();
    UpdateMenuSummary();
}

void MainWindow::BrowseSlotIcon_Click(IInspectable const&, RoutedEventArgs const&) {
    if (iconSlotIndex_ < 0 || iconSlotIndex_ >= (int)iconSlots_.size()) return;
    std::wstring path;
    if (!PickFile(false, path, L"Icons (*.ico;*.png)\0*.ico;*.png\0Executables & DLLs (*.exe;*.dll)\0*.exe;*.dll\0All files (*.*)\0*.*\0", L"ico"))
        return;
    SetSlotValue(iconSlots_[iconSlotIndex_].key, path);
    dirty_ = true;
    ApplyUiIcons();
    RefreshIconSlots();
    RefreshMenuPreview();
    UpdateMenuSummary();
}

void MainWindow::ClearSlotIcon_Click(IInspectable const&, RoutedEventArgs const&) {
    if (iconSlotIndex_ < 0 || iconSlotIndex_ >= (int)iconSlots_.size()) return;
    SetSlotValue(iconSlots_[iconSlotIndex_].key, L"");
    dirty_ = true;
    ApplyUiIcons();
    RefreshIconSlots();
    RefreshMenuPreview();
    UpdateMenuSummary();
    IconsStatusText().Text(L"Reset slot to default.");
}

void MainWindow::ApplyWindowsDefaults_Click(IInspectable const&, RoutedEventArgs const&) {
    config_.displayIcon = L"%SystemRoot%\\System32\\display.dll,-1";
    config_.monitorIcon = L"%SystemRoot%\\System32\\imageres.dll,-109";
    config_.monitorOffIcon = L"%SystemRoot%\\System32\\imageres.dll,-109";
    config_.perMonitorIcon = L"%SystemRoot%\\System32\\imageres.dll,-109";
    config_.consoleIcon = L"%SystemRoot%\\System32\\joy.cpl,0";
    config_.consoleOffIcon = L"%SystemRoot%\\System32\\joy.cpl,0";
    config_.uiTitleIcon.clear();
    config_.uiModulesIcon.clear();
    config_.uiBuilderIcon.clear();
    config_.uiIconsIcon.clear();
    config_.uiDisplaysIcon.clear();
    config_.uiSettingsIcon.clear();
    for (auto& g : config_.groups) {
        g.icon.clear();
        for (auto& item : g.items) item.icon.clear();
    }
    dirty_ = true;
    ApplyUiIcons();
    RefreshIconSlots();
    RefreshGroupFields();
    RefreshItemFields();
    RefreshMenuPreview();
    UpdateMenuSummary();
    IconsStatusText().Text(L"Applied Windows Default Icons preset.");
}

void MainWindow::ApplyWhitePack_Click(IInspectable const&, RoutedEventArgs const&) {
    config_.displayIcon = L"icons\\resolution.ico,0";
    config_.monitorIcon = L"icons\\monitor.ico,0";
    config_.monitorOffIcon = L"icons\\monitor-off.ico,0";
    config_.perMonitorIcon = L"icons\\layers.ico,0";
    config_.consoleIcon = L"icons\\console.ico,0";
    config_.consoleOffIcon = L"icons\\power.ico,0";
    dirty_ = true;
    RefreshIconSlots();
    RefreshMenuPreview();
    UpdateMenuSummary();
    IconsStatusText().Text(L"Applied Custom White Icons preset.");
}

void MainWindow::SaveIcons_Click(IInspectable const&, RoutedEventArgs const&) {
    Persist(false);
    IconsStatusText().Text(H(L"Icons saved to " + swiftres::ConfigPath()));
}

void MainWindow::OpenIconPickerDialog(const std::wstring& title, const std::wstring& current,
                                      std::function<void(const std::wstring&)> onPicked) {
    ContentDialog dlg;
    dlg.XamlRoot(RootGrid().XamlRoot());
    dlg.Title(box_value(H(title)));
    dlg.PrimaryButtonText(L"Apply");
    dlg.SecondaryButtonText(L"Clear");
    dlg.CloseButtonText(L"Cancel");
    dlg.DefaultButton(ContentDialogButton::Primary);

    StackPanel root;
    root.Spacing(10);

    TextBox pathBox;
    pathBox.Text(H(current));
    pathBox.PlaceholderText(L"icons\\bolt.ico,0 or C:\\path\\icon.ico");

    GridView grid;
    grid.SelectionMode(ListViewSelectionMode::None);
    grid.IsItemClickEnabled(true);
    grid.MaxHeight(210);
    for (auto& spec : whiteIconPaths_) {
        Border tile;
        tile.Width(42);
        tile.Height(42);
        tile.CornerRadius(CornerRadius{ 8, 8, 8, 8 });
        tile.Background(SolidColorBrush(winrt::Windows::UI::Color{ 255, 14, 14, 20 }));
        tile.BorderBrush(SolidColorBrush(winrt::Windows::UI::Color{ 255, 36, 36, 48 }));
        tile.BorderThickness(Thickness{ 1, 1, 1, 1 });
        tile.Tag(box_value(H(spec)));
        tile.Child(MakeIconPreview(spec, L"\uE7F4", 20));
        grid.Items().Append(tile);
    }
    grid.ItemClick([&pathBox](IInspectable const&, ItemClickEventArgs const& e) {
        if (auto fe = e.ClickedItem().try_as<FrameworkElement>()) {
            pathBox.Text(unbox_value<hstring>(fe.Tag()));
        }
    });

    Button browseBtn;
    browseBtn.Content(box_value(L"Browse file..."));
    browseBtn.Click([&pathBox](IInspectable const&, RoutedEventArgs const&) {
        std::wstring p;
        if (PickFile(false, p, L"Icons (*.ico;*.png)\0*.ico;*.png\0Executables & DLLs (*.exe;*.dll)\0*.exe;*.dll\0All files (*.*)\0*.*\0", L"ico")) {
            pathBox.Text(H(p));
        }
    });

    root.Children().Append(grid);
    root.Children().Append(pathBox);
    root.Children().Append(browseBtn);
    dlg.Content(root);

    auto op = dlg.ShowAsync();
    op.Completed([this, onPicked, pathBox](auto const& asyncOp, auto const&) {
        auto res = asyncOp.GetResults();
        DispatcherQueue().TryEnqueue([res, onPicked, pathBox]() {
            if (res == ContentDialogResult::Primary) {
                onPicked(swiftres::Trim(W(pathBox.Text())));
            } else if (res == ContentDialogResult::Secondary) {
                onPicked(L"");
            }
        });
    });
}

void MainWindow::PickGroupIcon_Click(IInspectable const&, RoutedEventArgs const&) {
    int g = SelectedGroup();
    if (g < 0) return;
    OpenIconPickerDialog(L"Pick group icon", config_.groups[g].icon, [this](const std::wstring& val) {
        GroupIconBox().Text(H(val));
        CommitGroupFields();
        RefreshIconSlots();
    });
}

void MainWindow::PickItemIcon_Click(IInspectable const&, RoutedEventArgs const&) {
    int g = SelectedGroup();
    int i = SelectedItem();
    if (g < 0 || i < 0) return;
    OpenIconPickerDialog(L"Pick item icon", config_.groups[g].items[i].icon, [this](const std::wstring& val) {
        ItemIconBox().Text(H(val));
        CommitItemFields();
    });
}

} // namespace winrt::SwiftRes::implementation
