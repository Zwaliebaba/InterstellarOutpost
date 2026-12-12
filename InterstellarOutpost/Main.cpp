// Interstellar Outpost: the window, the fixed 60 Hz simulation loop and the render call (Design/MVP-Flight.md §6, §7).
#include "pch.h"

#include "FlightInput.h"
#include "FlightScene.h"
#include "FlightTuning.h"
#include "GraphicsDevice.h"
#include "Keyboard.h"
#include "SpriteRenderer.h"
#include "SwapChain.h"
#include "Window.h"

namespace
{

constexpr wchar_t TITLE[] = L"Interstellar Outpost";

// A frame longer than this, such as after a debugger break or a window drag, is not caught up tick by tick.
constexpr double MAX_FRAME_SECONDS = 0.25;

std::wstring Widen(const std::string& _utf8)
{
  if (_utf8.empty())
  {
    return {};
  }
  const int length = MultiByteToWideChar(CP_UTF8, 0, _utf8.data(), static_cast<int>(_utf8.size()), nullptr, 0);
  std::wstring wide(static_cast<std::size_t>(length), L'\0');
  MultiByteToWideChar(CP_UTF8, 0, _utf8.data(), static_cast<int>(_utf8.size()), wide.data(), length);
  return wide;
}

int Fail(const std::string& _message)
{
  MessageBoxW(nullptr, Widen(_message).c_str(), TITLE, MB_OK | MB_ICONERROR);
  return 1;
}

/// The bake writes to x64\Sprites and the executable lives in x64\<Configuration>, so the sprites are one folder up.
std::filesystem::path SpritesFolder()
{
  std::wstring modulePath(MAX_PATH, L'\0');
  for (;;)
  {
    const DWORD length = GetModuleFileNameW(nullptr, modulePath.data(), static_cast<DWORD>(modulePath.size()));
    if (length < modulePath.size())
    {
      modulePath.resize(length);
      break;
    }
    modulePath.resize(modulePath.size() * 2);
  }
  return std::filesystem::path(modulePath).parent_path().parent_path() / L"Sprites";
}

Game::FlightKeys SampleKeys(const Engine::Keyboard& _keyboard) noexcept
{
  Game::FlightKeys keys;
  keys.up = _keyboard.IsDown('W') || _keyboard.IsDown(VK_UP);
  keys.right = _keyboard.IsDown('D') || _keyboard.IsDown(VK_RIGHT);
  keys.down = _keyboard.IsDown('S') || _keyboard.IsDown(VK_DOWN);
  keys.left = _keyboard.IsDown('A') || _keyboard.IsDown(VK_LEFT);
  return keys;
}

std::int64_t Counter() noexcept
{
  LARGE_INTEGER counter{};
  QueryPerformanceCounter(&counter);
  return counter.QuadPart;
}

int Run(HINSTANCE _instance)
{
  Engine::Keyboard keyboard;
  Engine::Window window;
  if (!window.Create(_instance, {TITLE, Engine::INTERNAL_WIDTH_PIXELS, Engine::INTERNAL_HEIGHT_PIXELS}, keyboard))
  {
    return Fail("The window could not be created.");
  }

  std::string error;
  Engine::GraphicsDevice device;
  if (!device.Create(error))
  {
    return Fail("Interstellar Outpost needs a Direct3D 12 graphics card with feature level 11_0 and Shader Model 6.0.\n\n" + error);
  }
  Engine::SwapChain swapChain;
  if (!swapChain.Create(device, window.Handle(), static_cast<std::uint32_t>(window.ClientWidthPixels()),
                        static_cast<std::uint32_t>(window.ClientHeightPixels()), error))
  {
    return Fail(error);
  }
  Engine::SpriteRenderer renderer;
  if (!renderer.Create(device, Game::SPACE_COLOR_BGRA, error))
  {
    return Fail(error);
  }
  Game::FlightScene scene;
  if (!scene.Load(renderer, SpritesFolder(), error))
  {
    return Fail("The sprites could not be loaded. Build the solution, which bakes them into x64\\Sprites.\n\n" + error);
  }

  LARGE_INTEGER frequency{};
  QueryPerformanceFrequency(&frequency);
  const std::int64_t startCounter = Counter();
  std::int64_t previousCounter = startCounter;
  std::uint64_t previousClockMs = 0;
  double accumulatorSeconds = 0.0;

  while (window.PumpMessages())
  {
    const std::int64_t nowCounter = Counter();
    const double frameSeconds = static_cast<double>(nowCounter - previousCounter) / static_cast<double>(frequency.QuadPart);
    previousCounter = nowCounter;
    const auto clockMs = static_cast<std::uint64_t>((nowCounter - startCounter) * 1000 / frequency.QuadPart);
    const std::uint64_t deltaMs = clockMs - previousClockMs;
    previousClockMs = clockMs;

    if (window.IsMinimized())
    {
      Sleep(16); // nothing to present to; keep the loop from spinning
      continue;
    }
    if (window.ConsumeResized())
    {
      device.WaitForIdle();
      if (!swapChain.Resize(static_cast<std::uint32_t>(window.ClientWidthPixels()), static_cast<std::uint32_t>(window.ClientHeightPixels()),
                            error))
      {
        return Fail(error);
      }
    }

    accumulatorSeconds += std::min(frameSeconds, MAX_FRAME_SECONDS);
    while (accumulatorSeconds >= static_cast<double>(Game::TICK_SECONDS))
    {
      scene.Tick(Game::DirectionFromKeys(SampleKeys(keyboard)));
      accumulatorSeconds -= static_cast<double>(Game::TICK_SECONDS);
    }

    scene.Render(renderer, static_cast<float>(accumulatorSeconds / static_cast<double>(Game::TICK_SECONDS)), deltaMs);
    if (!renderer.RenderFrame(swapChain, error))
    {
      return Fail(error);
    }
  }
  return 0;
}

} // namespace

// The entry point's name is the SDK's (R4), not ours.
// NOLINTNEXTLINE(readability-identifier-naming)
int WINAPI wWinMain(_In_ HINSTANCE _instance, _In_opt_ HINSTANCE, _In_ PWSTR, _In_ int)
{
  // Whole-number scaling needs real pixels: without this, Windows would stretch the image on a scaled display.
  SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
  return Run(_instance);
}
