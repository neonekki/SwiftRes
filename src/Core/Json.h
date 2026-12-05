#pragma once
#include <string>
#include <vector>
#include <utility>

namespace swiftres {

enum class JsonType { Null, Bool, Number, String, Array, Object };

struct Json {
    JsonType type = JsonType::Null;
    bool boolValue = false;
    double number = 0;
    std::wstring string;
    std::vector<Json> array;
    std::vector<std::pair<std::wstring, Json>> object;

    static Json Null() { return Json(); }
    static Json Bool(bool v);
    static Json Num(double v);
    static Json Str(const std::wstring& v);
    static Json Arr();
    static Json Obj();

    bool IsNull() const { return type == JsonType::Null; }
    bool IsObject() const { return type == JsonType::Object; }
    bool IsArray() const { return type == JsonType::Array; }
    size_t Size() const;
    void Push(const Json& v);
    Json& Set(const std::wstring& key, const Json& v);
    void Remove(const std::wstring& key);
    const Json* Find(const std::wstring& key) const;

    std::wstring GetStr(const std::wstring& key, const std::wstring& def = L"") const;
    bool GetBool(const std::wstring& key, bool def = false) const;
    int GetInt(const std::wstring& key, int def = 0) const;
    double GetNum(const std::wstring& key, double def = 0) const;
};

std::wstring JsonEscape(const std::wstring& s);
std::wstring JsonWrite(const Json& v);
bool JsonParse(const std::wstring& text, Json& out, std::wstring& error);

} // namespace swiftres