// The game's Win32 window: whole-number sizing, F11 borderless fullscreen, key state, the mouse and its wheel.
#pragma once

#include "WindowsHeaders.h"

#include "Keyboard.h"
#include "Mouse.h"

namespace Neuron
{

class Window
{
public:
  struct Desc
  {
    const wchar_t* title = L"";
    int baseWidthPixels = 640;    // the client area is a whole multiple of this
    int baseHeightPixels = 360;   // and of this, and never smaller than either
    bool startFullscreen = false; // borderless on the window's monitor from the first frame; F11 goes back to windowed
  };

  Window() = default;
  ~Window();
  Window(const Window&) = delete;
  Window& operator=(const Window&) = delete;

  /// Opens the window at the largest whole multiple of the base size that fits the primary monitor's work area. Key and mouse
  /// messages are passed to _keyboard and _mouse while the window has the focus.
  [[nodiscard]] bool Create(HINSTANCE _instance, const Desc& _desc, Keyboard& _keyboard, Mouse& _mouse);

  /// Handles every waiting message. False once the window has been closed.
  [[nodiscard]] bool PumpMessages();

  [[nodiscard]] HWND Handle() const noexcept
  {
    return m_handle;
  }
  [[nodiscard]] int ClientWidthPixels() const noexcept
  {
    return m_clientWidthPixels;
  }
  [[nodiscard]] int ClientHeightPixels() const noexcept
  {
    return m_clientHeightPixels;
  }
  [[nodiscard]] bool IsMinimized() const noexcept
  {
    return m_minimized;
  }

  /// True once after each change of client size.
  [[nodiscard]] bool ConsumeResized() noexcept;

  /// How far the mouse wheel turned since the last call, in notches: positive away from the player. A fine-grained wheel
  /// or a touchpad reports fractions of a notch.
  [[nodiscard]] float ConsumeWheelNotches() noexcept;

  void ToggleFullscreen();

  /// Replaces the title in the caption and on the taskbar.
  void SetTitle(const wchar_t* _title) noexcept;

private:
  static LRESULT CALLBACK WindowProc(HWND _handle, UINT _message, WPARAM _wParam, LPARAM _lParam);
  LRESULT HandleMessage(UINT _message, WPARAM _wParam, LPARAM _lParam);

  HWND m_handle = nullptr;
  HINSTANCE m_instance = nullptr;
  Keyboard* m_keyboard = nullptr;
  Mouse* m_mouse = nullptr;
  RECT m_windowedRect{};
  SIZE m_minimumWindowSize{};
  int m_clientWidthPixels = 0;
  int m_clientHeightPixels = 0;
  bool m_fullscreen = false;
  bool m_minimized = false;
  bool m_resized = false;
  int m_wheelDelta = 0; // in WHEEL_DELTA units, 120 to a notch
  bool m_quit = false;
};

} // namespace Neuron
