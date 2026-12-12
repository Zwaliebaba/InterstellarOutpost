#include "pch.h"

#include "JsonValue.h"

#include <charconv>
#include <cmath>
#include <limits>

namespace Engine
{

/// Recursive descent over RFC 8259 JSON, with a depth limit so a hostile file cannot exhaust the stack.
class JsonParser
{
public:
  explicit JsonParser(std::string_view _text) noexcept
    : m_text(_text)
  {
  }

  bool ParseDocument(JsonValue& _outValue, std::string& _outError)
  {
    SkipWhitespace();
    if (!ParseValue(_outValue, 0))
    {
      _outError = m_error + " at byte " + std::to_string(m_position);
      return false;
    }
    SkipWhitespace();
    if (m_position != m_text.size())
    {
      _outError = "unexpected text after the document at byte " + std::to_string(m_position);
      return false;
    }
    return true;
  }

private:
  static constexpr int MAX_DEPTH = 64;

  bool Fail(const char* _message)
  {
    m_error = _message;
    return false;
  }

  void SkipWhitespace() noexcept
  {
    while (m_position < m_text.size())
    {
      const char c = m_text[m_position];
      if (c != ' ' && c != '\t' && c != '\n' && c != '\r')
      {
        return;
      }
      ++m_position;
    }
  }

  bool Consume(std::string_view _literal) noexcept
  {
    if (m_text.substr(m_position, _literal.size()) != _literal)
    {
      return false;
    }
    m_position += _literal.size();
    return true;
  }

  bool ParseValue(JsonValue& _outValue, int _depth)
  {
    if (_depth > MAX_DEPTH)
    {
      return Fail("nesting is too deep");
    }
    if (m_position >= m_text.size())
    {
      return Fail("unexpected end of the document");
    }
    switch (m_text[m_position])
    {
    case '{':
      return ParseObject(_outValue, _depth);
    case '[':
      return ParseArray(_outValue, _depth);
    case '"':
      _outValue.m_kind = JsonValue::Kind::String;
      return ParseString(_outValue.m_string);
    case 't':
      _outValue.m_kind = JsonValue::Kind::Bool;
      _outValue.m_bool = true;
      return Consume("true") || Fail("bad literal");
    case 'f':
      _outValue.m_kind = JsonValue::Kind::Bool;
      _outValue.m_bool = false;
      return Consume("false") || Fail("bad literal");
    case 'n':
      _outValue.m_kind = JsonValue::Kind::Null;
      return Consume("null") || Fail("bad literal");
    default:
      return ParseNumber(_outValue);
    }
  }

  bool ParseObject(JsonValue& _outValue, int _depth)
  {
    _outValue.m_kind = JsonValue::Kind::Object;
    ++m_position; // {
    SkipWhitespace();
    if (Consume("}"))
    {
      return true;
    }
    while (true)
    {
      SkipWhitespace();
      if (m_position >= m_text.size() || m_text[m_position] != '"')
      {
        return Fail("expected a member name");
      }
      std::string key;
      if (!ParseString(key))
      {
        return false;
      }
      SkipWhitespace();
      if (!Consume(":"))
      {
        return Fail("expected ':'");
      }
      SkipWhitespace();
      JsonValue member;
      if (!ParseValue(member, _depth + 1))
      {
        return false;
      }
      _outValue.m_keys.push_back(std::move(key));
      _outValue.m_items.push_back(std::move(member));
      SkipWhitespace();
      if (Consume("}"))
      {
        return true;
      }
      if (!Consume(","))
      {
        return Fail("expected ',' or '}'");
      }
    }
  }

  bool ParseArray(JsonValue& _outValue, int _depth)
  {
    _outValue.m_kind = JsonValue::Kind::Array;
    ++m_position; // [
    SkipWhitespace();
    if (Consume("]"))
    {
      return true;
    }
    while (true)
    {
      SkipWhitespace();
      JsonValue element;
      if (!ParseValue(element, _depth + 1))
      {
        return false;
      }
      _outValue.m_items.push_back(std::move(element));
      SkipWhitespace();
      if (Consume("]"))
      {
        return true;
      }
      if (!Consume(","))
      {
        return Fail("expected ',' or ']'");
      }
    }
  }

  bool ParseHex4(std::uint32_t& _outCode)
  {
    if (m_text.size() - m_position < 4)
    {
      return Fail("short \\u escape");
    }
    _outCode = 0;
    for (int i = 0; i < 4; ++i)
    {
      const char c = m_text[m_position++];
      std::uint32_t digit = 0;
      if (c >= '0' && c <= '9')
      {
        digit = static_cast<std::uint32_t>(c - '0');
      }
      else if (c >= 'a' && c <= 'f')
      {
        digit = static_cast<std::uint32_t>(c - 'a' + 10);
      }
      else if (c >= 'A' && c <= 'F')
      {
        digit = static_cast<std::uint32_t>(c - 'A' + 10);
      }
      else
      {
        return Fail("bad \\u escape");
      }
      _outCode = (_outCode << 4) | digit;
    }
    return true;
  }

  static void AppendUtf8(std::string& _out, std::uint32_t _codePoint)
  {
    if (_codePoint < 0x80)
    {
      _out += static_cast<char>(_codePoint);
    }
    else if (_codePoint < 0x800)
    {
      _out += static_cast<char>(0xC0 | (_codePoint >> 6));
      _out += static_cast<char>(0x80 | (_codePoint & 0x3F));
    }
    else if (_codePoint < 0x10000)
    {
      _out += static_cast<char>(0xE0 | (_codePoint >> 12));
      _out += static_cast<char>(0x80 | ((_codePoint >> 6) & 0x3F));
      _out += static_cast<char>(0x80 | (_codePoint & 0x3F));
    }
    else
    {
      _out += static_cast<char>(0xF0 | (_codePoint >> 18));
      _out += static_cast<char>(0x80 | ((_codePoint >> 12) & 0x3F));
      _out += static_cast<char>(0x80 | ((_codePoint >> 6) & 0x3F));
      _out += static_cast<char>(0x80 | (_codePoint & 0x3F));
    }
  }

  bool ParseString(std::string& _out)
  {
    ++m_position; // opening quote
    while (m_position < m_text.size())
    {
      const char c = m_text[m_position++];
      if (c == '"')
      {
        return true;
      }
      if (static_cast<unsigned char>(c) < 0x20)
      {
        return Fail("control character in a string");
      }
      if (c != '\\')
      {
        _out += c;
        continue;
      }
      if (m_position >= m_text.size())
      {
        break;
      }
      const char escape = m_text[m_position++];
      switch (escape)
      {
      case '"':
      case '\\':
      case '/':
        _out += escape;
        break;
      case 'b':
        _out += '\b';
        break;
      case 'f':
        _out += '\f';
        break;
      case 'n':
        _out += '\n';
        break;
      case 'r':
        _out += '\r';
        break;
      case 't':
        _out += '\t';
        break;
      case 'u':
      {
        std::uint32_t code = 0;
        if (!ParseHex4(code))
        {
          return false;
        }
        if (code >= 0xD800 && code <= 0xDBFF)
        {
          std::uint32_t low = 0;
          if (!Consume("\\u") || !ParseHex4(low) || low < 0xDC00 || low > 0xDFFF)
          {
            return Fail("unpaired surrogate");
          }
          code = 0x10000 + ((code - 0xD800) << 10) + (low - 0xDC00);
        }
        else if (code >= 0xDC00 && code <= 0xDFFF)
        {
          return Fail("unpaired surrogate");
        }
        AppendUtf8(_out, code);
        break;
      }
      default:
        return Fail("bad escape");
      }
    }
    return Fail("unterminated string");
  }

  bool ParseNumber(JsonValue& _outValue)
  {
    const std::size_t start = m_position;
    if (m_position < m_text.size() && m_text[m_position] == '-')
    {
      ++m_position;
    }
    const auto isDigit = [this]() { return m_position < m_text.size() && m_text[m_position] >= '0' && m_text[m_position] <= '9'; };
    if (!isDigit())
    {
      return Fail("expected a value");
    }
    if (m_text[m_position] == '0')
    {
      ++m_position;
    }
    else
    {
      while (isDigit())
      {
        ++m_position;
      }
    }
    if (m_position < m_text.size() && m_text[m_position] == '.')
    {
      ++m_position;
      if (!isDigit())
      {
        return Fail("expected a digit after '.'");
      }
      while (isDigit())
      {
        ++m_position;
      }
    }
    if (m_position < m_text.size() && (m_text[m_position] == 'e' || m_text[m_position] == 'E'))
    {
      ++m_position;
      if (m_position < m_text.size() && (m_text[m_position] == '+' || m_text[m_position] == '-'))
      {
        ++m_position;
      }
      if (!isDigit())
      {
        return Fail("expected a digit in the exponent");
      }
      while (isDigit())
      {
        ++m_position;
      }
    }
    const char* first = m_text.data() + start;
    const char* last = m_text.data() + m_position;
    double value = 0.0;
    const auto [end, error] = std::from_chars(first, last, value);
    if (error != std::errc{} || end != last)
    {
      return Fail("number out of range");
    }
    _outValue.m_kind = JsonValue::Kind::Number;
    _outValue.m_number = value;
    return true;
  }

  std::string_view m_text;
  std::size_t m_position = 0;
  std::string m_error;
};

bool JsonValue::Parse(std::string_view _text, JsonValue& _outValue, std::string& _outError)
{
  _outValue = JsonValue{};
  JsonParser parser(_text);
  return parser.ParseDocument(_outValue, _outError);
}

const JsonValue* JsonValue::Find(std::string_view _key) const noexcept
{
  if (m_kind != Kind::Object)
  {
    return nullptr;
  }
  for (std::size_t i = 0; i < m_keys.size(); ++i)
  {
    if (m_keys[i] == _key)
    {
      return &m_items[i];
    }
  }
  return nullptr;
}

bool JsonValue::ReadInt(std::string_view _key, int& _outValue) const noexcept
{
  const JsonValue* member = Find(_key);
  if (member == nullptr || member->m_kind != Kind::Number)
  {
    return false;
  }
  const double number = member->m_number;
  if (number != std::floor(number) || number < static_cast<double>(std::numeric_limits<int>::min()) ||
      number > static_cast<double>(std::numeric_limits<int>::max()))
  {
    return false;
  }
  _outValue = static_cast<int>(number);
  return true;
}

bool JsonValue::ReadString(std::string_view _key, std::string& _outValue) const
{
  const JsonValue* member = Find(_key);
  if (member == nullptr || member->m_kind != Kind::String)
  {
    return false;
  }
  _outValue = member->m_string;
  return true;
}

} // namespace Engine
