---
trigger: always_on
---

# Release Packaging Rules

- **Self-contained only:** Ship the `WindowsAppSDKSelfContained=true` build (`bin\x64\Release\`). Do not introduce a framework-dependent, "slim", or runtime-bootstrapper variant — the app must extract and run on a stock Windows 11 install with nothing else.
- **WinUI components only:** `src/App/SwiftRes.vcxproj` must reference `Microsoft.WindowsAppSDK.Base`, `.Foundation`, `.InteractiveExperiences`, `.WinUI`, `.DWrite`, and `.Runtime` (2.7.0). Do not switch back to the `Microsoft.WindowsAppSDK` metapackage: it adds ~58 MB of unused AI/ML/Search/Widgets files (`onnxruntime`, `DirectML`, …).
- **English (`en-us`) only:** Ship only the `en-us` localization folder with `SwiftRes.exe`. Do not include or re-introduce any other Windows App SDK locale `.mui` folders (`af-ZA`, `ar-SA`, `de-DE`, etc.) in build outputs or release archives. The `ExcludeNonEnUsLocales` target in `SwiftRes.vcxproj` enforces this.
- **No debug/linker artifacts in releases:** Do not ship `.pdb`, `.lib`, or `.exp` files in release packages or `bin\x64\Release`. Release PDBs and import libs stay in `$(IntDir)`.
- **No external runtime prerequisites:** The app and CLI link the C runtime statically (`/MT`). Do not switch either project to `/MD`, and do not add a Visual C++ Redistributable or .NET requirement.
- **Keep the icon and version in sync:** Both exes embed `assets/icon.ico` through their `.rc` files. Version resources are `1.1.0.0`; keep `MainWindow.xaml`, `src/Cli/main.cpp`, both `.rc` files, and the README release filename aligned.
