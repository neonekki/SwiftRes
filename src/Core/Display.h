#pragma once
#include <windows.h>
#include <string>
#include <vector>

namespace swiftres {

struct TargetInfo {
    std::wstring friendly;
    std::wstring path;
};

struct DisplayInfo {
    int index = 0;
    std::wstring gdi;
    std::wstring name;
    std::wstring id;
    int width = 0;
    int height = 0;
    int targetWidth = 0;
    int targetHeight = 0;
    double hz = 0;
    bool primary = false;
    bool active = true;
};

struct SwitchResult {
    int code = 0;
    bool fast = false;
    std::wstring message;
    std::wstring detail;
    bool ok() const { return code == 0; }
};

int QueryActive(std::vector<DISPLAYCONFIG_PATH_INFO>& paths, std::vector<DISPLAYCONFIG_MODE_INFO>& modes);
int QueryAll(std::vector<DISPLAYCONFIG_PATH_INFO>& paths, std::vector<DISPLAYCONFIG_MODE_INFO>& modes);
std::wstring SourceName(const DISPLAYCONFIG_PATH_INFO& path);
TargetInfo TargetOf(const DISPLAYCONFIG_PATH_INFO& path);
std::wstring IdentityOf(const DISPLAYCONFIG_PATH_INFO& path);
std::wstring FriendlyOf(const DISPLAYCONFIG_PATH_INFO& path);
std::wstring SourceKey(const DISPLAYCONFIG_PATH_INFO& path);
int FindIdentity(const std::vector<DISPLAYCONFIG_PATH_INFO>& paths, const std::wstring& id);
int FindPrimaryIndex(const std::vector<DISPLAYCONFIG_PATH_INFO>& paths, const std::vector<DISPLAYCONFIG_MODE_INFO>& modes);
std::wstring PrimaryGdiName();
std::vector<DisplayInfo> ActiveDisplays();

bool TryCurrentMode(const std::wstring& gdi, DEVMODEW& mode);
int MaxHz(const std::wstring& gdi, int width, int height);
RECT PathRect(const DISPLAYCONFIG_PATH_INFO& path, const std::vector<DISPLAYCONFIG_MODE_INFO>& modes);

int ApplyConfig(std::vector<DISPLAYCONFIG_PATH_INFO> paths,
                std::vector<DISPLAYCONFIG_MODE_INFO> modes, bool save);
int ApplyConsoleConfig(std::vector<DISPLAYCONFIG_PATH_INFO> paths,
                       std::vector<DISPLAYCONFIG_MODE_INFO> modes, bool save);
bool DisplayActive(const std::wstring& id, int attempts = 6);
void Reflow(std::vector<DISPLAYCONFIG_PATH_INFO>& paths,
            std::vector<DISPLAYCONFIG_MODE_INFO>& modes, int changed,
            int oldX, int oldY, int oldW, int oldH, int newW, int newH);

SwitchResult SetResolution(int width, int height, const std::wstring& monitorId,
                           int displayIndex, bool forceLegacy, bool saveToDatabase);

} // namespace swiftres