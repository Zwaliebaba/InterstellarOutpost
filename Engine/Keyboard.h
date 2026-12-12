// Which keys are held, fed by the window's key messages and read once per simulation tick.
#pragma once

#include <array>
#include <cstdint>

namespace Engine
{

class Keyboard
{
public:
  /// _virtualKey is a Win32 virtual-key code.
  void SetKey(std::uint8_t _virtualKey, bool _down) noexcept
  {
    m_down[_virtualKey] = _down;
  }

  /// Everything up, as when the window loses focus, so no key sticks down while the player is elsewhere.
  void ReleaseAll() noexcept
  {
    m_down.fill(false);
  }

  [[nodiscard]] bool IsDown(std::uint8_t _virtualKey) const noexcept
  {
    return m_down[_virtualKey];
  }

private:
  std::array<bool, 256> m_down{};
};

} // namespace Engine
