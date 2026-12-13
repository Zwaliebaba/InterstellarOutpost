// The mouse: where the cursor is in the window, which buttons went down since the frame last looked, and whether Shift was
// held, fed by the window's mouse messages and read once a frame.
#pragma once

#include "IsoProjection.h"

#include <array>
#include <cstddef>
#include <cstdint>

namespace Neuron
{

/// The buttons the game reads.
enum class MouseButton : std::uint8_t
{
  Left,
  Right
};

inline constexpr std::size_t MOUSE_BUTTON_COUNT = 2;

class Mouse
{
public:
  /// The cursor moved to _cursorWindowPixels, in the client area's pixels from its top-left corner. _shift says whether Shift
  /// is held, as the message reports it.
  void MoveTo(PixelPoint _cursorWindowPixels, bool _shift) noexcept
  {
    m_cursorWindowPixels = _cursorWindowPixels;
    m_shift = _shift;
  }

  /// _button went down with the cursor at _cursorWindowPixels. It counts as pressed until the next EndFrame; a second press
  /// in the same frame takes the place of the first.
  void Press(MouseButton _button, PixelPoint _cursorWindowPixels, bool _shift) noexcept
  {
    MoveTo(_cursorWindowPixels, _shift);
    Button& button = m_buttons[Index(_button)];
    button.down = true;
    button.pressed = true;
    button.pressedAtPixels = _cursorWindowPixels;
    button.shiftAtPress = _shift;
  }

  void Release(MouseButton _button, PixelPoint _cursorWindowPixels, bool _shift) noexcept
  {
    MoveTo(_cursorWindowPixels, _shift);
    m_buttons[Index(_button)].down = false;
  }

  /// Every button up and every press of this frame forgotten, as when the window loses focus: a click elsewhere is not the
  /// game's.
  void ReleaseAll() noexcept
  {
    m_buttons.fill({});
    m_shift = false;
  }

  /// The frame has read this frame's presses: from now on only new ones count.
  void EndFrame() noexcept
  {
    for (Button& button : m_buttons)
    {
      button.pressed = false;
    }
  }

  [[nodiscard]] PixelPoint CursorPixels() const noexcept
  {
    return m_cursorWindowPixels;
  }

  [[nodiscard]] bool IsDown(MouseButton _button) const noexcept
  {
    return m_buttons[Index(_button)].down;
  }

  /// True when _button went down since the last EndFrame.
  [[nodiscard]] bool WasPressed(MouseButton _button) const noexcept
  {
    return m_buttons[Index(_button)].pressed;
  }

  /// Where the cursor was when _button last went down.
  [[nodiscard]] PixelPoint PressedAtPixels(MouseButton _button) const noexcept
  {
    return m_buttons[Index(_button)].pressedAtPixels;
  }

  /// Whether Shift was held when _button last went down.
  [[nodiscard]] bool ShiftAtPress(MouseButton _button) const noexcept
  {
    return m_buttons[Index(_button)].shiftAtPress;
  }

  /// Whether Shift was held at the last mouse message.
  [[nodiscard]] bool ShiftHeld() const noexcept
  {
    return m_shift;
  }

private:
  struct Button
  {
    bool down = false;
    bool pressed = false;
    PixelPoint pressedAtPixels;
    bool shiftAtPress = false;
  };

  [[nodiscard]] static constexpr std::size_t Index(MouseButton _button) noexcept
  {
    return static_cast<std::size_t>(_button);
  }

  std::array<Button, MOUSE_BUTTON_COUNT> m_buttons{};
  PixelPoint m_cursorWindowPixels;
  bool m_shift = false;
};

} // namespace Neuron
