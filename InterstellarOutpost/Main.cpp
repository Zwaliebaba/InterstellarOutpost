// Interstellar Outpost: the window, the fixed 60 Hz loop that runs the server and the client, and the render call
// (Design/MVP-Flight.md §6, §7; ADR-006). For now the server runs in this process and the two talk through a loopback
// connection; nothing but this file knows that.
#include "pch.h"

#include "DroneRoutes.h"
#include "FlightClient.h"
#include "FlightInput.h"
#include "FlightScene.h"
#include "FlightServer.h"
#include "FlightTuning.h"
#include "GraphicsDevice.h"
#include "Keyboard.h"
#include "LoopbackTransport.h"
#include "SpriteRenderer.h"
#include "SwapChain.h"
#include "TickClock.h"
#include "ViewZoom.h"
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

Game::FlightKeys SampleKeys(const Neuron::Keyboard& _keyboard) noexcept
{
  Game::FlightKeys keys;
  keys.speedUp = _keyboard.IsDown('W') || _keyboard.IsDown(VK_UP);
  keys.slowDown = _keyboard.IsDown('S') || _keyboard.IsDown(VK_DOWN);
  keys.turnLeft = _keyboard.IsDown('A') || _keyboard.IsDown(VK_LEFT);
  keys.turnRight = _keyboard.IsDown('D') || _keyboard.IsDown(VK_RIGHT);
  keys.fire = _keyboard.IsDown(VK_SPACE);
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
  Neuron::Keyboard keyboard;
  Neuron::Window window;
  if (!window.Create(_instance,
                     {.title = TITLE,
                      .baseWidthPixels = Neuron::MIN_VIEW_WIDTH_PIXELS,
                      .baseHeightPixels = Neuron::MIN_VIEW_HEIGHT_PIXELS,
                      .startFullscreen = true},
                     keyboard))
  {
    return Fail("The window could not be created.");
  }

  std::string error;
  Neuron::GraphicsDevice device;
  if (!device.Create(error))
  {
    return Fail("Interstellar Outpost needs a Direct3D 12 graphics card with feature level 11_0 and Shader Model 6.0.\n\n" + error);
  }
  Neuron::SwapChain swapChain;
  if (!swapChain.Create(device, window.Handle(), static_cast<std::uint32_t>(window.ClientWidthPixels()),
                        static_cast<std::uint32_t>(window.ClientHeightPixels()), error))
  {
    return Fail(error);
  }
  // Zoom 1.0 is the standard level; the wheel zooms out to an area the field's size round the ship (Design.md, ADR-009).
  Game::ViewZoom zoom;
  const auto resizeView = [&swapChain, &zoom](Neuron::SpriteRenderer& _renderer, std::string& _outError)
  {
    const Neuron::PixelSize windowPixels{static_cast<int>(swapChain.WidthPixels()), static_cast<int>(swapChain.HeightPixels())};
    zoom.SetFurthest(Game::FieldZoom(windowPixels));
    return _renderer.Resize(windowPixels.widthPixels, windowPixels.heightPixels, zoom.Furthest(), _outError);
  };
  Neuron::SpriteRenderer renderer;
  if (!renderer.Create(device, Game::SPACE_COLOR_BGRA, error) || !resizeView(renderer, error))
  {
    return Fail(error);
  }
  Game::FlightScene scene;
  if (!scene.Load(renderer, SpritesFolder(), error))
  {
    return Fail("The sprites could not be loaded. Build the solution, which bakes them into x64\\Sprites.\n\n" + error);
  }

  // The server, and this client's connection to it. MsQuic replaces the loopback when the server moves out (ADR-006).
  Neuron::LoopbackTransport::Pair connection = Neuron::LoopbackTransport::CreatePair();
  Game::FlightServer server;
  for (const auto& route : Game::DRONE_ROUTES)
  {
    server.AddDrone(route);
  }
  server.Connect(std::move(connection.server));
  Game::FlightClient client(std::move(connection.client));
  Neuron::TickClock clock(static_cast<double>(Game::TICK_SECONDS), MAX_FRAME_SECONDS);

  LARGE_INTEGER frequency{};
  QueryPerformanceFrequency(&frequency);
  const std::int64_t startCounter = Counter();
  std::int64_t previousCounter = startCounter;
  std::uint64_t previousClockMs = 0;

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
                            error) ||
          !resizeView(renderer, error))
      {
        return Fail(error);
      }
    }

    // Each tick in the order a remote server would see it: the command goes out, the server ticks, the snapshot comes
    // back. In one process that costs no latency; across a network the snapshot arrives later and the client still only
    // draws what the server said.
    for (int tick = clock.Advance(frameSeconds); tick > 0; --tick)
    {
      static_cast<void>(client.SendCommand(Game::CommandFromKeys(SampleKeys(keyboard))));
      server.Tick();
      Game::WorldSnapshot snapshot;
      while (client.Receive(snapshot))
      {
        scene.ApplySnapshot(snapshot);
      }
    }
    if (!client.IsConnected())
    {
      return Fail("The connection to the server closed.");
    }

    zoom.Scroll(window.ConsumeWheelNotches());
    zoom.Update(static_cast<float>(deltaMs) / 1000.0f);
    renderer.SetZoom(zoom.Current());
    scene.Render(renderer, clock.TickFraction(), deltaMs);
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
  // Drawing at the display's native resolution needs real pixels: without this, Windows would stretch the image on a
  // scaled display.
  SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
  return Run(_instance);
}
