#include "pch.h"
#include "Json.h"

#include <cmath>
#include <cstdlib>

int JsonValue::AsInt(int fallback) const
{
  if (m_type != JsonType::Number)
    return fallback;
  return static_cast<int>(std::llround(m_number));
}

namespace
{
  const JsonValue& nullValue()
  {
    static const JsonValue s_null;
    return s_null;
  }
}

bool JsonValue::Has(const std::string& key) const
{
  return m_type == JsonType::Object && m_object.find(key) != m_object.end();
}

const JsonValue& JsonValue::operator[](const std::string& key) const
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

namespace
{
  int hexDigit(char c)
  {
    if (c >= '0' && c <= '9')
      return c - '0';
    if (c >= 'a' && c <= 'f')
      return c - 'a' + 10;
    if (c >= 'A' && c <= 'F')
      return c - 'A' + 10;
    return -1;
  }

  void appendUtf8(std::string& out, unsigned int code)
  {
    if (code < 0x80)
    {
      out.push_back(static_cast<char>(code));
    }
    else if (code < 0x800)
    {
      out.push_back(static_cast<char>(0xC0 | (code >> 6)));
      out.push_back(static_cast<char>(0x80 | (code & 0x3F)));
    }
    else
    {
      out.push_back(static_cast<char>(0xE0 | (code >> 12)));
      out.push_back(static_cast<char>(0x80 | ((code >> 6) & 0x3F)));
      out.push_back(static_cast<char>(0x80 | (code & 0x3F)));
    }
  }

  // Hand-written recursive-descent JSON reader.
  class JsonReader
  {
  public:
    JsonReader(const char* pData, size_t size) : m_cur(pData), m_end(pData + size) {}

    bool ParseDocument(JsonValue& out)
    {
      SkipTrivia();
      if (!ParseValue(out))
        return false;
      SkipTrivia();
      if (m_cur != m_end)
        return Fail("unexpected trailing characters");
      return true;
    }

    const std::string& Error() const { return m_error; }

  private:
    const char* m_cur;
    const char* m_end;
    int m_line = 1;
    std::string m_error;

    bool AtEnd() const { return m_cur >= m_end; }
    char Cur() const { return *m_cur; }

    void Step()
    {
      if (*m_cur == '\n')
        m_line++;
      m_cur++;
    }

    bool Fail(const std::string& message)
    {
      if (m_error.empty())
        m_error = "line " + std::to_string(m_line) + ": " + message;
      return false;
    }

    // Skip whitespace, "//" line comments and "/* */" block comments.
    void SkipTrivia()
    {
      while (!AtEnd())
      {
        char c = Cur();
        if (c == ' ' || c == '\t' || c == '\r' || c == '\n')
        {
          Step();
        }
        else if (c == '/' && m_cur + 1 < m_end && m_cur[1] == '/')
        {
          while (!AtEnd() && Cur() != '\n')
            Step();
        }
        else if (c == '/' && m_cur + 1 < m_end && m_cur[1] == '*')
        {
          Step();
          Step();
          while (!AtEnd() && !(Cur() == '*' && m_cur + 1 < m_end && m_cur[1] == '/'))
            Step();
          if (!AtEnd())
          {
            Step();
            Step();
          }
        }
        else
        {
          break;
        }
      }
    }

    bool ParseValue(JsonValue& out)
    {
      SkipTrivia();
      if (AtEnd())
        return Fail("unexpected end of input");

      switch (Cur())
      {
        case '{':
          return ParseObject(out);
        case '[':
          return ParseArray(out);
        case '"':
        {
          std::string text;
          if (!ParseString(text))
            return false;
          out.SetString(std::move(text));
          return true;
        }
        case 't':
        case 'f':
          return ParseBool(out);
        case 'n':
          return ParseNull(out);
        default:
        {
          char c = Cur();
          if (c == '-' || (c >= '0' && c <= '9'))
            return ParseNumber(out);
          return Fail("unexpected character");
        }
      }
    }

    bool ParseObject(JsonValue& out)
    {
      out.SetObject();
      Step(); // consume '{'
      SkipTrivia();
      if (!AtEnd() && Cur() == '}')
      {
        Step();
        return true;
      }
      while (true)
      {
        SkipTrivia();
        if (AtEnd() || Cur() != '"')
          return Fail("expected string key in object");

        std::string key;
        if (!ParseString(key))
          return false;

        SkipTrivia();
        if (AtEnd() || Cur() != ':')
          return Fail("expected ':' after object key");
        Step(); // consume ':'

        if (!ParseValue(out.AddMember(key)))
          return false;

        SkipTrivia();
        if (AtEnd())
          return Fail("unterminated object");
        if (Cur() == ',')
        {
          Step();
          SkipTrivia();
          if (!AtEnd() && Cur() == '}') // tolerate a trailing comma
          {
            Step();
            return true;
          }
          continue;
        }
        if (Cur() == '}')
        {
          Step();
          return true;
        }
        return Fail("expected ',' or '}' in object");
      }
    }

    bool ParseArray(JsonValue& out)
    {
      out.SetArray();
      Step(); // consume '['
      SkipTrivia();
      if (!AtEnd() && Cur() == ']')
      {
        Step();
        return true;
      }
      while (true)
      {
        if (!ParseValue(out.AppendElement()))
          return false;

        SkipTrivia();
        if (AtEnd())
          return Fail("unterminated array");
        if (Cur() == ',')
        {
          Step();
          SkipTrivia();
          if (!AtEnd() && Cur() == ']') // tolerate a trailing comma
          {
            Step();
            return true;
          }
          continue;
        }
        if (Cur() == ']')
        {
          Step();
          return true;
        }
        return Fail("expected ',' or ']' in array");
      }
    }

    bool ParseString(std::string& out)
    {
      out.clear();
      Step(); // consume opening quote
      while (true)
      {
        if (AtEnd())
          return Fail("unterminated string");

        char c = Cur();
        if (c == '"')
        {
          Step();
          return true;
        }
        if (c == '\\')
        {
          Step();
          if (AtEnd())
            return Fail("unterminated escape sequence");

          switch (Cur())
          {
            case '"': out.push_back('"'); break;
            case '\\': out.push_back('\\'); break;
            case '/': out.push_back('/'); break;
            case 'b': out.push_back('\b'); break;
            case 'f': out.push_back('\f'); break;
            case 'n': out.push_back('\n'); break;
            case 'r': out.push_back('\r'); break;
            case 't': out.push_back('\t'); break;
            case 'u':
            {
              unsigned int code = 0;
              for (int i = 0; i < 4; i++)
              {
                Step();
                if (AtEnd())
                  return Fail("truncated \\u escape");
                int digit = hexDigit(Cur());
                if (digit < 0)
                  return Fail("invalid \\u escape");
                code = (code << 4) | static_cast<unsigned int>(digit);
              }
              appendUtf8(out, code);
              break;
            }
            default:
              return Fail("invalid escape sequence");
          }
          Step();
          continue;
        }
        if (static_cast<unsigned char>(c) < 0x20)
          return Fail("control character in string");

        out.push_back(c);
        Step();
      }
    }

    bool ParseNumber(JsonValue& out)
    {
      const char* start = m_cur;
      if (!AtEnd() && Cur() == '-')
        Step();
      while (!AtEnd())
      {
        char c = Cur();
        if ((c >= '0' && c <= '9') || c == '.' || c == 'e' || c == 'E' || c == '+' || c == '-')
          Step();
        else
          break;
      }

      std::string token(start, m_cur);
      if (token.empty() || token == "-")
        return Fail("invalid number");

      char* parseEnd = nullptr;
      double value = strtod(token.c_str(), &parseEnd);
      if (parseEnd != token.c_str() + token.size())
        return Fail("invalid number");

      out.SetNumber(value);
      return true;
    }

    bool ParseBool(JsonValue& out)
    {
      if (MatchLiteral("true"))
      {
        out.SetBool(true);
        return true;
      }
      if (MatchLiteral("false"))
      {
        out.SetBool(false);
        return true;
      }
      return Fail("invalid literal");
    }

    bool ParseNull(JsonValue&)
    {
      if (MatchLiteral("null"))
        return true; // the value is left as the default null
      return Fail("invalid literal");
    }

    bool MatchLiteral(const char* literal)
    {
      const char* p = m_cur;
      for (const char* l = literal; *l != '\0'; l++)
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

bool jsonParse(const char* pData, size_t size, JsonValue& outRoot, std::string& outError)
{
  outError.clear();

  if (pData == nullptr || size == 0)
  {
    outError = "empty input";
    return false;
  }

  JsonReader reader(pData, size);
  if (!reader.ParseDocument(outRoot))
  {
    outError = reader.Error();
    if (outError.empty())
      outError = "parse error";
    return false;
  }

  return true;
}
