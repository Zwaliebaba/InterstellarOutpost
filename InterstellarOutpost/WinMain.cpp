#include "pch.h"
#include "WinMain.h"
#include <direct.h>
#include <cstring>
#include "LegacyAudio.h"
#include "config.h"
#include "d3drender.h"
#include "Display.h"
#include "dx6texman.h"
#include "frontend.h"
#include "game.h"
#include "GTime.h"
#include "Init.h"
#include "Levels.h"
#include "lighting.h"
#include "Loop.h"
#include "mixer.h"
#include "multiplay.h"
#include "NetPlayStub.h"
#include "Objects.h"
#include "Renderer.h"    // New unified API
#include "pieMode.h"
#include "pieState.h"    // Still needed for pie_SetSwirlyBoxes
#include "Screen.h"
#include "research.h"
#include "warzoneConfig.h"
#include "Wrappers.h"
#include "pieBlitFunc.h"

// Warzone 2100 . Pumpkin Studios

// Quick Note on defines
//
// covermount		- Single Player Demo
//		noninteract	- incomplete. used with covermount to stop player input
//		multidemo	- used with covermount to make a multiplayer demo.
//

uint32_t gameStatus = GS_TITLE_SCREEN; // Start game in title mode.
uint32_t lastStatus = GS_TITLE_SCREEN;
//flag to indicate when initialisation is complete
bool videoInitialized = false;
bool gameInitialized = false;
bool frontendInitialized = false;
bool reInit = false;
bool bGlideFound = false;
bool bDisableLobby;

int WINAPI WinMain(HINSTANCE hInstance, HINSTANCE hPrevInstance, LPSTR lpCmdLine, int nShowCmd)
{
  // DX12 migration: --renderer=dx12 runs the game with the DirectX 12
  // renderer; screenInitialize then brings up GraphicsCore instead of the
  // DX9 device. See dx12-migration.md.
  if (lpCmdLine && strstr(lpCmdLine, "--renderer=dx12"))
    Renderer::SetRenderMode(Renderer::RenderMode::DX12);

  FRAME_STATUS frameRet;
  bool paused = false; //, firstTime = TRUE;
  bool bVidMem;
  int32_t dispBitDepth;
  GAMECODE loopStatus = {};

  wchar_t filename[MAX_PATH];
  GetModuleFileNameW(nullptr, filename, MAX_PATH);
  auto path = std::wstring(filename);
  path = path.substr(0, path.find_last_of('\\'));

  FileSys::SetHomeDirectory(path);

  war_SetDefaultStates();

  war_SetRendMode(REND_MODE_HAL);

init: //jump here from the end if re_initialising

  loadRenderMode(); //get the registry entry for clRendMode

  bDisableLobby = true;

  // find out if the lobby stuff has been disabled
  if (!bDisableLobby && !lobbyInitialize()) // ajl. Init net stuff. Lobby can modify startup conditions like commandline.
    return -1;

  reInit = false; //just so we dont restart again

  //always start windowed toggle to fullscreen later
  if (war_GetRendMode() == REND_MODE_HAL)
  {
    bVidMem = true;
    dispBitDepth = DISP_HARDBITDEPTH;
  }
  else if (war_GetRendMode() == REND_MODE_REF)
  {
    bVidMem = true;
    dispBitDepth = DISP_HARDBITDEPTH;
  }
  else if (war_GetRendMode() == REND_MODE_RGB)
  {
    bVidMem = false;
    dispBitDepth = DISP_HARDBITDEPTH;
  }
  else
  {
    bVidMem = false;
    dispBitDepth = DISP_BITDEPTH;
  }

  if (!frameInitialize(hInstance, "Warzone 2100", DISP_WIDTH(),DISP_HEIGHT, dispBitDepth, false, bVidMem))
    return -1;

  Renderer::SetFogEnabled(false);
  Renderer::Present(ClearMode::Black);

  if (gameStatus == GS_VIDEO_MODE)
    gameStatus = GS_TITLE_SCREEN;

  Renderer::LoadBackdrop(SCREEN_RANDOMBDROP);
  Renderer::SetFogEnabled(false);
  Renderer::Present(ClearMode::Black);

  if (!systemInitialize())
    return -1;

  //set all the pause states to false
  setAllPauseStates(false);

  bool quit = false;
  while (!quit)
  {
    // Do the game mode specific initialisation.
    switch (gameStatus)
    {
    case GS_TITLE_SCREEN:
      screen_RestartBackDrop();

      if (!frontendInitialize("wrf\\frontend.wrf"))
        goto exit;

      frontendInitialized = true;
      frontendInitVars();
      break;

    case GS_SAVEGAMELOAD:
      screen_RestartBackDrop();
      gameStatus = GS_NORMAL;
      // load up a save game
      if (!loadGameInit(saveGameName,false))
        goto exit;
      screen_StopBackDrop();
      break;
    case GS_NORMAL:
      if (!levLoadData(pLevelName, nullptr, 0))
        goto exit;
      //after data is loaded check the research stats are valid
      if (!checkResearchStats())
      {
        Fatal("Invalid Research Stats");
        goto exit;
      }
      //and check the structure stats are valid
      if (!checkStructureStats())
        Fatal("Invalid Structure Stats");

      //set a flag for the trigger/event system to indicate initialisation is complete
      gameInitialized = true;
      screen_StopBackDrop();
      break;
    case GS_VIDEO_MODE:
      Fatal("Video_mode no longer valid");
      break;

    default: Fatal("Unknown game status on startup!");
    }

    DebugTrace("Entering main loop\n");

    bool Restart = false;

    while (!Restart)
    {
      frameRet = frameUpdate();

      if (frameRet == FRAME_SETFOCUS)
        D3DTestCooperativeLevel(true);
      else
        D3DTestCooperativeLevel(false);

      switch (frameRet)
      {
      case FRAME_KILLFOCUS:
        paused = true;
        gameTimeStop();
        mixer_SaveIngameVols();
        mixer_RestoreWinVols();
        audio_StopAll();
        break;
      case FRAME_SETFOCUS:
        paused = false;
        gameTimeStart();
        if (!dispModeChange())
        {
          quit = true;
          Restart = true;
        }
        dtm_RestoreTextures();
        mixer_SaveWinVols();
        mixer_RestoreIngameVols();
        break;
      case FRAME_QUIT:
        quit = true;
        Restart = true;
        break;
      }

      lastStatus = gameStatus;

      if ((!paused) && (!quit))
      {
        switch (gameStatus)
        {
        case GS_TITLE_SCREEN:
          pie_SetSwirlyBoxes(true);
          switch (titleLoop())
          {
          case TITLECODE_QUITGAME: DebugTrace("TITLECODE_QUITGAME\n");
            Restart = true;
            quit = true;
            break;

          case TITLECODE_SAVEGAMELOAD: DebugTrace("TITLECODE_SAVEGAMELOAD\n");
            gameStatus = GS_SAVEGAMELOAD;
            Restart = true;
            break;
          case TITLECODE_STARTGAME: DebugTrace("TITLECODE_STARTGAME\n");
            gameStatus = GS_NORMAL;
            Restart = true;
            break;

          case TITLECODE_CONTINUE:
            break;

          default: Fatal("Unknown code returned by titleLoop");
          }
          pie_SetSwirlyBoxes(false);
          break;

        case GS_NORMAL:
          loopStatus = gameLoop();
          switch (loopStatus)
          {
          case GAMECODE_QUITGAME: DebugTrace("GAMECODE_QUITGAME\n");
            gameStatus = GS_TITLE_SCREEN;
            Restart = true;
            if (NetPlay.bLobbyLaunched)
              quit = true;
            break;
          case GAMECODE_FASTEXIT: DebugTrace("GAMECODE_FASTEXIT\n");
            Restart = true;
            quit = true;
            break;

          case GAMECODE_LOADGAME: DebugTrace("GAMECODE_LOADGAME\n");
            Restart = true;
            gameStatus = GS_SAVEGAMELOAD;
            break;

          case GAMECODE_NEWLEVEL: DebugTrace("GAMECODE_NEWLEVEL\n");
            // gameStatus is unchanged, just loading additional data
            Restart = true;
            break;

          case GAMECODE_RESTARTGAME: DebugTrace("GAMECODE_RESTARTGAME\n");
            Restart = true;
            break;

          case GAMECODE_CONTINUE:
            break;

          default: Fatal("Unknown code returned by gameLoop");
          }
          break;

        case GS_VIDEO_MODE:
          Fatal("Video_mode no longer valid");

        default: Fatal("Weirdy game status I'm afraid!!");
          break;
        }

        gameTimeUpdate();
      }
    } // End of !Restart loop.

    // Do game mode specific shutdown.	
    switch (lastStatus)
    {
    case GS_TITLE_SCREEN:
      if (!frontendShutdown())
        goto exit;
      frontendInitialized = false;
      break;

    case GS_NORMAL:
      if (loopStatus != GAMECODE_NEWLEVEL)
      {
        initLoadingScreen(true,false); // returning to f.e. do a loader.render not active
        Renderer::EnableFog(false); //dont let the normal loop code set status on
        fogStatus = 0;
        if (loopStatus != GAMECODE_LOADGAME)
          levReleaseAll();
      }
      gameInitialized = false;
      break;

    case GS_VIDEO_MODE: Fatal("Video_mode no longer valid");
      if (videoInitialized)
        videoInitialized = false;
      break;

    default: Fatal("Unknown game status on shutdown!");
      break;
    }
  } // End of !quit loop.

  DebugTrace("Shuting down application\n");

  systemShutdown();

  frameShutDown();

  if (reInit)
    goto init;

  PostQuitMessage(0);

  return 0;

exit: DebugTrace("Shutting down after fail\n");

  systemShutdown();

  frameShutDown();

  PostQuitMessage(1);

  return 1;
}

uint32_t GetGameMode(void) { return gameStatus; }

void SetGameMode(uint32_t status)
{
  ASSERT_TEXT(
    status == GS_TITLE_SCREEN || status == GS_MISSION_SCREEN || status == GS_NORMAL || status == GS_VIDEO_MODE || status == GS_SAVEGAMELOAD,
    "SetGameMode: invalid game mode");

  gameStatus = status;
}
