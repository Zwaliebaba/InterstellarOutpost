#include "pch.h"
#include "Wrappers.h"
#include "Display3d.h"
#include "FrameResource.h"
#include "FrontEnd.h"
#include "Input.h"
#include "Multiint.h"
#include "Objects.h"
#include "Screen.h"
#include "audio.h"
#include "config.h"
#include "gtime.h"
#include "hci.h"		// access to widget screen.
#include "intfac.h"
#include "intimage.h"
#include "ivisdef.h" //ivis palette code
#include "keyedit.h"
#include "mission.h"
#include "multilimit.h"
#include "multiplay.h"
#include "multistat.h"
#include "netPlay.h"	// multiplayer 
#include "pieBlitFunc.h"
#include "piePalette.h"
#include "pieState.h"
#include "piemode.h"
#include "resource.h"

#ifdef _WIN32

extern void frontEndCheckCD(tMode tModeNext, CD_INDEX cdIndex);

typedef struct _star
{
  UWORD xPos;
  SDWORD speed;
} STAR;

STAR stars[30];	// quick hack for loading stuff
#endif

#ifdef _WIN32
#define LOADBARY	460		// position of load bar.
#define LOADBARY2	470
#define LOAD_BOX_SHADES	6
#else
#define LOADBARY	(460-16)		// position of load bar.
#define LOADBARY2	(470-16)
#define LOAD_BOX_SHADES	6
#endif

extern IMAGEFILE* FrontImages;
extern int WFont;
extern BOOL bLoadSaveUp;

static BOOL firstcall;
static UDWORD loadScreenCallNo = 0;
static BOOL bPlayerHasLost = FALSE;
static BOOL bPlayerHasWon = FALSE;
static UBYTE scriptWinLoseVideo = PLAY_NONE;

void startCreditsScreen(BOOL bRenderActive);
void runCreditsScreen(void);
UDWORD lastTick = 0;

#ifdef _WIN32
void initStars(void)
{
  for (UDWORD i = 0; i < 20; i++)
  {
    stars[i].xPos = (UWORD)(rand() % 598);		// scatter them
    stars[i].speed = rand() % 10 + 2;	// always move
  }
}
#endif
// //////////////////////////////////////////////////////////////////
// Initialize frontend globals and statics.
//
BOOL frontendInitVars(void)
{
  firstcall = TRUE;
#ifdef _WIN32
  initStars();
#endif

  return TRUE;
}

// //////////////////////////////////////////////////////////////////
// play the intro if first EVER boot.
BOOL playIntroOnInstall(VOID)
{
#ifdef _WIN32
  DWORD result;

  if (!openWarzoneKey())
    return FALSE;

  if (!getWarzoneKeyNumeric("nointro", &result))
  {
    setWarzoneKeyNumeric("nointro", 1);
    closeWarzoneKey();

    frontEndCheckCD(SHOWINTRO, DISC_ONE);
    return TRUE;
  }
  closeWarzoneKey();
  return FALSE;

#else
	return FALSE;
#endif
}

// ///////////////// /////////////////////////////////////////////////
// Main Front end game loop.
TITLECODE titleLoop(void)
{
  TITLECODE RetCode = TITLECODE_CONTINUE;
#ifdef PSX
	StartScene();	// Setup all the primative handling for this frame
#ifdef _DEBUG
	pollhost();
#endif
	iV_SetScaleFlags_PSX(IV_SCALE_POSITION | IV_SCALE_SIZE);
#endif

#ifdef _WIN32
  pie_GlobalRenderBegin();
  pie_SetDepthBufferStatus(DEPTH_CMP_ALWAYS_WRT_ON);
  pie_SetFogStatus(FALSE);
  screen_RestartBackDrop();
#else
	if(GetControllerType(0) == CON_MOUSE) {
		EnableMouseDraw(TRUE);
	}
#endif

  if (firstcall)
  {
#ifndef COVERMOUNT
    if (playIntroOnInstall() == FALSE)
#endif
    {
      startTitleMenu();
      titleMode = TITLE;
    }

    firstcall = FALSE;

    pie_SetMouse(IntImages, IMAGE_CURSOR_DEFAULT);			// reset cursor (hw)

#ifdef _WIN32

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
#endif
  }

  switch (titleMode)								// run relevant title screen code.
  {
#ifdef _WIN32										// MULTIPLAYER screens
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
#endif

    case TITLE:
      runTitleMenu();
      break;

    case SINGLE:
      runSinglePlayerMenu();
      break;

    case TUTORIAL:
      runTutorialMenu();
      break;

#ifdef _WIN32
    //		case GRAPHICS:
    //			runGraphicsOptionsMenu();
    //			break;

    case CREDITS:
      runCreditsScreen();
      break;
#endif
    //		case DEMOMODE:
    //			runDemoMenu();
    //			break;
    //	case VIDEO:
    //			runVideoOptionsMenu();
    //			break;
    case OPTIONS:
      runOptionsMenu();
      break;

    case GAME:
      runGameOptionsMenu();
      break;

#ifdef _WIN32
    case GAME2:
      runGameOptions2Menu();
      break;
#endif

    case QUIT:
      RetCode = TITLECODE_QUITGAME;
      break;

    case STARTGAME:
    case LOADSAVEGAME:
#ifdef _WIN32
      initLoadingScreen(TRUE,TRUE);//render active
#endif
      if (titleMode == LOADSAVEGAME)
        RetCode = TITLECODE_SAVEGAMELOAD;
      else
        RetCode = TITLECODE_STARTGAME;
#ifdef _WIN32
      pie_GlobalRenderEnd(TRUE);//force to black
#endif
      return RetCode;			// don't flip!
      break;

    case SHOWINTRO:
#ifdef PSX		// ffs js
			screenFlip(TRUE);//flip to clear screen but not here//reshow intro video.
	  		screenFlip(TRUE);//flip to clear screen but not here
#else
      pie_SetFogStatus(FALSE);
      pie_ScreenFlip(CLEAR_BLACK);//flip to clear screen but not here//reshow intro video.
      pie_ScreenFlip(CLEAR_BLACK);//flip to clear screen but not here
#endif
      changeTitleMode(TITLE);
      RetCode = TITLECODE_SHOWINTRO;
      break;

    default:
      Fatal("unknown title screen mode ");
  }

  audio_Update();

  pie_GlobalRenderEnd(TRUE);//force to black
  pie_SetFogStatus(FALSE);
  pie_ScreenFlip(CLEAR_BLACK);//title loop

  if ((keyDown(KEY_LALT) || keyDown(KEY_RALT)) &&	/* Check for toggling display mode */
    keyPressed(KEY_RETURN))
    screenToggleMode();
  return RetCode;
}

//loadbar update
void loadingScreenCallback(void)
{
  if (GetTickCount() - lastTick < 16)	// cos 1000/60Hz gives roughly 16...:-)
    return;

  UDWORD currTick = GetTickCount();
  if (currTick - lastTick > 500)
  {
    currTick -= lastTick;
    DebugTrace("loadingScreenCallback: pause %d\n", currTick);
  }
  lastTick = GetTickCount();
  pie_GlobalRenderBegin();
  DrawBegin();
  if (pie_GetRenderEngine() == ENGINE_D3D)
    pie_UniTransBoxFill(1, 1, 2, 2, 0x00010101, 32);
  /* Draw the black rectangle at the bottom */

  UDWORD topX = 10 + D_W;
  UDWORD topY = 450 + D_H - 1;
  UDWORD botX = 630 + D_W;
  UDWORD botY = 470 + D_H + 1;

    pie_UniTransBoxFill(topX, topY, botX, botY, 0x00010101, 24);

  for (UDWORD i = 1; i < 19; i++)
  {
    if (stars[i].xPos + stars[i].speed >= 598)
      stars[i].xPos = 1;
    else
      stars[i].xPos = (UWORD)(stars[i].xPos + stars[i].speed);
      pie_UniTransBoxFill(10 + stars[i].xPos + D_W, 450 + i + D_H, 10 + stars[i].xPos + 2 * stars[i].speed + D_W,
                          450 + i + 2 + D_H, 0x00ffffff, 255);
  }

  DrawEnd();
  pie_GlobalRenderEnd(TRUE);//force to black
  pie_ScreenFlip(CLEAR_OFF_AND_NO_BUFFER_DOWNLOAD);//loading callback		// dont clear.
}

// fill buffers with the static screen
void initLoadingScreen(const BOOL drawbdrop, const BOOL bRenderActive)
{
  if (!drawbdrop)	// fill buffers
  {
    //just init the load bar with the current screen
    // setup the callback....
    pie_SetFogStatus(FALSE);
    pie_ScreenFlip(CLEAR_BLACK);//init loading
    pie_ScreenFlip(CLEAR_BLACK);//init loading
    resSetLoadCallback(loadingScreenCallback);
    loadScreenCallNo = 0;
    return;
  }
  if (bRenderActive)
    pie_GlobalRenderEnd(TRUE);//force to black

  pie_ResetBackDrop();

  pie_SetFogStatus(FALSE);
  pie_ScreenFlip(CLEAR_BLACK);//init loading
  pie_ScreenFlip(CLEAR_BLACK);//init loading

  // setup the callback....
  resSetLoadCallback(loadingScreenCallback);
  loadScreenCallNo = 0;

  screen_StopBackDrop();

  if (bRenderActive)
    pie_GlobalRenderBegin();
}

UDWORD lastChange = 0;

// fill buffers with the static screen
void startCreditsScreen(const BOOL bRenderActive)
{
#ifdef COVERMOUNT
	SCREENTYPE	screen = SCREEN_SLIDE1;
#else
  SCREENTYPE screen = SCREEN_CREDITS;
#endif

  lastChange = gameTime;
  // fill buffers
  pie_LoadBackDrop(screen,FALSE);

  if (bRenderActive)
    pie_GlobalRenderEnd(TRUE);//force to black

  pie_SetFogStatus(FALSE);
  pie_ScreenFlip(CLEAR_BLACK);//flip to set back buffer
  pie_ScreenFlip(CLEAR_BLACK);//init loading

  if (bRenderActive)
    pie_GlobalRenderBegin();
}

/* This function does nothing - since it's already been drawn */
void runCreditsScreen(void)
{
  // Check for key presses now.

  if (keyReleased(KEY_ESC) || keyReleased(KEY_SPACE) || mouseReleased(MOUSE_LMB) || gameTime - lastChange > 4000)
  {
    lastChange = gameTime;
    changeTitleMode(QUIT);
  }
}

// shut down the loading screen
void closeLoadingScreen(void)
{
  resSetLoadCallback(NULL);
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
BOOL testPlayerHasLost(void) { return bPlayerHasLost; }

void setPlayerHasLost(const BOOL val) { bPlayerHasLost = val; }

////////////////////////////////////////////////////////////////////////////////
BOOL testPlayerHasWon(void) { return bPlayerHasWon; }

void setPlayerHasWon(const BOOL val) { bPlayerHasWon = val; }

/*access functions for scriptWinLoseVideo - used to indicate when the script is playing the win/lose video*/
void setScriptWinLoseVideo(const UBYTE val) { scriptWinLoseVideo = val; }

UBYTE getScriptWinLoseVideo(void) { return scriptWinLoseVideo; }
