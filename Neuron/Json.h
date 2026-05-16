#pragma once

#include <map>
#include <string>
#include <vector>

// A minimal JSON document model and reader.
//
// The reader is a small hand-written recursive-descent parser - it does not
// depend on lex/yacc or any external library. It works on wide-character
// data so it pairs directly with FileSys::TextFile. As a convenience for
// hand-edited configuration files it also accepts "//" line comments,
// "/* */" block comments and a trailing comma before a closing ] or }.

enum class JsonType
{
  Null,
  Boolean,
  Number,
  String,
  Array,
  Object,
};

class JsonValue
{
public:
  JsonType Type() const { return m_type; }

  bool IsNull() const { return m_type == JsonType::Null; }
  bool IsBool() const { return m_type == JsonType::Boolean; }
  bool IsNumber() const { return m_type == JsonType::Number; }
  bool IsString() const { return m_type == JsonType::String; }
  bool IsArray() const { return m_type == JsonType::Array; }
  bool IsObject() const { return m_type == JsonType::Object; }

  bool AsBool(bool fallback = false) const { return m_type == JsonType::Boolean ? m_bool : fallback; }
  double AsDouble(double fallback = 0.0) const { return m_type == JsonType::Number ? m_number : fallback; }
  int AsInt(int fallback = 0) const;
  const std::wstring& AsString() const { return m_string; }

  // Object lookup. Returns a shared null value when this is not an object
  // or the key is absent, so chained access stays safe.
  bool Has(const std::wstring& key) const;
  const JsonValue& operator[](const std::wstring& key) const;

  // Array access. Returns a shared null value for out-of-range indices.
  size_t Size() const { return m_array.size(); }
  const JsonValue& operator[](size_t index) const;

  // Builders used by the reader.
  void SetBool(bool v) { m_type = JsonType::Boolean; m_bool = v; }
  void SetNumber(double v) { m_type = JsonType::Number; m_number = v; }
  void SetString(std::wstring v) { m_type = JsonType::String; m_string = std::move(v); }
  void SetArray() { m_type = JsonType::Array; }
  void SetObject() { m_type = JsonType::Object; }
  JsonValue& AppendElement() { return m_array.emplace_back(); }
  JsonValue& AddMember(const std::wstring& key) { return m_object[key]; }

private:
  JsonType m_type = JsonType::Null;
  bool m_bool = false;
  double m_number = 0.0;
  std::wstring m_string;
  std::vector<JsonValue> m_array;
  std::map<std::wstring, JsonValue> m_object;
};

// Parse a JSON document from a wide-character buffer that need not be
// null-terminated. On success fills outRoot and returns true; on failure
// returns false and fills outError with a human-readable message.
bool jsonParse(const wchar_t* pData, size_t size, JsonValue& outRoot, std::wstring& outError);

// Widen a byte buffer to wide characters for jsonParse, and narrow a parsed
// wide string back to bytes. Configuration data is ASCII so the mapping is 1:1.
std::wstring jsonWiden(const char* pData, size_t size);
std::string jsonNarrow(const std::wstring& wide);
