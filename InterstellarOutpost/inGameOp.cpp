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
#include "mission.h"
#include "mixer.h"
#include "multiplay.h"
#include "pieState.h"
#include "Renderer.h"
#include "resource.h"

extern void addText(int FontID, uint32_t FormID, uint32_t id, uint32_t PosX, uint32_t PosY, char* txt, uint32_t attachID, bool* State);

//status bools.(for hci.h)
bool ClosingInGameOp = false;
bool InGameOpUp = false;

// ////////////////////////////////////////////////////////////////////////////
// functions

// ////////////////////////////////////////////////////////////////////////////

void AddMaxStringWidth(STR_RES* psRes, uint32_t StringID);
uint32_t GetMaxStringWidth(void);
void ResetMaxStringWidth(void);

static bool addQuitOptions(void)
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
  sFormInit.x = static_cast<int16_t>(INTINGAMEOP3_X);
  sFormInit.y = static_cast<int16_t>(INTINGAMEOP3_Y);
  sFormInit.height = INTINGAMEOP3_H;
  sFormInit.pDisplay = intOpenPlainForm;
  sFormInit.disableChildren = true;
  widgAddForm(psWScreen, &sFormInit);

  //resume
  addIGTextButton(INTINGAMEOP_RESUME,INTINGAMEOP_1_Y, STR_GAME_RESUME,OPALIGN);

  //  quit
  addIGTextButton(INTINGAMEOP_QUIT_CONFIRM,INTINGAMEOP_2_Y, STR_GAME_QUIT,OPALIGN);

  return true;
}

static bool _addSlideOptions()
{
  W_FORMINIT sFormInit;

  if (widgGetFromID(psWScreen,INTINGAMEOP))
    widgDelete(psWScreen, INTINGAMEOP);		// get rid of the old stuff.

  memset(&sFormInit, 0, sizeof(W_FORMINIT));

  // add form
  sFormInit.formID = 0;
  sFormInit.id = INTINGAMEOP;
  sFormInit.style = WFORM_PLAIN;
  sFormInit.x = static_cast<int16_t>(INTINGAMEOP2_X);
  sFormInit.y = static_cast<int16_t>(INTINGAMEOP2_Y);
  sFormInit.width = INTINGAMEOP2_W;
  sFormInit.height = INTINGAMEOP2_H;
  sFormInit.pDisplay = intOpenPlainForm;
  sFormInit.disableChildren = true;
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

  return true;
}

static bool addSlideOptions(void) { return _addSlideOptions(); }

// ////////////////////////////////////////////////////////////////////////////

static uint32_t MaxStringWidth;

void ResetMaxStringWidth(void) { MaxStringWidth = 0; }

void AddMaxStringWidth(STR_RES* psRes, uint32_t StringID)
{
  uint32_t StringWidth = iV_GetTextWidth(strresGetString(psRes, StringID));
  if (StringWidth > MaxStringWidth)
    MaxStringWidth = StringWidth;
}

uint32_t GetMaxStringWidth(void) { return MaxStringWidth; }

static bool _intAddInGameOptions(void)
{
  W_FORMINIT sFormInit;

  audio_StopAll();

  //clear out any mission widgets - timers etc that may be on the screen
  clearMissionWidgets();

  setWidgetsStatus(true);

  //if already open, then close!
  if (widgGetFromID(psWScreen,INTINGAMEOP))
  {
    intCloseInGameOptions(true);
    return true;
  }

  intResetScreen(false);

  memset(&sFormInit, 0, sizeof(W_FORMINIT));

  sFormInit.width = INTINGAMEOP_W;

  // add form
  sFormInit.formID = 0;
  sFormInit.id = INTINGAMEOP;
  sFormInit.style = WFORM_PLAIN;
  sFormInit.x = static_cast<int16_t>(INTINGAMEOP_X);
  sFormInit.y = static_cast<int16_t>(INTINGAMEOP_Y);
  sFormInit.height = INTINGAMEOP_HS;

  sFormInit.pDisplay = intOpenPlainForm;
  sFormInit.disableChildren = true;

  widgAddForm(psWScreen, &sFormInit);

  // add 'quit' text
  addIGTextButton(INTINGAMEOP_QUIT,INTINGAMEOP_3_Y, STR_GAME_QUIT,OPALIGN);

  // add 'resume'
  addIGTextButton(INTINGAMEOP_RESUME,INTINGAMEOP_1_Y, STR_GAME_RESUME,OPALIGN);

  // add 'options'
  addIGTextButton(INTINGAMEOP_OPTIONS,INTINGAMEOP_2_Y, STR_FE_OPTIONS,OPALIGN);

  intMode = INT_INGAMEOP;			// change interface mode.
  InGameOpUp = true;					// inform interface.

  Renderer::SetMouseCursor(IntImages, IMAGE_CURSOR_DEFAULT);			// reset cursor (hw)
  frameSetCursorFromRes(IDC_DEFAULT);						// reset cursor	(sw)

  return true;
}

bool intAddInGameOptions(void) { return _intAddInGameOptions(); }

// ////////////////////////////////////////////////////////////////////////////

void ProcessOptionFinished(void)
{
  intMode = INT_NORMAL;
}

void intCloseInGameOptionsNoAnim(bool bResetMissionWidgets)
{
  widgDelete(psWScreen, INTINGAMEOP);
  InGameOpUp = false;

  ProcessOptionFinished();

  //don't add the widgets if the load/save screen is put up or exiting to front end
  if (bResetMissionWidgets)
    //put any widgets back on for the missions
    resetMissionWidgets();
}

// ////////////////////////////////////////////////////////////////////////////
bool intCloseInGameOptions(bool bResetMissionWidgets)
{
  // close the form.
  // Start the window close animation.
  auto Form = (W_TABFORM*)widgGetFromID(psWScreen,INTINGAMEOP);
  if (Form)
  {
    Form->display = intClosePlainForm;
    Form->pUserData = static_cast<void*>(nullptr);	// Used to signal when the close anim has finished.
    Form->disableChildren = true;
    ClosingInGameOp = true;		// like orderup/closingorder
    InGameOpUp = false;
  }

  ProcessOptionFinished();

  //don't add the widgets if the load/save screen is put up or exiting to front end
  if (bResetMissionWidgets)
    //put any widgets back on for the missions
    resetMissionWidgets();

  return true;
}

// ////////////////////////////////////////////////////////////////////////////
// In Game Options house keeping stuff.
bool intRunInGameOptions(void)
{
  return true;
}

// ////////////////////////////////////////////////////////////////////////////
// process clicks made by user.
void intProcessInGameOptions(uint32_t id)
{
  switch (id)
  {
    // NORMAL KEYS
    case INTINGAMEOP_QUIT:				//quit was pressed
      addQuitOptions();
      break;

    case INTINGAMEOP_QUIT_CONFIRM:		//quit was confirmed.
      intCloseInGameOptions(false);
      break;

    case INTINGAMEOP_OPTIONS:			//game options  was pressed
      addSlideOptions();
      break;

    case INTINGAMEOP_RESUME:			//resume was pressed.
      intCloseInGameOptions(true);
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
