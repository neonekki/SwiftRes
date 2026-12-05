#pragma once
#include <windows.h>
#include <string>
#include <vector>
#include <utility>

namespace swiftres {

struct Result {
    int code = 0;
    std::wstring message;
    Result() = default;
    Result(int c, std::wstring m) : code(c), message(std::move(m)) {}
    bool ok() const { return code == 0; }
};

std::wstring BaseDir();
std::wstring ExePath();
std::wstring ExeDir();
std::wstring SysDir();
std::wstring PathJoin(const std::wstring& a, const std::wstring& b);
std::wstring FileName(const std::wstring& path);
bool EnsureDir(const std::wstring& dir);
std::wstring Format(const wchar_t* fmt, ...);
std::wstring ToLower(std::wstring s);
bool EqualsIgnoreCase(const std::wstring& a, const std::wstring& b);
bool StartsWithIgnoreCase(const std::wstring& s, const std::wstring& prefix);
std::wstring Trim(const std::wstring& s);
std::vector<std::wstring> SplitWs(const std::wstring& s);
std::vector<std::wstring> Split(const std::wstring& s, wchar_t sep);
bool FileExists(const std::wstring& p);
bool DirExists(const std::wstring& p);
bool ReadFileBytes(const std::wstring& path, std::vector<unsigned char>& out);
bool WriteFileBytes(const std::wstring& path, const void* data, size_t size);
std::string WideToUtf8(const std::wstring& s);
std::wstring Utf8ToWide(const std::string& s);
std::wstring ReadTextFileUtf8(const std::wstring& path);
bool WriteTextFileUtf8(const std::wstring& path, const std::wstring& text);
std::wstring Win32Text(int code);
std::wstring GuidText(const GUID& g);
bool IsAdmin();
int RunElevatedSelf(const std::wstring& args);
std::wstring ExpandEnv(const std::wstring& s);
std::wstring GetEnv(const wchar_t* name);
void LogLine(const std::wstring& file, const std::wstring& text);
std::wstring LogPath(const std::wstring& file);
void OpenFolder(const std::wstring& dir);
void ShowErrorBox(const std::wstring& message, const std::wstring& title = L"SwiftRes");
bool HasConsole();
void Say(const std::wstring& text);

bool RegReadString(HKEY root, const wchar_t* sub, const wchar_t* name, std::wstring& out);
bool RegWriteString(HKEY root, const wchar_t* sub, const wchar_t* name, const std::wstring& value);
bool RegWriteExpandString(HKEY root, const wchar_t* sub, const wchar_t* name, const std::wstring& value);
bool RegReadDword(HKEY root, const wchar_t* sub, const wchar_t* name, DWORD& out);
bool RegWriteDword(HKEY root, const wchar_t* sub, const wchar_t* name, DWORD value);
bool RegDeleteValue(HKEY root, const wchar_t* sub, const wchar_t* name);
bool RegDeleteKeyTree(HKEY root, const wchar_t* sub);
bool RegKeyExists(HKEY root, const wchar_t* sub);
std::vector<std::wstring> RegSubKeys(HKEY root, const wchar_t* sub);
std::vector<std::wstring> RegValueNames(HKEY root, const wchar_t* sub);
bool RegRename(HKEY root, const wchar_t* parent, const std::wstring& oldName, const std::wstring& newName);
bool RegCopyTree(HKEY root, const std::wstring& source, const std::wstring& destination);

} // namespace swiftres