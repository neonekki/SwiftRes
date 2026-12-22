// The downloadable SwiftRes.exe: unpacks the app to a fixed per-user folder and starts it from there.
// The folder must not move or carry a version, because the Explorer menu entries point into it.
#include <windows.h>
#include <shlobj.h>
#include <cstring>
#include <string>
#include <vector>

struct PackedFile {
    int id;
    const wchar_t* path;
};

// Written by pack.cmd together with files.rc
static const PackedFile kFiles[] = {
#include "files.inc"
};

static int Fail(const std::wstring& message) {
    MessageBoxW(nullptr, message.c_str(), L"SwiftRes", MB_ICONERROR | MB_OK);
    return 1;
}

static bool SameContent(const std::wstring& path, const void* data, DWORD size) {
    HANDLE file = CreateFileW(path.c_str(), GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_DELETE, nullptr, OPEN_EXISTING, 0, nullptr);
    if (file == INVALID_HANDLE_VALUE) return false;
    LARGE_INTEGER length{};
    DWORD read = 0;
    std::vector<char> current(size);
    bool same = GetFileSizeEx(file, &length) && length.QuadPart == size &&
                ReadFile(file, current.data(), size, &read, nullptr) && read == size &&
                memcmp(current.data(), data, size) == 0;
    CloseHandle(file);
    return same;
}

static bool WriteWholeFile(const std::wstring& path, const void* data, DWORD size) {
    HANDLE file = CreateFileW(path.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, 0, nullptr);
    if (file == INVALID_HANDLE_VALUE) return false;
    DWORD written = 0;
    bool ok = WriteFile(file, data, size, &written, nullptr) && written == size;
    CloseHandle(file);
    if (!ok) DeleteFileW(path.c_str());
    return ok;
}

// A running exe or loaded DLL cannot be opened for writing.
static bool IsLocked(const std::wstring& path) {
    HANDLE file = CreateFileW(path.c_str(), GENERIC_WRITE | DELETE, FILE_SHARE_READ, nullptr, OPEN_EXISTING, 0, nullptr);
    if (file == INVALID_HANDLE_VALUE) return GetLastError() != ERROR_FILE_NOT_FOUND;
    CloseHandle(file);
    return false;
}

static std::wstring Install(const std::wstring& dir) {
    int made = SHCreateDirectoryExW(nullptr, (dir + L"\\icons").c_str(), nullptr);
    if (made != ERROR_SUCCESS && made != ERROR_ALREADY_EXISTS && made != ERROR_FILE_EXISTS)
        return L"SwiftRes could not create its folder:\n" + dir;

    std::vector<std::wstring> changed;
    for (auto& entry : kFiles) {
        HRSRC resource = FindResourceW(nullptr, MAKEINTRESOURCEW(entry.id), RT_RCDATA);
        const void* data = resource ? LockResource(LoadResource(nullptr, resource)) : nullptr;
        if (!data) return L"This copy of SwiftRes.exe is damaged. Please download it again.";
        DWORD size = SizeofResource(nullptr, resource);
        std::wstring path = dir + L"\\" + entry.path;
        if (SameContent(path, data, size)) continue;
        if (!WriteWholeFile(path + L".new", data, size))
            return L"SwiftRes could not write to its folder:\n" + dir + L"\n\nCheck free disk space and folder permissions.";
        changed.push_back(path);
    }

    // Replace nothing until everything can be replaced. The CLI may just be finishing a menu click, so wait a little.
    for (auto& path : changed)
        for (int tries = 0; IsLocked(path); tries++) {
            if (tries == 20) return L"SwiftRes is still running, so it could not be updated.\n\nClose it and start this file again.";
            Sleep(100);
        }
    for (auto& path : changed)
        if (!MoveFileExW((path + L".new").c_str(), path.c_str(), MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH))
            return L"SwiftRes could not replace this file:\n" + path + L"\n\nClose SwiftRes and start this file again.";
    return L"";
}

int WINAPI wWinMain(HINSTANCE, HINSTANCE, PWSTR args, int show) {
    PWSTR local = nullptr;
    if (FAILED(SHGetKnownFolderPath(FOLDERID_LocalAppData, 0, nullptr, &local)))
        return Fail(L"SwiftRes could not find your local app data folder.");
    std::wstring dir = std::wstring(local) + L"\\SwiftRes\\app";
    CoTaskMemFree(local);

    HANDLE mutex = CreateMutexW(nullptr, FALSE, L"SwiftResInstall");
    if (mutex) WaitForSingleObject(mutex, 30000);
    std::wstring error = Install(dir);
    if (mutex) ReleaseMutex(mutex);
    if (!error.empty()) return Fail(error);

    std::wstring exe = dir + L"\\SwiftRes.exe";
    std::wstring command = L"\"" + exe + L"\" " + args;
    STARTUPINFOW startup{ sizeof(startup) };
    startup.dwFlags = STARTF_USESHOWWINDOW;
    startup.wShowWindow = static_cast<WORD>(show);
    PROCESS_INFORMATION process{};
    if (!CreateProcessW(exe.c_str(), command.data(), nullptr, nullptr, FALSE, 0, nullptr, dir.c_str(), &startup, &process))
        return Fail(L"SwiftRes could not be started:\n" + exe);
    CloseHandle(process.hThread);
    CloseHandle(process.hProcess);
    return 0;
}
