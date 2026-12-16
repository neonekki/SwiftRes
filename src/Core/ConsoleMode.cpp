#include "ConsoleMode.h"
#include "Config.h"
#include "Display.h"
#include "Monitors.h"
#include "Util.h"
#include <windows.h>
#include <vector>
#include <map>
#include <set>
#include <algorithm>
#include <thread>
#include <chrono>

namespace swiftres {

static std::wstring ConsoleStatePath() { return LogPath(L"console.dat"); }
static const wchar_t* RunOnceKey = L"Software\\Microsoft\\Windows\\CurrentVersion\\RunOnce";
static const wchar_t* RunOnceValue = L"SwiftResConsoleRecover";

static long long BootTicks() {
    FILETIME ft{};
    GetSystemTimeAsFileTime(&ft);
    ULARGE_INTEGER u{};
    u.LowPart = ft.dwLowDateTime;
    u.HighPart = ft.dwHighDateTime;
    return (long long)u.QuadPart - (long long)(GetTickCount64() * 10000ULL);
}

static bool SameBoot(long long saved) {
    long long diff = BootTicks() - saved;
    if (diff < 0) diff = -diff;
    return diff < 600000000LL;
}

void SetConsoleRunOnce() {
    std::wstring cli = DefaultCliPath();
    if (!FileExists(cli)) cli = ExePath();
    bool ok = RegWriteString(HKEY_CURRENT_USER, RunOnceKey, RunOnceValue, L"\"" + cli + L"\" console recover");
    LogLine(L"console.log", ok ? L"runonce set: console recover" : L"runonce set failed");
}

void RemoveConsoleRunOnce() {
    RegDeleteValue(HKEY_CURRENT_USER, RunOnceKey, RunOnceValue);
}

static bool SaveState(const std::wstring& id,
                      const std::vector<DISPLAYCONFIG_PATH_INFO>& paths,
                      const std::vector<DISPLAYCONFIG_MODE_INFO>& modes) {
    EnsureDir(BaseDir());
    std::vector<unsigned char> buf;
    auto put = [&](const void* data, size_t n) {
        const unsigned char* p = (const unsigned char*)data;
        buf.insert(buf.end(), p, p + n);
    };
    int32_t version = 1;
    long long boot = BootTicks();
    int32_t idLen = (int32_t)id.size();
    int32_t pathCount = (int32_t)paths.size();
    int32_t modeCount = (int32_t)modes.size();
    int32_t pathSize = (int32_t)sizeof(DISPLAYCONFIG_PATH_INFO);
    int32_t modeSize = (int32_t)sizeof(DISPLAYCONFIG_MODE_INFO);
    put("CMOD", 4);
    put(&version, 4);
    put(&boot, 8);
    put(&idLen, 4);
    put(id.data(), id.size() * sizeof(wchar_t));
    put(&pathCount, 4);
    put(&modeCount, 4);
    put(&pathSize, 4);
    put(&modeSize, 4);
    put(paths.data(), paths.size() * sizeof(DISPLAYCONFIG_PATH_INFO));
    put(modes.data(), modes.size() * sizeof(DISPLAYCONFIG_MODE_INFO));
    return WriteFileBytes(ConsoleStatePath(), buf.data(), buf.size());
}

static bool LoadState(std::wstring& id, std::vector<DISPLAYCONFIG_PATH_INFO>& paths,
                      std::vector<DISPLAYCONFIG_MODE_INFO>& modes, long long& boot) {
    id.clear();
    paths.clear();
    modes.clear();
    boot = 0;
    std::vector<unsigned char> buf;
    if (!ReadFileBytes(ConsoleStatePath(), buf)) return false;
    size_t pos = 0;
    auto take = [&](void* out, size_t n) {
        if (pos + n > buf.size()) return false;
        memcpy(out, buf.data() + pos, n);
        pos += n;
        return true;
    };
    char magic[4] = {};
    int32_t version = 0, idLen = 0, pathCount = 0, modeCount = 0, pathSize = 0, modeSize = 0;
    if (!take(magic, 4) || memcmp(magic, "CMOD", 4) != 0) return false;
    if (!take(&version, 4) || version != 1) return false;
    if (!take(&boot, 8)) return false;
    if (!take(&idLen, 4) || idLen < 0 || idLen > 4096) return false;
    id.resize((size_t)idLen);
    if (idLen > 0 && !take(id.data(), (size_t)idLen * sizeof(wchar_t))) return false;
    if (!take(&pathCount, 4) || !take(&modeCount, 4)) return false;
    if (!take(&pathSize, 4) || !take(&modeSize, 4)) return false;
    if (pathSize != (int32_t)sizeof(DISPLAYCONFIG_PATH_INFO) ||
        modeSize != (int32_t)sizeof(DISPLAYCONFIG_MODE_INFO)) return false;
    if (pathCount < 0 || pathCount > 128 || modeCount < 0 || modeCount > 2048) return false;
    paths.resize((size_t)pathCount);
    modes.resize((size_t)modeCount);
    if (pathCount > 0 && !take(paths.data(), (size_t)pathCount * (size_t)pathSize)) return false;
    if (modeCount > 0 && !take(modes.data(), (size_t)modeCount * (size_t)modeSize)) return false;
    return true;
}

static void DeleteState() {
    DeleteFileW(ConsoleStatePath().c_str());
}

static int ChooseKeep(const std::vector<DISPLAYCONFIG_PATH_INFO>& paths,
                      const std::vector<DISPLAYCONFIG_MODE_INFO>& modes, int disable) {
    RECT disabledRect = PathRect(paths[disable], modes);
    long long dcx = disabledRect.left + (disabledRect.right - disabledRect.left) / 2;
    long long dcy = disabledRect.top + (disabledRect.bottom - disabledRect.top) / 2;
    int best = -1;
    long long bestScore = LLONG_MIN;
    for (size_t i = 0; i < paths.size(); i++) {
        if ((int)i == disable) continue;
        RECT rect = PathRect(paths[i], modes);
        long long width = rect.right - rect.left;
        long long height = rect.bottom - rect.top;
        if (width <= 0 || height <= 0) continue;
        long long area = width * height;
        int landscape = width >= height ? 1 : 0;
        long long cx = rect.left + width / 2;
        long long cy = rect.top + height / 2;
        long long distance = llabs(cx - dcx) + llabs(cy - dcy);
        long long score = (long long)landscape * 1000000000000LL + area - distance;
        if (score > bestScore) { bestScore = score; best = (int)i; }
    }
    if (best < 0)
        for (size_t i = 0; i < paths.size(); i++)
            if ((int)i != disable) { best = (int)i; break; }
    return best;
}

static std::vector<DISPLAYCONFIG_PATH_INFO> BuildRemaining(
    const std::vector<DISPLAYCONFIG_PATH_INFO>& paths,
    std::vector<DISPLAYCONFIG_MODE_INFO>& modes, int disable, int keep) {
    RECT disabledRect = PathRect(paths[disable], modes);
    std::vector<DISPLAYCONFIG_PATH_INFO> remaining;
    for (size_t i = 0; i < paths.size(); i++)
        if ((int)i != disable) remaining.push_back(paths[i]);

    std::vector<bool> shifted(modes.size(), false);
    for (auto& path : remaining) {
        UINT32 index = path.sourceInfo.modeInfoIdx;
        if (index >= modes.size() || modes[index].infoType != DISPLAYCONFIG_MODE_INFO_TYPE_SOURCE ||
            shifted[index]) continue;
        RECT rect = PathRect(path, modes);
        if (rect.left < disabledRect.left)
            modes[index].sourceMode.position.x += (disabledRect.right - disabledRect.left);
        shifted[index] = true;
    }

    long long shiftX = 0, shiftY = 0;
    UINT32 keepIndex = paths[keep].sourceInfo.modeInfoIdx;
    if (keepIndex < modes.size() && modes[keepIndex].infoType == DISPLAYCONFIG_MODE_INFO_TYPE_SOURCE) {
        shiftX = modes[keepIndex].sourceMode.position.x;
        shiftY = modes[keepIndex].sourceMode.position.y;
    } else {
        RECT keepRect = PathRect(paths[keep], modes);
        shiftX = keepRect.left;
        shiftY = keepRect.top;
    }
    std::vector<bool> moved(modes.size(), false);
    for (auto& path : remaining) {
        UINT32 index = path.sourceInfo.modeInfoIdx;
        if (index >= modes.size() || modes[index].infoType != DISPLAYCONFIG_MODE_INFO_TYPE_SOURCE ||
            moved[index]) continue;
        modes[index].sourceMode.position.x -= (int)shiftX;
        modes[index].sourceMode.position.y -= (int)shiftY;
        moved[index] = true;
    }
    return remaining;
}

static int SaveCurrentConfig(const std::wstring& logName) {
    std::vector<DISPLAYCONFIG_PATH_INFO> paths;
    std::vector<DISPLAYCONFIG_MODE_INFO> modes;
    int err = QueryActive(paths, modes);
    if (err != 0) return err;
    err = ApplyConsoleConfig(paths, modes, true);
    LogLine(logName, Format(L"restore  saved current layout -> %d %s", err, Win32Text(err).c_str()));
    return err;
}

static int RecoverAllDisplays(const std::wstring& logName) {
    std::vector<DISPLAYCONFIG_PATH_INFO> allPaths;
    std::vector<DISPLAYCONFIG_MODE_INFO> allModes;
    int err = QueryAll(allPaths, allModes);
    if (err != 0) return err;

    std::map<std::wstring, bool> targets;
    for (auto& path : allPaths) {
        if (path.targetInfo.targetAvailable == 0) continue;
        std::wstring id = TargetOf(path).path;
        if (id.empty()) continue;
        bool active = (path.flags & DISPLAYCONFIG_PATH_ACTIVE) != 0;
        auto it = targets.find(id);
        if (it == targets.end() || active) targets[id] = active;
    }
    int total = 0, activeCount = 0;
    for (auto& kv : targets) { total++; if (kv.second) activeCount++; }
    LogLine(logName, Format(L"recover-all  available targets=%d active=%d", total, activeCount));
    if (activeCount >= total) return 0;

    err = (int)SetDisplayConfig(0, nullptr, 0, nullptr, SDC_APPLY | SDC_TOPOLOGY_EXTEND | SDC_ALLOW_CHANGES);
    LogLine(logName, Format(L"recover-all  extend -> %d %s", err, Win32Text(err).c_str()));
    if (err == 0) {
        std::this_thread::sleep_for(std::chrono::milliseconds(300));
        SaveCurrentConfig(logName);
    }
    return err;
}

static int RestoreSavedDisplay(const std::wstring& savedId, const std::wstring& logName) {
    std::vector<DISPLAYCONFIG_PATH_INFO> activePaths;
    std::vector<DISPLAYCONFIG_MODE_INFO> activeModes;
    int err = QueryActive(activePaths, activeModes);
    if (err != 0) return err;
    if (FindIdentity(activePaths, savedId) >= 0) return 0;

    std::vector<DISPLAYCONFIG_PATH_INFO> allPaths;
    std::vector<DISPLAYCONFIG_MODE_INFO> allModes;
    err = QueryAll(allPaths, allModes);
    if (err != 0) return err;

    std::set<std::wstring> usedSources;
    for (auto& path : activePaths) usedSources.insert(SourceKey(path));

    int candidate = -1, fallback = -1;
    for (size_t i = 0; i < allPaths.size(); i++) {
        if (allPaths[i].flags & DISPLAYCONFIG_PATH_ACTIVE) continue;
        if (allPaths[i].targetInfo.targetAvailable == 0) continue;
        if (!EqualsIgnoreCase(TargetOf(allPaths[i]).path, savedId)) continue;
        if (fallback < 0) fallback = (int)i;
        if (usedSources.find(SourceKey(allPaths[i])) == usedSources.end()) { candidate = (int)i; break; }
    }
    if (candidate < 0) candidate = fallback;
    if (candidate < 0) {
        LogLine(logName, L"restore  saved display has no available path");
        return -1;
    }

    std::vector<DISPLAYCONFIG_PATH_INFO> newPaths = activePaths;
    DISPLAYCONFIG_PATH_INFO added = allPaths[candidate];
    added.flags |= DISPLAYCONFIG_PATH_ACTIVE;
    added.sourceInfo.modeInfoIdx = DISPLAYCONFIG_PATH_MODE_IDX_INVALID;
    added.targetInfo.modeInfoIdx = DISPLAYCONFIG_PATH_MODE_IDX_INVALID;
    newPaths.push_back(added);

    err = ApplyConsoleConfig(newPaths, activeModes, true);
    LogLine(logName, Format(L"restore  rebuilt path set (%d paths) -> %d %s",
                            (int)newPaths.size(), err, Win32Text(err).c_str()));
    return err;
}

static int RestoreConsoleLayout(const std::wstring& savedId,
                                const std::vector<DISPLAYCONFIG_PATH_INFO>& savedPaths,
                                const std::vector<DISPLAYCONFIG_MODE_INFO>& savedModes,
                                long long boot, const std::wstring& logName) {
    if (SameBoot(boot)) {
        int exact = ApplyConsoleConfig(savedPaths, savedModes, true);
        LogLine(logName, Format(L"restore  exact -> %d %s", exact, Win32Text(exact).c_str()));
        if (exact == 0 && DisplayActive(savedId)) return 0;
    } else {
        LogLine(logName, L"restore  saved layout is from a previous boot; rebuilding");
    }

    int database = (int)SetDisplayConfig(0, nullptr, 0, nullptr, SDC_APPLY | SDC_USE_DATABASE_CURRENT);
    LogLine(logName, Format(L"restore  database current -> %d %s", database, Win32Text(database).c_str()));
    if (database == 0 && DisplayActive(savedId)) return 0;

    int rebuilt = RestoreSavedDisplay(savedId, logName);
    if (rebuilt == 0 && DisplayActive(savedId)) return 0;

    int extend = (int)SetDisplayConfig(0, nullptr, 0, nullptr, SDC_APPLY | SDC_TOPOLOGY_EXTEND | SDC_ALLOW_CHANGES);
    LogLine(logName, Format(L"restore  extend -> %d %s", extend, Win32Text(extend).c_str()));
    if (extend == 0 && DisplayActive(savedId)) {
        SaveCurrentConfig(logName);
        return 0;
    }
    return rebuilt != 0 ? rebuilt : (database != 0 ? database : extend);
}

int ConsoleStatus() {
    try {
        if (!FileExists(ConsoleStatePath())) { RemoveConsoleRunOnce(); return 0; }
        std::wstring id;
        std::vector<DISPLAYCONFIG_PATH_INFO> savedPaths;
        std::vector<DISPLAYCONFIG_MODE_INFO> savedModes;
        long long boot = 0;
        if (!LoadState(id, savedPaths, savedModes, boot) || id.empty()) {
            DeleteState();
            RemoveConsoleRunOnce();
            return 0;
        }
        std::vector<DISPLAYCONFIG_PATH_INFO> paths;
        std::vector<DISPLAYCONFIG_MODE_INFO> modes;
        if (QueryActive(paths, modes) != 0) return 0;
        if (FindIdentity(paths, id) >= 0) {
            DeleteState();
            RemoveConsoleRunOnce();
            return 0;
        }
        return 1;
    } catch (...) {
        return 0;
    }
}

ConsoleResult ConsoleOn(const std::wstring& monitorId) {
    ConsoleResult result;
    if (!MonitorsEnabled()) {
        result.code = 1;
        result.message = L"Monitors are off. Turn them on first.";
        return result;
    }
    std::vector<DISPLAYCONFIG_PATH_INFO> paths;
    std::vector<DISPLAYCONFIG_MODE_INFO> modes;
    int err = QueryActive(paths, modes);
    if (err != 0) {
        result.code = err;
        result.message = L"Could not read the display configuration (Windows error " +
                         std::to_wstring(err) + L").";
        return result;
    }
    if (paths.size() < 2) {
        result.code = 1;
        result.message = L"Console Mode needs at least two active displays.";
        return result;
    }

    std::wstring savedId;
    std::vector<DISPLAYCONFIG_PATH_INFO> savedPaths;
    std::vector<DISPLAYCONFIG_MODE_INFO> savedModes;
    long long boot = 0;
    bool hasState = LoadState(savedId, savedPaths, savedModes, boot);
    if (hasState && savedId.empty()) { hasState = false; DeleteState(); }

    int savedIndex = hasState ? FindIdentity(paths, savedId) : -1;
    if (hasState && savedIndex < 0) {
        result.code = 1;
        result.message = L"Console Mode is already on.";
        return result;
    }
    if (hasState && savedIndex >= 0) {
        DeleteState();
        hasState = false;
    }

    int disable = -1;
    if (!monitorId.empty()) {
        int configured = FindIdentity(paths, monitorId);
        if (configured >= 0) {
            disable = configured;
        } else {
            LogLine(L"console.log", L"on  configured console display is not active; using the default");
        }
    }
    if (disable < 0) {
        int primary = FindPrimaryIndex(paths, modes);
        if (primary < 0) {
            result.code = 1;
            result.message = L"Could not identify the primary display.";
            return result;
        }
        disable = primary;
    }
    int keep = ChooseKeep(paths, modes, disable);
    if (keep < 0) {
        result.code = 1;
        result.message = L"Could not choose a display to keep.";
        return result;
    }

    std::wstring disabledId = IdentityOf(paths[disable]);
    LogLine(L"console.log", L"on  disabling " + FriendlyOf(paths[disable]) + L" (" + disabledId +
                             L"); keeping " + FriendlyOf(paths[keep]));
    if (!SaveState(disabledId, paths, modes)) {
        result.code = 1;
        result.message = L"Could not save the current display layout.";
        return result;
    }
    SetConsoleRunOnce();

    std::vector<DISPLAYCONFIG_MODE_INFO> newModes = modes;
    std::vector<DISPLAYCONFIG_PATH_INFO> newPaths = BuildRemaining(paths, newModes, disable, keep);

    err = ApplyConsoleConfig(newPaths, newModes, false);
    if (err == 0) {
        if (!DisplayActive(disabledId, 1)) {
            result.message = L"Console Mode is on. " + FriendlyOf(paths[disable]) + L" is off; " +
                             FriendlyOf(paths[keep]) + L" is now the main display.";
            return result;
        }
        LogLine(L"console.log", L"on  read-back says the disabled display is still active");
    } else {
        LogLine(L"console.log", Format(L"on  apply failed: %d %s", err, Win32Text(err).c_str()));
    }

    std::this_thread::sleep_for(std::chrono::milliseconds(350));
    err = ApplyConsoleConfig(newPaths, newModes, false);
    if (err == 0 && !DisplayActive(disabledId, 1)) {
        result.message = L"Console Mode is on. " + FriendlyOf(paths[disable]) + L" is off; " +
                         FriendlyOf(paths[keep]) + L" is now the main display.";
        return result;
    }

    result.code = err != 0 ? err : 1;
    result.message = L"Could not turn off the display.";
    return result;
}

ConsoleResult ConsoleOff() {
    ConsoleResult result;
    if (!FileExists(ConsoleStatePath())) {
        RemoveConsoleRunOnce();
        result.code = 1;
        result.message = L"Console Mode is already off.";
        return result;
    }

    std::wstring savedId;
    std::vector<DISPLAYCONFIG_PATH_INFO> savedPaths;
    std::vector<DISPLAYCONFIG_MODE_INFO> savedModes;
    long long boot = 0;
    bool loaded = LoadState(savedId, savedPaths, savedModes, boot);
    if (!loaded || savedId.empty()) {
        DeleteState();
        RemoveConsoleRunOnce();
        LogLine(L"console.log", L"off  saved state is unreadable; enabling every connected display");
        int recover = RecoverAllDisplays(L"console.log");
        if (recover == 0) {
            result.message = L"Console Mode is off. All connected displays are enabled.";
            return result;
        }
        result.code = recover;
        result.message = L"Could not restore the display layout (Windows error " +
                         std::to_wstring(recover) + L").";
        return result;
    }

    if (DisplayActive(savedId, 1)) {
        DeleteState();
        RemoveConsoleRunOnce();
        result.code = 1;
        result.message = L"Console Mode is already off.";
        return result;
    }

    int err = RestoreConsoleLayout(savedId, savedPaths, savedModes, boot, L"console.log");
    if (DisplayActive(savedId)) {
        SaveCurrentConfig(L"console.log");
        DeleteState();
        RemoveConsoleRunOnce();
        result.message = L"Console Mode is off. Display layout restored.";
        return result;
    }

    result.code = err != 0 ? err : 1;
    result.message = L"Could not restore the display layout.";
    return result;
}

ConsoleResult ConsoleRecover() {
    ConsoleResult result;
    if (!FileExists(ConsoleStatePath())) {
        RemoveConsoleRunOnce();
        result.message = L"Console Mode is already off.";
        return result;
    }

    std::wstring savedId;
    std::vector<DISPLAYCONFIG_PATH_INFO> savedPaths;
    std::vector<DISPLAYCONFIG_MODE_INFO> savedModes;
    long long boot = 0;
    bool loaded = LoadState(savedId, savedPaths, savedModes, boot);
    if (!loaded || savedId.empty()) {
        DeleteState();
        RemoveConsoleRunOnce();
        LogLine(L"console.log", L"recover  saved state is unreadable; enabling every connected display");
        int recover = RecoverAllDisplays(L"console.log");
        if (recover == 0) {
            result.message = L"Console Mode ended. All connected displays are enabled.";
            return result;
        }
        result.code = 1;
        result.message = L"Console Mode state was unreadable and the displays could not be restored.";
        return result;
    }

    if (DisplayActive(savedId, 1)) {
        DeleteState();
        RemoveConsoleRunOnce();
        result.message = L"Console Mode is already off.";
        return result;
    }

    RestoreConsoleLayout(savedId, savedPaths, savedModes, boot, L"console.log");
    if (DisplayActive(savedId)) {
        SaveCurrentConfig(L"console.log");
        DeleteState();
        RemoveConsoleRunOnce();
        result.message = L"Console Mode ended. Display layout restored.";
        return result;
    }

    result.code = 1;
    result.message = L"Console Mode could not be restored automatically.";
    return result;
}

} // namespace swiftres