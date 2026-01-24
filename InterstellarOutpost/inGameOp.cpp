#include "pch.h"
#include "inGameOp.h"
#include "Display3D.h"
#include "FrontEnd.h"
#include "HCI.h"
#include "IntDisplay.h"
#include "IntImage.h"
#include "KeyBind.h"
#include "Loop.h"
#include "NetPlayStub.h"
#include "ScriptExtern.h"
#include "Text.h"
#include "TextDraw.h"
#include "Widget.h"
#include "LegacyAudio.h"
#include "loadsave.h"
#include "mission.h"
#include "mixer.h"
#include "multiplay.h"
#include "pieState.h"
#include "resource.h"

extern void addText(int FontID, UDWORD FormID, UDWORD id, UDWORD PosX, UDWORD PosY, char* txt, UDWORD attachID, BOOL* State);

//status bools.(for hci.h)
BOOL ClosingInGameOp = FALSE;
BOOL InGameOpUp = FALSE;

// ////////////////////////////////////////////////////////////////////////////
// functions

// ////////////////////////////////////////////////////////////////////////////

void AddMaxStringWidth(STR_RES* psRes, UDWORD StringID);
UDWORD GetMaxStringWidth(void);
void ResetMaxStringWidth(void);

static BOOL addQuitOptions(void)
{
  W_FORMINIT sFormInit;

  if (widgGetFromID(psWScreen,INTINGAMEOP))
    widgDelete(psWScreen, INTINGAMEOP);		// get rid of the old stuff.

  memset(&sFormInit, 0, sizeof(W_FORMINIT));

  sFormInit.width = INTINGAMEOP3_W;

  // add form
  sFormInit.formID = 0;
  sFormInit.id = INTINGAMEOP;
  sFormInit.style = WFORM_PLAIN;
  sFormInit.x = static_cast<SWORD>(INTINGAMEOP3_X);
  sFormInit.y = static_cast<SWORD>(INTINGAMEOP3_Y);
  sFormInit.height = INTINGAMEOP3_H;
  sFormInit.pDisplay = intOpenPlainForm;
  sFormInit.disableChildren = TRUE;
  widgAddForm(psWScreen, &sFormInit);

  //resume
  addIGTextButton(INTINGAMEOP_RESUME,INTINGAMEOP_1_Y, STR_GAME_RESUME,OPALIGN);

  //  quit
  addIGTextButton(INTINGAMEOP_QUIT_CONFIRM,INTINGAMEOP_2_Y, STR_GAME_QUIT,OPALIGN);

  return TRUE;
}

static BOOL _addSlideOptions()
{
  W_FORMINIT sFormInit;

  if (widgGetFromID(psWScreen,INTINGAMEOP))
    widgDelete(psWScreen, INTINGAMEOP);		// get rid of the old stuff.

  memset(&sFormInit, 0, sizeof(W_FORMINIT));

  // add form
  sFormInit.formID = 0;
  sFormInit.id = INTINGAMEOP;
  sFormInit.style = WFORM_PLAIN;
  sFormInit.x = static_cast<SWORD>(INTINGAMEOP2_X);
  sFormInit.y = static_cast<SWORD>(INTINGAMEOP2_Y);
  sFormInit.width = INTINGAMEOP2_W;
  sFormInit.height = INTINGAMEOP2_H;
  sFormInit.pDisplay = intOpenPlainForm;
  sFormInit.disableChildren = TRUE;
  widgAddForm(psWScreen, &sFormInit);

  addIGTextButton(INTINGAMEOP_RESUME,INTINGAMEOP_3_Y, STR_GAME_RESUME,WBUT_PLAIN);

  // fx vol
  addIGTextButton(INTINGAMEOP_FXVOL,INTINGAMEOP_1_Y, STR_FE_FX,WBUT_PLAIN);
  addFESlider(INTINGAMEOP_FXVOL_S, INTINGAMEOP, INTINGAMEOP_MID, INTINGAMEOP_1_Y - 5, AUDIO_VOL_MAX, sound_GetGlobalVolume(),
         INTINGAMEOP_FXVOL);

  // cd vol
  addIGTextButton(INTINGAMEOP_CDVOL,INTINGAMEOP_2_Y, STR_FE_MUSIC,WBUT_PLAIN);
  addFESlider(INTINGAMEOP_CDVOL_S,INTINGAMEOP, INTINGAMEOP_MID,INTINGAMEOP_2_Y - 5, AUDIO_VOL_MAX, mixer_GetCDVolume(),
           INTINGAMEOP_CDVOL);

  return TRUE;
}

static BOOL addSlideOptions(void) { return _addSlideOptions(); }

// ////////////////////////////////////////////////////////////////////////////

static UDWORD MaxStringWidth;

void ResetMaxStringWidth(void) { MaxStringWidth = 0; }

void AddMaxStringWidth(STR_RES* psRes, UDWORD StringID)
{
  UDWORD StringWidth = iV_GetTextWidth(strresGetString(psRes, StringID));
  if (StringWidth > MaxStringWidth)
    MaxStringWidth = StringWidth;
}

UDWORD GetMaxStringWidth(void) { return MaxStringWidth; }

static BOOL _intAddInGameOptions(void)
{
  W_FORMINIT sFormInit;

  audio_StopAll();

  //clear out any mission widgets - timers etc that may be on the screen
  clearMissionWidgets();

  setWidgetsStatus(TRUE);

  //if already open, then close!
  if (widgGetFromID(psWScreen,INTINGAMEOP))
  {
    intCloseInGameOptions(FALSE, TRUE);
    return TRUE;
  }

  intResetScreen(FALSE);

  // Pause the game.
  if (!gamePaused())
    kf_TogglePauseMode();

  memset(&sFormInit, 0, sizeof(W_FORMINIT));

  sFormInit.width = INTINGAMEOP_W;

  // add form
  sFormInit.formID = 0;
  sFormInit.id = INTINGAMEOP;
  sFormInit.style = WFORM_PLAIN;
  sFormInit.x = static_cast<SWORD>(INTINGAMEOP_X);
  sFormInit.y = static_cast<SWORD>(INTINGAMEOP_Y);
  sFormInit.height = INTINGAMEOP_H;

  if ((!bMultiPlayer || (NetPlay.bComms == 0)) && !bInTutorial) {}
  else
    sFormInit.height = INTINGAMEOP_HS;

  sFormInit.pDisplay = intOpenPlainForm;
  sFormInit.disableChildren = TRUE;

  widgAddForm(psWScreen, &sFormInit);

  // add 'quit' text
  if ((!bMultiPlayer || (NetPlay.bComms == 0)) && !bInTutorial)
    addIGTextButton(INTINGAMEOP_QUIT,INTINGAMEOP_5_Y, STR_GAME_QUIT,OPALIGN);
  else
    addIGTextButton(INTINGAMEOP_QUIT,INTINGAMEOP_3_Y, STR_GAME_QUIT,OPALIGN);

  // add 'resume'
  addIGTextButton(INTINGAMEOP_RESUME,INTINGAMEOP_1_Y, STR_GAME_RESUME,OPALIGN);

  // add 'options'
  addIGTextButton(INTINGAMEOP_OPTIONS,INTINGAMEOP_2_Y, STR_FE_OPTIONS,OPALIGN);

  if ((!bMultiPlayer || (NetPlay.bComms == 0)) && !bInTutorial)
  {
    // add 'load'
    addIGTextButton(INTINGAMEOP_LOAD,INTINGAMEOP_3_Y, STR_MISC_LOADGAME,OPALIGN);
    // add 'save'
    addIGTextButton(INTINGAMEOP_SAVE,INTINGAMEOP_4_Y, STR_MISC_SAVEGAME,OPALIGN);
  }

  intMode = INT_INGAMEOP;			// change interface mode.
  InGameOpUp = TRUE;					// inform interface.

  pie_SetMouse(IntImages, IMAGE_CURSOR_DEFAULT);			// reset cursor (hw)
  frameSetCursorFromRes(IDC_DEFAULT);						// reset cursor	(sw)

  return TRUE;
}

BOOL intAddInGameOptions(void) { return _intAddInGameOptions(); }

// ////////////////////////////////////////////////////////////////////////////

void ProcessOptionFinished(void)
{
  intMode = INT_NORMAL;

  //unpause.
  if (gamePaused())
    kf_TogglePauseMode();
}

void intCloseInGameOptionsNoAnim(BOOL bResetMissionWidgets)
{
  widgDelete(psWScreen, INTINGAMEOP);
  InGameOpUp = FALSE;

  ProcessOptionFinished();

  //don't add the widgets if the load/save screen is put up or exiting to front end
  if (bResetMissionWidgets)
    //put any widgets back on for the missions
    resetMissionWidgets();
}

// ////////////////////////////////////////////////////////////////////////////
BOOL intCloseInGameOptions(BOOL bPutUpLoadSave, BOOL bResetMissionWidgets)
{
  if (bPutUpLoadSave)
  {
    WIDGET* widg = widgGetFromID(psWScreen,INTINGAMEOP);
    if (widg)
      widgDelete(psWScreen,INTINGAMEOP);

    InGameOpUp = FALSE;
    ClosingInGameOp = TRUE;
  }
  else
  {
    // close the form.
    // Start the window close animation.
    auto Form = (W_TABFORM*)widgGetFromID(psWScreen,INTINGAMEOP);
    if (Form)
    {
      Form->display = intClosePlainForm;
      Form->pUserData = static_cast<void*>(nullptr);	// Used to signal when the close anim has finished.
      Form->disableChildren = TRUE;
      ClosingInGameOp = TRUE;		// like orderup/closingorder
      InGameOpUp = FALSE;
    }
  }

  ProcessOptionFinished();

  //don't add the widgets if the load/save screen is put up or exiting to front end
  if (bResetMissionWidgets)
    //put any widgets back on for the missions
    resetMissionWidgets();

  return TRUE;
}

// ////////////////////////////////////////////////////////////////////////////
// In Game Options house keeping stuff.
BOOL intRunInGameOptions(void)
{
  return TRUE;
}

// ////////////////////////////////////////////////////////////////////////////
// process clicks made by user.
void intProcessInGameOptions(UDWORD id)
{
  switch (id)
  {
    // NORMAL KEYS
    case INTINGAMEOP_QUIT:				//quit was pressed
      addQuitOptions();
      break;

    case INTINGAMEOP_QUIT_CONFIRM:		//quit was confirmed.
      intCloseInGameOptions(FALSE, FALSE);
      break;

    case INTINGAMEOP_OPTIONS:			//game options  was pressed
      addSlideOptions();
      break;

    case INTINGAMEOP_RESUME:			//resume was pressed.
      intCloseInGameOptions(FALSE, TRUE);
      break;

    case INTINGAMEOP_LOAD:
      intCloseInGameOptions(TRUE, FALSE);
    addLoadSave(LOAD_INGAME, "savegame\\", "gam", strresGetString(psStringRes, STR_MR_LOAD_GAME));
      break;
    case INTINGAMEOP_SAVE:
      intCloseInGameOptions(TRUE, FALSE);
      addLoadSave(SAVE_INGAME, "savegame\\", "gam", strresGetString(psStringRes, STR_MR_SAVE_GAME));
      break;

    // GAME OPTIONS KEYS 
    case INTINGAMEOP_FXVOL:
    case INTINGAMEOP_CDVOL:
      break;

    case INTINGAMEOP_FXVOL_S:
      mixer_SetWavVolume(widgGetSliderPos(psWScreen,INTINGAMEOP_FXVOL_S));
      break;
    case INTINGAMEOP_CDVOL_S:
      mixer_SetCDVolume(widgGetSliderPos(psWScreen,INTINGAMEOP_CDVOL_S));
      break;

    default:
      break;
  }
}
