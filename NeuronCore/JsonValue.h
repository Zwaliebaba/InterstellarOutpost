// A small JSON reader for the sprite sidecars (ADR-001). Hand-written because R14 rules out a library.
#pragma once

#include <cstddef>
#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

namespace Neuron
{

/// One JSON value, with its children owned. Read-only once parsed.
class JsonValue
{
public:
  enum class Kind : std::uint8_t
  {
    Null,
    Bool,
    Number,
    String,
    Array,
    Object
  };

  /// Parses a whole document. On failure, _outError says what and where (as a byte offset).
  [[nodiscard]] static bool Parse(std::string_view _text, JsonValue& _outValue, std::string& _outError);

  [[nodiscard]] Kind GetKind() const noexcept
  {
    return m_kind;
  }
  [[nodiscard]] bool IsNull() const noexcept
  {
    return m_kind == Kind::Null;
  }

  [[nodiscard]] bool AsBool() const noexcept
  {
    return m_bool;
  }
  [[nodiscard]] double AsNumber() const noexcept
  {
    return m_number;
  }
  [[nodiscard]] const std::string& AsString() const noexcept
  {
    return m_string;
  }

  /// The elements of an array, or the values of an object in document order.
  [[nodiscard]] const std::vector<JsonValue>& Items() const noexcept
  {
    return m_items;
  }

  /// An object's member by key, or null when this is not an object or has no such member.
  [[nodiscard]] const JsonValue* Find(std::string_view _key) const noexcept;

  /// An object's member as a whole number that fits in an int. False when it is missing, not a number or not whole.
  [[nodiscard]] bool ReadInt(std::string_view _key, int& _outValue) const noexcept;

  /// An object's member as a string. False when it is missing or not a string.
  [[nodiscard]] bool ReadString(std::string_view _key, std::string& _outValue) const;

private:
  friend class JsonParser;

  Kind m_kind = Kind::Null;
  bool m_bool = false;
  double m_number = 0.0;
  std::string m_string;
  std::vector<JsonValue> m_items;
  std::vector<std::string> m_keys; // parallel to m_items for an object
};

} // namespace Neuron
