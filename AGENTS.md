# SwiftRes — agent notes

Native C++20 WinUI 3 desktop app + Win32 CLI. Unpackaged, portable, no background services.
Two binaries share `src/Core`: `SwiftRes.exe` (WinUI configurator) and `SwiftResCli.exe` (invoked by Explorer/hotkeys).

## Build

- `build.cmd Release` (or `Debug`). It calls `vcvars64.bat` and builds both projects into `bin\x64\<Config>\`.
- `build-cli.cmd Release` builds only the CLI.
- `bin/` and `obj/` are gitignored. Never commit build output, and never ship `.pdb`, `.lib`, or `.exp` (Release keeps them in `$(IntDir)`).
- **One distribution mode only:** self-contained WinUI 3 (`WindowsAppSDKSelfContained=true`). Do not add a framework-dependent / "slim" build: it needs a ~48 MB Windows App SDK runtime install, so it is worse than the ~22 MB self-contained zip for a portable app.
- Release links the CRT statically (`/MT`, CLI already did). Do not switch either project to `/MD` or add a Visual C++ Redistributable or .NET requirement: the app must run on a stock Windows 11 install.

## Windows App SDK dependencies

- Reference **component packages only**, never the `Microsoft.WindowsAppSDK` metapackage:
  `Base`, `Foundation`, `InteractiveExperiences`, `WinUI`, `DWrite`, `Runtime` — all `2.7.0`.
- The metapackage drags in AI/ML/Search/Widgets payloads (~58 MB of `onnxruntime`, `DirectML`, `Microsoft.Windows.Search`, …) the app never uses. That was the original bloat: 117 MB / 125 files → 59 MB / 70 files.
- Keep the `ExcludeNonEnUsLocales` target in `src/App/SwiftRes.vcxproj`: builds and release archives ship en-US `.mui` files only.

## Icon and version resources

- App icon: `assets/icon.png` (README logo and title bar) and `assets/icon.ico` (16–256). Both are finished art shared with the other neonekki apps; no script here generates them.
- Both exes embed the icon + VERSIONINFO through `src/App/SwiftRes.rc` and `src/Cli/SwiftResCli.rc`. Keep `IDI_APPICON` (101) in sync with `src/App/resource.h`.
- `MainWindow::ConfigureWindowAndTitleBar` sets `WM_SETICON` from the embedded icon (needed because the window uses a custom titlebar).
- Version is **1.2.0**. If you bump it, update `version` in `src/Cli/main.cpp`, both `.rc` VERSIONINFO blocks, and the README release filename. The window reads its version from the exe's VERSIONINFO.

## Look

- Light, dark or OLED black, following Windows; `NEONEKKI_THEME=light|dark|oled` forces one for a single run. The rule and its compile-time checks are in `src/App/Theme.h`.
- Colours live in `kPalette` (`MainWindow.xaml.cpp`), which recolours WinUI's own base brushes. In XAML use those brushes (`{ThemeResource ...}`), never literal colours.

## Verify a release build

1. `build.cmd Release` succeeds.
2. `SwiftRes.exe` launches and shows its window; `SwiftResCli.exe version` prints `1.2.0`.
3. `dumpbin /dependents bin\x64\Release\SwiftRes.exe` lists no `MSVCP140.dll` / `VCRUNTIME140.dll`.
4. `bin\x64\Release` has ~70 files, ~59 MB, no `.pdb`/`.lib`/`.exp`, no non-en-US `.mui` folders.
5. `[System.Drawing.Icon]::ExtractAssociatedIcon` on both exes returns the monitor icon, and `VersionInfo.FileVersion` is `1.2.0.0`.
