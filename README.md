# SwiftRes

A lightweight, native resolution switcher for the Windows desktop right-click menu.  
It replaces `Resolution_Context_Menu_V2.bat` with two native C++ binaries.

| Binary | Role |
|---|---|
| `SwiftRes.exe` | WinUI 3 configurator (C++/WinRT, no webview, runs only when opened) |
| `SwiftResCli.exe` | Small Win32 helper that the context-menu items call |

No background process, no tray icon, no web runtime.

## Features

- **Resolution** entry on the desktop right-click menu (replaces V2)
- One-click resolutions, inline lists or submenus
- Optional per-monitor submenus (up to six active displays) using a stable
  monitor device path instead of a display index
- Monitor power on/off (SetupAPI device enable/disable)
- Console Mode: switch one display to a chosen resolution and disable the rest,
  with saved-layout recovery and a RunOnce fallback after a reboot
- Fast (CCD / `SetDisplayConfig`) and Legacy (`ChangeDisplaySettingsEx`)
  switching methods
- Labels with optional refresh rate and an active-mode dot (`●`)
- Custom labels, icons, ordering, enable/disable per item
- Config export/import as JSON, plus on-disk logs
- Safe install: builds the new menu under a temporary key, swaps it in, and
  notifies Explorer (`SHChangeNotify`)

## Requirements

- Windows 11 (x64)
- Visual Studio with Desktop C++ workload, toolset `v145` (VS 18 / 2026),
  Windows SDK `10.0.26100.0`
- NuGet packages in the local cache:
  `Microsoft.WindowsAppSDK 2.7.0` and `Microsoft.Windows.CppWinRT 2.0.250303.1`
  (`NuGet.config` points at `%USERPROFILE%\.nuget\packages` for offline builds)

## Build

```bat
build.cmd Debug
build.cmd Release
```

Outputs:

```text
bin\x64\Release\SwiftRes.exe          (and WinUI runtime files)
bin\x64\Release\SwiftResCli.exe
```

`SwiftRes.sln` opens both projects in Visual Studio. The WinUI app is
self-contained (the Windows App SDK is deployed next to the EXE).

## Use

1. Run `SwiftRes.exe`.
2. In **Settings**, point `SwiftResCli.exe` at the built CLI binary.
3. In **Menu builder**, arrange groups and items, then **Install menu**.
4. Right-click the desktop background and pick **Resolution**.

The configurator and the menu share one JSON config:

```text
%LOCALAPPDATA%\SwiftRes\config.json
```

Logs live next to it (`last.log`, `console.log`, `mon.log`, `install.log`,
`info.txt`, `selftest.txt`, …).

## CLI reference

```text
swiftres <width> <height> [displayIndex]
swiftres apply <width> <height> [--monitor <id|index>]
swiftres install [--cli <path>] [--default "1920x1080 1728x1080 1440x1080 1280x960"]
swiftres uninstall-menu
swiftres refresh-labels
swiftres mon on|off|status
swiftres console on|off|status|recover
swiftres method fast|legacy|status
swiftres info
swiftres selftest [file]
swiftres config path|show|export <file>|import <file>
swiftres version
```

`apply` without `--monitor` targets the primary display. `--monitor` accepts
either the stable device path or an active display index.

## How switching works

- **Fast**: queries the active CCD paths, retargets the source/target mode when
  the requested size fits and the refresh rate is not lowered, then calls
  `SetDisplayConfig`. Falls back to Legacy when needed.
- **Legacy**: `ChangeDisplaySettingsEx` on the target GDI device.
- **Console Mode**: saves the current CCD layout, applies the requested mode,
  disables all other monitor devices, and registers a RunOnce recovery entry so
  a reboot restores the desktop. `console recover` restores manually.

Monitor power and Console Mode need administrator rights; the CLI relaunches
itself elevated with a UAC prompt.

## Safe testing

Set `SWIFTRES_TEST_KEY` to install under a different leaf name:

```bat
set SWIFTRES_TEST_KEY=SwiftResTest
SwiftResCli.exe install
```

That creates `HKCU\...\shell\SwiftResTest` and leaves the real **Resolution**
menu untouched.

## Layout

```text
src/Core      shared engine (display, monitors, console mode, config, menu)
src/Cli       SwiftResCli.exe (Win32, /MT)
src/App       SwiftRes.exe  (WinUI 3, C++/WinRT, self-contained)
```

## License

[MIT](LICENSE)
