#include "pch.h"
#include "IntelMap.h"
#include "Button.h"
#include "Display.h"
#include "GTime.h"
#include "HCI.h"
#include "IntDisplay.h"
#include "IntImage.h"
#include "Loop.h"
#include "MapDisplay.h"
#include "Message.h"
#include "Objects.h"
#include "Research.h"
#include "ScriptExtern.h"
#include "Text.h"
#include "TextDraw.h"
#include "Widget.h"
#include "LegacyAudio.h"
#include "intfac.h"
#include "ivispatch.h"
#include "multiplay.h"
#include "pieBlitFunc.h"
#include "piedef.h"
#include "rendmode.h"

/* Intelligence Map screen IDs */
#define IDINTMAP_MSGFORM		6001	//The intelligence map tabbed form
#define IDINTMAP_CLOSE			6004	//The close button icon for the 3D view
#define	IDINTMAP_PAUSELABEL		6005	//The paused message
#define	IDINITMAP_TITLEVIEW		6006	//The Title view part of MSGVIEW
#define	IDINITMAP_PIEVIEW		6007	//The PIE view part of MSGVIEW
#define IDINTMAP_FLICVIEW		6008	//The Flic View part of MSGVIEW
#define IDINTMAP_TEXTVIEW		6009	//The Text area of MSGVIEW
#define	IDINTMAP_TITLELABEL		6010	//The title text

#define IDINTMAP_MSGSTART		6100	//The first button on the intelligence form
#define	IDINTMAP_MSGEND			6139	//The last button on the intelligence form (40 MAX)

/* Intelligence Map screen positions */
#define INTMAP_X				OBJ_BACKX
#define INTMAP_Y				OBJ_BACKY
#define INTMAP_WIDTH			OBJ_BACKWIDTH
#define INTMAP_HEIGHT			OBJ_BACKHEIGHT

#define INTMAP_LABELX			RET_X
#define INTMAP_LABELY			10
#define INTMAP_LABELWIDTH		60
#define INTMAP_LABELHEIGHT		20

/*tabbed message form screen positions */
#define INTMAP_MSGX				OBJ_TABX
#define INTMAP_MSGY				OBJ_TABY
#define INTMAP_MSGWIDTH			OBJ_WIDTH
#define INTMAP_MSGHEIGHT		OBJ_HEIGHT

/* Length of time the message stays on the bottom of the screen for in milliseconds */
#define	INTEL_TXT_LIFE			2000

//define the 3D View sizes and positions that are required - relative to INTMAP_FORM
#define	INTMAP_RESEARCHX		(100 + D_W)
#define INTMAP_RESEARCHY		(30	+ D_H)
#define	INTMAP_RESEARCHWIDTH	440
#define INTMAP_RESEARCHHEIGHT	288

/*dimensions for Title view section relative to IDINTMAP_MSGVIEW*/
/*dimensions for PIE view section relative to IDINTMAP_MSGVIEW*/
#define	INTMAP_TITLEX			0
#define INTMAP_TITLEY			0
#define	INTMAP_TITLEWIDTH		INTMAP_RESEARCHWIDTH
#define INTMAP_TITLEHEIGHT		18
#define	INTMAP_PIEX				3
#define INTMAP_PIEY				24

/*dimensions for FLIC view section relative to IDINTMAP_MSGVIEW*/
#define	INTMAP_FLICX			245
#define INTMAP_FLICY			24
#define	INTMAP_FLICWIDTH		192
#define INTMAP_FLICHEIGHT		170
/*dimensions for TEXT view section relative to IDINTMAP_MSGVIEW*/
#define	INTMAP_TEXTX			0
#define INTMAP_TEXTY			200
#define	INTMAP_TEXTWIDTH		INTMAP_RESEARCHWIDTH
#define INTMAP_TEXTHEIGHT		88
#define TEXT_XINDENT				5
#define TEXT_YINDENT				5

//position for text on full screen video
#define VIDEO_TEXT_TOP_X				20
#define VIDEO_TEXT_TOP_Y				20
#define VIDEO_TEXT_BOTTOM_X				20
#define VIDEO_TEXT_BOTTOM_Y				444

#define TEXT_START_FRAME	0
#define TEXT_END_FRAME			9999

/* the widget screen */
extern W_SCREEN* psWScreen;

/* Static variables ********************/
static uint32_t messageID;
static bool immediateMessage = false;

//flags whether to open the Intel Screen with a message
static bool playCurrent;

/* functions declarations ****************/
static bool intAddMessageForm(bool playCurrent);
/*Displays the buttons used on the intelligence map */
static void intDisplayMessageButton(WIDGET* psWidget, uint32_t xOffset, uint32_t yOffset, uint32_t* pColours);

/*deal with the actual button press - proxMsg is set to true if a proximity 
  button has been pressed*/
static void intIntelButtonPressed(bool proxMsg, uint32_t id);

static void intDisplayPIEView(WIDGET* psWidget, uint32_t xOffset, uint32_t yOffset, uint32_t* pColours);
static void intDisplayFLICView(WIDGET* psWidget, uint32_t xOffset, uint32_t yOffset, uint32_t* pColours);
static void intDisplayTEXTView(WIDGET* psWidget, uint32_t xOffset, uint32_t yOffset, uint32_t* pColours);

/*********************** VARIABLES ****************************/
// The current message being displayed
MESSAGE* psCurrentMsg = nullptr;

// The display stats for the current messages' text
TEXT_DISPLAY currentTextDisplay;

#define PAUSE_DISPLAY_CONDITION (!bMultiPlayer)
#define PAUSEMESSAGE_YOFFSET (0)

/* Add the Intelligence Map widgets to the widget screen */
bool _intAddIntelMap(void)
{
  W_FORMINIT sFormInit;
  W_LABINIT sLabInit;
  bool Animate = true;

  //check playCurrent with psCurrentMsg
  if (psCurrentMsg == nullptr)
    playCurrent = false;
  else
    playCurrent = true;

  // Is the form already up?
  if (widgGetFromID(psWScreen,IDINTMAP_FORM) != nullptr)
  {
    intRemoveIntelMapNoAnim();
    Animate = false;
  }
  else
    audio_StopAll();

  //add message to indicate game is paused - single player mode
  if (PAUSE_DISPLAY_CONDITION)
    if (widgGetFromID(psWScreen,IDINTMAP_PAUSELABEL) == nullptr)
    {
      memset(&sLabInit, 0, sizeof(W_LABINIT));
      sLabInit.id = IDINTMAP_PAUSELABEL;
      sLabInit.formID = 0;
      sLabInit.style = WLAB_PLAIN;
      sLabInit.x = INTMAP_LABELX;
      sLabInit.y = INTMAP_LABELY + PAUSEMESSAGE_YOFFSET;
      sLabInit.width = INTMAP_LABELWIDTH;
      sLabInit.height = INTMAP_LABELHEIGHT;
      sLabInit.pText = strresGetString(psStringRes, STR_MISC_PAUSED);
      sLabInit.FontID = WFont;
      if (!widgAddLabel(psWScreen, &sLabInit))
        return false;
    }

  //set pause states before putting the interface up
  setIntelligencePauseState();

  sFormInit = {};

  // Add the main Intelligence Map form 
  sFormInit.formID = 0;
  sFormInit.id = IDINTMAP_FORM;
  sFormInit.style = WFORM_PLAIN;
  sFormInit.x = static_cast<int16_t>(INTMAP_X);
  sFormInit.y = static_cast<int16_t>(INTMAP_Y);
  sFormInit.width = INTMAP_WIDTH;
  sFormInit.height = INTMAP_HEIGHT;
  // If the window was closed then do open animation.
  if (Animate)
  {
    sFormInit.pDisplay = intOpenPlainForm;
    sFormInit.disableChildren = true;
  }
  else
  // otherwise just recreate it.
    sFormInit.pDisplay = intDisplayPlainForm;

  //sFormInit.pDisplay = intDisplayPlainForm;
  if (!widgAddForm(psWScreen, &sFormInit))
    return false;

  if (!intAddMessageForm(playCurrent))
    return false;

  return true;
}

/* Add the Message sub form */
static bool intAddMessageForm(bool playCurrent)
{
  W_FORMINIT sFormInit;
  W_FORMINIT sBFormInit;
  uint32_t numButtons, i;
  MESSAGE* psMessage;
  RESEARCH* psResearch;
  int32_t BufferID;

  /* Add the Message form */
  memset(&sFormInit, 0, sizeof(W_FORMINIT));
  sFormInit.formID = IDINTMAP_FORM;
  sFormInit.id = IDINTMAP_MSGFORM;
  sFormInit.style = WFORM_TABBED;
  sFormInit.width = INTMAP_MSGWIDTH;
  sFormInit.height = INTMAP_MSGHEIGHT;
  sFormInit.x = INTMAP_MSGX;
  sFormInit.y = INTMAP_MSGY;

  sFormInit.majorPos = WFORM_TABTOP;
  sFormInit.minorPos = WFORM_TABNONE;
  sFormInit.majorSize = OBJ_TABWIDTH;
  sFormInit.majorOffset = OBJ_TABOFFSET;
  sFormInit.tabVertOffset = (OBJ_TABHEIGHT / 2);
  sFormInit.tabMajorThickness = OBJ_TABHEIGHT;

  numButtons = 0;
  //numProxMsg = 0;
  /*work out the number of buttons */
  for (psMessage = apsMessages[selectedPlayer]; psMessage; psMessage = psMessage->psNext)
  {
    //ignore proximity messages here
    if (psMessage->type != MSG_PROXIMITY)
      numButtons++;

    //stop adding the buttons once max has been reached
    if (numButtons > (IDINTMAP_MSGEND - IDINTMAP_MSGSTART))
      break;
  }

  //set the number of tabs required
  sFormInit.numMajor = numForms((OBJ_BUTWIDTH + OBJ_GAP) * numButtons, (OBJ_WIDTH - OBJ_GAP) * 2);

  //set minor tabs to 1
  for (i = 0; i < sFormInit.numMajor; i++)
    sFormInit.aNumMinors[i] = 1;

  sFormInit.pFormDisplay = intDisplayObjectForm;
  sFormInit.pUserData = static_cast<void*>(&StandardTab);
  sFormInit.pTabDisplay = intDisplayTab;

  if (!widgAddForm(psWScreen, &sFormInit))
    return false;

  /* Add the message buttons */
  memset(&sBFormInit, 0, sizeof(W_FORMINIT));
  sBFormInit.formID = IDINTMAP_MSGFORM;
  sBFormInit.id = IDINTMAP_MSGSTART;
  sBFormInit.majorID = 0;
  sBFormInit.minorID = 0;
  sBFormInit.style = WFORM_CLICKABLE;
  sBFormInit.x = OBJ_STARTX;
  sBFormInit.y = OBJ_STATSTARTY;
  sBFormInit.width = OBJ_BUTWIDTH;
  sBFormInit.height = OBJ_BUTHEIGHT;

  ClearObjectBuffers();

  //add each button
  messageID = 0;
  for (psMessage = apsMessages[selectedPlayer]; psMessage; psMessage = psMessage->psNext)
  {
    if (psMessage->type == MSG_PROXIMITY)
      //ignore proximity messages here
      continue;

    /* Set the tip and add the button */
    switch (psMessage->type)
    {
      case MSG_RESEARCH:
        psResearch = getResearchForMsg((VIEWDATA*)psMessage->pViewData);
        if (psResearch) { sBFormInit.pTip = getStatName(psResearch); }
        else
          sBFormInit.pTip = strresGetString(psStringRes, STR_INT_RESMESSAGE);
        break;
      case MSG_CAMPAIGN:
        sBFormInit.pTip = strresGetString(psStringRes, STR_INT_GENMESSAGE);
        break;
      case MSG_MISSION:
        sBFormInit.pTip = strresGetString(psStringRes, STR_INT_MISMESSAGE);
        break;
    }

    BufferID = GetObjectBuffer();
    ASSERT_TEXT(BufferID >= 0,"Unable to acquire object buffer.");
    RENDERBUTTON_INUSE(&ObjectBuffers[BufferID]);
    ObjectBuffers[BufferID].Data = static_cast<void*>(psMessage);
    sBFormInit.pUserData = static_cast<void*>(&ObjectBuffers[BufferID]);
    sBFormInit.pDisplay = intDisplayMessageButton;

    if (!widgAddForm(psWScreen, &sBFormInit))
      return false;

    /* if the current message matches psSelected lock the button */
    if (psMessage == psCurrentMsg)
    {
      messageID = sBFormInit.id;
      widgSetButtonState(psWScreen, messageID, WBUT_LOCK);
      widgSetTabs(psWScreen, IDINTMAP_MSGFORM, sBFormInit.majorID, 0);
    }

    /* Update the init struct for the next button */
    sBFormInit.id += 1;

    //stop adding the buttons when at max
    if (sBFormInit.id > IDINTMAP_MSGEND)
      break;

    ASSERT_TEXT(sBFormInit.id < (IDINTMAP_MSGEND+1),"Too many message buttons");

    sBFormInit.x += OBJ_BUTWIDTH + OBJ_GAP;
    if (sBFormInit.x + OBJ_BUTWIDTH + OBJ_GAP > INTMAP_MSGWIDTH)
    {
      sBFormInit.x = OBJ_STARTX;
      sBFormInit.y += OBJ_BUTHEIGHT + OBJ_GAP;
    }

    if (sBFormInit.y + OBJ_BUTHEIGHT + OBJ_GAP > INTMAP_MSGHEIGHT)
    {
      sBFormInit.y = OBJ_STATSTARTY;
      sBFormInit.majorID += 1;
    }
  }
  //check to play current message instantly
  if (playCurrent)
  {
    //is it a proximity message?
    if (psCurrentMsg->type != MSG_PROXIMITY)
      intIntelButtonPressed(false, messageID);
  }
  return true;
}

/*Add the 3D world view for the particular message (only research nmessages now) */
bool intAddMessageView(MESSAGE* psMessage)
{
  W_FORMINIT sFormInit;
  W_BUTINIT sButInit;
  W_LABINIT sLabInit;
  bool Animate = false;
  RESEARCH* psResearch;

  ASSERT_TEXT(psMessage->type == MSG_RESEARCH, "intAddMessageView: invalid message type");

  // Is the form already up?
  if (widgGetFromID(psWScreen,IDINTMAP_MSGVIEW) != nullptr)
  {
    intRemoveMessageView(false);
    Animate = false;
  }

  /* Add the base form */
  memset(&sFormInit, 0, sizeof(W_FORMINIT));
  sFormInit.formID = 0;
  sFormInit.id = IDINTMAP_MSGVIEW;
  sFormInit.style = WFORM_PLAIN;
  //size and position depends on the type of message - ONLY RESEARCH now
  sFormInit.width = INTMAP_RESEARCHWIDTH;
  sFormInit.height = INTMAP_RESEARCHHEIGHT;
  sFormInit.x = static_cast<int16_t>(INTMAP_RESEARCHX);
  sFormInit.y = static_cast<int16_t>(INTMAP_RESEARCHY);

  // If the window was closed then do open animation.
  if (Animate)
  {
    sFormInit.pDisplay = intOpenPlainForm;
    sFormInit.disableChildren = true;
  }
  else
  // otherwise just display it.
    sFormInit.pDisplay = intDisplayPlainForm;

  if (!widgAddForm(psWScreen, &sFormInit))
    return false;

  /* Add the close box */
  memset(&sButInit, 0, sizeof(W_BUTINIT));
  sButInit.formID = IDINTMAP_MSGVIEW;
  sButInit.id = IDINTMAP_CLOSE;
  sButInit.style = WBUT_PLAIN;
  sButInit.x = static_cast<int16_t>(sFormInit.width - OPT_GAP - CLOSE_SIZE);
  sButInit.y = OPT_GAP;
  sButInit.width = CLOSE_SIZE;
  sButInit.height = CLOSE_SIZE;
  sButInit.pTip = strresGetString(psStringRes, STR_MISC_CLOSE);
  sButInit.pDisplay = intDisplayImageHilight;
  sButInit.pUserData = (void*)PACKDWORD_TRI(0, IMAGE_CLOSEHILIGHT, IMAGE_CLOSE);
  if (!widgAddButton(psWScreen, &sButInit))
    return false;

  /*add the Label for the title box*/
  memset(&sLabInit, 0, sizeof(W_LABINIT));
  sLabInit.id = IDINTMAP_TITLELABEL;
  sLabInit.formID = IDINTMAP_MSGVIEW;
  sLabInit.style = WLAB_PLAIN;
  sLabInit.x = INTMAP_TITLEX + TEXT_XINDENT;
  sLabInit.y = INTMAP_TITLEY + TEXT_YINDENT;
  sLabInit.width = INTMAP_TITLEWIDTH;
  sLabInit.height = INTMAP_TITLEHEIGHT;
  //print research name in title bar

  ASSERT_TEXT(psMessage->type != MSG_PROXIMITY, "intAddMessageView:Invalid message type for research");

  psResearch = getResearchForMsg((VIEWDATA*)psMessage->pViewData);

  ASSERT_TEXT(psResearch!=NULL,"Research not found");
  //sLabInit.pText=psResearch->pName;
  sLabInit.pText = getStatName(psResearch);

  sLabInit.FontID = WFont;
  if (!widgAddLabel(psWScreen, &sLabInit))
    return false;

  /*Add the PIE box*/

  memset(&sFormInit, 0, sizeof(W_FORMINIT));
  sFormInit.formID = IDINTMAP_MSGVIEW;
  sFormInit.id = IDINITMAP_PIEVIEW;
  sFormInit.style = WFORM_PLAIN;
  sFormInit.x = INTMAP_PIEX;
  sFormInit.y = INTMAP_PIEY;
  sFormInit.width = INTMAP_PIEWIDTH;
  sFormInit.height = INTMAP_PIEHEIGHT;
  sFormInit.pDisplay = intDisplayPIEView;
  sFormInit.pUserData = static_cast<void*>(psMessage);
  if (!widgAddForm(psWScreen, &sFormInit))
    return false;

  /*Add the Flic box */
  memset(&sFormInit, 0, sizeof(W_FORMINIT));
  sFormInit.formID = IDINTMAP_MSGVIEW;
  sFormInit.id = IDINTMAP_FLICVIEW;
  sFormInit.style = WFORM_PLAIN;
  sFormInit.x = INTMAP_FLICX;
  sFormInit.y = INTMAP_FLICY;
  sFormInit.width = INTMAP_FLICWIDTH;
  sFormInit.height = INTMAP_FLICHEIGHT;
  sFormInit.pDisplay = intDisplayFLICView;
  sFormInit.pUserData = static_cast<void*>(psMessage);
  if (!widgAddForm(psWScreen, &sFormInit))
    return false;

  /*Add the text box*/
  memset(&sFormInit, 0, sizeof(W_FORMINIT));
  sFormInit.formID = IDINTMAP_MSGVIEW;
  sFormInit.id = IDINTMAP_TEXTVIEW;
  sFormInit.style = WFORM_PLAIN;
  sFormInit.x = INTMAP_TEXTX;
  sFormInit.y = INTMAP_TEXTY;
  sFormInit.width = INTMAP_TEXTWIDTH;
  sFormInit.height = INTMAP_TEXTHEIGHT;
  sFormInit.pDisplay = intDisplayTEXTView;
  sFormInit.pUserData = static_cast<void*>(psMessage);
  if (!widgAddForm(psWScreen, &sFormInit))
    return false;

  return true;
}

/* Process return codes from the Intelligence Map */
void intProcessIntelMap(uint32_t id)
{
  if (id >= IDINTMAP_MSGSTART && id <= IDINTMAP_MSGEND)
    intIntelButtonPressed(false, id);
  else if (id == IDINTMAP_CLOSE)
  {
    //if close button pressed on 3D View then close the view only
    psCurrentMsg = nullptr;
    intRemoveMessageView(true);
  }
}

// Add all the Video Sequences for a message 
void StartMessageSequences(MESSAGE* psMessage, bool Start)
{
  //should never have a proximity message here
  if (psMessage->type == MSG_PROXIMITY)
    return;

  if (psMessage->pViewData && ((VIEWDATA*)psMessage->pViewData)->type == VIEW_RES)
  {
    VIEW_RESEARCH* psViewReplay = static_cast<VIEW_RESEARCH*>(((VIEWDATA*)psCurrentMsg->pViewData)->pData);
    // Do nothing now..
  }
}

uint32_t ButtonPresses = 0;

/* 
deal with the actual button press - proxMsg is set to true if a proximity 
button has been pressed
*/
void _intIntelButtonPressed(bool proxMsg, uint32_t id)
{
  MESSAGE* psMessage;
  //, i;
  //	char aAudioName[MAX_STR_LENGTH];	// made static to reduce stack usage.

  UNUSEDPARAMETER(proxMsg);

  ASSERT_TEXT(proxMsg = true, "intIntelButtonPressed: Shouldn't be able to get a proximity message!");

  /* message button has been pressed - clear the old button and messageView*/
  if (messageID != 0)
  {
    widgSetButtonState(psWScreen, messageID, 0);
    intRemoveMessageView(false);
    psCurrentMsg = nullptr;
    //initTextDisplay(psCurrentMsg, WFont, 255);
  }

  /* Lock the new button */
  // This means we can't click on the same movie button twice.
  widgSetButtonState(psWScreen, id, WBUT_CLICKLOCK);
  messageID = id;

  //Find the message for the new button */
  uint32_t currID = IDINTMAP_MSGSTART;
  for (psMessage = apsMessages[selectedPlayer]; psMessage; psMessage = psMessage->psNext)
    if (psMessage->type != MSG_PROXIMITY)
    {
      if (currID == id)
        break;
      currID++;
    }

  //deal with the message if one
  if (psMessage)
  {
    //set the current message
    psCurrentMsg = psMessage;

    //set the read flag
    psCurrentMsg->read = true;

    //should never have a proximity message
    if (psMessage->type == MSG_PROXIMITY)
      return;

    if (((VIEWDATA*)psMessage->pViewData)->type == VIEW_RES)
    {
      RESEARCH* psResearch = getResearchForMsg((VIEWDATA*)psMessage->pViewData);
      if (psResearch != nullptr)
        switch (psResearch->iconID)
        {
          case IMAGE_RES_DROIDTECH:
            audio_PlayStream("sequenceAudio\\Res_Droid.wav", AUDIO_VOL_MAX, nullptr);
            break;
          case IMAGE_RES_WEAPONTECH:
            audio_PlayStream("sequenceAudio\\Res_Weapons.wav", AUDIO_VOL_MAX, nullptr);
            break;
          case IMAGE_RES_COMPUTERTECH:
            audio_PlayStream("sequenceAudio\\Res_com.wav", AUDIO_VOL_MAX, nullptr);
            break;
          case IMAGE_RES_POWERTECH:
            audio_PlayStream("sequenceAudio\\Res_Power.wav", AUDIO_VOL_MAX, nullptr);
            break;
          case IMAGE_RES_SYSTEMTECH:
            audio_PlayStream("sequenceAudio\\Res_SysTech.wav", AUDIO_VOL_MAX, nullptr);
            break;
          case IMAGE_RES_STRUCTURETECH:
            audio_PlayStream("sequenceAudio\\Res_StruTech.wav", AUDIO_VOL_MAX, nullptr);
            break;
          case IMAGE_RES_CYBORGTECH:
            audio_PlayStream("sequenceAudio\\Res_Droid.wav", AUDIO_VOL_MAX, nullptr);
            break;
          case IMAGE_RES_DEFENCE:
            audio_PlayStream("sequenceAudio\\Res_StruTech.wav", AUDIO_VOL_MAX, nullptr);
            break;
        }
      //and finally for the dumb?
      if (psMessage->pViewData)
        intAddMessageView(psMessage);
    }
  }
}

void intCleanUpIntelMap(void)
{
  MESSAGE* psNext;

  //remove any research messages that have been read
  for (MESSAGE* psMessage = apsMessages[selectedPlayer]; psMessage != nullptr; psMessage = psNext)
  {
    psNext = psMessage->psNext;
    if (psMessage->type == MSG_RESEARCH && psMessage->read)
      removeMessage(psMessage, selectedPlayer);
  }
  resetIntelligencePauseState();
  immediateMessage = false;
}

/* Remove the Intelligence Map widgets from the screen */
void intRemoveIntelMap(void)
{
  //remove 3dView if still there
  WIDGET* Widg = widgGetFromID(psWScreen,IDINTMAP_MSGVIEW);
  if (Widg)
    intRemoveMessageView(false);

  // Start the window close animation.
  W_TABFORM* Form = (W_TABFORM*)widgGetFromID(psWScreen,IDINTMAP_FORM);
  Form->display = intClosePlainForm;
  Form->disableChildren = true;
  Form->pUserData = static_cast<void*>(0);	// Used to signal when the close anim has finished.
  ClosingIntelMap = true;
  //remove the text label
  widgDelete(psWScreen, IDINTMAP_PAUSELABEL);

  intCleanUpIntelMap();
}

/* Remove the Intelligence Map widgets from the screen */
void intRemoveIntelMapNoAnim(void)
{
  //remove 3dView if still there
  WIDGET* Widg = widgGetFromID(psWScreen,IDINTMAP_MSGVIEW);
  if (Widg)
    intRemoveMessageView(false);
  //remove main Intelligence screen
  widgDelete(psWScreen, IDINTMAP_FORM);
  //remove the text label
  widgDelete(psWScreen, IDINTMAP_PAUSELABEL);

  intCleanUpIntelMap();
}

/* Remove the Message View from the Intelligence screen */
void intRemoveMessageView(bool animated)
{
  //remove 3dView if still there
  W_TABFORM* Form = (W_TABFORM*)widgGetFromID(psWScreen,IDINTMAP_MSGVIEW);
  if (Form)
  {
    if (animated)
    {
      widgDelete(psWScreen, IDINTMAP_CLOSE);
      // Start the window close animation.
      Form->display = intClosePlainForm;
      Form->disableChildren = true;
      Form->pUserData = static_cast<void*>(0);	// Used to signal when the close anim has finished.
      ClosingMessageView = true;
    }
    else
    {
      //remove without the animating close window
      widgDelete(psWScreen, IDINTMAP_MSGVIEW);
    }
  }
}

/*Displays the buttons used on the intelligence map */
void intDisplayMessageButton(WIDGET* psWidget, uint32_t xOffset, uint32_t yOffset, uint32_t* pColours)
{
  auto psButton = (W_CLICKFORM*)psWidget;
  auto psBuffer = static_cast<RENDERED_BUTTON*>(psButton->pUserData);
  uint32_t IMDType = 0;
  int32_t image = -1;
  RESEARCH* pResearch = nullptr;
  BASE_STATS* psResGraphic = nullptr;
  bool MovieButton = false;

  OpenButtonRender(static_cast<uint16_t>(xOffset + psButton->x), static_cast<uint16_t>(yOffset + psButton->y), psButton->width, psButton->height);

  uint32_t Down = psButton->state & (WBUTS_DOWN | WBUTS_CLICKLOCK);
  bool Hilight = psButton->state & WBUTS_HILITE;

  // Get the object associated with this widget.
  MESSAGE* psMsg = static_cast<MESSAGE*>(psBuffer->Data);
  //shouldn't have any proximity messages here...
  if (psMsg->type == MSG_PROXIMITY)
    return;
  //set the graphic for the button
  switch (psMsg->type)
  {
    case MSG_RESEARCH:
      pResearch = getResearchForMsg((VIEWDATA*)psMsg->pViewData);
    //set the IMDType depending on what stat is associated with the research
      if (pResearch->psStat)
      {
        //we have a Stat associated with this research topic
        if (StatIsStructure(pResearch->psStat))
        {
          //this defines how the button is drawn
          IMDType = IMDTYPE_STRUCTURESTAT;
          psResGraphic = pResearch->psStat;
        }
        else
        {
          uint32_t compID = StatIsComponent(pResearch->psStat);
          if (compID != COMP_UNKNOWN)
          {
            //this defines how the button is drawn
            IMDType = IMDTYPE_COMPONENT;
            psResGraphic = pResearch->psStat;
          }
          else
          {
            Fatal("intDisplayMessageButton: invalid stat");
          }
        }
      }
      else
      {
        //no Stat for this research topic so use the research topic to define what is drawn
        psResGraphic = (BASE_STATS*)pResearch;
        IMDType = IMDTYPE_RESEARCH;
      }
      break;
    case MSG_CAMPAIGN:
      image = IMAGE_INTEL_CAMPAIGN;
      MovieButton = true;
      break;
    case MSG_MISSION:
      image = IMAGE_INTEL_MISSION;
      MovieButton = true;
      break;
    default: Fatal("Unknown message type");
      return;
  }

  //if research message
  if (pResearch)
  {
    if (pResearch->iconID != NO_RESEARCH_ICON)
      image = pResearch->iconID;

    //do we have the same icon for the top right hand corner?
    if (image > 0)
      RenderToButton(IntImages, static_cast<uint16_t>(image), psResGraphic, selectedPlayer, psBuffer, Down, IMDType,TOPBUTTON);
    else
      RenderToButton(nullptr, 0, pResearch, selectedPlayer, psBuffer, Down, IMDType,TOPBUTTON); //ajl, changed from 0 to selectedPlayer
  }
  else
  //draw buttons for mission and general messages
  {
    if (image > 0)
    {
      if (MovieButton)
        // draw the button with the relevant image, don't add Down to the image ID if it's
        // a movie button.
        RenderImageToButton(IntImages, static_cast<uint16_t>(image), psBuffer, Down,TOPBUTTON);
      else
        //draw the button with the relevant image
        RenderImageToButton(IntImages, static_cast<uint16_t>(image + Down), psBuffer, Down,TOPBUTTON);
    }
  }

  // Draw the button.
  RenderButton(psWidget, psBuffer, xOffset + psButton->x, yOffset + psButton->y, TOPBUTTON, Down);

  CloseButtonRender();

  if (Hilight)
  {
    iV_DrawTransImage(IntImages, IMAGE_BUT_HILITE, xOffset + psButton->x, yOffset + psButton->y);
  }
}

/* displays the PIE view for the current message */
void intDisplayPIEView(WIDGET* psWidget, uint32_t xOffset, uint32_t yOffset, uint32_t* pColours)
{
  auto Form = (W_TABFORM*)psWidget;
  auto psMessage = static_cast<MESSAGE*>(Form->pUserData);
  UNUSEDPARAMETER(pColours);

  //shouldn't have any proximity messages here...
  if (psMessage->type == MSG_PROXIMITY)
    return;

  if (psMessage && psMessage->pViewData)
  {
    uint32_t x0 = xOffset + Form->x;
    uint32_t y0 = yOffset + Form->y;
    uint32_t x1 = x0 + Form->width;
    uint32_t y1 = y0 + Form->height;

    //moved from after close render
    RenderWindowFrame(&FrameNormal, x0 - 1, y0 - 1, x1 - x0 + 2, y1 - y0 + 2);

    OpenButtonRender(static_cast<uint16_t>(xOffset + Form->x), static_cast<uint16_t>(yOffset + Form->y), Form->width, Form->height);

    if (((VIEWDATA*)psMessage->pViewData)->type != VIEW_RES)
    {
      Fatal("intDisplayPIEView: Invalid message type");
    }

    RESEARCH* psResearch = getResearchForMsg((VIEWDATA*)psCurrentMsg->pViewData);
    renderResearchToBuffer(pIntelMapSurface, psResearch, x0 + (x1 - x0) / 2, y0 + (y1 - y0) / 2);
    CloseButtonRender();

    //draw image icon in top left of window
    int16_t image = static_cast<int16_t>(getResearchForMsg((VIEWDATA*)psMessage->pViewData)->iconID);
    if (image > 0)
      iV_DrawTransImage(IntImages, image, x0, y0);
  }
}

/* displays the FLIC view for the current message */
void intDisplayFLICView(WIDGET* psWidget, uint32_t xOffset, uint32_t yOffset, uint32_t* pColours)
{
  auto Form = (W_TABFORM*)psWidget;
  auto psMessage = static_cast<MESSAGE*>(Form->pUserData);
  UNUSEDPARAMETER(pColours);

  //shouldn't have any proximity messages here...
  if (psMessage->type == MSG_PROXIMITY)
    return;

  if (psMessage && psMessage->pViewData)
  {
    OpenButtonRender(static_cast<uint16_t>(xOffset + Form->x), static_cast<uint16_t>(yOffset + Form->y), Form->width, Form->height);

    if (((VIEWDATA*)psMessage->pViewData)->type != VIEW_RES)
    {
      Fatal("intDisplayFLICView: Invalid message type");
    }
    CloseButtonRender();
  }
}

/* displays the TEXT view for the current message */
void intDisplayTEXTView(WIDGET* psWidget, uint32_t xOffset, uint32_t yOffset, uint32_t* pColours)
{
  auto Form = (W_TABFORM*)psWidget;
  auto psMessage = static_cast<MESSAGE*>(Form->pUserData);
  uint32_t linePitch;
  UNUSEDPARAMETER(pColours);

  uint32_t x0 = xOffset + Form->x;
  uint32_t y0 = yOffset + Form->y;
  uint32_t x1 = x0 + Form->width;
  uint32_t y1 = y0 + Form->height;
  uint32_t ty = y0;

  RenderWindowFrame(&FrameNormal, x0, y0, x1 - x0, y1 - y0);

  if (psMessage)
  {
    iV_SetFont(WFont);
    /* Get the travel to the next line */
    linePitch = iV_GetTextLineSize();
    /* Fix for spacing.... */
    linePitch += 6;
    ty += 3;
    /* Fix for spacing.... */

    iV_SetTextColour(iV_PaletteNearestColour(255, 255, 255));
    //add each message
    for (uint32_t i = 0; i < ((VIEWDATA*)psMessage->pViewData)->numText; i++)
    {
      //check haven't run out of room first!
      if (i * linePitch > Form->height)
      {
        Fatal("intDisplayTEXTView: Run out of room!");
      }
      //need to check the string will fit!
      iV_DrawText(((VIEWDATA*)psMessage->pViewData)->ppTextMsg[i], x0 + TEXT_XINDENT, (ty + TEXT_YINDENT * 3) + (i * linePitch));
    }
  }
}

/*sets psCurrentMsg for the Intelligence screen*/
void setCurrentMsg(void)
{
  MESSAGE* psLastMsg = nullptr;
  for (MESSAGE* psMsg = apsMessages[selectedPlayer]; psMsg != nullptr; psMsg = psMsg->psNext)
    if (psMsg->type != MSG_PROXIMITY)
      psLastMsg = psMsg;
  psCurrentMsg = psLastMsg;
}

/*sets which states need to be paused when the intelligence screen is up*/
void setIntelligencePauseState(void)
{
  if (!bMultiPlayer)
  {
    gameTimeStop();
    setGameUpdatePause(true);
    if (!bInTutorial)
    {	// Don't pause the scripts or the console if the tutorial is running.
      setScriptPause(true);
      setConsolePause(true);
    }
    setScrollPause(true);
  }
}

/*resets the pause states */
void resetIntelligencePauseState(void)
{
  if (!bMultiPlayer)
  {
    setGameUpdatePause(false);
    if (!bInTutorial)
      setScriptPause(false);
    setScrollPause(false);
    setConsolePause(false);
    gameTimeStart();
  }
}

void displayImmediateMessage(MESSAGE* psMessage)
{
  DebugTrace("\n\n\n\n\n\nDisplayImmedMessage\n\n\n\n\n");

  // Need to unload the research strings because the movies need the memory.

  StartMessageSequences(psMessage,true);
}

// return whether a message is immediate
bool messageIsImmediate(void) { return immediateMessage; }

/*sets the flag*/
void setMessageImmediate(bool state) { immediateMessage = state; }

bool intAddIntelMap(void)
{
  return _intAddIntelMap();
}

void intIntelButtonPressed(bool proxMsg, uint32_t id)
{
  _intIntelButtonPressed(proxMsg, id);
}
