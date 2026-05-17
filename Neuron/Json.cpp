#include "pch.h"
#include "Json.h"
#include <cmath>
#include <cwchar>
#include <limits>

int JsonValue::AsInt(int fallback) const
{
  if (m_type != JsonType::Number || !std::isfinite(m_number))
    return fallback;

  const long long rounded = std::llround(m_number);
  if (rounded < static_cast<long long>(std::numeric_limits<int>::min()) || rounded > static_cast<long long>(std::numeric_limits<int>::max()))
    return fallback;

  return static_cast<int>(rounded);
}

namespace
{
  const JsonValue& nullValue()
  {
    static const JsonValue s_null;
    return s_null;
  }
}

bool JsonValue::Has(const std::wstring& key) const
{
  return m_type == JsonType::Object && m_object.find(key) != m_object.end();
}

const JsonValue& JsonValue::operator[](const std::wstring& key) const
{
  if (m_type == JsonType::Object)
  {
    auto it = m_object.find(key);
    if (it != m_object.end())
      return it->second;
  }
  return nullValue();
}

const JsonValue& JsonValue::operator[](size_t index) const
{
  if (m_type == JsonType::Array && index < m_array.size())
    return m_array[index];
  return nullValue();
}

std::wstring jsonWiden(const char* pData, size_t size)
{
  std::wstring wide;
  if (pData == nullptr)
    return wide;
  wide.reserve(size);
  for (size_t i = 0; i < size; i++)
    wide.push_back(static_cast<wchar_t>(static_cast<unsigned char>(pData[i])));
  return wide;
}

std::string jsonNarrow(const std::wstring& wide)
{
  std::string narrow;
  narrow.reserve(wide.size());
  for (wchar_t c : wide)
    narrow.push_back(static_cast<char>(c));
  return narrow;
}

namespace
{
  int hexDigit(wchar_t c)
  {
    if (c >= L'0' && c <= L'9')
      return c - L'0';
    if (c >= L'a' && c <= L'f')
      return c - L'a' + 10;
    if (c >= L'A' && c <= L'F')
      return c - L'A' + 10;
    return -1;
  }

  bool isDigit(wchar_t c) { return c >= L'0' && c <= L'9'; }

  std::wstring describeChar(wchar_t c)
  {
    switch (c)
    {
      case L'\n': return L"\\n";
      case L'\r': return L"\\r";
      case L'\t': return L"\\t";
      default:
        break;
    }

    if (c >= 0x20 && c <= 0x7e)
      return std::wstring(1, c);

    wchar_t buffer[16] = {};
    swprintf_s(buffer, L"U+%04X", static_cast<unsigned int>(c));
    return buffer;
  }

  // Hand-written recursive-descent JSON reader.
  class JsonReader
  {
  public:
    JsonReader(const wchar_t* pData, size_t size) : m_cur(pData), m_end(pData + size) {}

    bool ParseDocument(JsonValue& out)
    {
      if (!SkipTrivia())
        return false;
      if (!ParseValue(out, 0))
        return false;
      if (!SkipTrivia())
        return false;
      if (m_cur != m_end)
        return Fail(L"unexpected trailing characters");
      return true;
    }

    const std::wstring& Error() const { return m_error; }

  private:
    static constexpr int kMaxDepth = 256;

    const wchar_t* m_cur;
    const wchar_t* m_end;
    int m_line = 1;
    int m_column = 1;
    std::wstring m_error;

    bool AtEnd() const { return m_cur >= m_end; }
    wchar_t Cur() const { return *m_cur; }

    void Step()
    {
      if (*m_cur == L'\n')
      {
        m_line++;
        m_column = 1;
      }
      else
      {
        m_column++;
      }
      m_cur++;
    }

    bool Fail(const std::wstring& message)
    {
      if (m_error.empty())
        m_error = L"line " + std::to_wstring(m_line) + L", column " + std::to_wstring(m_column) + L": " + message;
      return false;
    }

    bool FailUnexpected(wchar_t c)
    {
      return Fail(L"unexpected character '" + describeChar(c) + L"'");
    }

    // Skip JSON whitespace.
    bool SkipTrivia()
    {
      while (!AtEnd())
      {
        wchar_t c = Cur();
        if (c == L' ' || c == L'\t' || c == L'\r' || c == L'\n')
          Step();
        else
          break;
      }

      return true;
    }

    bool ParseValue(JsonValue& out, int depth)
    {
      if (depth > kMaxDepth)
        return Fail(L"maximum nesting depth exceeded");

      if (!SkipTrivia())
        return false;
      if (AtEnd())
        return Fail(L"unexpected end of input");

      switch (Cur())
      {
        case L'{':
          return ParseObject(out, depth + 1);
        case L'[':
          return ParseArray(out, depth + 1);
        case L'"':
        {
          std::wstring text;
          if (!ParseString(text))
            return false;
          out.SetString(std::move(text));
          return true;
        }
        case L't':
        case L'f':
          return ParseBool(out);
        case L'n':
          return ParseNull(out);
        default:
        {
          wchar_t c = Cur();
          if (c == L'-' || isDigit(c))
            return ParseNumber(out);
          return FailUnexpected(c);
        }
      }
    }

    bool ParseObject(JsonValue& out, int depth)
    {
      out.SetObject();
      Step(); // consume '{'
      if (!SkipTrivia())
        return false;
      if (!AtEnd() && Cur() == L'}')
      {
        Step();
        return true;
      }
      while (true)
      {
        if (!SkipTrivia())
          return false;
        if (AtEnd() || Cur() != L'"')
          return Fail(L"expected string key in object");

        std::wstring key;
        if (!ParseString(key))
          return false;

        if (!SkipTrivia())
          return false;
        if (AtEnd() || Cur() != L':')
          return Fail(L"expected ':' after object key");
        Step(); // consume ':'

        if (!ParseValue(out.AddMember(key), depth))
          return false;

        if (!SkipTrivia())
          return false;
        if (AtEnd())
          return Fail(L"unterminated object");
        if (Cur() == L',')
        {
          Step();
          if (!SkipTrivia())
            return false;
          continue;
        }
        if (Cur() == L'}')
        {
          Step();
          return true;
        }
        return Fail(L"expected ',' or '}' in object");
      }
    }

    bool ParseArray(JsonValue& out, int depth)
    {
      out.SetArray();
      Step(); // consume '['
      if (!SkipTrivia())
        return false;
      if (!AtEnd() && Cur() == L']')
      {
        Step();
        return true;
      }
      while (true)
      {
        if (!ParseValue(out.AppendElement(), depth))
          return false;

        if (!SkipTrivia())
          return false;
        if (AtEnd())
          return Fail(L"unterminated array");
        if (Cur() == L',')
        {
          Step();
          if (!SkipTrivia())
            return false;
          continue;
        }
        if (Cur() == L']')
        {
          Step();
          return true;
        }
        return Fail(L"expected ',' or ']' in array");
      }
    }

    bool ParseString(std::wstring& out)
    {
      out.clear();
      Step(); // consume opening quote
      while (true)
      {
        if (AtEnd())
          return Fail(L"unterminated string");

        wchar_t c = Cur();
        if (c == L'"')
        {
          Step();
          return true;
        }
        if (c == L'\\')
        {
          Step();
          if (AtEnd())
            return Fail(L"unterminated escape sequence");

          switch (Cur())
          {
            case L'"': out.push_back(L'"'); break;
            case L'\\': out.push_back(L'\\'); break;
            case L'/': out.push_back(L'/'); break;
            case L'b': out.push_back(L'\b'); break;
            case L'f': out.push_back(L'\f'); break;
            case L'n': out.push_back(L'\n'); break;
            case L'r': out.push_back(L'\r'); break;
            case L't': out.push_back(L'\t'); break;
            case L'u':
            {
              unsigned int code = 0;
              for (int i = 0; i < 4; i++)
              {
                Step();
                if (AtEnd())
                  return Fail(L"truncated \\u escape");
                int digit = hexDigit(Cur());
                if (digit < 0)
                  return Fail(L"invalid \\u escape");
                code = (code << 4) | static_cast<unsigned int>(digit);
              }
              out.push_back(static_cast<wchar_t>(code));
              break;
            }
            default:
              return Fail(L"invalid escape sequence");
          }
          Step();
          continue;
        }
        if (c < 0x20)
          return Fail(L"control character in string");

        out.push_back(c);
        Step();
      }
    }

    bool ParseNumber(JsonValue& out)
    {
      const wchar_t* start = m_cur;

      if (!AtEnd() && Cur() == L'-')
        Step();

      if (AtEnd())
        return Fail(L"invalid number");

      if (Cur() == L'0')
      {
        Step();
        if (!AtEnd() && isDigit(Cur()))
          return Fail(L"invalid number (leading zeros are not allowed)");
      }
      else if (Cur() >= L'1' && Cur() <= L'9')
      {
        while (!AtEnd() && isDigit(Cur()))
          Step();
      }
      else
      {
        return Fail(L"invalid number");
      }

      if (!AtEnd() && Cur() == L'.')
      {
        Step();
        if (AtEnd() || !isDigit(Cur()))
          return Fail(L"invalid number");
        while (!AtEnd() && isDigit(Cur()))
          Step();
      }

      if (!AtEnd() && (Cur() == L'e' || Cur() == L'E'))
      {
        Step();
        if (!AtEnd() && (Cur() == L'+' || Cur() == L'-'))
          Step();
        if (AtEnd() || !isDigit(Cur()))
          return Fail(L"invalid number");
        while (!AtEnd() && isDigit(Cur()))
          Step();
      }

      std::wstring token(start, m_cur);
      wchar_t* parseEnd = nullptr;
      double value = wcstod(token.c_str(), &parseEnd);
      if (parseEnd != token.c_str() + token.size())
        return Fail(L"invalid number");
      if (!std::isfinite(value))
        return Fail(L"number out of range");

      out.SetNumber(value);
      return true;
    }

    bool ParseBool(JsonValue& out)
    {
      if (MatchLiteral(L"true"))
      {
        out.SetBool(true);
        return true;
      }
      if (MatchLiteral(L"false"))
      {
        out.SetBool(false);
        return true;
      }
      return Fail(L"invalid literal");
    }

    bool ParseNull(JsonValue&)
    {
      if (MatchLiteral(L"null"))
        return true; // the value is left as the default null
      return Fail(L"invalid literal");
    }

    bool MatchLiteral(const wchar_t* literal)
    {
      const wchar_t* p = m_cur;
      for (const wchar_t* l = literal; *l != L'\0'; l++)
      {
        if (p >= m_end || *p != *l)
          return false;
        p++;
      }
      m_cur = p;
      return true;
    }
  };
}

bool jsonParse(const wchar_t* pData, size_t size, JsonValue& outRoot, std::wstring& outError)
{
  outError.clear();

  if (pData == nullptr || size == 0)
  {
    outError = L"empty input";
    return false;
  }

  JsonReader reader(pData, size);
  if (!reader.ParseDocument(outRoot))
  {
    outError = reader.Error();
    if (outError.empty())
      outError = L"parse error";
    return false;
  }

  return true;
}
