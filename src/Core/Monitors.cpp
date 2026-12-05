#include "Monitors.h"
#include "Util.h"
#include <windows.h>
#include <setupapi.h>
#include <cfgmgr32.h>
#include <devguid.h>

#pragma comment(lib, "setupapi.lib")
#pragma comment(lib, "cfgmgr32.lib")

namespace swiftres {

static bool IsStarted(SP_DEVINFO_DATA& data) {
    DWORD status = 0, problem = 0;
    if (CM_Get_DevNode_Status(&status, &problem, data.DevInst, 0) != CR_SUCCESS) return false;
    return (status & DN_STARTED) != 0 && problem == 0;
}

bool MonitorsEnabled() {
    HDEVINFO set = SetupDiGetClassDevsW(&GUID_DEVCLASS_MONITOR, nullptr, nullptr, DIGCF_PRESENT);
    if (set == INVALID_HANDLE_VALUE) return false;
    bool any = false;
    for (DWORD i = 0;; i++) {
        SP_DEVINFO_DATA data{};
        data.cbSize = sizeof(data);
        if (!SetupDiEnumDeviceInfo(set, i, &data)) break;
        if (IsStarted(data)) { any = true; break; }
    }
    SetupDiDestroyDeviceInfoList(set);
    return any;
}

int SetMonitorDevices(bool enable, int& changed, int& failed) {
    changed = 0;
    failed = 0;
    HDEVINFO set = SetupDiGetClassDevsW(&GUID_DEVCLASS_MONITOR, nullptr, nullptr, DIGCF_PRESENT);
    if (set == INVALID_HANDLE_VALUE) {
        failed = 1;
        return (int)GetLastError();
    }
    int lastError = 0;
    for (DWORD i = 0;; i++) {
        SP_DEVINFO_DATA data{};
        data.cbSize = sizeof(data);
        if (!SetupDiEnumDeviceInfo(set, i, &data)) break;

        bool started = IsStarted(data);
        if (enable ? started : !started) continue;

        SP_PROPCHANGE_PARAMS change{};
        change.ClassInstallHeader.cbSize = sizeof(SP_CLASSINSTALL_HEADER);
        change.ClassInstallHeader.InstallFunction = DIF_PROPERTYCHANGE;
        change.StateChange = enable ? DICS_ENABLE : DICS_DISABLE;
        change.Scope = DICS_FLAG_GLOBAL;
        change.HwProfile = 0;

        if (!SetupDiSetClassInstallParamsW(set, &data,
                (SP_CLASSINSTALL_HEADER*)&change, sizeof(change)) ||
            !SetupDiCallClassInstaller(DIF_PROPERTYCHANGE, set, &data)) {
            failed++;
            lastError = (int)GetLastError();
        } else {
            changed++;
        }
    }
    SetupDiDestroyDeviceInfoList(set);
    return lastError;
}

} // namespace swiftres