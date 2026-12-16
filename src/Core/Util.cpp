#include "Util.h"
#include <shellapi.h>
#include <shlobj.h>
#include <shlwapi.h>
#include <cstdarg>
#include <cstdio>
#include <algorithm>

#pragma comment(lib, "shell32.lib")
#pragma comment(lib, "shlwapi.lib")
#pragma comment(lib, "advapi32.lib")
#pragma comment(lib, "ole32.lib")
#pragma comment(lib, "user32.lib")

namespace swiftres {

std::wstring BaseDir() {
    static std::wstring cached;
    if (!cached.empty()) return cached;
    wchar_t buf[MAX_PATH * 2] = {};
    DWORD n = GetEnvironmentVariableW(L"LOCALAPPDATA", buf, (DWORD)_countof(buf));
    if (n == 0 || n >= _countof(buf)) {
        PWSTR known = nullptr;
        if (SUCCEEDED(SHGetKnownFolderPath(FOLDERID_LocalAppData, 0, nullptr, &known))) {
            cached = known;
            CoTaskMemFree(known);
        } else {
            cached = L".";
        }
    } else {
        cached = buf;
    }
    cached = PathJoin(cached, L"SwiftRes");
    return cached;
}

std::wstring ExePath() {
    static std::wstring cached;
    if (!cached.empty()) return cached;
    wchar_t buf[MAX_PATH * 4] = {};
    DWORD n = GetModuleFileNameW(nullptr, buf, (DWORD)_countof(buf));
    if (n == 0) return L"";
    cached.assign(buf, n);
    return cached;
}

std::wstring ExeDir() {
    std::wstring exe = ExePath();
    size_t p = exe.find_last_of(L"\\/");
    return p == std::wstring::npos ? L"." : exe.substr(0, p);
}

std::wstring SysDir() {
    wchar_t buf[MAX_PATH] = {};
    UINT n = GetSystemDirectoryW(buf, (UINT)_countof(buf));
    return n ? std::wstring(buf, n) : L"C:\\Windows\\System32";
}

std::wstring PathJoin(const std::wstring& a, const std::wstring& b) {
    if (a.empty()) return b;
    if (b.empty()) return a;
    wchar_t last = a.back();
    if (last == L'\\' || last == L'/') return a + b;
    return a + L"\\" + b;
}

std::wstring FileName(const std::wstring& path) {
    size_t p = path.find_last_of(L"\\/");
    return p == std::wstring::npos ? path : path.substr(p + 1);
}

bool EnsureDir(const std::wstring& dir) {
    if (dir.empty()) return false;
    if (CreateDirectoryW(dir.c_str(), nullptr)) return true;
    return GetLastError() == ERROR_ALREADY_EXISTS;
}

std::wstring Format(const wchar_t* fmt, ...) {
    va_list args;
    va_start(args, fmt);
    va_list copy;
    va_copy(copy, args);
    int len = _vscwprintf(fmt, copy);
    va_end(copy);
    if (len <= 0) { va_end(args); return L""; }
    std::wstring s((size_t)len, L'\0');
    vswprintf_s(&s[0], s.size() + 1, fmt, args);
    va_end(args);
    return s;
}

std::wstring ToLower(std::wstring s) {
    for (auto& c : s) c = (wchar_t)towlower(c);
    return s;
}

bool EqualsIgnoreCase(const std::wstring& a, const std::wstring& b) {
    return _wcsicmp(a.c_str(), b.c_str()) == 0;
}

bool StartsWithIgnoreCase(const std::wstring& s, const std::wstring& prefix) {
    if (s.size() < prefix.size()) return false;
    return _wcsnicmp(s.c_str(), prefix.c_str(), prefix.size()) == 0;
}

std::wstring Trim(const std::wstring& s) {
    size_t a = s.find_first_not_of(L" \t\r\n");
    if (a == std::wstring::npos) return L"";
    size_t b = s.find_last_not_of(L" \t\r\n");
    return s.substr(a, b - a + 1);
}

std::vector<std::wstring> SplitWs(const std::wstring& s) {
    std::vector<std::wstring> out;
    std::wstring cur;
    for (wchar_t c : s) {
        if (c == L' ' || c == L'\t' || c == L'\r' || c == L'\n') {
            if (!cur.empty()) { out.push_back(cur); cur.clear(); }
        } else cur.push_back(c);
    }
    if (!cur.empty()) out.push_back(cur);
    return out;
}

std::vector<std::wstring> Split(const std::wstring& s, wchar_t sep) {
    std::vector<std::wstring> out;
    std::wstring cur;
    for (wchar_t c : s) {
        if (c == sep) { out.push_back(cur); cur.clear(); }
        else cur.push_back(c);
    }
    out.push_back(cur);
    return out;
}

bool FileExists(const std::wstring& p) {
    DWORD a = GetFileAttributesW(p.c_str());
    return a != INVALID_FILE_ATTRIBUTES && !(a & FILE_ATTRIBUTE_DIRECTORY);
}

bool DirExists(const std::wstring& p) {
    DWORD a = GetFileAttributesW(p.c_str());
    return a != INVALID_FILE_ATTRIBUTES && (a & FILE_ATTRIBUTE_DIRECTORY);
}

bool ReadFileBytes(const std::wstring& path, std::vector<unsigned char>& out) {
    HANDLE h = CreateFileW(path.c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING, 0, nullptr);
    if (h == INVALID_HANDLE_VALUE) return false;
    LARGE_INTEGER size{};
    if (!GetFileSizeEx(h, &size) || size.QuadPart < 0 || size.QuadPart > (64ll << 20)) {
        CloseHandle(h);
        return false;
    }
    out.resize((size_t)size.QuadPart);
    DWORD read = 0;
    bool ok = out.empty() || (ReadFile(h, out.data(), (DWORD)out.size(), &read, nullptr) && read == out.size());
    CloseHandle(h);
    return ok;
}

bool WriteFileBytes(const std::wstring& path, const void* data, size_t size) {
    HANDLE h = CreateFileW(path.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (h == INVALID_HANDLE_VALUE) return false;
    DWORD written = 0;
    bool ok = size == 0 || (WriteFile(h, data, (DWORD)size, &written, nullptr) && written == size);
    CloseHandle(h);
    return ok;
}

std::string WideToUtf8(const std::wstring& s) {
    if (s.empty()) return {};
    int n = WideCharToMultiByte(CP_UTF8, 0, s.c_str(), (int)s.size(), nullptr, 0, nullptr, nullptr);
    if (n <= 0) return {};
    std::string out((size_t)n, '\0');
    WideCharToMultiByte(CP_UTF8, 0, s.c_str(), (int)s.size(), &out[0], n, nullptr, nullptr);
    return out;
}

std::wstring Utf8ToWide(const std::string& s) {
    if (s.empty()) return {};
    int n = MultiByteToWideChar(CP_UTF8, 0, s.c_str(), (int)s.size(), nullptr, 0);
    if (n <= 0) return {};
    std::wstring out((size_t)n, L'\0');
    MultiByteToWideChar(CP_UTF8, 0, s.c_str(), (int)s.size(), &out[0], n);
    return out;
}

std::wstring ReadTextFileUtf8(const std::wstring& path) {
    std::vector<unsigned char> bytes;
    if (!ReadFileBytes(path, bytes)) return L"";
    if (bytes.size() >= 3 && bytes[0] == 0xEF && bytes[1] == 0xBB && bytes[2] == 0xBF)
        return Utf8ToWide(std::string(bytes.begin() + 3, bytes.end()));
    return Utf8ToWide(std::string(bytes.begin(), bytes.end()));
}

bool WriteTextFileUtf8(const std::wstring& path, const std::wstring& text) {
    std::string utf8 = WideToUtf8(text);
    return WriteFileBytes(path, utf8.data(), utf8.size());
}

std::wstring Win32Text(int code) {
    if (code == 0) return L"";
    wchar_t* msg = nullptr;
    DWORD n = FormatMessageW(FORMAT_MESSAGE_ALLOCATE_BUFFER | FORMAT_MESSAGE_FROM_SYSTEM | FORMAT_MESSAGE_IGNORE_INSERTS,
                             nullptr, (DWORD)code, 0, (LPWSTR)&msg, 0, nullptr);
    std::wstring s = (n && msg) ? std::wstring(msg, n) : L"";
    if (msg) LocalFree(msg);
    while (!s.empty() && (s.back() == L'\r' || s.back() == L'\n' || s.back() == L' ')) s.pop_back();
    return s;
}

std::wstring GuidText(const GUID& g) {
    wchar_t buf[64] = {};
    StringFromGUID2(g, buf, (int)_countof(buf));
    return buf;
}

bool IsAdmin() {
    SID_IDENTIFIER_AUTHORITY nt = SECURITY_NT_AUTHORITY;
    PSID adminGroup = nullptr;
    BOOL isMember = FALSE;
    if (AllocateAndInitializeSid(&nt, 2, SECURITY_BUILTIN_DOMAIN_RID, DOMAIN_ALIAS_RID_ADMINS, 0, 0, 0, 0, 0, 0, &adminGroup)) {
        CheckTokenMembership(nullptr, adminGroup, &isMember);
        FreeSid(adminGroup);
    }
    return isMember != FALSE;
}

int RunElevatedSelf(const std::wstring& args) {
    SHELLEXECUTEINFOW info{};
    info.cbSize = sizeof(info);
    info.fMask = SEE_MASK_NOCLOSEPROCESS | SEE_MASK_FLAG_NO_UI;
    info.lpVerb = L"runas";
    std::wstring exe = ExePath(); // must outlive ShellExecuteExW
    info.lpFile = exe.c_str();
    info.lpParameters = args.empty() ? nullptr : args.c_str();
    info.nShow = SW_HIDE;
    if (!ShellExecuteExW(&info)) {
        int err = (int)GetLastError();
        if (err == ERROR_CANCELLED) return 2;
        return 1;
    }
    if (!info.hProcess) return 0;
    DWORD wait = WaitForSingleObject(info.hProcess, 300000);
    DWORD code = 1;
    if (wait == WAIT_OBJECT_0) GetExitCodeProcess(info.hProcess, &code);
    CloseHandle(info.hProcess);
    return (int)code;
}

std::wstring ExpandEnv(const std::wstring& s) {
    wchar_t buf[4096] = {};
    DWORD n = ExpandEnvironmentStringsW(s.c_str(), buf, (DWORD)_countof(buf));
    if (n == 0 || n > _countof(buf)) return s;
    return buf;
}

std::wstring GetEnv(const wchar_t* name) {
    wchar_t buf[4096] = {};
    DWORD n = GetEnvironmentVariableW(name, buf, (DWORD)_countof(buf));
    if (n == 0 || n >= _countof(buf)) return L"";
    return std::wstring(buf, n);
}

std::wstring LogPath(const std::wstring& file) { return PathJoin(BaseDir(), file); }

void LogLine(const std::wstring& file, const std::wstring& text) {
    std::wstring dir = BaseDir();
    EnsureDir(dir);
    std::wstring path = PathJoin(dir, file);
    WIN32_FILE_ATTRIBUTE_DATA fad{};
    if (GetFileAttributesExW(path.c_str(), GetFileExInfoStandard, &fad)) {
        ULARGE_INTEGER size{};
        size.LowPart = fad.nFileSizeLow;
        size.HighPart = fad.nFileSizeHigh;
        if (size.QuadPart > 256 * 1024) DeleteFileW(path.c_str());
    }
    HANDLE h = CreateFileW(path.c_str(), FILE_APPEND_DATA, FILE_SHARE_READ, nullptr, OPEN_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (h == INVALID_HANDLE_VALUE) return;
    SYSTEMTIME st{};
    GetLocalTime(&st);
    std::wstring line = Format(L"%04d-%02d-%02dT%02d:%02d:%02d  ", st.wYear, st.wMonth, st.wDay, st.wHour, st.wMinute, st.wSecond);
    line += text;
    line += L"\r\n";
    std::string utf8 = WideToUtf8(line);
    DWORD written = 0;
    WriteFile(h, utf8.data(), (DWORD)utf8.size(), &written, nullptr);
    CloseHandle(h);
}

void OpenFolder(const std::wstring& dir) {
    EnsureDir(dir);
    ShellExecuteW(nullptr, L"open", dir.c_str(), nullptr, nullptr, SW_SHOWNORMAL);
}

void ShowErrorBox(const std::wstring& message, const std::wstring& title) {
    MessageBoxW(nullptr, message.c_str(), title.c_str(), MB_ICONERROR | MB_OK | MB_TOPMOST);
}

bool HasConsole() {
    return GetConsoleWindow() != nullptr;
}

void Say(const std::wstring& text) {
    if (!HasConsole()) return;
    std::wstring line = text + L"\r\n";
    std::string utf8 = WideToUtf8(line);
    HANDLE h = GetStdHandle(STD_OUTPUT_HANDLE);
    if (h && h != INVALID_HANDLE_VALUE) {
        DWORD written = 0;
        WriteFile(h, utf8.data(), (DWORD)utf8.size(), &written, nullptr);
    }
}

bool RegReadString(HKEY root, const wchar_t* sub, const wchar_t* name, std::wstring& out) {
    out.clear();
    HKEY key = nullptr;
    if (RegOpenKeyExW(root, sub, 0, KEY_READ, &key) != ERROR_SUCCESS) return false;
    DWORD type = 0, size = 0;
    LONG rc = RegQueryValueExW(key, name, nullptr, &type, nullptr, &size);
    if (rc == ERROR_SUCCESS && (type == REG_SZ || type == REG_EXPAND_SZ || type == REG_MULTI_SZ) && size > 0) {
        std::vector<wchar_t> buf(size / sizeof(wchar_t) + 2, L'\0');
        if (RegQueryValueExW(key, name, nullptr, &type, (LPBYTE)buf.data(), &size) == ERROR_SUCCESS)
            out.assign(buf.data());
    }
    RegCloseKey(key);
    return !out.empty();
}

bool RegWriteString(HKEY root, const wchar_t* sub, const wchar_t* name, const std::wstring& value) {
    HKEY key = nullptr;
    if (RegCreateKeyExW(root, sub, 0, nullptr, 0, KEY_WRITE, nullptr, &key, nullptr) != ERROR_SUCCESS) return false;
    LONG rc = RegSetValueExW(key, name, 0, REG_SZ, (const BYTE*)value.c_str(),
                             (DWORD)((value.size() + 1) * sizeof(wchar_t)));
    RegCloseKey(key);
    return rc == ERROR_SUCCESS;
}

bool RegWriteExpandString(HKEY root, const wchar_t* sub, const wchar_t* name, const std::wstring& value) {
    HKEY key = nullptr;
    if (RegCreateKeyExW(root, sub, 0, nullptr, 0, KEY_WRITE, nullptr, &key, nullptr) != ERROR_SUCCESS) return false;
    LONG rc = RegSetValueExW(key, name, 0, REG_EXPAND_SZ, (const BYTE*)value.c_str(),
                             (DWORD)((value.size() + 1) * sizeof(wchar_t)));
    RegCloseKey(key);
    return rc == ERROR_SUCCESS;
}

bool RegReadDword(HKEY root, const wchar_t* sub, const wchar_t* name, DWORD& out) {
    HKEY key = nullptr;
    if (RegOpenKeyExW(root, sub, 0, KEY_READ, &key) != ERROR_SUCCESS) return false;
    DWORD type = 0, size = sizeof(DWORD), value = 0;
    bool ok = RegQueryValueExW(key, name, nullptr, &type, (LPBYTE)&value, &size) == ERROR_SUCCESS && type == REG_DWORD;
    RegCloseKey(key);
    if (ok) out = value;
    return ok;
}

bool RegWriteDword(HKEY root, const wchar_t* sub, const wchar_t* name, DWORD value) {
    HKEY key = nullptr;
    if (RegCreateKeyExW(root, sub, 0, nullptr, 0, KEY_WRITE, nullptr, &key, nullptr) != ERROR_SUCCESS) return false;
    LONG rc = RegSetValueExW(key, name, 0, REG_DWORD, (const BYTE*)&value, sizeof(value));
    RegCloseKey(key);
    return rc == ERROR_SUCCESS;
}

bool RegDeleteValue(HKEY root, const wchar_t* sub, const wchar_t* name) {
    HKEY key = nullptr;
    if (RegOpenKeyExW(root, sub, 0, KEY_SET_VALUE, &key) != ERROR_SUCCESS) return false;
    LONG rc = RegDeleteValueW(key, name);
    RegCloseKey(key);
    return rc == ERROR_SUCCESS;
}

bool RegDeleteKeyTree(HKEY root, const wchar_t* sub) {
    LONG rc = RegDeleteTreeW(root, sub);
    return rc == ERROR_SUCCESS || rc == ERROR_FILE_NOT_FOUND;
}

bool RegKeyExists(HKEY root, const wchar_t* sub) {
    HKEY key = nullptr;
    if (RegOpenKeyExW(root, sub, 0, KEY_READ, &key) != ERROR_SUCCESS) return false;
    RegCloseKey(key);
    return true;
}

std::vector<std::wstring> RegSubKeys(HKEY root, const wchar_t* sub) {
    std::vector<std::wstring> out;
    HKEY key = nullptr;
    if (RegOpenKeyExW(root, sub, 0, KEY_READ, &key) != ERROR_SUCCESS) return out;
    for (DWORD i = 0;; i++) {
        wchar_t name[512] = {};
        DWORD len = (DWORD)_countof(name);
        LONG rc = RegEnumKeyExW(key, i, name, &len, nullptr, nullptr, nullptr, nullptr);
        if (rc != ERROR_SUCCESS) break;
        out.emplace_back(name, len);
    }
    RegCloseKey(key);
    return out;
}

std::vector<std::wstring> RegValueNames(HKEY root, const wchar_t* sub) {
    std::vector<std::wstring> out;
    HKEY key = nullptr;
    if (RegOpenKeyExW(root, sub, 0, KEY_READ, &key) != ERROR_SUCCESS) return out;
    for (DWORD i = 0;; i++) {
        wchar_t name[512] = {};
        DWORD len = (DWORD)_countof(name);
        LONG rc = RegEnumValueW(key, i, name, &len, nullptr, nullptr, nullptr, nullptr);
        if (rc != ERROR_SUCCESS) break;
        out.emplace_back(name, len);
    }
    RegCloseKey(key);
    return out;
}

bool RegRename(HKEY root, const wchar_t* parent, const std::wstring& oldName, const std::wstring& newName) {
    HKEY key = nullptr;
    if (RegOpenKeyExW(root, parent, 0, KEY_READ | KEY_WRITE, &key) != ERROR_SUCCESS) return false;
    LONG rc = RegRenameKey(key, oldName.c_str(), newName.c_str());
    RegCloseKey(key);
    return rc == ERROR_SUCCESS;
}

static void CopyValues(HKEY source, HKEY dest) {
    for (DWORD i = 0;; i++) {
        wchar_t name[512] = {};
        DWORD len = (DWORD)_countof(name);
        DWORD type = 0, size = 0;
        LONG rc = RegEnumValueW(source, i, name, &len, nullptr, &type, nullptr, &size);
        if (rc != ERROR_SUCCESS) break;
        std::vector<BYTE> data(size + 4, 0);
        if (RegQueryValueExW(source, name, nullptr, &type, data.data(), &size) == ERROR_SUCCESS)
            RegSetValueExW(dest, name, 0, type, data.data(), size);
    }
    for (DWORD i = 0;; i++) {
        wchar_t name[512] = {};
        DWORD len = (DWORD)_countof(name);
        if (RegEnumKeyExW(source, i, name, &len, nullptr, nullptr, nullptr, nullptr) != ERROR_SUCCESS) break;
        HKEY s = nullptr, d = nullptr;
        if (RegOpenKeyExW(source, name, 0, KEY_READ, &s) == ERROR_SUCCESS) {
            if (RegCreateKeyExW(dest, name, 0, nullptr, 0, KEY_WRITE, nullptr, &d, nullptr) == ERROR_SUCCESS) {
                CopyValues(s, d);
                RegCloseKey(d);
            }
            RegCloseKey(s);
        }
    }
}

bool RegCopyTree(HKEY root, const std::wstring& source, const std::wstring& destination) {
    HKEY s = nullptr;
    if (RegOpenKeyExW(root, source.c_str(), 0, KEY_READ, &s) != ERROR_SUCCESS) return false;
    HKEY d = nullptr;
    if (RegCreateKeyExW(root, destination.c_str(), 0, nullptr, 0, KEY_WRITE, nullptr, &d, nullptr) != ERROR_SUCCESS) {
        RegCloseKey(s);
        return false;
    }
    CopyValues(s, d);
    RegCloseKey(d);
    RegCloseKey(s);
    return true;
}

} // namespace swiftres