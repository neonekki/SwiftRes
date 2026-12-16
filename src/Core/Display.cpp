#include "Display.h"
#include "Util.h"
#include <algorithm>
#include <map>
#include <chrono>
#include <thread>

#pragma comment(lib, "user32.lib")
#pragma comment(lib, "setupapi.lib")
#pragma comment(lib, "cfgmgr32.lib")

namespace swiftres {

static int QueryFlags(UINT32 flags, std::vector<DISPLAYCONFIG_PATH_INFO>& paths, std::vector<DISPLAYCONFIG_MODE_INFO>& modes) {
    paths.clear();
    modes.clear();
    for (int attempt = 0; attempt < 8; attempt++) {
        UINT32 pathCount = 0, modeCount = 0;
        LONG err = GetDisplayConfigBufferSizes(flags, &pathCount, &modeCount);
        if (err != ERROR_SUCCESS) return (int)err;
        std::vector<DISPLAYCONFIG_PATH_INFO> p(pathCount);
        std::vector<DISPLAYCONFIG_MODE_INFO> m(modeCount);
        UINT32 gotPaths = pathCount, gotModes = modeCount;
        err = QueryDisplayConfig(flags, &gotPaths, p.data(), &gotModes, m.data(), nullptr);
        if (err == ERROR_SUCCESS) {
            p.resize(gotPaths);
            m.resize(gotModes);
            paths = std::move(p);
            modes = std::move(m);
            return 0;
        }
        if (err != ERROR_INSUFFICIENT_BUFFER) return (int)err;
    }
    return ERROR_INSUFFICIENT_BUFFER;
}

int QueryActive(std::vector<DISPLAYCONFIG_PATH_INFO>& paths, std::vector<DISPLAYCONFIG_MODE_INFO>& modes) {
    return QueryFlags(QDC_ONLY_ACTIVE_PATHS, paths, modes);
}

int QueryAll(std::vector<DISPLAYCONFIG_PATH_INFO>& paths, std::vector<DISPLAYCONFIG_MODE_INFO>& modes) {
    return QueryFlags(QDC_ALL_PATHS, paths, modes);
}

std::wstring SourceName(const DISPLAYCONFIG_PATH_INFO& path) {
    DISPLAYCONFIG_SOURCE_DEVICE_NAME name{};
    name.header.type = DISPLAYCONFIG_DEVICE_INFO_GET_SOURCE_NAME;
    name.header.size = sizeof(name);
    name.header.adapterId = path.sourceInfo.adapterId;
    name.header.id = path.sourceInfo.id;
    if (DisplayConfigGetDeviceInfo(&name.header) != ERROR_SUCCESS) return L"";
    return name.viewGdiDeviceName;
}

TargetInfo TargetOf(const DISPLAYCONFIG_PATH_INFO& path) {
    TargetInfo out;
    DISPLAYCONFIG_TARGET_DEVICE_NAME name{};
    name.header.type = DISPLAYCONFIG_DEVICE_INFO_GET_TARGET_NAME;
    name.header.size = sizeof(name);
    name.header.adapterId = path.targetInfo.adapterId;
    name.header.id = path.targetInfo.id;
    if (DisplayConfigGetDeviceInfo(&name.header) == ERROR_SUCCESS) {
        out.friendly = name.monitorFriendlyDeviceName;
        out.path = name.monitorDevicePath;
    }
    return out;
}

std::wstring IdentityOf(const DISPLAYCONFIG_PATH_INFO& path) {
    std::wstring id = TargetOf(path).path;
    if (id.empty()) id = L"GDI:" + SourceName(path);
    return id;
}

std::wstring FriendlyOf(const DISPLAYCONFIG_PATH_INFO& path) {
    std::wstring s = TargetOf(path).friendly;
    if (s.empty()) s = SourceName(path);
    if (s.empty()) s = L"display";
    return s;
}

std::wstring SourceKey(const DISPLAYCONFIG_PATH_INFO& path) {
    return Format(L"%u:%d:%u", path.sourceInfo.adapterId.LowPart,
                  path.sourceInfo.adapterId.HighPart, path.sourceInfo.id);
}

int FindIdentity(const std::vector<DISPLAYCONFIG_PATH_INFO>& paths, const std::wstring& id) {
    if (id.empty()) return -1;
    bool gdi = StartsWithIgnoreCase(id, L"GDI:");
    std::wstring name = gdi ? id.substr(4) : L"";
    for (size_t i = 0; i < paths.size(); i++) {
        if (gdi) {
            if (EqualsIgnoreCase(SourceName(paths[i]), name)) return (int)i;
        } else {
            if (EqualsIgnoreCase(TargetOf(paths[i]).path, id)) return (int)i;
        }
    }
    return -1;
}

std::wstring PrimaryGdiName() {
    for (DWORD i = 0;; i++) {
        DISPLAY_DEVICEW dd{};
        dd.cb = sizeof(dd);
        if (!EnumDisplayDevicesW(nullptr, i, &dd, 0)) break;
        if ((dd.StateFlags & DISPLAY_DEVICE_ACTIVE) && (dd.StateFlags & DISPLAY_DEVICE_PRIMARY_DEVICE))
            return dd.DeviceName;
    }
    return L"";
}

int FindPrimaryIndex(const std::vector<DISPLAYCONFIG_PATH_INFO>& paths,
                     const std::vector<DISPLAYCONFIG_MODE_INFO>& modes) {
    std::wstring gdi = PrimaryGdiName();
    if (!gdi.empty()) {
        for (size_t i = 0; i < paths.size(); i++)
            if (EqualsIgnoreCase(SourceName(paths[i]), gdi)) return (int)i;
    }
    for (size_t i = 0; i < paths.size(); i++) {
        UINT32 idx = paths[i].sourceInfo.modeInfoIdx;
        if (idx < modes.size() && modes[idx].infoType == DISPLAYCONFIG_MODE_INFO_TYPE_SOURCE &&
            modes[idx].sourceMode.position.x == 0 && modes[idx].sourceMode.position.y == 0)
            return (int)i;
    }
    return paths.empty() ? -1 : 0;
}

std::vector<DisplayInfo> ActiveDisplays() {
    std::vector<DisplayInfo> out;
    std::vector<DISPLAYCONFIG_PATH_INFO> paths;
    std::vector<DISPLAYCONFIG_MODE_INFO> modes;
    if (QueryFlags(QDC_ONLY_ACTIVE_PATHS, paths, modes) != 0) return out;
    std::wstring primaryGdi = PrimaryGdiName();
    int primary = FindPrimaryIndex(paths, modes);
    for (size_t i = 0; i < paths.size(); i++) {
        DisplayInfo info;
        info.index = (int)i;
        info.gdi = SourceName(paths[i]);
        info.name = FriendlyOf(paths[i]);
        info.id = IdentityOf(paths[i]);
        info.primary = (int)i == primary || (!primaryGdi.empty() && EqualsIgnoreCase(info.gdi, primaryGdi));
        UINT32 si = paths[i].sourceInfo.modeInfoIdx;
        if (si < modes.size() && modes[si].infoType == DISPLAYCONFIG_MODE_INFO_TYPE_SOURCE) {
            info.width = (int)modes[si].sourceMode.width;
            info.height = (int)modes[si].sourceMode.height;
        }
        UINT32 ti = paths[i].targetInfo.modeInfoIdx;
        if (ti < modes.size() && modes[ti].infoType == DISPLAYCONFIG_MODE_INFO_TYPE_TARGET) {
            auto const& v = modes[ti].targetMode.targetVideoSignalInfo;
            info.targetWidth = (int)v.activeSize.cx;
            info.targetHeight = (int)v.activeSize.cy;
            if (v.vSyncFreq.Denominator != 0)
                info.hz = (double)v.vSyncFreq.Numerator / (double)v.vSyncFreq.Denominator;
        }
        out.push_back(std::move(info));
    }
    return out;
}

bool TryCurrentMode(const std::wstring& gdi, DEVMODEW& mode) {
    mode = {};
    mode.dmSize = sizeof(DEVMODEW);
    if (gdi.empty()) return false;
    return EnumDisplaySettingsExW(gdi.c_str(), ENUM_CURRENT_SETTINGS, &mode, 0) != FALSE;
}

using ModeKey = std::pair<int, int>;

struct HzCache {
    std::map<ModeKey, int> atCurrentBpp;
    std::map<ModeKey, int> at32Bpp;
    int bpp = 32;
};
static std::map<std::wstring, HzCache> g_hzCache;

static void UpdateMax(std::map<ModeKey, int>& map, const ModeKey& key, int hz) {
    auto it = map.find(key);
    if (it == map.end() || hz > it->second) map[key] = hz;
}

static HzCache& CacheFor(const std::wstring& gdi) {
    auto it = g_hzCache.find(gdi);
    if (it != g_hzCache.end()) return it->second;
    HzCache cache;
    DEVMODEW current{};
    int bpp = 32;
    if (TryCurrentMode(gdi, current) && current.dmBitsPerPel > 0) bpp = (int)current.dmBitsPerPel;
    cache.bpp = bpp;
    for (int i = 0; i < 20000; i++) {
        DEVMODEW dm{};
        dm.dmSize = sizeof(DEVMODEW);
        if (!EnumDisplaySettingsExW(gdi.c_str(), (DWORD)i, &dm, 0)) break;
        if (dm.dmDisplayFlags & DM_INTERLACED) continue;
        ModeKey key{ (int)dm.dmPelsWidth, (int)dm.dmPelsHeight };
        if ((int)dm.dmBitsPerPel == bpp) UpdateMax(cache.atCurrentBpp, key, (int)dm.dmDisplayFrequency);
        if ((int)dm.dmBitsPerPel == 32) UpdateMax(cache.at32Bpp, key, (int)dm.dmDisplayFrequency);
    }
    auto inserted = g_hzCache.emplace(gdi, std::move(cache));
    return inserted.first->second;
}

int MaxHz(const std::wstring& gdi, int width, int height) {
    if (gdi.empty()) return 0;
    HzCache& cache = CacheFor(gdi);
    ModeKey key{ width, height };
    auto it = cache.atCurrentBpp.find(key);
    if (it != cache.atCurrentBpp.end()) return it->second;
    if (cache.bpp != 32) {
        it = cache.at32Bpp.find(key);
        if (it != cache.at32Bpp.end()) return it->second;
    }
    return 0;
}

std::vector<ModeInfo> SupportedModes(const std::wstring& gdi) {
    std::vector<ModeInfo> out;
    if (gdi.empty()) return out;
    HzCache& cache = CacheFor(gdi);
    auto& map = cache.atCurrentBpp.empty() ? cache.at32Bpp : cache.atCurrentBpp;
    for (auto& [key, hz] : map) out.push_back({ key.first, key.second, hz });
    std::sort(out.begin(), out.end(), [](const ModeInfo& a, const ModeInfo& b) {
        return a.width != b.width ? a.width > b.width : a.height > b.height;
    });
    return out;
}

int ExpectedHz(const DisplayInfo& display, int width, int height, bool legacy) {
    int current = (int)(display.hz + 0.5);
    if (display.width == width && display.height == height) return current;
    int maxHz = MaxHz(display.gdi, width, height);
    if (maxHz <= 0) return 0;
    // Mirrors SetResolution: GPU scaling keeps the current signal when it fits and is not slower.
    bool scaled = !legacy && width <= display.targetWidth && height <= display.targetHeight &&
                  display.hz + 0.5 >= (double)maxHz;
    return scaled ? current : maxHz;
}

RECT PathRect(const DISPLAYCONFIG_PATH_INFO& path, const std::vector<DISPLAYCONFIG_MODE_INFO>& modes) {
    RECT rect{};
    UINT32 idx = path.sourceInfo.modeInfoIdx;
    if (idx < modes.size() && modes[idx].infoType == DISPLAYCONFIG_MODE_INFO_TYPE_SOURCE) {
        auto const& sm = modes[idx].sourceMode;
        rect.left = sm.position.x;
        rect.top = sm.position.y;
        rect.right = rect.left + (LONG)sm.width;
        rect.bottom = rect.top + (LONG)sm.height;
        return rect;
    }
    DEVMODEW dm{};
    if (TryCurrentMode(SourceName(path), dm) && dm.dmPelsWidth > 0 && dm.dmPelsHeight > 0) {
        rect.left = dm.dmPosition.x;
        rect.top = dm.dmPosition.y;
        rect.right = rect.left + (LONG)dm.dmPelsWidth;
        rect.bottom = rect.top + (LONG)dm.dmPelsHeight;
    }
    return rect;
}

int ApplyConfig(std::vector<DISPLAYCONFIG_PATH_INFO> paths,
                std::vector<DISPLAYCONFIG_MODE_INFO> modes, bool save) {
    UINT32 flags = SDC_USE_SUPPLIED_DISPLAY_CONFIG | SDC_APPLY | SDC_ALLOW_CHANGES;
    if (save) flags |= SDC_SAVE_TO_DATABASE;
    LONG rc = SetDisplayConfig((UINT32)paths.size(), paths.empty() ? nullptr : paths.data(),
                               (UINT32)modes.size(), modes.empty() ? nullptr : modes.data(), flags);
    return (int)rc;
}

static std::vector<DISPLAYCONFIG_MODE_INFO> CompactModes(
    std::vector<DISPLAYCONFIG_PATH_INFO>& paths,
    const std::vector<DISPLAYCONFIG_MODE_INFO>& modes, bool& ok) {
    ok = true;
    std::map<UINT32, UINT32> map;
    std::vector<UINT32> order;
    for (auto& path : paths) {
        UINT32 indexes[2] = { path.sourceInfo.modeInfoIdx, path.targetInfo.modeInfoIdx };
        for (UINT32 index : indexes) {
            if (index == DISPLAYCONFIG_PATH_MODE_IDX_INVALID) continue;
            if (index >= modes.size()) { ok = false; return modes; }
            if (map.find(index) == map.end()) {
                map[index] = (UINT32)order.size();
                order.push_back(index);
            }
        }
    }
    std::vector<DISPLAYCONFIG_MODE_INFO> compact;
    compact.reserve(order.size());
    for (UINT32 index : order) compact.push_back(modes[index]);
    for (auto& path : paths) {
        if (path.sourceInfo.modeInfoIdx != DISPLAYCONFIG_PATH_MODE_IDX_INVALID)
            path.sourceInfo.modeInfoIdx = map[path.sourceInfo.modeInfoIdx];
        if (path.targetInfo.modeInfoIdx != DISPLAYCONFIG_PATH_MODE_IDX_INVALID)
            path.targetInfo.modeInfoIdx = map[path.targetInfo.modeInfoIdx];
    }
    return compact;
}

int ApplyConsoleConfig(std::vector<DISPLAYCONFIG_PATH_INFO> paths,
                       std::vector<DISPLAYCONFIG_MODE_INFO> modes, bool save) {
    std::vector<DISPLAYCONFIG_PATH_INFO> working = paths;
    bool ok = false;
    std::vector<DISPLAYCONFIG_MODE_INFO> compact = CompactModes(working, modes, ok);
    UINT32 flags = SDC_USE_SUPPLIED_DISPLAY_CONFIG | SDC_APPLY | SDC_ALLOW_CHANGES;
    if (save) flags |= SDC_SAVE_TO_DATABASE;

    int firstError = 0;
    if (ok) {
        firstError = (int)SetDisplayConfig((UINT32)working.size(), working.empty() ? nullptr : working.data(),
                                           (UINT32)compact.size(), compact.empty() ? nullptr : compact.data(), flags);
        if (firstError == 0) return 0;
    }
    int secondError = (int)SetDisplayConfig((UINT32)paths.size(), paths.empty() ? nullptr : paths.data(),
                                            (UINT32)modes.size(), modes.empty() ? nullptr : modes.data(), flags);
    if (secondError == 0) return 0;
    return firstError != 0 ? firstError : secondError;
}

bool DisplayActive(const std::wstring& id, int attempts) {
    for (int i = 0; i < attempts; i++) {
        if (i > 0) std::this_thread::sleep_for(std::chrono::milliseconds(200));
        std::vector<DISPLAYCONFIG_PATH_INFO> paths;
        std::vector<DISPLAYCONFIG_MODE_INFO> modes;
        if (QueryFlags(QDC_ONLY_ACTIVE_PATHS, paths, modes) == 0 && FindIdentity(paths, id) >= 0)
            return true;
    }
    return false;
}

void Reflow(std::vector<DISPLAYCONFIG_PATH_INFO>& paths,
            std::vector<DISPLAYCONFIG_MODE_INFO>& modes, int changed,
            int oldX, int oldY, int oldW, int oldH, int newW, int newH) {
    int oldRight = oldX + oldW;
    int oldBottom = oldY + oldH;
    int dx = newW - oldW;
    int dy = newH - oldH;
    if (dx == 0 && dy == 0) return;
    UINT32 changedIdx = paths[changed].sourceInfo.modeInfoIdx;
    std::vector<UINT32> seen;
    for (size_t i = 0; i < paths.size(); i++) {
        if ((int)i == changed) continue;
        UINT32 idx = paths[i].sourceInfo.modeInfoIdx;
        if (idx >= modes.size() || modes[idx].infoType != DISPLAYCONFIG_MODE_INFO_TYPE_SOURCE) continue;
        if (idx == changedIdx) continue;
        if (std::find(seen.begin(), seen.end(), idx) != seen.end()) continue;
        seen.push_back(idx);
        int x = modes[idx].sourceMode.position.x;
        int y = modes[idx].sourceMode.position.y;
        int w = (int)modes[idx].sourceMode.width;
        int h = (int)modes[idx].sourceMode.height;
        bool toRight = x >= oldRight && y < oldBottom && (y + h) > oldY;
        bool below = y >= oldBottom && x < oldRight && (x + w) > oldX;
        if (toRight && dx != 0) modes[idx].sourceMode.position.x = x + dx;
        if (below && dy != 0) modes[idx].sourceMode.position.y = y + dy;
    }
}

struct ReadStateResult {
    bool found = false;
    int width = 0, height = 0, targetWidth = 0, targetHeight = 0;
    double hz = 0;
    std::wstring gdi;
};

static ReadStateResult ReadState(const std::wstring& identity) {
    ReadStateResult state;
    std::vector<DISPLAYCONFIG_PATH_INFO> paths;
    std::vector<DISPLAYCONFIG_MODE_INFO> modes;
    if (QueryFlags(QDC_ONLY_ACTIVE_PATHS, paths, modes) != 0) return state;
    int i = FindIdentity(paths, identity);
    if (i < 0) return state;
    state.found = true;
    state.gdi = SourceName(paths[i]);
    UINT32 si = paths[i].sourceInfo.modeInfoIdx;
    if (si < modes.size() && modes[si].infoType == DISPLAYCONFIG_MODE_INFO_TYPE_SOURCE) {
        state.width = (int)modes[si].sourceMode.width;
        state.height = (int)modes[si].sourceMode.height;
    }
    UINT32 ti = paths[i].targetInfo.modeInfoIdx;
    if (ti < modes.size() && modes[ti].infoType == DISPLAYCONFIG_MODE_INFO_TYPE_TARGET) {
        auto const& v = modes[ti].targetMode.targetVideoSignalInfo;
        state.targetWidth = (int)v.activeSize.cx;
        state.targetHeight = (int)v.activeSize.cy;
        if (v.vSyncFreq.Denominator != 0)
            state.hz = (double)v.vSyncFreq.Numerator / (double)v.vSyncFreq.Denominator;
    }
    return state;
}

static int LegacySet(const std::wstring& gdi, int width, int height, const std::wstring& identity,
                     const std::wstring& logName, std::wstring& detail) {
    if (gdi.empty()) return -1;
    DEVMODEW current{};
    int bpp = 32;
    if (TryCurrentMode(gdi, current) && current.dmBitsPerPel > 0) bpp = (int)current.dmBitsPerPel;

    DEVMODEW best{};
    int bestHz = 0;
    for (int i = 0; i < 20000; i++) {
        DEVMODEW dm{};
        dm.dmSize = sizeof(DEVMODEW);
        if (!EnumDisplaySettingsExW(gdi.c_str(), (DWORD)i, &dm, 0)) break;
        if ((int)dm.dmPelsWidth != width || (int)dm.dmPelsHeight != height) continue;
        if ((int)dm.dmBitsPerPel != bpp) continue;
        if (dm.dmDisplayFlags & DM_INTERLACED) continue;
        if ((int)dm.dmDisplayFrequency > bestHz) {
            bestHz = (int)dm.dmDisplayFrequency;
            best = dm;
        }
    }
    if (bestHz <= 0) {
        LogLine(logName, Format(L"driver list has no %dx%d mode for %s", width, height, gdi.c_str()));
        return -1;
    }

    for (int attempt = 0; attempt < 4; attempt++) {
        if (attempt > 0) std::this_thread::sleep_for(std::chrono::milliseconds(450));
        DEVMODEW dm = best;
        dm.dmFields = DM_PELSWIDTH | DM_PELSHEIGHT | DM_BITSPERPEL | DM_DISPLAYFREQUENCY;
        LONG rc = ChangeDisplaySettingsExW(gdi.c_str(), &dm, nullptr, CDS_UPDATEREGISTRY, nullptr);
        LogLine(logName, Format(L"driver set %dx%d@%d attempt %d -> %d %s", width, height, bestHz,
                                attempt, (int)rc, Win32Text((int)rc).c_str()));
        if (rc == DISP_CHANGE_SUCCESSFUL) {
            std::this_thread::sleep_for(std::chrono::milliseconds(250));
            ReadStateResult check = ReadState(identity);
            if (check.found && check.width == width && check.height == height) {
                LogLine(logName, Format(L"driver mode success: %dx%d target %dx%d@%.2f", width, height,
                                        check.targetWidth, check.targetHeight, check.hz));
                return 0;
            }
        }
    }

    DEVMODEW noHz = best;
    noHz.dmFields = DM_PELSWIDTH | DM_PELSHEIGHT | DM_BITSPERPEL;
    LONG rc2 = ChangeDisplaySettingsExW(gdi.c_str(), &noHz, nullptr, CDS_UPDATEREGISTRY, nullptr);
    LogLine(logName, Format(L"driver set without Hz -> %d %s", (int)rc2, Win32Text((int)rc2).c_str()));
    if (rc2 == DISP_CHANGE_SUCCESSFUL) {
        std::this_thread::sleep_for(std::chrono::milliseconds(250));
        ReadStateResult check = ReadState(identity);
        if (check.found && check.width == width && check.height == height) return 0;
    }
    detail = L"The display driver did not accept the mode.";
    return -1;
}

SwitchResult SetResolution(int width, int height, const std::wstring& monitorId,
                           int displayIndex, bool forceLegacy, bool saveToDatabase) {
    const std::wstring logName = L"last.log";
    SwitchResult result;
    auto start = std::chrono::steady_clock::now();
    auto elapsedMs = [&]() {
        return (long)std::chrono::duration_cast<std::chrono::milliseconds>(
            std::chrono::steady_clock::now() - start).count();
    };

    if (width < 320 || height < 200 || width > 16384 || height > 16384) {
        result.code = 1;
        result.message = Format(L"Invalid resolution: %dx%d.", width, height);
        return result;
    }

    std::vector<DISPLAYCONFIG_PATH_INFO> paths;
    std::vector<DISPLAYCONFIG_MODE_INFO> modes;
    long queryStart = elapsedMs();
    int err = QueryFlags(QDC_ONLY_ACTIVE_PATHS, paths, modes);
    long queryMs = elapsedMs() - queryStart;
    if (err != 0) {
        LogLine(logName, Format(L"query failed: %d %s", err, Win32Text(err).c_str()));
        result.code = err;
        result.message = Format(L"Could not read the display configuration (Windows error %d).", err);
        return result;
    }
    if (paths.empty()) {
        result.code = 1;
        result.message = L"No active displays were found.";
        return result;
    }

    int pi = displayIndex >= 0 ? displayIndex : FindIdentity(paths, monitorId);
    if (pi < 0 && monitorId.empty()) pi = FindPrimaryIndex(paths, modes);
    if (pi < 0 && displayIndex < 0 && monitorId.empty()) pi = 0;
    if (pi < 0 || pi >= (int)paths.size()) {
        result.code = 1;
        result.message = monitorId.empty() ? L"Could not identify the display to change."
                                           : L"That monitor is not active. Check the connection or run Monitors On.";
        return result;
    }

    std::wstring identity = IdentityOf(paths[pi]);
    std::wstring gdi = SourceName(paths[pi]);
    std::wstring friendly = FriendlyOf(paths[pi]);
    UINT32 si = paths[pi].sourceInfo.modeInfoIdx;
    if (si >= modes.size() || modes[si].infoType != DISPLAYCONFIG_MODE_INFO_TYPE_SOURCE) {
        result.code = 1;
        result.message = L"Could not read the current mode of " + friendly + L".";
        return result;
    }

    auto currentSource = modes[si].sourceMode;
    int oldW = (int)currentSource.width;
    int oldH = (int)currentSource.height;
    int oldX = currentSource.position.x;
    int oldY = currentSource.position.y;

    int targetW = 0, targetH = 0;
    double targetHz = 0;
    UINT32 ti = paths[pi].targetInfo.modeInfoIdx;
    if (ti < modes.size() && modes[ti].infoType == DISPLAYCONFIG_MODE_INFO_TYPE_TARGET) {
        auto const& v = modes[ti].targetMode.targetVideoSignalInfo;
        targetW = (int)v.activeSize.cx;
        targetH = (int)v.activeSize.cy;
        if (v.vSyncFreq.Denominator != 0)
            targetHz = (double)v.vSyncFreq.Numerator / (double)v.vSyncFreq.Denominator;
    }

    if (oldW == width && oldH == height) {
        LogLine(logName, Format(L"%s is already %dx%d; nothing to do.", friendly.c_str(), width, height));
        result.message = Format(L"%s is already %dx%d.", friendly.c_str(), width, height);
        return result;
    }

    long maxStart = elapsedMs();
    int maxHz = MaxHz(gdi, width, height);
    long maxMs = elapsedMs() - maxStart;
    if (maxHz <= 0) {
        LogLine(logName, Format(L"unsupported: %dx%d on %s (%s)", width, height, friendly.c_str(), gdi.c_str()));
        result.code = 1;
        result.message = Format(L"Could not switch to %dx%d.\r\n\r\n%s does not offer %dx%d.\r\n"
                                L"If this is a custom resolution, create it in your GPU control panel first.",
                                width, height, friendly.c_str(), width, height);
        return result;
    }

    bool useVirtual = !forceLegacy && targetW > 0 && targetH > 0 &&
                      width <= targetW && height <= targetH &&
                      targetHz + 0.5 >= (double)maxHz;

    LogLine(logName, Format(L"target %dx%d on %s [%s]; current %dx%d at %d,%d; target mode %dx%d@%.2f; "
                            L"maxHz %d; virtual=%d; legacy=%d; save=%d; query=%ldms max=%ldms",
                            width, height, friendly.c_str(), gdi.c_str(), oldW, oldH, oldX, oldY,
                            targetW, targetH, targetHz, maxHz, useVirtual ? 1 : 0, forceLegacy ? 1 : 0,
                            saveToDatabase ? 1 : 0, queryMs, maxMs));

    if (useVirtual) {
        std::vector<DISPLAYCONFIG_MODE_INFO> newModes = modes;
        newModes[si].sourceMode.width = (UINT32)width;
        newModes[si].sourceMode.height = (UINT32)height;
        Reflow(paths, newModes, pi, oldX, oldY, oldW, oldH, width, height);

        for (int attempt = 0; attempt < 2; attempt++) {
            if (attempt > 0) std::this_thread::sleep_for(std::chrono::milliseconds(250));
            long applyStart = elapsedMs();
            err = ApplyConfig(paths, newModes, saveToDatabase);
            long applyMs = elapsedMs() - applyStart;
            LogLine(logName, Format(L"virtual set attempt %d -> %d %s apply=%ldms", attempt, err,
                                    Win32Text(err).c_str(), applyMs));
            if (err == 0) {
                std::this_thread::sleep_for(std::chrono::milliseconds(80));
                ReadStateResult check = ReadState(identity);
                if (check.found && check.width == width && check.height == height) {
                    LogLine(logName, Format(L"virtual success: %dx%d; target now %dx%d@%.2f; total=%ldms",
                                            width, height, check.targetWidth, check.targetHeight, check.hz,
                                            elapsedMs()));
                    result.fast = true;
                    result.message = Format(L"Switched %s to %dx%d @ %dHz.", friendly.c_str(), width, height,
                                            (int)(targetHz + 0.5));
                    return result;
                }
                LogLine(logName, Format(L"virtual read-back mismatch: found=%d %dx%d", check.found ? 1 : 0,
                                        check.width, check.height));
            }
        }
        LogLine(logName, L"virtual change failed; trying a driver mode change");
    }

    std::wstring detail;
    int fallback = LegacySet(gdi, width, height, identity, logName, detail);
    if (fallback == 0) {
        result.fast = false;
        result.message = Format(L"Switched %s to %dx%d using the driver.", friendly.c_str(), width, height);
        return result;
    }
    result.code = fallback != 0 ? fallback : 1;
    result.message = Format(L"Could not switch to %dx%d.\r\n\r\n%s\r\n"
                            L"If this is a custom resolution, create it in your GPU control panel first.",
                            width, height, detail.empty() ? L"The display driver did not accept the mode." : detail.c_str());
    return result;
}

} // namespace swiftres