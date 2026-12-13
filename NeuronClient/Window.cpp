#include "pch.h"

#include "Window.h"

namespace Neuron
{

namespace
{

constexpr wchar_t CLASS_NAME[] = L"InterstellarOutpostWindow";
constexpr DWORD WINDOWED_STYLE = WS_OVERLAPPEDWINDOW;
constexpr DWORD FULLSCREEN_STYLE = WS_POPUP;

SIZE WindowSizeForClient(int _clientWidthPixels, int _clientHeightPixels, DWORD _style) noexcept
{
  RECT rect{0, 0, _clientWidthPixels, _clientHeightPixels};
  AdjustWindowRectEx(&rect, _style, FALSE, 0);
  return {rect.right - rect.left, rect.bottom - rect.top};
}

/// The cursor's position a mouse message carries, in client pixels: signed, as it is left of or above the client area while a
/// button is held outside it.
PixelPoint CursorOf(LPARAM _lParam) noexcept
{
  return {static_cast<short>(LOWORD(_lParam)), static_cast<short>(HIWORD(_lParam))};
}

bool ShiftOf(WPARAM _wParam) noexcept
{
  return (_wParam & MK_SHIFT) != 0;
}

} // namespace

Window::~Window()
{
  if (m_handle != nullptr)
  {
    DestroyWindow(m_handle);
  }
  if (m_instance != nullptr)
  {
    UnregisterClassW(CLASS_NAME, m_instance);
  }
}

bool Window::Create(HINSTANCE _instance, const Desc& _desc, Keyboard& _keyboard, Mouse& _mouse)
{
  m_keyboard = &_keyboard;
  m_mouse = &_mouse;

  WNDCLASSEXW windowClass{};
  windowClass.cbSize = sizeof(windowClass);
  windowClass.style = CS_HREDRAW | CS_VREDRAW;
  windowClass.lpfnWndProc = &Window::WindowProc;
  windowClass.hInstance = _instance;
  windowClass.hCursor = LoadCursorW(nullptr, IDC_ARROW);
  windowClass.lpszClassName = CLASS_NAME;
  if (RegisterClassExW(&windowClass) == 0)
  {
    return false;
  }
  m_instance = _instance;

  // The process is per-monitor DPI aware (Main.cpp), so these are physical pixels: no system bitmap stretching, which
  // would blur every pixel of the art.
  RECT workArea{};
  SystemParametersInfoW(SPI_GETWORKAREA, 0, &workArea, 0);
  const int workWidth = workArea.right - workArea.left;
  const int workHeight = workArea.bottom - workArea.top;
  int scale = 1;
  while (true)
  {
    const SIZE next = WindowSizeForClient(_desc.baseWidthPixels * (scale + 1), _desc.baseHeightPixels * (scale + 1), WINDOWED_STYLE);
    if (next.cx > workWidth || next.cy > workHeight)
    {
      break;
    }
    ++scale;
  }
  const SIZE windowSize = WindowSizeForClient(_desc.baseWidthPixels * scale, _desc.baseHeightPixels * scale, WINDOWED_STYLE);
  m_minimumWindowSize = WindowSizeForClient(_desc.baseWidthPixels, _desc.baseHeightPixels, WINDOWED_STYLE);
  const int left = workArea.left + (workWidth - windowSize.cx) / 2;
  const int top = workArea.top + (workHeight - windowSize.cy) / 2;

  m_handle =
    CreateWindowExW(0, CLASS_NAME, _desc.title, WINDOWED_STYLE, left, top, windowSize.cx, windowSize.cy, nullptr, nullptr, _instance, this);
  if (m_handle == nullptr)
  {
    return false;
  }
  // Before the window is shown, so a fullscreen start never flashes the windowed frame first. The windowed rectangle
  // computed above is what F11 returns to.
  if (_desc.startFullscreen)
  {
    ToggleFullscreen();
  }
  ShowWindow(m_handle, SW_SHOW);
  return true;
}

bool Window::PumpMessages()
{
  MSG message{};
  while (PeekMessageW(&message, nullptr, 0, 0, PM_REMOVE))
  {
    if (message.message == WM_QUIT)
    {
      m_quit = true;
    }
    TranslateMessage(&message);
    DispatchMessageW(&message);
  }
  return !m_quit;
}

bool Window::ConsumeResized() noexcept
{
  const bool resized = m_resized;
  m_resized = false;
  return resized;
}

float Window::ConsumeWheelNotches() noexcept
{
  const float notches = static_cast<float>(m_wheelDelta) / static_cast<float>(WHEEL_DELTA);
  m_wheelDelta = 0;
  return notches;
}

void Window::SetTitle(const wchar_t* _title) noexcept
{
  SetWindowTextW(m_handle, _title);
}

void Window::ToggleFullscreen()
{
  // Keep whatever visibility the window has: Create calls this before the window is first shown.
  const LONG_PTR visible = GetWindowLongPtrW(m_handle, GWL_STYLE) & WS_VISIBLE;
  if (!m_fullscreen)
  {
    GetWindowRect(m_handle, &m_windowedRect);
    MONITORINFO monitor{};
    monitor.cbSize = sizeof(monitor);
    GetMonitorInfoW(MonitorFromWindow(m_handle, MONITOR_DEFAULTTONEAREST), &monitor);
    SetWindowLongPtrW(m_handle, GWL_STYLE, static_cast<LONG_PTR>(FULLSCREEN_STYLE) | visible);
    SetWindowPos(m_handle, HWND_TOP, monitor.rcMonitor.left, monitor.rcMonitor.top, monitor.rcMonitor.right - monitor.rcMonitor.left,
                 monitor.rcMonitor.bottom - monitor.rcMonitor.top, SWP_FRAMECHANGED | SWP_NOOWNERZORDER);
    m_fullscreen = true;
  }
  else
  {
    SetWindowLongPtrW(m_handle, GWL_STYLE, static_cast<LONG_PTR>(WINDOWED_STYLE) | visible);
    SetWindowPos(m_handle, nullptr, m_windowedRect.left, m_windowedRect.top, m_windowedRect.right - m_windowedRect.left,
                 m_windowedRect.bottom - m_windowedRect.top, SWP_FRAMECHANGED | SWP_NOOWNERZORDER | SWP_NOZORDER);
    m_fullscreen = false;
  }
}

LRESULT CALLBACK Window::WindowProc(HWND _handle, UINT _message, WPARAM _wParam, LPARAM _lParam)
{
  if (_message == WM_NCCREATE)
  {
    // Win32 hands pointers over as integers (LPARAM, LONG_PTR); the casts below are the API, not a choice.
    const auto* create = reinterpret_cast<const CREATESTRUCTW*>(_lParam); // NOLINT(performance-no-int-to-ptr)
    auto* created = static_cast<Window*>(create->lpCreateParams);
    created->m_handle = _handle;
    SetWindowLongPtrW(_handle, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(created));
  }
  auto* window = reinterpret_cast<Window*>(GetWindowLongPtrW(_handle, GWLP_USERDATA)); // NOLINT(performance-no-int-to-ptr)
  if (window == nullptr)
  {
    return DefWindowProcW(_handle, _message, _wParam, _lParam);
  }
  if (_message == WM_NCDESTROY)
  {
    // The last message: detach, so the destructor does not destroy a window that is already gone.
    SetWindowLongPtrW(_handle, GWLP_USERDATA, 0);
    window->m_handle = nullptr;
    return DefWindowProcW(_handle, _message, _wParam, _lParam);
  }
  return window->HandleMessage(_message, _wParam, _lParam);
}

LRESULT Window::HandleMessage(UINT _message, WPARAM _wParam, LPARAM _lParam)
{
  switch (_message)
  {
  case WM_SIZE:
    m_minimized = _wParam == SIZE_MINIMIZED;
    if (!m_minimized)
    {
      m_clientWidthPixels = LOWORD(_lParam);
      m_clientHeightPixels = HIWORD(_lParam);
      m_resized = true;
    }
    return 0;

  case WM_GETMINMAXINFO:
  {
    auto* limits = reinterpret_cast<MINMAXINFO*>(_lParam); // NOLINT(performance-no-int-to-ptr)
    limits->ptMinTrackSize.x = m_minimumWindowSize.cx;
    limits->ptMinTrackSize.y = m_minimumWindowSize.cy;
    return 0;
  }

  case WM_DPICHANGED:
  {
    const auto* suggested = reinterpret_cast<const RECT*>(_lParam); // NOLINT(performance-no-int-to-ptr)
    SetWindowPos(m_handle, nullptr, suggested->left, suggested->top, suggested->right - suggested->left, suggested->bottom - suggested->top,
                 SWP_NOZORDER | SWP_NOACTIVATE);
    return 0;
  }

  case WM_KEYDOWN:
  case WM_SYSKEYDOWN:
  {
    const bool firstPress = (_lParam & (LPARAM{1} << 30)) == 0;
    if (_wParam == VK_F11 && firstPress)
    {
      ToggleFullscreen();
      return 0;
    }
    if (_wParam == VK_ESCAPE)
    {
      PostMessageW(m_handle, WM_CLOSE, 0, 0);
      return 0;
    }
    if (_wParam < 256)
    {
      m_keyboard->SetKey(static_cast<std::uint8_t>(_wParam), true);
    }
    break; // let DefWindowProc keep Alt+F4 and the system menu
  }

  case WM_KEYUP:
  case WM_SYSKEYUP:
    if (_wParam < 256)
    {
      m_keyboard->SetKey(static_cast<std::uint8_t>(_wParam), false);
    }
    break;

  case WM_MOUSEWHEEL:
    m_wheelDelta += GET_WHEEL_DELTA_WPARAM(_wParam);
    return 0;

  case WM_MOUSEMOVE:
    m_mouse->MoveTo(CursorOf(_lParam), ShiftOf(_wParam));
    return 0;

  // A press counts only while the window has the focus, as keys do; its release always does, so no button sticks down.
  case WM_LBUTTONDOWN:
  case WM_RBUTTONDOWN:
    if (GetFocus() == m_handle)
    {
      m_mouse->Press(_message == WM_LBUTTONDOWN ? MouseButton::Left : MouseButton::Right, CursorOf(_lParam), ShiftOf(_wParam));
    }
    return 0;

  case WM_LBUTTONUP:
  case WM_RBUTTONUP:
    m_mouse->Release(_message == WM_LBUTTONUP ? MouseButton::Left : MouseButton::Right, CursorOf(_lParam), ShiftOf(_wParam));
    return 0;

  case WM_MOUSEACTIVATE:
    // The click that brings the window back to the front only does that: it is not a click in the game.
    if (LOWORD(_lParam) == HTCLIENT)
    {
      return MA_ACTIVATEANDEAT;
    }
    break;

  case WM_KILLFOCUS:
    m_keyboard->ReleaseAll();
    m_mouse->ReleaseAll();
    return 0;

  case WM_ERASEBKGND:
    return 1; // Direct3D paints every pixel; erasing first only flickers

  case WM_DESTROY:
    PostQuitMessage(0);
    return 0;

  default:
    break;
  }
  return DefWindowProcW(m_handle, _message, _wParam, _lParam);
}

} // namespace Neuron
