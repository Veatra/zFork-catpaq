// Minimal, dependency-free JSON reader for zpaqfranz's JSONL protocol.
// Only one JSON value per line (flat objects with numbers, strings, arrays of
// numbers and null), which is all zpaqfranz -json emits.
#pragma once

#include <cstdint>
#include <string>
#include <utility>
#include <vector>

namespace catpaq {

struct JsonValue {
    enum class Type { Null, Bool, Number, String, Array, Object };

    Type type = Type::Null;
    bool boolean = false;
    bool isInteger = false;
    int64_t integer = 0;
    double number = 0.0;
    std::wstring str;
    std::vector<JsonValue> arr;
    std::vector<std::pair<std::wstring, JsonValue>> obj;

    // Object member lookup (nullptr when absent or when this is not an object).
    const JsonValue* Find(const wchar_t* key) const;
    bool Has(const wchar_t* key) const { return Find(key) != nullptr; }
    std::wstring GetString(const wchar_t* key, const std::wstring& def = L"") const;
    int64_t GetInt(const wchar_t* key, int64_t def = 0) const;
    double GetDouble(const wchar_t* key, double def = 0.0) const;
    bool GetBool(const wchar_t* key, bool def = false) const;
    bool IsNull(const wchar_t* key) const;
};

// Parses a single line (leading/trailing whitespace and '\r' allowed).
bool ParseJsonLine(const std::wstring& line, JsonValue& out);

} // namespace catpaq
