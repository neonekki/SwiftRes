# SwiftRes — agent notes

Native C++20 WinUI 3 desktop app + Win32 CLI. Unpackaged, no background services.
Two binaries share `src/Core`: `SwiftRes.exe` (WinUI configurator) and `SwiftResCli.exe` (invoked by Explorer/hotkeys).
People download a third one, `dist\SwiftRes.exe`: a small launcher (`src/Launcher`) that carries both and unpacks them.

## Build

- `build.cmd Release` (or `Debug`). It calls `vcvars64.bat` and builds both projects into `bin\x64\<Config>\`. Release then runs `pack.cmd`, which writes the single download `dist\SwiftRes.exe`.
- `build-cli.cmd Release` builds only the CLI.
- `bin/`, `obj/` and `dist/` are gitignored. Never commit build output, and never ship `.pdb`, `.lib`, or `.exp` (Release keeps them in `$(IntDir)`).
- **One distribution mode only:** framework-dependent WinUI 3 (`WindowsAppSDKSelfContained=false`) packed into one ~2.7 MB exe. The user chose this over the old self-contained zip (~22 MB, ~70 files). Do not add a second variant.
- The launcher unpacks to `%LOCALAPPDATA%\SwiftRes\app`. Keep that path fixed and unversioned: Explorer menu entries and the saved `cliPath` point into it. It must never touch `config.json` or the logs one level up.
- A new file the app needs at runtime must be added to the list in `pack.cmd`; everything in `bin\x64\Release\icons` is packed automatically.
- Release links the CRT statically (`/MT`) in all three exes. Do not switch to `/MD` or add a Visual C++ Redistributable or .NET requirement. The Windows App Runtime is the only prerequisite, and only for the configurator: `SwiftResCli.exe` and the launcher must run without it.

## Windows App SDK dependencies

- Reference **component packages only**, never the `Microsoft.WindowsAppSDK` metapackage:
  `Base`, `Foundation`, `InteractiveExperiences`, `WinUI`, `DWrite`, `Runtime` — all `2.7.0`.
- The metapackage drags in AI/ML/Search/Widgets payloads (~58 MB of `onnxruntime`, `DirectML`, `Microsoft.Windows.Search`, …) the app never uses. That was the original bloat: 117 MB / 125 files → 59 MB / 70 files.
- Keep `WindowsAppSdkBootstrapInitialize` and `..._OnNoMatch_ShowUI` in `src/App/SwiftRes.vcxproj`: they show Microsoft's download dialog when the runtime is missing. Without them the app exits silently.
- Raising the package version also raises the runtime people need. Update the README link with it.

## Icon and version resources

- App icon: `assets/icon.png` (README logo and title bar) and `assets/icon.ico` (16–256). Both are finished art shared with the other neonekki apps; no script here generates them.
- Both exes embed the icon + VERSIONINFO through `src/App/SwiftRes.rc` and `src/Cli/SwiftResCli.rc`. Keep `IDI_APPICON` (101) in sync with `src/App/resource.h`.
- `MainWindow::ConfigureWindowAndTitleBar` sets `WM_SETICON` from the embedded icon (needed because the window uses a custom titlebar).
- Version is **1.3.0**. If you bump it, update `version` in `src/Cli/main.cpp`, both `.rc` VERSIONINFO blocks. The window reads its version from the exe's VERSIONINFO.

## Look

- Light, dark or OLED black, following Windows; `NEONEKKI_THEME=light|dark|oled` forces one for a single run. The rule and its compile-time checks are in `src/App/Theme.h`.
- Colours live in `kPalette` (`MainWindow.xaml.cpp`), which recolours WinUI's own base brushes. In XAML use those brushes (`{ThemeResource ...}`), never literal colours.

## Verify a release build

1. `build.cmd Release` succeeds and leaves one ~2.7 MB file, `dist\SwiftRes.exe`.
2. Copy only that file to an empty folder and start it: the window opens from `%LOCALAPPDATA%\SwiftRes\app`, and `SwiftResCli.exe version` in there prints `1.3.0`.
3. `dumpbin /dependents` on all three exes lists no `MSVCP140.dll` / `VCRUNTIME140.dll`, and only the configurator lists `Microsoft.WindowsAppRuntime.Bootstrap.dll`.
4. `[System.Drawing.Icon]::ExtractAssociatedIcon` on all three exes returns the monitor icon, and `VersionInfo.FileVersion` is `1.3.0.0`.
