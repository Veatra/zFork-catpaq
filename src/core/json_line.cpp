#include "core/json_line.h"

#include <cwchar>
#include <cstdlib>

namespace catpaq {

const JsonValue* JsonValue::Find(const wchar_t* key) const {
    if (type != Type::Object || !key) return nullptr;
    for (const auto& kv : obj) {
        if (kv.first == key) return &kv.second;
    }
    return nullptr;
}

std::wstring JsonValue::GetString(const wchar_t* key, const std::wstring& def) const {
    const JsonValue* v = Find(key);
    if (!v || v->type != Type::String) return def;
    return v->str;
}

int64_t JsonValue::GetInt(const wchar_t* key, int64_t def) const {
    const JsonValue* v = Find(key);
    if (!v || v->type != Type::Number) return def;
    if (v->isInteger) return v->integer;
    return (int64_t)v->number;
}

double JsonValue::GetDouble(const wchar_t* key, double def) const {
    const JsonValue* v = Find(key);
    if (!v || v->type != Type::Number) return def;
    return v->number;
}

bool JsonValue::GetBool(const wchar_t* key, bool def) const {
    const JsonValue* v = Find(key);
    if (!v || v->type != Type::Bool) return def;
    return v->boolean;
}

bool JsonValue::IsNull(const wchar_t* key) const {
    const JsonValue* v = Find(key);
    return !v || v->type == Type::Null;
}

namespace {

class Parser {
public:
    explicit Parser(const std::wstring& s) : s_(s) {}

    bool ParseValue(JsonValue& out, int depth = 0) {
        if (depth > 64) return false;
        SkipWs();
        if (pos_ >= s_.size()) return false;
        const wchar_t c = s_[pos_];
        if (c == L'{') return ParseObject(out, depth);
        if (c == L'[') return ParseArray(out, depth);
        if (c == L'"') {
            out = JsonValue();
            out.type = JsonValue::Type::String;
            return ParseString(out.str);
        }
        if (c == L't' && Match(L"true")) {
            out = JsonValue();
            out.type = JsonValue::Type::Bool;
            out.boolean = true;
            return true;
        }
        if (c == L'f' && Match(L"false")) {
            out = JsonValue();
            out.type = JsonValue::Type::Bool;
            out.boolean = false;
            return true;
        }
        if (c == L'n' && Match(L"null")) {
            out = JsonValue();
            out.type = JsonValue::Type::Null;
            return true;
        }
        if (c == L'-' || (c >= L'0' && c <= L'9')) return ParseNumber(out);
        return false;
    }

    void SkipWs() {
        while (pos_ < s_.size()) {
            const wchar_t c = s_[pos_];
            if (c == L' ' || c == L'\t' || c == L'\r' || c == L'\n') ++pos_;
            else break;
        }
    }

    size_t pos_ = 0;

private:
    const std::wstring& s_;

    bool Match(const wchar_t* lit) {
        size_t i = 0;
        while (lit[i]) {
            if (pos_ + i >= s_.size() || s_[pos_ + i] != lit[i]) return false;
            ++i;
        }
        pos_ += i;
        return true;
    }

    bool ParseObject(JsonValue& out, int depth) {
        out = JsonValue();
        out.type = JsonValue::Type::Object;
        ++pos_; // '{'
        SkipWs();
        if (pos_ < s_.size() && s_[pos_] == L'}') { ++pos_; return true; }
        for (;;) {
            SkipWs();
            if (pos_ >= s_.size() || s_[pos_] != L'"') return false;
            std::wstring key;
            if (!ParseString(key)) return false;
            SkipWs();
            if (pos_ >= s_.size() || s_[pos_] != L':') return false;
            ++pos_;
            JsonValue val;
            if (!ParseValue(val, depth + 1)) return false;
            out.obj.emplace_back(std::move(key), std::move(val));
            SkipWs();
            if (pos_ >= s_.size()) return false;
            if (s_[pos_] == L',') { ++pos_; continue; }
            if (s_[pos_] == L'}') { ++pos_; return true; }
            return false;
        }
    }

    bool ParseArray(JsonValue& out, int depth) {
        out = JsonValue();
        out.type = JsonValue::Type::Array;
        ++pos_; // '['
        SkipWs();
        if (pos_ < s_.size() && s_[pos_] == L']') { ++pos_; return true; }
        for (;;) {
            JsonValue val;
            if (!ParseValue(val, depth + 1)) return false;
            out.arr.push_back(std::move(val));
            SkipWs();
            if (pos_ >= s_.size()) return false;
            if (s_[pos_] == L',') { ++pos_; continue; }
            if (s_[pos_] == L']') { ++pos_; return true; }
            return false;
        }
    }

    bool ParseHex4(unsigned& cp) {
        if (pos_ + 4 > s_.size()) return false;
        cp = 0;
        for (int i = 0; i < 4; ++i) {
            const wchar_t c = s_[pos_++];
            cp <<= 4;
            if (c >= L'0' && c <= L'9') cp |= (unsigned)(c - L'0');
            else if (c >= L'a' && c <= L'f') cp |= (unsigned)(c - L'a' + 10);
            else if (c >= L'A' && c <= L'F') cp |= (unsigned)(c - L'A' + 10);
            else return false;
        }
        return true;
    }

    bool ParseString(std::wstring& out) {
        out.clear();
        if (pos_ >= s_.size() || s_[pos_] != L'"') return false;
        ++pos_;
        while (pos_ < s_.size()) {
            wchar_t c = s_[pos_++];
            if (c == L'"') return true;
            if (c != L'\\') {
                out.push_back(c);
                continue;
            }
            if (pos_ >= s_.size()) return false;
            const wchar_t e = s_[pos_++];
            switch (e) {
                case L'"':  out.push_back(L'"'); break;
                case L'\\': out.push_back(L'\\'); break;
                case L'/':  out.push_back(L'/'); break;
                case L'b':  out.push_back(L'\b'); break;
                case L'f':  out.push_back(L'\f'); break;
                case L'n':  out.push_back(L'\n'); break;
                case L'r':  out.push_back(L'\r'); break;
                case L't':  out.push_back(L'\t'); break;
                case L'u': {
                    unsigned cp = 0;
                    if (!ParseHex4(cp)) return false;
                    if (cp >= 0xD800 && cp <= 0xDBFF) {
                        // High surrogate: expect a following \uXXXX low surrogate.
                        if (pos_ + 1 < s_.size() && s_[pos_] == L'\\' && s_[pos_ + 1] == L'u') {
                            const size_t save = pos_;
                            pos_ += 2;
                            unsigned lo = 0;
                            if (ParseHex4(lo) && lo >= 0xDC00 && lo <= 0xDFFF) {
                                const unsigned full = 0x10000 + ((cp - 0xD800) << 10) + (lo - 0xDC00);
                                out.push_back((wchar_t)(0xD800 + ((full - 0x10000) >> 10)));
                                out.push_back((wchar_t)(0xDC00 + ((full - 0x10000) & 0x3FF)));
                                break;
                            }
                            pos_ = save;
                        }
                        out.push_back((wchar_t)0xFFFD);
                    } else if (cp >= 0xDC00 && cp <= 0xDFFF) {
                        out.push_back((wchar_t)0xFFFD);
                    } else {
                        out.push_back((wchar_t)cp);
                    }
                    break;
                }
                default:
                    return false;
            }
        }
        return false;
    }

    bool ParseNumber(JsonValue& out) {
        const size_t start = pos_;
        if (pos_ < s_.size() && s_[pos_] == L'-') ++pos_;
        while (pos_ < s_.size() && s_[pos_] >= L'0' && s_[pos_] <= L'9') ++pos_;
        bool isInt = true;
        if (pos_ < s_.size() && s_[pos_] == L'.') {
            isInt = false;
            ++pos_;
            while (pos_ < s_.size() && s_[pos_] >= L'0' && s_[pos_] <= L'9') ++pos_;
        }
        if (pos_ < s_.size() && (s_[pos_] == L'e' || s_[pos_] == L'E')) {
            isInt = false;
            ++pos_;
            if (pos_ < s_.size() && (s_[pos_] == L'+' || s_[pos_] == L'-')) ++pos_;
            while (pos_ < s_.size() && s_[pos_] >= L'0' && s_[pos_] <= L'9') ++pos_;
        }
        const std::wstring token = s_.substr(start, pos_ - start);
        if (token.empty() || token == L"-") return false;
        out = JsonValue();
        out.type = JsonValue::Type::Number;
        wchar_t* endp = nullptr;
        out.number = wcstod(token.c_str(), &endp);
        if (isInt) {
            wchar_t* iend = nullptr;
            const long long v = wcstoll(token.c_str(), &iend, 10);
            if (iend && *iend == L'\0') {
                out.isInteger = true;
                out.integer = (int64_t)v;
            }
        }
        return endp && *endp == L'\0';
    }
};

} // namespace

bool ParseJsonLine(const std::wstring& line, JsonValue& out) {
    Parser p(line);
    if (!p.ParseValue(out)) return false;
    p.SkipWs();
    return p.pos_ >= line.size();
}

} // namespace catpaq
