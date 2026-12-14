// Interstellar Outpost: the window, the fixed 60 Hz loop that runs the server and the client, and the render call
// (Design/MVP-Flight.md §6, §7; ADR-006). For now the server runs in this process and the two talk over QUIC on
// 127.0.0.1 (ADR-019); nothing but this file knows that. The player's profile and the universe are kept in
// %LOCALAPPDATA%\InterstellarOutpost (ADR-022).
#include "pch.h"

#include "Checkpointer.h"
#include "DelayedTransport.h"
#include "DroneRoutes.h"
#include "FlightClient.h"
#include "FlightInput.h"
#include "FlightScene.h"
#include "FlightServer.h"
#include "FlightTuning.h"
#include "GraphicsDevice.h"
#include "Keyboard.h"
#include "MeasureRun.h"
#include "Mouse.h"
#include "Profile.h"
#include "QuicApi.h"
#include "QuicClientTransport.h"
#include "QuicListener.h"
#include "QuicSelfCheck.h"
#include "QuicServerApi.h"
#include "ShotDiagnostics.h"
#include "SpriteRenderer.h"
#include "SwapChain.h"
#include "TickClock.h"
#include "ViewZoom.h"
#include "Window.h"
#include "UniverseRecord.h"
#include "UniverseStore.h"

#include <bcrypt.h>
#include <shellapi.h>
#include <shlobj.h>

#include <array>
#include <cstddef>
#include <cstdio>
#include <iostream>
#include <memory>
#include <optional>
#include <span>
#include <string_view>
#include <system_error>
#include <utility>
#include <vector>

namespace
{

constexpr wchar_t TITLE[] = L"Interstellar Outpost";

// A frame longer than this, such as after a debugger break or a window drag, is not caught up tick by tick.
constexpr double MAX_FRAME_SECONDS = 0.25;

// F8 cycles the one-way delay on both ends of the connection through these, with a fifth of each as jitter
// (Design/MVP-Combat.md §6). Debugging only: QUIC on 127.0.0.1 adds next to none.
constexpr std::array<std::uint64_t, 4> DEBUG_DELAYS_MS = {0, 50, 100, 200};
constexpr std::uint64_t DEBUG_JITTER_DIVISOR = 5;

#if defined(_DEBUG)
// A Debug build tells the debugger how many orders the server has refused, once this many ticks (a minute) and only when the
// count has changed since it last did (ADR-031). A refused order is otherwise silent.
constexpr std::uint32_t DROPPED_ORDERS_LOG_TICKS = 60 * static_cast<std::uint32_t>(Game::TICKS_PER_SECOND);
#endif
constexpr std::uint64_t DELAY_SEED_TO_SERVER = 0x5EED0001u;
constexpr std::uint64_t DELAY_SEED_TO_CLIENT = 0x5EED0002u;

constexpr std::string_view QUIC_CHECK_USAGE = "usage: InterstellarOutpost --quic-check";

// The server's end of one connection, shared with the F8 key, which reaches it through a weak_ptr: the server frees a
// connection once it has closed, and the key must not touch it after that.
class SharedEnd final : public Neuron::Transport
{
public:
  explicit SharedEnd(std::shared_ptr<Neuron::Transport> _inner) noexcept
    : m_inner(std::move(_inner))
  {
  }

  [[nodiscard]] bool Send(std::span<const std::byte> _message) override
  {
    return m_inner->Send(_message);
  }

  [[nodiscard]] bool Receive(std::vector<std::byte>& _outMessage) override
  {
    return m_inner->Receive(_outMessage);
  }

  void Close() noexcept override
  {
    m_inner->Close();
  }

  [[nodiscard]] bool IsOpen() const noexcept override
  {
    return m_inner->IsOpen();
  }

private:
  std::shared_ptr<Neuron::Transport> m_inner;
};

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

/// The full path of this executable.
std::filesystem::path ExecutablePath()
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
  return modulePath;
}

/// A path as UTF-8, for a message.
std::string PathText(const std::filesystem::path& _path)
{
  const std::u8string text = _path.u8string();
  return {reinterpret_cast<const char*>(text.data()), text.size()};
}

/// The folder the saves are kept in, %LOCALAPPDATA%\InterstellarOutpost, made if it is not there yet.
bool SaveFolder(std::filesystem::path& _outFolder, std::string& _outError)
{
  PWSTR localAppData = nullptr;
  const HRESULT found = SHGetKnownFolderPath(FOLDERID_LocalAppData, KF_FLAG_CREATE, nullptr, &localAppData);
  if (FAILED(found))
  {
    CoTaskMemFree(localAppData);
    _outError = "The folder for saved games (%LOCALAPPDATA%) could not be found.";
    return false;
  }
  _outFolder = std::filesystem::path(localAppData) / L"InterstellarOutpost";
  CoTaskMemFree(localAppData);
  std::error_code error;
  std::filesystem::create_directories(_outFolder, error);
  if (error)
  {
    _outError = "The folder for saved games, " + PathText(_outFolder) + ", could not be made: " + error.message();
    return false;
  }
  return true;
}

/// Fills _outBytes from the system's preferred cryptographic random number generator.
bool FillRandom(std::span<std::byte> _outBytes) noexcept
{
  return BCRYPT_SUCCESS(BCryptGenRandom(nullptr, reinterpret_cast<PUCHAR>(_outBytes.data()), static_cast<ULONG>(_outBytes.size()),
                                        BCRYPT_USE_SYSTEM_PREFERRED_RNG));
}

/// The universe _store holds, or nothing on the first run, when there is no file. False, with _outError naming the file, when
/// there is one and it cannot be used: it is left as it is (Design/MVP-Mining.md §0, 14).
bool LoadUniverse(Game::FileUniverseStore& _store, std::optional<Game::UniverseRecord>& _outUniverse, std::string& _outError)
{
  std::vector<std::byte> bytes;
  std::string reason;
  switch (_store.Load(bytes, reason))
  {
  case Game::UniverseLoadOutcome::Empty:
    return true;
  case Game::UniverseLoadOutcome::Loaded:
    if (Game::UniverseRecord universe; Game::DecodeUniverse(bytes, universe, reason))
    {
      _outUniverse = std::move(universe);
      return true;
    }
    break;
  case Game::UniverseLoadOutcome::Failed:
    reason = "it " + reason;
    break;
  }
  _outError = "The saved universe " + PathText(_store.Path()) + " cannot be used: " + reason +
              ".\n\nIt has been left as it is. Deleting it starts a fresh universe.";
  return false;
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

/// Milliseconds on the performance counter, for the delayed transport's release times.
std::uint64_t CounterMs() noexcept
{
  static const std::int64_t FREQUENCY = []
  {
    LARGE_INTEGER frequency{};
    QueryPerformanceFrequency(&frequency);
    return frequency.QuadPart;
  }();
  const std::int64_t counter = Counter();
  return static_cast<std::uint64_t>(counter / FREQUENCY * 1000 + counter % FREQUENCY * 1000 / FREQUENCY);
}

std::wstring TitleWithDelay(std::uint64_t _delayMs)
{
  if (_delayMs == 0)
  {
    return TITLE;
  }
  return std::wstring(TITLE) + L" \u2014 delay " + std::to_wstring(_delayMs) + L" ms \u00B1 " +
         std::to_wstring(_delayMs / DEBUG_JITTER_DIVISOR) + L" ms each way (F8)";
}

int Run(HINSTANCE _instance)
{
  // The saves come first: a profile or a universe that cannot be read stops the game here, before the first frame, and is
  // never overwritten. Neither exists on the first run, which makes the profile and starts a fresh universe.
  std::string error;
  std::filesystem::path saveFolder;
  if (!SaveFolder(saveFolder, error))
  {
    return Fail(error);
  }
  std::array<std::byte, Game::PlayerId::SIZE_BYTES> randomBytes{};
  if (!FillRandom(randomBytes))
  {
    return Fail("The system's random number generator did not answer, so no player id could be made.");
  }
  Game::Profile profile;
  if (!Game::LoadOrCreateProfile(saveFolder / L"Profile.dat", randomBytes, profile, error))
  {
    return Fail(error);
  }
  Game::FileUniverseStore universeStore(saveFolder / L"Universe.dat");
  std::optional<Game::UniverseRecord> savedUniverse;
  if (!LoadUniverse(universeStore, savedUniverse, error))
  {
    return Fail(error);
  }

  Neuron::Keyboard keyboard;
  Neuron::Mouse mouse;
  Neuron::Window window;
  if (!window.Create(_instance,
                     {.title = TITLE,
                      .baseWidthPixels = Neuron::MIN_VIEW_WIDTH_PIXELS,
                      .baseHeightPixels = Neuron::MIN_VIEW_HEIGHT_PIXELS,
                      .startFullscreen = true},
                     keyboard, mouse))
  {
    return Fail("The window could not be created.");
  }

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

  // The server, its listener on 127.0.0.1, and this client's connection to it over QUIC, pinned to the certificate the
  // server made (ADR-019). Each end holds what arrives for the debug delay F8 sets, so prediction and smoothing can be
  // seen at work (ADR-013).
  const std::shared_ptr<Neuron::QuicServerApi> serverApi = Neuron::QuicServerApi::Open(error);
  if (serverApi == nullptr)
  {
    return Fail("The server could not start.\n\n" + error);
  }
  const std::unique_ptr<Neuron::QuicListener> listener = Neuron::QuicListener::Start(serverApi, 0, error);
  if (listener == nullptr)
  {
    return Fail("The server could not start.\n\n" + error);
  }
  Game::FlightServer server;
  for (const auto& route : Game::DRONE_ROUTES)
  {
    server.AddDrone(route);
  }
  if (savedUniverse.has_value())
  {
    server.Restore(*savedUniverse);
  }
  // Every CHECKPOINT_TICKS the universe is copied here and written on the checkpointer's own thread; on the way out, once more.
  Game::Checkpointer checkpointer(universeStore);
  const Game::Checkpointer::Capture captureWorld = [&server] { return server.Capture(); };
  // Every way out from here goes through this, clean or not. What can fail from now on is the client's (its connection, the
  // window, a frame), never the server's universe, so the universe is always written before the game ends.
  const auto finish = [&checkpointer, &server, &universeStore](std::string _exitError)
  {
    if (!checkpointer.Flush(server.Capture()))
    {
      _exitError += (_exitError.empty() ? "" : "\n\n") + std::string("The universe could not be saved to ") +
                    PathText(universeStore.Path()) + ": " + checkpointer.LastError();
    }
    return _exitError.empty() ? 0 : Fail(_exitError);
  };
  const std::span<const std::byte> certificate = serverApi->CertificateDer();
  const std::shared_ptr<Neuron::QuicApi> clientApi = Neuron::QuicApi::Open(error);
  std::unique_ptr<Neuron::QuicClientTransport> connection =
    clientApi == nullptr ? nullptr
                         : Neuron::QuicClientTransport::Connect(clientApi, listener->Port(),
                                                                std::vector<std::byte>(certificate.begin(), certificate.end()), error);
  if (connection == nullptr)
  {
    return finish("The client could not connect to the server.\n\n" + error);
  }
  auto toClient = std::make_unique<Neuron::DelayedTransport>(std::move(connection), CounterMs, DELAY_SEED_TO_CLIENT);
  Neuron::DelayedTransport& clientEnd = *toClient;
  Game::FlightClient client(std::move(toClient));
  if (!client.SendHello(profile.playerId))
  {
    return finish("The connection to the server closed.");
  }
  std::vector<std::weak_ptr<Neuron::DelayedTransport>> serverEnds;
  std::uint64_t serverEndSeed = DELAY_SEED_TO_SERVER;
  std::size_t delayIndex = 0;
  bool delayKeyWasDown = false;
#if defined(_DEBUG)
  std::uint64_t droppedOrdersLogged = 0;
  bool diagnosticsKeyWasDown = false;
  bool reviewKeyWasDown = false;
  std::wstring shownTitle = TITLE;
#endif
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
          !resizeView(renderer, error) || !scene.ResizeHud(renderer, error))
      {
        return finish(error);
      }
    }

    // Connections the listener has accepted join the server between ticks, under the delay F8 has set.
    for (std::unique_ptr<Neuron::Transport> accepted; listener->Accept(accepted);)
    {
      auto serverEnd = std::make_shared<Neuron::DelayedTransport>(std::move(accepted), CounterMs, serverEndSeed++);
      serverEnd->SetDelay(DEBUG_DELAYS_MS[delayIndex], DEBUG_DELAYS_MS[delayIndex] / DEBUG_JITTER_DIVISOR);
      serverEnds.push_back(serverEnd);
      // Every player who joins is a person at a client, so a new one starts the tutorial story (ADR-035) and first arrives where it
      // sees the dark Starbase ahead (ADR-037).
      server.Connect(std::make_unique<SharedEnd>(std::move(serverEnd)), Game::SHIP_START_WORLD, Game::PLAYER_FACTION, true,
                     Game::STORY_ARRIVAL_WORLD);
    }
    std::erase_if(serverEnds, [](const std::weak_ptr<Neuron::DelayedTransport>& _serverEnd) { return _serverEnd.expired(); });

    const bool delayKeyDown = keyboard.IsDown(VK_F8);
    if (delayKeyDown && !delayKeyWasDown)
    {
      delayIndex = (delayIndex + 1) % DEBUG_DELAYS_MS.size();
      const std::uint64_t delayMs = DEBUG_DELAYS_MS[delayIndex];
      for (const std::weak_ptr<Neuron::DelayedTransport>& weakEnd : serverEnds)
      {
        if (const std::shared_ptr<Neuron::DelayedTransport> serverEnd = weakEnd.lock())
        {
          serverEnd->SetDelay(delayMs, delayMs / DEBUG_JITTER_DIVISOR);
        }
      }
      clientEnd.SetDelay(delayMs, delayMs / DEBUG_JITTER_DIVISOR);
      window.SetTitle(TitleWithDelay(delayMs).c_str());
      scene.SetDebugDelay(delayMs, delayMs / DEBUG_JITTER_DIVISOR);
    }
    delayKeyWasDown = delayKeyDown;
#if defined(_DEBUG)
    // F9 shows or hides the shots' diagnostics, in a Debug build only (Design/MVP-Combat.md §6).
    const bool diagnosticsKeyDown = keyboard.IsDown(VK_F9);
    if (diagnosticsKeyDown && !diagnosticsKeyWasDown)
    {
      scene.Diagnostics().Toggle();
    }
    diagnosticsKeyWasDown = diagnosticsKeyDown;
    // F10 steps every station through its states, to see their art (Design/StationStates.md).
    const bool reviewKeyDown = keyboard.IsDown(VK_F10);
    if (reviewKeyDown && !reviewKeyWasDown)
    {
      scene.StepStationStatesForReview();
    }
    reviewKeyWasDown = reviewKeyDown;
#endif

    // The clicks since the last frame, on what the last frame drew: the HUD's first, then selection and orders (ADR-029). The
    // orders go to the server ahead of this frame's commands, and take effect on its next tick.
    for (const Neuron::MouseButton button : {Neuron::MouseButton::Left, Neuron::MouseButton::Right})
    {
      if (mouse.WasPressed(button))
      {
        for (const Game::OrderRequest& order : scene.Click(button, mouse.PressedAtPixels(button), mouse.ShiftAtPress(button)))
        {
          static_cast<void>(client.SendOrder(order)); // a closed connection is found after the ticks, as for commands
        }
      }
    }
    if (const std::optional<Game::StoryRequest> storyRequest = scene.TakeStoryRequest())
    {
      static_cast<void>(client.SendStoryRequest(*storyRequest));
    }
    mouse.EndFrame();

    // Each tick in the order a remote server would see it: the command goes out and the client flies it at once, the
    // server ticks, and whatever snapshots have arrived correct the client. Each command says where the last frame drew the
    // other ships, so the server tests its shots against them there (ADR-033).
    for (int tick = clock.Advance(frameSeconds); tick > 0; --tick)
    {
      Game::ShipCommand command = Game::CommandFromKeys(SampleKeys(keyboard));
      command.viewTick = scene.ViewTick();
      if (client.SendCommand(command))
      {
        scene.Tick(client.UnappliedCommands().back());
      }
      server.Tick();
#if defined(_DEBUG)
      if (server.CurrentTick() % DROPPED_ORDERS_LOG_TICKS == 0 && server.DroppedOrders() != droppedOrdersLogged)
      {
        droppedOrdersLogged = server.DroppedOrders();
        OutputDebugStringA(("Server: " + std::to_string(droppedOrdersLogged) + " orders dropped so far.\n").c_str());
      }
#endif
      checkpointer.Tick(server.CurrentTick(), captureWorld);
      Game::SectorSnapshot snapshot;
      while (client.Receive(snapshot))
      {
        scene.ApplySnapshot(snapshot, client.UnappliedCommands());
      }
    }
    if (!client.IsConnected())
    {
      return finish("The connection to the server closed.");
    }
#if defined(_DEBUG)
    // While F9's diagnostics show: the server's hitboxes, which the client and the server share this process to read, and the
    // own shots' counts beside F8's delay in the title. The ships' hull boxes are where the server would test a shot fired from
    // this frame against them: where the frame draws them, as far back as the server rewinds.
    Game::ShotDiagnostics& diagnostics = scene.Diagnostics();
    std::wstring title = TitleWithDelay(DEBUG_DELAYS_MS[delayIndex]);
    if (diagnostics.Shown())
    {
      Game::ServerHitboxes hitboxes;
      for (const Game::ShotHull& hull : server.DebugShotHulls(scene.ViewTickAt(clock.TickFraction())))
      {
        hitboxes.shipsWorld.push_back(hull.cornersWorld);
      }
      hitboxes.rocks = Game::RockCircles(server.Belt().Rocks(), server.CurrentTick());
      diagnostics.SetServerHitboxes(std::move(hitboxes));
      title += L" \u2014 " + Widen(Game::ShotCountsText(diagnostics.Counts()));
    }
    if (title != shownTitle)
    {
      window.SetTitle(title.c_str());
      shownTitle = std::move(title);
    }
#endif

    zoom.Scroll(window.ConsumeWheelNotches());
    zoom.Update(static_cast<float>(deltaMs) / 1000.0f);
    renderer.SetZoom(zoom.Current());
    scene.SetStockpileOre(client.StockpileOre());
    scene.SetStory(client.Story());
    scene.Render(renderer, clock.TickFraction(), deltaMs);
    if (!renderer.RenderFrame(swapChain, error))
    {
      return finish(error);
    }
  }
  return finish({}); // the window closed
}

/// Points standard output and error at a console when the process was given none, as a GUI-subsystem executable run
/// from a console is: the parent's console if there is one, else a new one. Output the caller redirected is left alone.
void ConnectStandardOutput()
{
  const HANDLE output = GetStdHandle(STD_OUTPUT_HANDLE);
  if (output != nullptr && output != INVALID_HANDLE_VALUE)
  {
    return;
  }
  if (AttachConsole(ATTACH_PARENT_PROCESS) || AllocConsole())
  {
    FILE* stream = nullptr;
    static_cast<void>(freopen_s(&stream, "CONOUT$", "w", stdout));
    static_cast<void>(freopen_s(&stream, "CONOUT$", "w", stderr));
    std::cout.clear();
    std::cerr.clear();
  }
}

/// Runs one of the command-line modes if the command line asks for one, and says whether it did: the headless measurement
/// (`--measure`, ADR-016) or the end-to-end check of the QUIC connection (`--quic-check`, ADR-019). Neither opens a window or
/// creates a graphics device, so this runs before either. Standard output goes where the caller redirected it, or else to
/// the console that started the executable, or to a new one; _outExitCode is the mode's.
bool RunCommandLineMode(int& _outExitCode)
{
  int argumentCount = 0;
  wchar_t** argumentValues = CommandLineToArgvW(GetCommandLineW(), &argumentCount);
  if (argumentValues == nullptr)
  {
    return false;
  }
  // The arguments after the program name. The views are into argumentValues, which lives until the end of the run.
  const std::vector<std::wstring_view> arguments(argumentValues + std::min(argumentCount, 1), argumentValues + argumentCount);
  const bool measuring = std::ranges::find(arguments, std::wstring_view(L"--measure")) != arguments.end();
  const bool checkingQuic = std::ranges::find(arguments, std::wstring_view(L"--quic-check")) != arguments.end();
  if (measuring || checkingQuic)
  {
    ConnectStandardOutput();
    if (measuring && checkingQuic)
    {
      std::cout << Game::MEASURE_USAGE << "\n" << QUIC_CHECK_USAGE << "\n";
      _outExitCode = 64;
    }
    else if (checkingQuic)
    {
      if (arguments.size() == 1)
      {
        _outExitCode = Game::RunQuicSelfCheck(std::cout);
      }
      else
      {
        std::cout << QUIC_CHECK_USAGE << "\n";
        _outExitCode = 64;
      }
    }
    else if (const std::optional<Game::MeasureOptions> options = Game::ParseMeasureArguments(arguments); options.has_value())
    {
      _outExitCode = Game::RunMeasurement(*options, std::cout, ExecutablePath().parent_path() / L"measure.csv");
    }
    else
    {
      std::cout << Game::MEASURE_USAGE << "\n";
      _outExitCode = 64;
    }
    std::cout.flush();
  }
  LocalFree(static_cast<HLOCAL>(argumentValues));
  return measuring || checkingQuic;
}

} // namespace

// The entry point's name is the SDK's (R4), not ours.
// NOLINTNEXTLINE(readability-identifier-naming)
int WINAPI wWinMain(_In_ HINSTANCE _instance, _In_opt_ HINSTANCE, _In_ PWSTR, _In_ int)
{
  int commandLineExitCode = 0;
  if (RunCommandLineMode(commandLineExitCode))
  {
    return commandLineExitCode;
  }
  // Drawing at the display's native resolution needs real pixels: without this, Windows would stretch the image on a
  // scaled display.
  SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
  return Run(_instance);
}
