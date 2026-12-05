#include "Json.h"
#include "Util.h"
#include <cwchar>
#include <cmath>
#include <cstdlib>

namespace swiftres {

Json Json::Bool(bool v) { Json j; j.type = JsonType::Bool; j.boolValue = v; return j; }
Json Json::Num(double v) { Json j; j.type = JsonType::Number; j.number = v; return j; }
Json Json::Str(const std::wstring& v) { Json j; j.type = JsonType::String; j.string = v; return j; }
Json Json::Arr() { Json j; j.type = JsonType::Array; return j; }
Json Json::Obj() { Json j; j.type = JsonType::Object; return j; }

size_t Json::Size() const {
    if (type == JsonType::Array) return array.size();
    if (type == JsonType::Object) return object.size();
    return 0;
}

void Json::Push(const Json& v) {
    if (type != JsonType::Array) { type = JsonType::Array; array.clear(); }
    array.push_back(v);
}

Json& Json::Set(const std::wstring& key, const Json& v) {
    if (type != JsonType::Object) { type = JsonType::Object; object.clear(); }
    for (auto& kv : object) {
        if (kv.first == key) { kv.second = v; return kv.second; }
    }
    object.emplace_back(key, v);
    return object.back().second;
}

void Json::Remove(const std::wstring& key) {
    for (size_t i = 0; i < object.size(); i++) {
        if (object[i].first == key) { object.erase(object.begin() + i); return; }
    }
}

const Json* Json::Find(const std::wstring& key) const {
    if (type != JsonType::Object) return nullptr;
    for (auto& kv : object) if (kv.first == key) return &kv.second;
    return nullptr;
}

std::wstring Json::GetStr(const std::wstring& key, const std::wstring& def) const {
    const Json* v = Find(key);
    return (v && v->type == JsonType::String) ? v->string : def;
}

bool Json::GetBool(const std::wstring& key, bool def) const {
    const Json* v = Find(key);
    return (v && v->type == JsonType::Bool) ? v->boolValue : def;
}

int Json::GetInt(const std::wstring& key, int def) const {
    const Json* v = Find(key);
    if (!v) return def;
    if (v->type == JsonType::Number) return (int)std::lround(v->number);
    if (v->type == JsonType::String) return _wtoi(v->string.c_str());
    return def;
}

double Json::GetNum(const std::wstring& key, double def) const {
    const Json* v = Find(key);
    if (!v) return def;
    if (v->type == JsonType::Number) return v->number;
    if (v->type == JsonType::String) return _wtof(v->string.c_str());
    return def;
}

std::wstring JsonEscape(const std::wstring& s) {
    std::wstring out;
    out.reserve(s.size() + 8);
    for (wchar_t c : s) {
        switch (c) {
        case L'"': out += L"\\\""; break;
        case L'\\': out += L"\\\\"; break;
        case L'\b': out += L"\\b"; break;
        case L'\f': out += L"\\f"; break;
        case L'\n': out += L"\\n"; break;
        case L'\r': out += L"\\r"; break;
        case L'\t': out += L"\\t"; break;
        default:
            if (c < 0x20) out += Format(L"\\u%04x", (unsigned)c);
            else out += c;
        }
    }
    return out;
}

static void WriteValue(const Json& v, int depth, std::wstring& out) {
    std::wstring pad((size_t)depth * 2, L' ');
    std::wstring pad2((size_t)(depth + 1) * 2, L' ');
    switch (v.type) {
    case JsonType::Null: out += L"null"; break;
    case JsonType::Bool: out += v.boolValue ? L"true" : L"false"; break;
    case JsonType::Number: {
        if (v.number == std::floor(v.number) && std::fabs(v.number) < 1e15)
            out += Format(L"%.0f", v.number);
        else
            out += Format(L"%.6g", v.number);
        break;
    }
    case JsonType::String:
        out += L"\"" + JsonEscape(v.string) + L"\"";
        break;
    case JsonType::Array: {
        if (v.array.empty()) { out += L"[]"; break; }
        out += L"[\n";
        for (size_t i = 0; i < v.array.size(); i++) {
            out += pad2;
            WriteValue(v.array[i], depth + 1, out);
            if (i + 1 < v.array.size()) out += L",";
            out += L"\n";
        }
        out += pad + L"]";
        break;
    }
    case JsonType::Object: {
        if (v.object.empty()) { out += L"{}"; break; }
        out += L"{\n";
        for (size_t i = 0; i < v.object.size(); i++) {
            out += pad2 + L"\"" + JsonEscape(v.object[i].first) + L"\": ";
            WriteValue(v.object[i].second, depth + 1, out);
            if (i + 1 < v.object.size()) out += L",";
            out += L"\n";
        }
        out += pad + L"}";
        break;
    }
    }
}

std::wstring JsonWrite(const Json& v) {
    std::wstring out;
    WriteValue(v, 0, out);
    out += L"\n";
    return out;
}

struct Parser {
    const std::wstring& text;
    size_t pos = 0;
    std::wstring error;

    explicit Parser(const std::wstring& t) : text(t) {}

    void Skip() {
        while (pos < text.size()) {
            wchar_t c = text[pos];
            if (c == L' ' || c == L'\t' || c == L'\r' || c == L'\n') { pos++; continue; }
            break;
        }
    }

    bool Fail(const std::wstring& msg) {
        if (error.empty())
            error = Format(L"%s at offset %d", msg.c_str(), (int)pos);
        return false;
    }

    bool ParseValue(Json& out) {
        Skip();
        if (pos >= text.size()) return Fail(L"unexpected end of input");
        wchar_t c = text[pos];
        if (c == L'{') return ParseObject(out);
        if (c == L'[') return ParseArray(out);
        if (c == L'"') { out.type = JsonType::String; return ParseString(out.string); }
        if (c == L't') return Literal(L"true", Json::Bool(true), out);
        if (c == L'f') return Literal(L"false", Json::Bool(false), out);
        if (c == L'n') return Literal(L"null", Json::Null(), out);
        if (c == L'-' || (c >= L'0' && c <= L'9')) return ParseNumber(out);
        return Fail(L"unexpected character");
    }

    bool Literal(const wchar_t* lit, const Json& value, Json& out) {
        size_t n = wcslen(lit);
        if (text.compare(pos, n, lit) != 0) return Fail(L"invalid literal");
        pos += n;
        out = value;
        return true;
    }

    bool ParseString(std::wstring& out) {
        if (pos >= text.size() || text[pos] != L'"') return Fail(L"expected string");
        pos++;
        out.clear();
        while (pos < text.size()) {
            wchar_t c = text[pos++];
            if (c == L'"') return true;
            if (c == L'\\') {
                if (pos >= text.size()) return Fail(L"bad escape");
                wchar_t e = text[pos++];
                switch (e) {
                case L'"': out += L'"'; break;
                case L'\\': out += L'\\'; break;
                case L'/': out += L'/'; break;
                case L'b': out += L'\b'; break;
                case L'f': out += L'\f'; break;
                case L'n': out += L'\n'; break;
                case L'r': out += L'\r'; break;
                case L't': out += L'\t'; break;
                case L'u': {
                    if (pos + 4 > text.size()) return Fail(L"bad unicode escape");
                    unsigned v = 0;
                    for (int i = 0; i < 4; i++) {
                        wchar_t h = text[pos++];
                        v <<= 4;
                        if (h >= L'0' && h <= L'9') v |= (unsigned)(h - L'0');
                        else if (h >= L'a' && h <= L'f') v |= (unsigned)(h - L'a' + 10);
                        else if (h >= L'A' && h <= L'F') v |= (unsigned)(h - L'A' + 10);
                        else return Fail(L"bad unicode escape");
                    }
                    if (v >= 0xD800 && v <= 0xDBFF && pos + 6 <= text.size() &&
                        text[pos] == L'\\' && text[pos + 1] == L'u') {
                        pos += 2;
                        unsigned lo = 0;
                        for (int i = 0; i < 4; i++) {
                            wchar_t h = text[pos++];
                            lo <<= 4;
                            if (h >= L'0' && h <= L'9') lo |= (unsigned)(h - L'0');
                            else if (h >= L'a' && h <= L'f') lo |= (unsigned)(h - L'a' + 10);
                            else if (h >= L'A' && h <= L'F') lo |= (unsigned)(h - L'A' + 10);
                            else return Fail(L"bad unicode escape");
                        }
                        v = 0x10000 + ((v - 0xD800) << 10) + (lo - 0xDC00);
                        out += (wchar_t)v;
                    } else {
                        out += (wchar_t)v;
                    }
                    break;
                }
                default: return Fail(L"bad escape");
                }
            } else if (c < 0x20) {
                return Fail(L"control character in string");
            } else {
                out += c;
            }
        }
        return Fail(L"unterminated string");
    }

    bool ParseNumber(Json& out) {
        size_t start = pos;
        if (text[pos] == L'-') pos++;
        while (pos < text.size() && text[pos] >= L'0' && text[pos] <= L'9') pos++;
        if (pos < text.size() && text[pos] == L'.') {
            pos++;
            while (pos < text.size() && text[pos] >= L'0' && text[pos] <= L'9') pos++;
        }
        if (pos < text.size() && (text[pos] == L'e' || text[pos] == L'E')) {
            pos++;
            if (pos < text.size() && (text[pos] == L'+' || text[pos] == L'-')) pos++;
            while (pos < text.size() && text[pos] >= L'0' && text[pos] <= L'9') pos++;
        }
        std::wstring numText = text.substr(start, pos - start);
        if (numText.empty() || numText == L"-") return Fail(L"bad number");
        out.type = JsonType::Number;
        out.number = _wtof(numText.c_str());
        return true;
    }

    bool ParseArray(Json& out) {
        pos++;
        out = Json::Arr();
        Skip();
        if (pos < text.size() && text[pos] == L']') { pos++; return true; }
        while (true) {
            Json v;
            if (!ParseValue(v)) return false;
            out.array.push_back(v);
            Skip();
            if (pos >= text.size()) return Fail(L"unterminated array");
            if (text[pos] == L',') { pos++; continue; }
            if (text[pos] == L']') { pos++; return true; }
            return Fail(L"expected ',' or ']'");
        }
    }

    bool ParseObject(Json& out) {
        pos++;
        out = Json::Obj();
        Skip();
        if (pos < text.size() && text[pos] == L'}') { pos++; return true; }
        while (true) {
            Skip();
            std::wstring key;
            if (!ParseString(key)) return false;
            Skip();
            if (pos >= text.size() || text[pos] != L':') return Fail(L"expected ':'");
            pos++;
            Json v;
            if (!ParseValue(v)) return false;
            out.object.emplace_back(key, v);
            Skip();
            if (pos >= text.size()) return Fail(L"unterminated object");
            if (text[pos] == L',') { pos++; continue; }
            if (text[pos] == L'}') { pos++; return true; }
            return Fail(L"expected ',' or '}'");
        }
    }
};

bool JsonParse(const std::wstring& text, Json& out, std::wstring& error) {
    Parser p(text);
    if (!p.ParseValue(out)) { error = p.error; return false; }
    p.Skip();
    if (p.pos != text.size()) { error = L"trailing characters after JSON value"; return false; }
    return true;
}

} // namespace swiftres