#include "pch.h"
#include "Wrappers.h"
#include "FrontEnd.h"
#include "Multiint.h"
#include "Objects.h"
#include "Screen.h"
#include "LegacyAudio.h"
#include "hci.h"		
#include "intimage.h"
#include "ivisdef.h" 
#include "keyedit.h"
#include "mission.h"
#include "multilimit.h"
#include "multiplay.h"
#include "multistat.h"
#include "NetPlayStub.h"	
#include "pieBlitFunc.h"
#include "pieFunc.h"
#include "pieState.h"
#include "piemode.h"
#include "Renderer.h"  // New unified rendering API
#include "resource.h"
#include "vid.h"

struct STAR
{
  UWORD xPos;
  SDWORD speed;
};

STAR stars[30];	// quick hack for loading stuff

#define LOADBARY	460		// position of load bar.
#define LOADBARY2	470
#define LOAD_BOX_SHADES	6

extern IMAGEFILE* FrontImages;
extern int WFont;
extern BOOL bLoadSaveUp;

static BOOL firstcall;
static UDWORD loadScreenCallNo = 0;
static BOOL bPlayerHasLost = FALSE;
static BOOL bPlayerHasWon = FALSE;
static uint8_t scriptWinLoseVideo = PLAY_NONE;

UDWORD lastTick = 0;

void initStars(void)
{
  for (UDWORD i = 0; i < 20; i++)
  {
    stars[i].xPos = static_cast<UWORD>(rand() % 598);		// scatter them
    stars[i].speed = rand() % 10 + 2;	// always move
  }
}

// //////////////////////////////////////////////////////////////////
// Initialize frontend globals and statics.
//
BOOL frontendInitVars(void)
{
  firstcall = TRUE;
  initStars();

  return TRUE;
}

// ///////////////// /////////////////////////////////////////////////
// Main Front end game loop.
TITLECODE titleLoop(void)
{
  TITLECODE RetCode = TITLECODE_CONTINUE;

  Renderer::BeginFrame();
  Renderer::SetDepthMode(DepthMode::AlwaysWrite);
  Renderer::SetFogEnabled(FALSE);
  screen_RestartBackDrop();

  if (firstcall)
  {
    startTitleMenu();
    titleMode = TITLE;

    firstcall = FALSE;

    Renderer::SetMouseCursor(IntImages, IMAGE_CURSOR_DEFAULT);			// reset cursor (hw)

    frameSetCursorFromRes(IDC_DEFAULT);						// reset cursor	(sw)

    if (NetPlay.bLobbyLaunched)					// lobbies skip title screens & go into the game
    {
      if (NetPlay.bHost)
        ingame.bHostSetup = TRUE;
      else
        ingame.bHostSetup = FALSE;

      if (NetPlay.lpDirectPlay4A)		// make sure lobby is valid.
        changeTitleMode(MULTIOPTION);
      else
        changeTitleMode(QUIT);
    }
    else if (gameSpy.bGameSpy)
    {
      // set host
      if (NetPlay.bHost)
        ingame.bHostSetup = TRUE;
      else
        ingame.bHostSetup = FALSE;
      // set protocol
      // set address
      // if host goto options.
      // if client goto game find.
      if (NetPlay.bHost)
        changeTitleMode(MULTIOPTION);
      else
        changeTitleMode(GAMEFIND);
    }
  }

  switch (titleMode)								// run relevant title screen code.
  {
    case PROTOCOL:
      runConnectionScreen();					// multiplayer connection screen.
      break;
    case MULTIOPTION:
      runMultiOptions();
      break;
    case GAMEFIND:
      runGameFind();
      break;
    case FORCESELECT:
      runForceSelect();
      break;
    case MULTI:
      runMultiPlayerMenu();
      break;
    case MULTILIMIT:
      runLimitScreen();
      break;
    case KEYMAP:
      runKeyMapEditor();
      break;
    case TITLE:
      runTitleMenu();
      break;

    case SINGLE:
      runSinglePlayerMenu();
      break;

    case OPTIONS:
      runOptionsMenu();
      break;

    case GAME:
      runGameOptionsMenu();
      break;

    case GAME2:
      runGameOptions2Menu();
      break;

    case QUIT:
      RetCode = TITLECODE_QUITGAME;
      break;

    case STARTGAME:
    case LOADSAVEGAME:
      initLoadingScreen(TRUE,TRUE);//render active
      if (titleMode == LOADSAVEGAME)
        RetCode = TITLECODE_SAVEGAMELOAD;
      else
        RetCode = TITLECODE_STARTGAME;

      Renderer::EndFrame();
      return RetCode;			// don't flip!
      break;

    case SHOWINTRO:
      Renderer::SetFogEnabled(FALSE);
      Renderer::Present(ClearMode::Black);//flip to clear screen but not here//reshow intro video.
      Renderer::Present(ClearMode::Black);//flip to clear screen but not here
      changeTitleMode(TITLE);
      RetCode = TITLECODE_SHOWINTRO;
      break;

    default: DBERROR(("unknown title screen mode "));
  }

  audio_Update();

  Renderer::EndFrame();
  Renderer::SetFogEnabled(FALSE);
  Renderer::Present(ClearMode::Black);//title loop

  return RetCode;
}

//loadbar update
void loadingScreenCallback(void)
{
  if (GetTickCount() - lastTick < 16)	
    return;

  UDWORD currTick = GetTickCount();
  if ((currTick - lastTick) > 500)
  {
    currTick -= lastTick;
    DebugTrace("loadingScreenCallback: pause {}\n", currTick);
  }
  lastTick = GetTickCount();
  Renderer::BeginFrame();
  DrawBegin();

  Renderer::DrawTransBoxColored(1, 1, 2, 2, 0x00010101, 32);
  /* Draw the black rectangle at the bottom */

  UDWORD topX = 10 + D_W;
  UDWORD topY = 450 + D_H - 1;
  UDWORD botX = 630 + D_W;
  UDWORD botY = 470 + D_H + 1;

  Renderer::DrawTransBoxColored(topX, topY, botX, botY, 0x00010101, 24);

  for (UDWORD i = 1; i < 19; i++)
  {
    if (stars[i].xPos + stars[i].speed >= 598)
      stars[i].xPos = 1;
    else
      stars[i].xPos = static_cast<UWORD>(stars[i].xPos + stars[i].speed);
      Renderer::DrawTransBoxColored(10 + stars[i].xPos + D_W, 450 + i + D_H, 10 + stars[i].xPos + (2 * stars[i].speed) + D_W, 450 + i + 2 + D_H, 0x00ffffff,
                          255);
  }

  DrawEnd();
  Renderer::EndFrame();//force to black
  Renderer::Present(ClearMode::None);//loading callback		// dont clear.
}

// fill buffers with the static screen
void initLoadingScreen(BOOL drawbdrop, BOOL bRenderActive)
{
  if (!drawbdrop)	// fill buffers
  {
    //just init the load bar with the current screen
    // setup the callback....
    Renderer::SetFogEnabled(FALSE);
    Renderer::Present(ClearMode::Black);//init loading
    Renderer::Present(ClearMode::Black);//init loading
    resSetLoadCallback(loadingScreenCallback);
    loadScreenCallNo = 0;
    return;
  }
  if (bRenderActive)
    Renderer::EndFrame();//force to black

  Renderer::ResetBackdrop();

  Renderer::SetFogEnabled(FALSE);
  Renderer::Present(ClearMode::Black);//init loading
  Renderer::Present(ClearMode::Black);//init loading

  // setup the callback....
  resSetLoadCallback(loadingScreenCallback);
  loadScreenCallNo = 0;

  screen_StopBackDrop();

  if (bRenderActive)
    Renderer::BeginFrame();
}

UDWORD lastChange = 0;

// shut down the loading screen
void closeLoadingScreen(void)
{
  resSetLoadCallback(nullptr);
  loadScreenCallNo = 0;
}

////////////////////////////////////////////////////////////////////////////////
////////////////////////////////////////////////////////////////////////////////
// Gameover screen.

BOOL displayGameOver(BOOL bDidit)
{
  if (bDidit)
    setPlayerHasWon(TRUE);	// quit to frontend..
  else
    setPlayerHasLost(TRUE);

  if (bMultiPlayer)
  {
    if (bDidit)
    {
      updateMultiStatsWins();
      multiplayerWinSequence(TRUE);
    }
    else
      updateMultiStatsLoses();
  }
  else
  {
    //clear out any mission widgets - timers etc that may be on the screen
    clearMissionWidgets();
    intAddMissionResult(bDidit, TRUE);
  }

  return TRUE;
}

////////////////////////////////////////////////////////////////////////////////
BOOL testPlayerHasLost(void) { return (bPlayerHasLost); }

void setPlayerHasLost(BOOL val) { bPlayerHasLost = val; }

////////////////////////////////////////////////////////////////////////////////
BOOL testPlayerHasWon(void) { return (bPlayerHasWon); }

void setPlayerHasWon(BOOL val) { bPlayerHasWon = val; }

/*access functions for scriptWinLoseVideo - used to indicate when the script is playing the win/lose video*/
void setScriptWinLoseVideo(uint8_t val) { scriptWinLoseVideo = val; }

uint8_t getScriptWinLoseVideo(void) { return scriptWinLoseVideo; }
