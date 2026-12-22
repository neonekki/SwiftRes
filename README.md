<div align="center">

<img src="assets/icon.png" alt="SwiftRes" width="96" height="96" />

# SwiftRes

**Instant desktop right-click resolution switching for Windows 11.**  
Native C++ & WinUI 3 — zero background services, zero tray clutter.

[![Windows 11](https://img.shields.io/badge/Windows-11%20x64-0ea5e9?style=flat-square&logo=windows11&logoColor=white)](https://github.com/neonekki/SwiftRes/releases/latest)
[![Built With](https://img.shields.io/badge/Built%20with-C%2B%2B20%20%2F%20WinUI%203-18181b?style=flat-square)](https://github.com/neonekki/SwiftRes)
[![Release](https://img.shields.io/github/v/release/neonekki/SwiftRes?style=flat-square&color=38bdf8)](https://github.com/neonekki/SwiftRes/releases/latest)
[![License](https://img.shields.io/badge/License-GPLv3-27272a?style=flat-square)](LICENSE)

[Download Latest](https://github.com/neonekki/SwiftRes/releases/latest) · [Features](#features) · [Quick Start](#quick-start) · [CLI](#cli) · [Build](#building-from-source)

<br />

<img src="assets/preview.png" alt="SwiftRes main window" width="880" />

</div>

---

## Why SwiftRes

Most resolution switchers stay parked in your system tray eating memory in the background. SwiftRes splits the job in two:

- **`SwiftRes.exe`** — a WinUI 3 configurator you open only when you want to tweak presets or manage displays.
- **`SwiftResCli.exe`** — a tiny native Win32 binary invoked directly by Windows Explorer only when you click an entry in your desktop right-click menu.

Nothing runs in the background while you game or work.

---

## Features

| Feature | Details |
| :--- | :--- |
| **Desktop Context Menu** | Adds a clean **Resolution** entry to the Windows desktop background menu with one-click presets, active-mode indicator (`●`), and optional refresh-rate labels. |
| **Fast CCD Switching** | Retargets active Windows display paths via `SetDisplayConfig` (`Fast` mode) for quick surface/stretched switches without full driver resets, with automatic fallback to `ChangeDisplaySettingsEx` (`Legacy` mode). |
| **Custom Menu Builder** | Create groups, inline lists or submenus, custom labels and icons, enable/disable individual entries, and reorder everything cleanly. |
| **Stable Per-Monitor Targeting** | Matches displays by hardware device path instead of shifting Windows display indices—supports up to six active monitors. |
| **Console Mode** | One-click single-display preset: saves your current multi-monitor layout, keeps one display, and turns off the monitor you choose on the Displays page (primary by default). Registers a `RunOnce` recovery guard in case of a reboot. |
| **Monitor Power Toggles** | Enable or disable monitor devices from the desktop menu or app UI via SetupAPI. |
| **Follows Windows** | Light, dark or OLED black, picked from your Windows theme and taskbar colour. |
| **Portable JSON Config** | Single config file in `%LOCALAPPDATA%\SwiftRes\config.json` with export/import support and per-action logs. |

---

## Quick Start

1. Download **`SwiftRes.exe`** from the [latest release](https://github.com/neonekki/SwiftRes/releases/latest).
2. Run it. The first start unpacks the app to your user folder and opens it.
3. Customize your presets in **Menu builder** (or keep the defaults) and click **Install menu**.
4. Right-click your desktop background and pick **Resolution**.

**Needs:** Windows 11 x64 and Microsoft's free [Windows App Runtime 2.7 (x64)](https://aka.ms/windowsappsdk/2.7/latest/windowsappruntimeinstall-x64.exe). If it is missing, SwiftRes says so and offers the download.

**Where it lives:** the app is kept in `%LOCALAPPDATA%\SwiftRes\app`, so the menu keeps working if you move or delete the download. To update, close SwiftRes and run the newer `SwiftRes.exe`.

**Coming from the zip version:** your settings are kept, but your menu still runs the old folder. In **Settings**, set the `SwiftResCli.exe` path to `%LOCALAPPDATA%\SwiftRes\app\SwiftResCli.exe` (type the full path or use **Browse**), choose **Save settings**, then **Install menu** on the Modules page. After that you can delete the old folder.

**Uninstall:** choose **Remove menu**, close SwiftRes, then delete `%LOCALAPPDATA%\SwiftRes`.

<details>
<summary>Preview: Menu Builder &amp; Displays Inspector</summary>
<br />
<p align="center">
  <img src="assets/preview-builder.png" alt="SwiftRes Menu Builder" width="840" />
</p>
</details>

---

## Switching Modes

- **Fast (default)** — Queries active CCD display paths, updates the source/target mode when the requested resolution fits without dropping refresh rate, and commits via `SetDisplayConfig`. Falls back to Legacy if the driver rejects the path change.
- **Legacy** — Calls `ChangeDisplaySettingsEx` directly on the target GDI device.
- **Console Mode** — Captures your active CCD topology, turns off the monitor selected under **Displays → Console Mode turns off** (primary by default), then restores the saved layout when toggled off or via `console recover`.

> Monitor power actions require administrator privileges and prompt via UAC. Console Mode runs without elevation.

---

## CLI

`SwiftResCli.exe` can also be scripted or bound to hotkeys. After the first start it is at `%LOCALAPPDATA%\SwiftRes\app\SwiftResCli.exe`, and it does not need the Windows App Runtime:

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

- `apply` defaults to the primary monitor when `--monitor` is omitted, and accepts either an active display index or a monitor device path.
- `cycle` switches to the entry after the current resolution, so one hotkey toggles between presets, for example `cycle 1920x1080 1440x1080`.
- `modes` lists every progressive mode the monitor's driver offers, with its highest refresh rate.
- Set `SWIFTRES_TEST_KEY` in the environment to install menu entries under a separate registry key (`HKCU\...\shell\<key>`) without touching your main **Resolution** menu.

---

## Configuration & Logs

Config and logs live in:

```text
%LOCALAPPDATA%\SwiftRes\
├── app\            the unpacked program
├── config.json
├── last.log
├── install.log
├── console.log
├── mon.log
└── info.txt
```

---

## Building from Source

### Requirements

- Windows 11 (x64)
- Visual Studio with the **Desktop development with C++** workload (`v145` toolset), Windows SDK `10.0.26100.0`
- NuGet packages in local cache: `Microsoft.WindowsAppSDK.Base`, `.Foundation`, `.InteractiveExperiences`, `.WinUI`, `.DWrite`, `.Runtime` (all 2.7.0) and `Microsoft.Windows.CppWinRT 2.0.250303.1` (`NuGet.config` targets `%USERPROFILE%\.nuget\packages`)

### Compile

```bat
build.cmd Release
```

Or build only the CLI helper:

```bat
build-cli.cmd Release
```

Output is `dist\SwiftRes.exe` (~2.7 MB), the single file to publish. The loose files it is packed from are in `bin\x64\Release\`.

Only the WinUI 3 components the app uses are referenced (`Base`, `Foundation`, `InteractiveExperiences`, `WinUI`, `DWrite`), and the runtime itself comes from the Windows App Runtime install. The C runtime is linked statically, so the Visual C++ Redistributable is not required.

---

## License

Released under the [GNU General Public License v3.0](LICENSE).
