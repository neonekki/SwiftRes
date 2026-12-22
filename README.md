<div align="center">

<img src="assets/icon.png" width="96" height="96" alt="SwiftRes icon">

# SwiftRes

**Switch your screen resolution from the desktop right-click menu on Windows 11.**

[![Latest release](https://img.shields.io/github/v/release/neonekki/SwiftRes?style=flat-square&labelColor=444444&color=000000&label=release)](https://github.com/neonekki/SwiftRes/releases/latest)
[![Windows 11](https://img.shields.io/badge/Windows-11%20x64-000000?style=flat-square&labelColor=444444&color=000000)](#needs)
[![License: GPLv3](https://img.shields.io/badge/license-GPLv3-000000?style=flat-square&labelColor=444444&color=000000)](LICENSE)

[Download](#download) · [Features](#features) · [Build](#build-from-source) · [Report a problem](https://github.com/neonekki/SwiftRes/issues)

<img src="docs/screenshot.png" width="900" alt="SwiftRes main window in the OLED theme">

</div>

## Download

1. Get **`SwiftRes.exe`** from the [latest release](https://github.com/neonekki/SwiftRes/releases/latest).
2. Run it. It is one file of about 3 MB. There is nothing to extract or install.

The first launch unpacks the app into `%LOCALAPPDATA%\SwiftRes\app`. Later launches reuse it, so the menu keeps working if you move or delete the download. To update, close SwiftRes and run the newer `SwiftRes.exe`.

**Coming from the zip version:** your settings are kept, but your menu still runs from the old folder. In **Settings**, set the `SwiftResCli.exe` path to the full path of `%LOCALAPPDATA%\SwiftRes\app\SwiftResCli.exe`, choose **Save settings**, then **Install menu** on the Modules page. After that you can delete the old folder.

## Needs

| What | Why | Link |
|---|---|---|
| Windows 11, x64 | The app is 64-bit | |
| Windows App Runtime 2.7 x64, or a newer 2.x | Draws the window (WinUI 3) | [Download from Microsoft](https://aka.ms/windowsappsdk/2.7/latest/windowsappruntimeinstall-x64.exe) |

If something is missing, Windows shows a popup that says what it is, with the download link.

## Features

- **Desktop menu**: adds a **Resolution** entry to the desktop right-click menu, with one-click presets, a mark on the active mode (`●`) and optional refresh rates in the labels.
- **Fast switching**: changes the desktop surface through `SetDisplayConfig` without a full driver reset. Falls back to `ChangeDisplaySettingsEx` when needed.
- **Menu builder**: groups, inline lists or submenus, custom labels and icons. Turn entries on or off and reorder them.
- **Per-monitor targets**: matches displays by hardware device path instead of the Windows display number, which can change. Up to six active monitors.
- **Console Mode**: one click saves your multi-monitor layout and turns off the monitor you choose (primary by default).
- **Monitor power**: turn monitor devices on or off from the desktop menu or the app, through SetupAPI.
- **One config file**: JSON with export and import, plus a log per action.
- **Themes**: Light, Dark and OLED. The app follows Windows and picks OLED when the taskbar is black.
- **Nothing in the background**: no service and no tray icon. `SwiftRes.exe` is the settings app. Windows Explorer starts the small `SwiftResCli.exe` only when you click a menu entry.

## How to use

1. Run **`SwiftRes.exe`**.
2. Change the presets in **Menu builder**, or keep the defaults.
3. Click **Install menu**.
4. Right-click your desktop background and pick **Resolution**.

<details>
<summary>Switching methods: Fast, Legacy and Console Mode</summary>

<br>

- **Fast (default)**: reads the active CCD display paths, updates the source or target mode when the resolution fits without dropping the refresh rate, and commits through `SetDisplayConfig`. Falls back to Legacy if the driver rejects the change.
- **Legacy**: calls `ChangeDisplaySettingsEx` directly on the target GDI device.
- **Console Mode**: saves your active CCD layout and turns off the monitor selected under **Displays > Console Mode turns off** (primary by default). The saved layout comes back when you turn it off, or with `console recover`.

</details>

## Good to know

- **Monitor power needs administrator rights** and asks through UAC. Console Mode runs without them.
- **Console Mode has a recovery guard**: a `RunOnce` entry restores your layout if the PC restarts while it is on. **Recover layout** on the Displays page does the same by hand.
- **To undo**: turn Console Mode off and turn the monitors on again on the Displays page. **Remove menu** takes the entry out of the desktop menu.
- **To remove**: undo as above and click **Remove menu**. Then delete `SwiftRes.exe` and `%LOCALAPPDATA%\SwiftRes`.

<details>
<summary>Files</summary>

<br>

Everything lives in `%LOCALAPPDATA%\SwiftRes`:

| Path | Contents |
|---|---|
| `config.json` | Your presets, menu and settings |
| `last.log`, `install.log`, `console.log`, `mon.log` | Logs per action |
| `info.txt` | Display report |
| `%LOCALAPPDATA%\SwiftRes\app` | The unpacked app |

The menu entry is stored per user under `HKCU\Software\Classes\Directory\Background\shell`.

</details>

## Keyboard and command line

The app has no keyboard shortcuts of its own. `SwiftResCli.exe` in `%LOCALAPPDATA%\SwiftRes\app` can be used in scripts or bound to hotkeys:

```text
SwiftResCli.exe <width> <height> [displayIndex]
SwiftResCli.exe apply <width> <height> [--monitor <id|index>]
SwiftResCli.exe cycle <WxH> <WxH> [...] [--monitor <id|index>]
SwiftResCli.exe modes [--monitor <id|index>]
SwiftResCli.exe install [--cli <path>] [--default "1920x1080 1728x1080 1440x1080 1280x960"]
SwiftResCli.exe uninstall-menu
SwiftResCli.exe refresh-labels
SwiftResCli.exe mon on|off|status
SwiftResCli.exe console on|off|status|recover
SwiftResCli.exe method fast|legacy|status
SwiftResCli.exe info
SwiftResCli.exe selftest [file]
SwiftResCli.exe config path|show|export <file>|import <file>
SwiftResCli.exe version
```

- `apply` uses the primary monitor when `--monitor` is left out. It accepts an active display index or a monitor device path.
- `cycle` switches to the entry after the current resolution, so one hotkey toggles between presets. Example: `cycle 1920x1080 1440x1080`.
- `modes` lists every progressive mode the monitor's driver offers, with its highest refresh rate.
- Set `SWIFTRES_TEST_KEY` in the environment to install menu entries under a separate registry key (`HKCU\...\shell\<key>`) without touching your main **Resolution** menu.

## Build from source

Needs Windows 11 x64 and Visual Studio with the **Desktop development with C++** workload (`v145` toolset) and Windows SDK `10.0.26100.0`.

```bat
build.cmd Release
```

Output: `dist\SwiftRes.exe`. To build only the command line tool, run `build-cli.cmd Release`.

<details>
<summary>NuGet packages and what is not shipped</summary>

<br>

These packages must be in the local cache. `NuGet.config` points to `%USERPROFILE%\.nuget\packages`.

- `Microsoft.WindowsAppSDK.Base`, `.Foundation`, `.InteractiveExperiences`, `.WinUI`, `.DWrite` and `.Runtime`, all 2.7.0
- `Microsoft.Windows.CppWinRT` 2.0.250303.1

Only the WinUI 3 components the app uses are referenced. The AI, ML, Search and Widgets parts of the `Microsoft.WindowsAppSDK` metapackage (about 58 MB of `onnxruntime`, `DirectML` and others) are not shipped. The C runtime is linked statically, so the Visual C++ Redistributable is not needed.

</details>

## Credits and license

SwiftRes is written in C++20 with WinUI 3 from the Windows App SDK.

GNU General Public License v3.0. See [LICENSE](LICENSE).

---

More by neonekki: [FlipModel](https://github.com/neonekki/FlipModelSwitcher) · [OpenNVRAM Editor](https://github.com/neonekki/OpenNvramEditor) · [ResolutionHub](https://github.com/neonekki/ResolutionHub)
