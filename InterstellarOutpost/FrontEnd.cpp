#include "pch.h"
#include "FrontEnd.h"
#include "BitImage.h"
#include "Button.h"
#include "Frend.h"
#include "InGameOp.h"
#include "IntImage.h"
#include "Label.h"
#include "Objects.h"
#include "Slider.h"
#include "TextDraw.h"
#include "advvis.h"
#include "LegacyAudio.h"
#include "component.h"
#include "config.h"
#include "difficulty.h"
#include "display.h"
#include "hci.h"				 
#include "intdisplay.h"
#include "ivisdef.h"
#include "keyedit.h"
#include "mixer.h"
#include "multiint.h"
#include "multilimit.h"
#include "multiplay.h"
#include "NetPlayStub.h"
#include "pieBlitFunc.h"
#include "pieFunc.h"
#include "text.h"					 
#include "vid.h"
#include "warzoneConfig.h"
#include "widget.h"
#include "wrappers.h"

#define VERSION_STRING	"VER 1.10"

extern void intUpdateOptionText(WIDGET* psWidget, struct W_CONTEXT* psContext);
static void displayTextAt270(WIDGET* psWidget, uint32_t xOffset, uint32_t yOffset, uint32_t* pColours);
static void startSinglePlayerMenu(void);

int StartWithGame = 1;	// New game starts in Cam 1.

char OnString[] = {"On "};
char OffString[] = {"Off"};

char strFog[MAX_STR_LENGTH];
char strTrans[MAX_STR_LENGTH];

// ////////////////////////////////////////////////////////////////////////////
// Local Definitions
// iPalette			titlePalette;
int FEFont;
char pLevelName[MAX_LEVEL_NAME_SIZE + 1];	//256];			// vital! the wrf file to use.
bool bForceEditorLoaded = false;
bool bUsingKeyboard = false;		// to disable mouse pointer when using keys.
bool bUsingSlider = false;

static bool bInFastPlay = false;

// This is used on the PSX so that things like the mission result screen
// can know if were in the fast play game and behave a bit differently if so.
// Currently just returns FALSE on the PC.
bool GetInFastPlay(void)
{
  return false;
}

// ////////////////////////////////////////////////////////////////////////////
// extern Definitions

//extern W_SCREEN		*psWScreen;					//The widget screen

extern bool firstcall;
extern IMAGEFILE* FrontImages;

bool startMultiPlayerMenu(void);
bool startOptionsMenu(void);
bool startGameOptionsMenu(void);
bool startGameOptions2Menu(void);
void removeTopForm(void);
void removeBottomForm(void);
void removeBackdrop(void);
void addText(int FontID, uint32_t FormID, uint32_t id, uint32_t PosX, uint32_t PosY, char* txt, uint32_t attachID, bool* State);
static void displayBigSlider(WIDGET* psWidget, uint32_t xOffset, uint32_t yOffset, uint32_t* pColours);

// Returns TRUE if escape key pressed on PC or close button pressed on Playstation.
//
bool CancelPressed(void)
{
  if (keyPressed(KEY_ESC))
    return true;

  return false;
}

// ////////////////////////////////////////////////////////////////////////////
// Change Mode
void changeTitleMode(tMode mode)
{
  widgDelete(psWScreen,FRONTEND_BACKDROP);		// delete backdrop.

  tMode oldMode = titleMode;							// store old mode
  titleMode = mode;								// set new mode

  switch (mode)
  {
    case SINGLE:
      startSinglePlayerMenu();
      break;
    case GAME:
      startGameOptionsMenu();
      break;
    case GAME2:
      startGameOptions2Menu();
      break;
    case OPTIONS:
      startOptionsMenu();
      break;
    case TITLE:
      startTitleMenu();
      break;
    case MULTI:
      startMultiPlayerMenu();		// goto multiplayer menu
      break;
    case PROTOCOL:
      startConnectionScreen();
      break;
    case FORCESELECT:
      bUsingKeyboard = false;
      startForceSelect();
      break;
    case MULTIOPTION:
      bUsingKeyboard = false;
      if (oldMode == MULTILIMIT)
        startMultiOptions(true);
      else
        startMultiOptions(false);
      break;
    case GAMEFIND:
      bUsingKeyboard = false;
      startGameFind();
      break;
    case MULTILIMIT:
      bUsingKeyboard = false;
      startLimitScreen();
      break;
    case KEYMAP:
      bUsingKeyboard = false;
      startKeyMapEditor(true);
      break;
    case STARTGAME:
    case QUIT:
    case LOADSAVEGAME:
      bUsingKeyboard = false;
      bForceEditorLoaded = false;
      break;

    default: Fatal("Unknown title mode requested");
      break;
  }
}

// ////////////////////////////////////////////////////////////////////////////
// Title Screen
bool startTitleMenu(void)
{

  //	widgDelete(psWScreen,1);	// close reticule if it's open. MAGIC NUMBERS?
  intRemoveReticule();

  addBackdrop();
  addTopForm();
  addBottomForm();

  addTextButton(FRONTEND_SINGLEPLAYER,FRONTEND_POS2X,FRONTEND_POS2Y, strresGetString(psStringRes, STR_FE_SINGLE),false,false);
  addTextButton(FRONTEND_MULTIPLAYER, FRONTEND_POS3X,FRONTEND_POS3Y, strresGetString(psStringRes, STR_FE_MULTI),false,false);
  addTextButton(FRONTEND_OPTIONS, FRONTEND_POS4X,FRONTEND_POS4Y, strresGetString(psStringRes, STR_FE_OPTIONS),false,false);
  addTextButton(FRONTEND_QUIT, FRONTEND_POS5X,FRONTEND_POS5Y, strresGetString(psStringRes, STR_FE_QUIT),false,false);
  addSideText(FRONTEND_SIDETEXT, FRONTEND_SIDEX,FRONTEND_SIDEY, strresGetString(psStringRes, STR_FE_SIDEMAIN));

  return true;
}

bool runTitleMenu(void)
{
  uint32_t id = widgRunScreen(psWScreen);						// Run the current set of widgets 

  switch (id)
  {
    case FRONTEND_QUIT:
      changeTitleMode(QUIT);
      break;
    case FRONTEND_MULTIPLAYER:
      changeTitleMode(MULTI);
      break;
    case FRONTEND_SINGLEPLAYER:
      strcpy(pLevelName, DEFAULT_LEVEL);
      changeTitleMode(STARTGAME);
      break;
    case FRONTEND_OPTIONS:
      changeTitleMode(OPTIONS);
      break;
    default:
      break;
  }

  DrawBegin();
  widgDisplayScreen(psWScreen);						// show the widgets currently running
  DrawEnd();

  return true;
}

// ////////////////////////////////////////////////////////////////////////////
// Single Player Menu

void startSinglePlayerMenu(void)
{
  addBackdrop();
  addTopForm();
  addBottomForm();

  addTextButton(FRONTEND_NEWGAME, FRONTEND_POS3X,FRONTEND_POS3Y, strresGetString(psStringRes, STR_FE_NEW),false,false);
  addSideText(FRONTEND_SIDETEXT,FRONTEND_SIDEX,FRONTEND_SIDEY, strresGetString(psStringRes, STR_FE_SIDESINGLE1));
  addMultiBut(psWScreen,FRONTEND_BOTFORM,FRONTEND_QUIT, 10, 10, 30, 29, STR_FE_RETURN, IMAGE_RETURN, IMAGE_RETURN_HI,true);
}

void endSinglePlayerMenu(void)
{
  removeTopForm();
  removeBottomForm();
  removeBackdrop();
}

void frontEndNewGame(void)
{
  switch (StartWithGame)
  {
    case 1:
      strcpy(pLevelName,DEFAULT_LEVEL);
      break;

    case 2:
      strcpy(pLevelName, "CAM_2A");
      break;

    case 3:
      strcpy(pLevelName, "CAM_3A");
      break;
  }

  changeTitleMode(STARTGAME);
}

bool runSinglePlayerMenu(void)
{
  uint32_t id = widgRunScreen(psWScreen);						// Run the current set of widgets

  switch (id)
  {
    case FRONTEND_NEWGAME:
      frontEndNewGame();
      break;

    case FRONTEND_QUIT:
      changeTitleMode(TITLE);
      break;

    default:
      break;
  }

  if (CancelPressed())
  {
    changeTitleMode(TITLE);
  }

  DrawBegin();
  widgDisplayScreen(psWScreen);						// show the widgets currently running
  DrawEnd();
  return true;
}

// ////////////////////////////////////////////////////////////////////////////
// Multi Player Menu

bool startMultiPlayerMenu(void)
{
  addBackdrop();
  addTopForm();
  addBottomForm();

  addSideText(FRONTEND_SIDETEXT, FRONTEND_SIDEX,FRONTEND_SIDEY, strresGetString(psStringRes, STR_FE_SIDEMULTI));

  addTextButton(FRONTEND_HOST, FRONTEND_POS3X,FRONTEND_POS3Y, strresGetString(psStringRes, STR_FE_HOST),false,false);
  addTextButton(FRONTEND_JOIN, FRONTEND_POS4X,FRONTEND_POS4Y, strresGetString(psStringRes, STR_FE_JOIN),false,false);

#ifdef MULTIDEMO
  addTextButton(FRONTEND_FORCEEDIT, FRONTEND_POS5X, FRONTEND_POS5Y, strresGetString(psStringRes, STR_FE_FORCEEDIT), false, true);
  addTextButton(FRONTEND_SKIRMISH, FRONTEND_POS6X, FRONTEND_POS6Y, strresGetString(psStringRes, STR_FE_SKIRMISH), false, true);
#else
  addTextButton(FRONTEND_FORCEEDIT,FRONTEND_POS5X,FRONTEND_POS5Y, strresGetString(psStringRes, STR_FE_FORCEEDIT),false,false);
  addTextButton(FRONTEND_SKIRMISH, FRONTEND_POS6X,FRONTEND_POS6Y, strresGetString(psStringRes, STR_FE_SKIRMISH),false,false);
#endif
  addMultiBut(psWScreen,FRONTEND_BOTFORM,FRONTEND_QUIT, 10, 10, 30, 29, STR_FE_RETURN, IMAGE_RETURN, IMAGE_RETURN_HI,true);

  return true;
}

bool runMultiPlayerMenu(void)
{
  uint32_t id = widgRunScreen(psWScreen);						// Run the current set of widgets 
  switch (id)
  {
    case FRONTEND_HOST:
      ingame.bHostSetup = true;
      changeTitleMode(PROTOCOL);
      break;
    case FRONTEND_JOIN:
      ingame.bHostSetup = false;
      changeTitleMode(PROTOCOL);
      break;
    case FRONTEND_FORCEEDIT:

      if (!bForceEditorLoaded)
      {
        initLoadingScreen(true, true);
        if (!resLoad("wrf\\piestats.wrf", 501, DisplayBuffer, displayBufferSize))
          return false;

        if (!resLoad("wrf\\forcedit2.wrf", 502, DisplayBuffer, displayBufferSize))
          return false;

        bForceEditorLoaded = true;
        closeLoadingScreen();
      }

      changeTitleMode(FORCESELECT);
      return true;//skip draw.
      break;

    case FRONTEND_SKIRMISH:
      ingame.bHostSetup = true;

      NETuseNetwork(false);						// pretend its a multiplayer.
      changeTitleMode(MULTIOPTION);
      break;

    case FRONTEND_QUIT:
      changeTitleMode(TITLE);
      break;
    default:
      break;
  }

  DrawBegin();
  widgDisplayScreen(psWScreen);					// show the widgets currently running
  DrawEnd();

  return true;
}

// ////////////////////////////////////////////////////////////////////////////
// Options Menu
bool startOptionsMenu(void)
{
  addBackdrop();
  addTopForm();
  addBottomForm();
  addSideText(FRONTEND_SIDETEXT, FRONTEND_SIDEX,FRONTEND_SIDEY, strresGetString(psStringRes, STR_FE_SIDEOPTIONS));
  addTextButton(FRONTEND_GAMEOPTIONS2,FRONTEND_POS3X,FRONTEND_POS3Y, strresGetString(psStringRes, STR_FE_GRAPHICS),false,false);
  addTextButton(FRONTEND_GAMEOPTIONS, FRONTEND_POS4X,FRONTEND_POS4Y, strresGetString(psStringRes, STR_FE_GAME),false,false);
  addTextButton(FRONTEND_KEYMAP, FRONTEND_POS5X,FRONTEND_POS5Y, strresGetString(psStringRes, STR_KM_KEYMAP),false,false);
  addMultiBut(psWScreen,FRONTEND_BOTFORM,FRONTEND_QUIT, 10, 10, 30, 29, STR_FE_RETURN, IMAGE_RETURN, IMAGE_RETURN_HI,true);

  return true;
}

bool runOptionsMenu(void)
{
  uint32_t id = widgRunScreen(psWScreen);						// Run the current set of widgets 
  switch (id)
  {
    case FRONTEND_GAMEOPTIONS:
      changeTitleMode(GAME);
      break;
    case FRONTEND_GAMEOPTIONS2:
      changeTitleMode(GAME2);
      break;
    case FRONTEND_KEYMAP:
      changeTitleMode(KEYMAP);
      break;

    case FRONTEND_QUIT:
      changeTitleMode(TITLE);
      break;

    default:
      break;
  }

  // If close button pressed then return from this menu.
  if (CancelPressed())
    changeTitleMode(TITLE);

  DrawBegin();
  widgDisplayScreen(psWScreen);						// show the widgets currently running
  DrawEnd();

  return true;
}

// ////////////////////////////////////////////////////////////////////////////
// Game Options Menu 2!
bool startGameOptions2Menu(void)
{
  addBackdrop();
  addTopForm();
  addBottomForm();

  ////////////
  // mouseflip
  addTextButton(FRONTEND_MFLIP, FRONTEND_POS2X - 35, FRONTEND_POS2Y, strresGetString(psStringRes, STR_FE_MFLIP),true,false);
  if (getInvertMouseStatus())
    // flipped
    addTextButton(FRONTEND_MFLIP_R, FRONTEND_POS2M - 55, FRONTEND_POS2Y, strresGetString(psStringRes, STR_FE_ON),true,false);
  else
    // not flipped
    addTextButton(FRONTEND_MFLIP_R, FRONTEND_POS2M - 55, FRONTEND_POS2Y, strresGetString(psStringRes, STR_FE_OFF),true,false);

  ////////////
  // screenshake
  addTextButton(FRONTEND_SSHAKE, FRONTEND_POS3X - 35, FRONTEND_POS3Y, strresGetString(psStringRes, STR_FE_SSHAKE),true,false);
  if (getShakeStatus())
    // shaking on
    addTextButton(FRONTEND_SSHAKE_R, FRONTEND_POS3M - 55, FRONTEND_POS3Y, strresGetString(psStringRes, STR_FE_ON),true,false);
  else
    //shaking off.
    addTextButton(FRONTEND_SSHAKE_R, FRONTEND_POS3M - 55, FRONTEND_POS3Y, strresGetString(psStringRes, STR_FE_OFF),true,false);

  ////////////
  // fog
  addTextButton(FRONTEND_FOGTYPE, FRONTEND_POS4X - 35, FRONTEND_POS4Y, strresGetString(psStringRes, STR_FE_FOG),true,false);
  if (war_GetFog())
    addTextButton(FRONTEND_FOGTYPE_R,FRONTEND_POS4M - 55,FRONTEND_POS4Y, strresGetString(psStringRes, STR_FE_CRAPFOG),true,false);
  else
    addTextButton(FRONTEND_FOGTYPE_R,FRONTEND_POS4M - 55,FRONTEND_POS4Y, strresGetString(psStringRes, STR_FE_GOODFOG),true,false);

  //	////////////
  //	//sequence mode.
  addTextButton(FRONTEND_SEQUENCE, FRONTEND_POS6X - 35,FRONTEND_POS6Y, strresGetString(psStringRes, STR_SEQ_PLAYBACK),true,false);
  if (war_GetSeqMode() == SEQ_FULL)
    addTextButton(FRONTEND_SEQUENCE_R, FRONTEND_POS6M - 55,FRONTEND_POS6Y, strresGetString(psStringRes, STR_SEQ_FULL),true,false);
  else if (war_GetSeqMode() == SEQ_SMALL)
    addTextButton(FRONTEND_SEQUENCE_R, FRONTEND_POS6M - 55,FRONTEND_POS6Y, strresGetString(psStringRes, STR_SEQ_WINDOW),true,false);
  else
  {
    addTextButton(FRONTEND_SEQUENCE_R, FRONTEND_POS6M - 55,FRONTEND_POS6Y, strresGetString(psStringRes, STR_SEQ_MINIMAL),true,
                  false);
  }

  ////////////
  //subtitle mode.
  if (bAllowSubtitles)
  {
    addTextButton(FRONTEND_SUBTITLES, FRONTEND_POS5X - 35,FRONTEND_POS5Y, strresGetString(psStringRes, STR_FE_SUBTITLES),true,
                  false);
  }
  else
    addTextButton(FRONTEND_SUBTITLES, FRONTEND_POS5X - 35,FRONTEND_POS5Y, strresGetString(psStringRes, STR_FE_SUBTITLES),true,true);

  if (bAllowSubtitles)
  {
     addTextButton(FRONTEND_SUBTITLES_R, FRONTEND_POS5M - 55,FRONTEND_POS5Y, strresGetString(psStringRes, STR_FE_ON),true,false);
  }
  else
    addTextButton(FRONTEND_SUBTITLES_R, FRONTEND_POS6M - 55,FRONTEND_POS5Y, strresGetString(psStringRes, STR_FE_OFF),true,true);

  ////////////
  // quit.
  addMultiBut(psWScreen,FRONTEND_BOTFORM,FRONTEND_QUIT, 10, 10, 30, 29, STR_FE_RETURN, IMAGE_RETURN, IMAGE_RETURN_HI,true);

  return true;
}

bool runGameOptions2Menu(void)
{
  uint32_t id = widgRunScreen(psWScreen);						// Run the current set of widgets 
  switch (id)
  {
    case FRONTEND_SSHAKE:
    case FRONTEND_SSHAKE_R:
      if (getShakeStatus())
      {
        setShakeStatus(false);
        widgSetString(psWScreen,FRONTEND_SSHAKE_R, strresGetString(psStringRes, STR_FE_OFF));
      }
      else
      {
        setShakeStatus(true);
        widgSetString(psWScreen,FRONTEND_SSHAKE_R, strresGetString(psStringRes, STR_FE_ON));
      }
      break;
      break;
    case FRONTEND_MFLIP:
    case FRONTEND_MFLIP_R:
      if (getInvertMouseStatus())
      {//	 flipped
        setInvertMouseStatus(false);
        widgSetString(psWScreen,FRONTEND_MFLIP_R, strresGetString(psStringRes, STR_FE_OFF));
      }
      else
      {	// not flipped
        setInvertMouseStatus(true);
        widgSetString(psWScreen,FRONTEND_MFLIP_R, strresGetString(psStringRes, STR_FE_ON));
      }
      break;

    case FRONTEND_FOGTYPE:
    case FRONTEND_FOGTYPE_R:
      if (war_GetFog())
      {	// turn off crap fog, turn on vis fog.
        war_SetFog(false);
        avSetStatus(true);
        widgSetString(psWScreen,FRONTEND_FOGTYPE_R, strresGetString(psStringRes, STR_FE_GOODFOG));
      }
      else
      {	// turn off vis fog, turn on normal crap fog.
        avSetStatus(false);
        war_SetFog(true);
        widgSetString(psWScreen,FRONTEND_FOGTYPE_R, strresGetString(psStringRes, STR_FE_CRAPFOG));
      }
      break;

    case FRONTEND_QUIT:
      changeTitleMode(OPTIONS);
      break;

    case FRONTEND_SUBTITLES:
    case FRONTEND_SUBTITLES_R:
      break;

    case FRONTEND_SEQUENCE:
    case FRONTEND_SEQUENCE_R:
      if (war_GetSeqMode() == SEQ_FULL)
      {
        war_SetSeqMode(SEQ_SMALL);
        widgSetString(psWScreen,FRONTEND_SEQUENCE_R, strresGetString(psStringRes, STR_SEQ_WINDOW));
      }
      else if (war_GetSeqMode() == SEQ_SMALL)
      {
        war_SetSeqMode(SEQ_SKIP);
        widgSetString(psWScreen,FRONTEND_SEQUENCE_R, strresGetString(psStringRes, STR_SEQ_MINIMAL));
      }
      else
      {
        war_SetSeqMode(SEQ_FULL);
        widgSetString(psWScreen,FRONTEND_SEQUENCE_R, strresGetString(psStringRes, STR_SEQ_FULL));
      }
      break;

    default:
      break;
  }

  // If close button pressed then return from this menu.
  if (CancelPressed())
    changeTitleMode(OPTIONS);

  DrawBegin();
  widgDisplayScreen(psWScreen);						// show the widgets currently running
  DrawEnd();

  return true;
}

// ////////////////////////////////////////////////////////////////////////////
// Game Options Menu
bool startGameOptionsMenu(void)
{
  addBackdrop();
  addTopForm();
  addBottomForm();

  // difficulty
  addTextButton(FRONTEND_DIFFICULTY, FRONTEND_POS2X - 25,FRONTEND_POS2Y, strresGetString(psStringRes, STR_FE_DIFFICULTY),true,
                false);
  switch (getDifficultyLevel())
  {
    case DL_EASY:
      addTextButton(FRONTEND_DIFFICULTY_R,FRONTEND_POS2M - 25,FRONTEND_POS2Y, strresGetString(psStringRes, STR_EASY),true,false);
      break;
    case DL_NORMAL:
      addTextButton(FRONTEND_DIFFICULTY_R,FRONTEND_POS2M - 25,FRONTEND_POS2Y, strresGetString(psStringRes, STR_NORMAL),true,false);
      break;
    case DL_HARD: default:
      addTextButton(FRONTEND_DIFFICULTY_R,FRONTEND_POS2M - 25,FRONTEND_POS2Y, strresGetString(psStringRes, STR_HARD),true,false);
      break;
  }

  // scroll speed.
  addTextButton(FRONTEND_SCROLLSPEED, FRONTEND_POS3X - 25,FRONTEND_POS3Y, strresGetString(psStringRes, STR_FE_SCROLL),true,false);
  addFESlider(FRONTEND_SCROLLSPEED_SL,FRONTEND_BOTFORM, FRONTEND_POS3M, FRONTEND_POS3Y + 5, 16, (scroll_speed_accel / 100),
              FRONTEND_SCROLLSPEED);

  //volume
  addTextButton(FRONTEND_FX, FRONTEND_POS4X - 25,FRONTEND_POS4Y, strresGetString(psStringRes, STR_FE_FX),true,false);
  addFESlider(FRONTEND_FX_SL,FRONTEND_BOTFORM, FRONTEND_POS4M, FRONTEND_POS4Y + 5, AUDIO_VOL_MAX, sound_GetGlobalVolume(),
              FRONTEND_FX);

  // cd audio
  addTextButton(FRONTEND_MUSIC, FRONTEND_POS5X - 25,FRONTEND_POS5Y, strresGetString(psStringRes, STR_FE_MUSIC),true,false);
  addFESlider(FRONTEND_MUSIC_SL,FRONTEND_BOTFORM, FRONTEND_POS5M, FRONTEND_POS5Y + 5,AUDIO_VOL_MAX, mixer_GetCDVolume(),
              FRONTEND_MUSIC);

  // colour stuff	
  uint32_t w = iV_GetImageWidth(FrontImages, IMAGE_PLAYER0);
  uint32_t h = iV_GetImageHeight(FrontImages, IMAGE_PLAYER0);
  addMultiBut(psWScreen,FRONTEND_BOTFORM,FE_P0, FRONTEND_POS7M + (0 * (w + 6)),FRONTEND_POS7Y, w, h, 0, IMAGE_PLAYER0,
              IMAGE_PLAYERX,true);
  //	addMultiBut(psWScreen,FRONTEND_BOTFORM,FE_P1, FRONTEND_POS6M-(3*(w+4)),FRONTEND_POS6Y,w,h,0,IMAGE_PLAYER1	,IMAGE_HI34,TRUE);
  //	addMultiBut(psWScreen,FRONTEND_BOTFORM,FE_P2, FRONTEND_POS6M-(2*(w+4)),FRONTEND_POS6Y,w,h,0,IMAGE_PLAYER2	,IMAGE_HI34,TRUE);
  //	addMultiBut(psWScreen,FRONTEND_BOTFORM,FE_P3, FRONTEND_POS6M-(1*(w+4)),FRONTEND_POS6Y,w,h,0,IMAGE_PLAYER3	,IMAGE_HI34,TRUE);
  addMultiBut(psWScreen,FRONTEND_BOTFORM,FE_P4, FRONTEND_POS7M + (1 * (w + 6)),FRONTEND_POS7Y, w, h, 0, IMAGE_PLAYER4,
              IMAGE_PLAYERX,true);
  addMultiBut(psWScreen,FRONTEND_BOTFORM,FE_P5, FRONTEND_POS7M + (2 * (w + 6)),FRONTEND_POS7Y, w, h, 0, IMAGE_PLAYER5,
              IMAGE_PLAYERX,true);
  addMultiBut(psWScreen,FRONTEND_BOTFORM,FE_P6, FRONTEND_POS7M + (3 * (w + 6)),FRONTEND_POS7Y, w, h, 0, IMAGE_PLAYER6,
              IMAGE_PLAYERX,true);
  addMultiBut(psWScreen,FRONTEND_BOTFORM,FE_P7, FRONTEND_POS7M + (4 * (w + 6)),FRONTEND_POS7Y, w, h, 0, IMAGE_PLAYER7,
              IMAGE_PLAYERX,true);

  widgSetButtonState(psWScreen, FE_P0 + getPlayerColour(0), WBUT_LOCK);
  addTextButton(FRONTEND_COLOUR, FRONTEND_POS7X - 25,FRONTEND_POS7Y, strresGetString(psStringRes, STR_FE_CLAN),true,false);

  // quit.
  addMultiBut(psWScreen,FRONTEND_BOTFORM,FRONTEND_QUIT, 10, 10, 30, 29, STR_FE_RETURN, IMAGE_RETURN, IMAGE_RETURN_HI,true);
  //add some text down the side of the form
  addSideText(FRONTEND_SIDETEXT, FRONTEND_SIDEX,FRONTEND_SIDEY, strresGetString(psStringRes, STR_FE_SIDEOPTIONS));

  return true;
}

bool runGameOptionsMenu(void)
{
  uint32_t id = widgRunScreen(psWScreen);						// Run the current set of widgets 
  switch (id)
  {
    case FRONTEND_SCROLLSPEED:
    case FRONTEND_FX:
    case FRONTEND_MUSIC:
      break;

    case FRONTEND_DIFFICULTY:
    case FRONTEND_DIFFICULTY_R:
      switch (getDifficultyLevel())
      {
        case DL_EASY:
          setDifficultyLevel(DL_NORMAL);
          widgSetString(psWScreen,FRONTEND_DIFFICULTY_R, strresGetString(psStringRes, STR_NORMAL));
          break;
        case DL_NORMAL:
          setDifficultyLevel(DL_HARD);
          widgSetString(psWScreen,FRONTEND_DIFFICULTY_R, strresGetString(psStringRes, STR_HARD));
          break;
        case DL_HARD:
          setDifficultyLevel(DL_EASY);
          widgSetString(psWScreen,FRONTEND_DIFFICULTY_R, strresGetString(psStringRes, STR_EASY));
          break;
      }
      break;

    case FRONTEND_SCROLLSPEED_SL:
      scroll_speed_accel = widgGetSliderPos(psWScreen,FRONTEND_SCROLLSPEED_SL) * 100; //0-1600
      if (scroll_speed_accel == 0)		// make sure you CAN scroll.
        scroll_speed_accel = 100;
      break;
    case FRONTEND_FX_SL:
      mixer_SetWavVolume(widgGetSliderPos(psWScreen,FRONTEND_FX_SL));
      break;

    case FRONTEND_MUSIC_SL:
      mixer_SetCDVolume(widgGetSliderPos(psWScreen,FRONTEND_MUSIC_SL));
      break;

    case FRONTEND_QUIT:
      changeTitleMode(OPTIONS);
      break;

    case FE_P0:
      widgSetButtonState(psWScreen, FE_P0, WBUT_LOCK);
      //		widgSetButtonState(psWScreen, FE_P1, 0);		
      //		widgSetButtonState(psWScreen, FE_P2, 0);		
      //		widgSetButtonState(psWScreen, FE_P3, 0);		
      widgSetButtonState(psWScreen, FE_P4, 0);
      widgSetButtonState(psWScreen, FE_P5, 0);
      widgSetButtonState(psWScreen, FE_P6, 0);
      widgSetButtonState(psWScreen, FE_P7, 0);
      setPlayerColour(0, 0);
      break;
    case FE_P4:
      widgSetButtonState(psWScreen, FE_P0, 0);
      //	widgSetButtonState(psWScreen, FE_P1, 0);		
      //	widgSetButtonState(psWScreen, FE_P2, 0);		
      //	widgSetButtonState(psWScreen, FE_P3, 0);		
      widgSetButtonState(psWScreen, FE_P4, WBUT_LOCK);
      widgSetButtonState(psWScreen, FE_P5, 0);
      widgSetButtonState(psWScreen, FE_P6, 0);
      widgSetButtonState(psWScreen, FE_P7, 0);
      setPlayerColour(0, 4);
      break;
    case FE_P5:
      widgSetButtonState(psWScreen, FE_P0, 0);
      //	widgSetButtonState(psWScreen, FE_P1, 0);		
      //	widgSetButtonState(psWScreen, FE_P2, 0);		
      //	widgSetButtonState(psWScreen, FE_P3, 0);		
      widgSetButtonState(psWScreen, FE_P4, 0);
      widgSetButtonState(psWScreen, FE_P5, WBUT_LOCK);
      widgSetButtonState(psWScreen, FE_P6, 0);
      widgSetButtonState(psWScreen, FE_P7, 0);
      setPlayerColour(0, 5);
      break;
    case FE_P6:
      widgSetButtonState(psWScreen, FE_P0, 0);
      //	widgSetButtonState(psWScreen, FE_P1, 0);		
      //	widgSetButtonState(psWScreen, FE_P2, 0);		
      //	widgSetButtonState(psWScreen, FE_P3, 0);		
      widgSetButtonState(psWScreen, FE_P4, 0);
      widgSetButtonState(psWScreen, FE_P5, 0);
      widgSetButtonState(psWScreen, FE_P6, WBUT_LOCK);
      widgSetButtonState(psWScreen, FE_P7, 0);
      setPlayerColour(0, 6);
      break;
    case FE_P7:
      widgSetButtonState(psWScreen, FE_P0, 0);
      widgSetButtonState(psWScreen, FE_P4, 0);
      widgSetButtonState(psWScreen, FE_P5, 0);
      widgSetButtonState(psWScreen, FE_P6, 0);
      widgSetButtonState(psWScreen, FE_P7, WBUT_LOCK);
      setPlayerColour(0, 7);
      break;
    default:
      break;
  }

  // If close button pressed then return from this menu.
  if (CancelPressed())
    changeTitleMode(TITLE);

  DrawBegin();
  widgDisplayScreen(psWScreen);						// show the widgets currently running
  DrawEnd();
  return true;
}

void addBackdrop(void)
{
  W_FORMINIT sFormInit = {};

  sFormInit.formID = 0;
  sFormInit.id = FRONTEND_BACKDROP;
  sFormInit.style = WFORM_PLAIN;
  sFormInit.x = static_cast<int16_t>((DISP_WIDTH() - HIDDEN_FRONTEND_WIDTH) / 2);
  sFormInit.y = static_cast<int16_t>((DISP_HEIGHT - HIDDEN_FRONTEND_HEIGHT) / 2);
  sFormInit.width = HIDDEN_FRONTEND_WIDTH - 1;
  sFormInit.height = HIDDEN_FRONTEND_HEIGHT - 1;
  sFormInit.pDisplay = displayTitleBitmap;
  widgAddForm(psWScreen, &sFormInit);
}

// ////////////////////////////////////////////////////////////////////////////

void removeBackdrop(void) { widgDelete(psWScreen, FRONTEND_BACKDROP); }

// ////////////////////////////////////////////////////////////////////////////

void addBottomForm(void)
{
  W_FORMINIT sFormInit = {};
  sFormInit.formID = FRONTEND_BACKDROP;
  sFormInit.id = FRONTEND_BOTFORM;
  sFormInit.style = WFORM_PLAIN;
  sFormInit.x = FRONTEND_BOTFORMX;
  sFormInit.y = FRONTEND_BOTFORMY;
  sFormInit.width = FRONTEND_BOTFORMW;
  sFormInit.height = FRONTEND_BOTFORMH;
  sFormInit.pDisplay = intOpenPlainForm;
  sFormInit.disableChildren = true;
  widgAddForm(psWScreen, &sFormInit);
}

// ////////////////////////////////////////////////////////////////////////////

void removeBottomForm(void) { widgDelete(psWScreen, FRONTEND_BOTFORM); }

// ////////////////////////////////////////////////////////////////////////////

void addTopForm(void)
{
  W_FORMINIT sFormInit;

  memset(&sFormInit, 0, sizeof(W_FORMINIT));
  sFormInit.formID = FRONTEND_BACKDROP;
  sFormInit.id = FRONTEND_TOPFORM;
  sFormInit.style = WFORM_PLAIN;
  if (titleMode == MULTIOPTION)
  {
    sFormInit.x = FRONTEND_TOPFORM_WIDEX;
    sFormInit.y = FRONTEND_TOPFORM_WIDEY;
    sFormInit.width = FRONTEND_TOPFORM_WIDEW;
    sFormInit.height = FRONTEND_TOPFORM_WIDEH;
  }
  else
  {
    sFormInit.x = FRONTEND_TOPFORMX;
    sFormInit.y = FRONTEND_TOPFORMY;
    sFormInit.width = FRONTEND_TOPFORMW;
    sFormInit.height = FRONTEND_TOPFORMH;
  }
  sFormInit.pDisplay = intDisplayPlainForm;
  widgAddForm(psWScreen, &sFormInit);

  sFormInit.formID = FRONTEND_TOPFORM;
  sFormInit.id = FRONTEND_LOGO;
  sFormInit.x = static_cast<short>((sFormInit.width / 2) - (FRONTEND_LOGOW / 2)); //115;
  sFormInit.y = static_cast<short>((sFormInit.height / 2) - (FRONTEND_LOGOH / 2));//18;
  sFormInit.width = FRONTEND_LOGOW;
  sFormInit.height = FRONTEND_LOGOH;
  sFormInit.pDisplay = displayLogo;
  widgAddForm(psWScreen, &sFormInit);
}

// ////////////////////////////////////////////////////////////////////////////

void removeTopForm(void) { widgDelete(psWScreen, FRONTEND_TOPFORM); }

// ////////////////////////////////////////////////////////////////////////////
void addTextButton(uint32_t id, uint32_t PosX, uint32_t PosY, const char* txt, bool bAlign, bool bGrey)
{
  W_BUTINIT sButInit;
  memset(&sButInit, 0, sizeof(W_BUTINIT));
  sButInit.formID = FRONTEND_BOTFORM;
  sButInit.id = id;
  sButInit.x = static_cast<short>(PosX);
  sButInit.y = static_cast<short>(PosY);

  if (bAlign)
  {
    sButInit.style = WBUT_PLAIN;
    sButInit.width = static_cast<short>(iV_GetTextWidth(txt) + 10);//FRONTEND_BUTWIDTH;
    sButInit.x += 35;
  }
  else
  {
    sButInit.style = WBUT_PLAIN | WBUT_TXTCENTRE;
    sButInit.width = FRONTEND_BUTWIDTH;
  }

  sButInit.pUserData = (void*)bGrey;				// store disable state

  sButInit.height = FRONTEND_BUTHEIGHT;
  sButInit.pDisplay = displayTextOption;
  sButInit.FontID = FEFont;
  sButInit.pText = txt;
  widgAddButton(psWScreen, &sButInit);

  if (bGrey)										// dont allow clicks to this button...
    widgSetButtonState(psWScreen, id,WBUT_DISABLE);
}

// ////////////////////////////////////////////////////////////////////////////
void addFESlider(uint32_t id, uint32_t parent, uint32_t x, uint32_t y, uint32_t stops, uint32_t pos, uint32_t attachID)
{
  W_SLDINIT sSldInit;
  attachID;

  memset(&sSldInit, 0, sizeof(W_SLDINIT));
  sSldInit.formID = parent;
  sSldInit.id = id;
  sSldInit.style = WSLD_PLAIN;
  sSldInit.x = static_cast<short>(x);
  sSldInit.y = static_cast<short>(y);
  sSldInit.width = iV_GetImageWidth(IntImages, IMAGE_SLIDER_BIG);
  sSldInit.height = iV_GetImageHeight(IntImages, IMAGE_SLIDER_BIG);
  sSldInit.orientation = WSLD_LEFT;
  sSldInit.numStops = static_cast<uint8_t>(stops);
  sSldInit.barSize = iV_GetImageHeight(IntImages, IMAGE_SLIDER_BIG);
  sSldInit.pos = static_cast<uint8_t>(pos);
  sSldInit.pDisplay = displayBigSlider;
  sSldInit.pCallback = intUpdateQuantitySlider;
  widgAddSlider(psWScreen, &sSldInit);
}

// ////////////////////////////////////////////////////////////////////////////
void addSideText(uint32_t id, uint32_t PosX, uint32_t PosY, const char* txt)
{
  W_LABINIT sLabInit;
  memset(&sLabInit, 0, sizeof(W_LABINIT));
  sLabInit.formID = FRONTEND_BACKDROP;
  sLabInit.id = id;
  sLabInit.style = WLAB_PLAIN;
  sLabInit.x = static_cast<short>(PosX);
  sLabInit.y = static_cast<short>(PosY);
  sLabInit.width = 30;
  sLabInit.height = FRONTEND_BOTFORMH;
  sLabInit.FontID = FEFont;
  sLabInit.pDisplay = displayTextAt270;
  sLabInit.pText = txt;
  widgAddLabel(psWScreen, &sLabInit);
}

void addText(int FontID, uint32_t FormID, uint32_t id, uint32_t PosX, uint32_t PosY, char* txt, uint32_t attachID, bool* State)
{
  W_LABINIT sLabInit;

  DebugTrace("addText : {}\n", txt);
  memset(&sLabInit, 0, sizeof(W_LABINIT));
  sLabInit.formID = FormID;
  sLabInit.id = id;
  sLabInit.style = WLAB_PLAIN;
  sLabInit.x = static_cast<short>(PosX);
  sLabInit.y = static_cast<short>(PosY + 4);
  sLabInit.width = 16;
  sLabInit.height = FRONTEND_BUTHEIGHT;
  sLabInit.FontID = FontID;
  sLabInit.pText = txt;
  sLabInit.UserData = attachID;
  sLabInit.pUserData = State;
  sLabInit.pCallback = intUpdateOptionText;
  widgAddLabel(psWScreen, &sLabInit);
}

// ////////////////////////////////////////////////////////////////////////////
// drawing functions

// show a background piccy
void displayTitleBitmap(WIDGET* psWidget, uint32_t xOffset, uint32_t yOffset, uint32_t* pColours)
{
  char sTmp[128];

  UNUSEDPARAMETER(pColours);
  UNUSEDPARAMETER(yOffset);
  UNUSEDPARAMETER(xOffset);
  UNUSEDPARAMETER(psWidget);

  iV_SetFont(WFont);
  iV_SetTextColour(-1);

  sprintf(sTmp, VERSION_STRING " - Build: %s D3D",__DATE__);
  pie_DrawText270(sTmp, DISP_WIDTH() - 10,DISP_HEIGHT - 15);
}

// ////////////////////////////////////////////////////////////////////////////
// show warzone logo
void displayLogo(WIDGET* psWidget, uint32_t xOffset, uint32_t yOffset, uint32_t* pColours)
{
  UNUSEDPARAMETER(pColours);
  iV_DrawTransImage(FrontImages, IMAGE_FE_LOGO, xOffset + psWidget->x, yOffset + psWidget->y);
}

// ////////////////////////////////////////////////////////////////////////////
// show a text option.
void displayTextOption(WIDGET* psWidget, uint32_t xOffset, uint32_t yOffset, uint32_t* pColours)
{
  int32_t fx;
  bool hilight = false;
  bool greyOut = (bool)psWidget->pUserData;			// if option is unavailable.

  UNUSEDPARAMETER(pColours);
  auto psBut = static_cast<W_BUTTON*>(psWidget);
  iV_SetFont(psBut->FontID);

  if (widgGetMouseOver(psWScreen) == psBut->id)					// if mouse is over text then hilight. 
    hilight = true;

  int32_t fw = iV_GetTextWidth(psBut->pText);
  int32_t fy = yOffset + psWidget->y + (psWidget->height - iV_GetTextLineSize()) / 2 - iV_GetTextAboveBase();

  if (psWidget->style & WBUT_TXTCENTRE)							//check for centering, calculate offset.
    fx = xOffset + psWidget->x + ((psWidget->width - fw) / 2);
  else
    fx = xOffset + psWidget->x;

  if (greyOut)														// unavailable
    iV_SetTextColour(PIE_TEXT_DARKBLUE);
  else															// available
  {
    if (hilight)													// hilight
      iV_SetTextColour(PIE_TEXT_WHITE);
    else														// dont highlight
      iV_SetTextColour(PIE_TEXT_LIGHTBLUE);//(unsigned short)iV_PaletteNearestColour(129,142,184)
  }

  iV_DrawText(psBut->pText, fx, fy);
}

// show text written on its side.
void displayTextAt270(WIDGET* psWidget, uint32_t xOffset, uint32_t yOffset, uint32_t* pColours)
{
  int32_t fx, fy;
  UNUSEDPARAMETER(pColours);
  UNUSEDPARAMETER(yOffset);

  auto psLab = static_cast<W_LABEL*>(psWidget);
  iV_SetFont(FEFont);

  iV_SetTextColour(PIE_TEXT_WHITE);

  fx = xOffset + psWidget->x;
  fy = yOffset + psWidget->y + iV_GetTextWidth(psLab->aText);

  iV_DrawText270(psLab->aText, fx, fy);
}

// ////////////////////////////////////////////////////////////////////////////
// show, well have a guess..
static void displayBigSlider(WIDGET* psWidget, uint32_t xOffset, uint32_t yOffset, uint32_t* pColours)
{
  auto Slider = static_cast<W_SLIDER*>(psWidget);
  uint32_t x = xOffset + psWidget->x;
  uint32_t y = yOffset + psWidget->y;
  int16_t sx;
  UNUSEDPARAMETER(pColours);

  iV_DrawTransImage(IntImages, IMAGE_SLIDER_BIG, x + STAT_SLD_OX, y + STAT_SLD_OY);			// draw bdrop

  sx = static_cast<int16_t>((Slider->width - 3 - Slider->barSize) * Slider->pos / Slider->numStops);	// determine pos.
  iV_DrawTransImage(IntImages, IMAGE_SLIDER_BIGBUT, x + 3 + sx, y + 3);								//draw amount
}

// Placed here to avoid automatic inlining in InGameOp.c by the Playstation compiler.
//
bool addIGTextButton(uint32_t id, uint16_t y, uint32_t StringID, uint32_t Style)
{
  W_BUTINIT sButInit = {};

  //resume
  sButInit.formID = INTINGAMEOP;
  sButInit.id = id;
  sButInit.style = Style;

  sButInit.x = INTINGAMEOP_1_X;
  sButInit.y = y;
  sButInit.width = INTINGAMEOP_OP_W;
  sButInit.height = INTINGAMEOP_OP_H;

  sButInit.FontID = WFont;
  sButInit.pDisplay = displayTextOption;
  sButInit.pText = strresGetString(psStringRes, StringID);
  widgAddButton(psWScreen, &sButInit);

  return true;
}
