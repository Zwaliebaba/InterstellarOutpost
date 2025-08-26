#include "pch.h"
#include "IntelMap.h"
#include "audio.h"
#include "Button.h"
#include "cdaudio.h"
#include "Display.h"
#include "GTime.h"
#include "HCI.h"
#include "IntDisplay.h"
#include "Loop.h"
#include "MapDisplay.h"
#include "Message.h"
#include "multiplay.h"
#include "Objects.h"
#include "piedef.h"
#include "rendmode.h"
#include "Research.h"
#include "ScriptExtern.h"
#include "seqDisp.h"
#include "Text.h"
#include "Widget.h"
#include "csnap.h"
#include "intfac.h"
#include "IntImage.h"
#include "TextDraw.h"

extern CURSORSNAP InterfaceSnap;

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

/*3D View message form screen positions relative to INTMAP_FORM */
//#define INTMAP_VIEWX			211
//#define INTMAP_VIEWY			(-260)	
//#define INTMAP_VIEWWIDTH		MSG_BUFFER_WIDTH
//#define INTMAP_VIEWHEIGHT		MSG_BUFFER_HEIGHT

/* Length of time the message stays on the bottom of the screen for in milliseconds */
#define	INTEL_TXT_LIFE			2000

//define the 3D View sizes and positions that are required - relative to INTMAP_FORM
//#ifdef WIN32
#define	INTMAP_RESEARCHX		(100 + D_W)
#define INTMAP_RESEARCHY		(30	+ D_H)
#ifdef WIN32
#define	INTMAP_RESEARCHWIDTH	440
#define INTMAP_RESEARCHHEIGHT	288
#else
#define	INTMAP_RESEARCHWIDTH	440
#define INTMAP_RESEARCHHEIGHT	200
#endif

/*dimensions for Title view section relative to IDINTMAP_MSGVIEW*/
/*dimensions for PIE view section relative to IDINTMAP_MSGVIEW*/
#ifdef WIN32
#define	INTMAP_TITLEX			0
#define INTMAP_TITLEY			0
#define	INTMAP_TITLEWIDTH		INTMAP_RESEARCHWIDTH
#define INTMAP_TITLEHEIGHT		18
#define	INTMAP_PIEX				3
#define INTMAP_PIEY				24
#else
#define	INTMAP_TITLEX			0
#define INTMAP_TITLEY			24
#define	INTMAP_TITLEWIDTH		INTMAP_RESEARCHWIDTH
#define INTMAP_TITLEHEIGHT		18
#define	INTMAP_PIEX				((INTMAP_RESEARCHWIDTH-INTMAP_PIEWIDTH)/2)
#define INTMAP_PIEY				(24+24)	//24	
#endif
//#define INTMAP_PIEWIDTH		240
//#define INTMAP_PIEHEIGHT		169
/*dimensions for FLIC view section relative to IDINTMAP_MSGVIEW*/
#define	INTMAP_FLICX			245
#define INTMAP_FLICY			24
#define	INTMAP_FLICWIDTH		192
#define INTMAP_FLICHEIGHT		170
/*dimensions for TEXT view section relative to IDINTMAP_MSGVIEW*/
#ifdef WIN32
#define	INTMAP_TEXTX			0
#define INTMAP_TEXTY			200
#define	INTMAP_TEXTWIDTH		INTMAP_RESEARCHWIDTH
#define INTMAP_TEXTHEIGHT		88
#define TEXT_XINDENT				5
#define TEXT_YINDENT				5
#else
#define	INTMAP_TEXTX			6
#define INTMAP_TEXTY			(200+INTMAP_RESEARCHY)
#define	INTMAP_TEXTWIDTH		(640-32)	//INTMAP_RESEARCHWIDTH
#define INTMAP_TEXTHEIGHT		88
#define TEXT_XINDENT			5
#define TEXT_YINDENT			0
#endif

//position for text on full screen video
#ifdef WIN32
#define VIDEO_TEXT_TOP_X				20
#define VIDEO_TEXT_TOP_Y				20
#define VIDEO_TEXT_BOTTOM_X				20
#define VIDEO_TEXT_BOTTOM_Y				444
#else

#ifdef 	DISPLAYMODE_PAL

#define VIDEO_TEXT_TOP_X			    LEFTMARGIN
#define VIDEO_TEXT_TOP_Y				28
#define VIDEO_TEXT_BOTTOM_X			    LEFTMARGIN
#define VIDEO_TEXT_BOTTOM_Y				400	//	SUBTITLES_Y_POS		// 999 indicates that the text should be formatted at the bottom of the screen


#else		// ntsc then !!


#define VIDEO_TEXT_TOP_X				LEFTMARGIN
#define VIDEO_TEXT_TOP_Y				50
#define VIDEO_TEXT_BOTTOM_X				LEFTMARGIN
#define VIDEO_TEXT_BOTTOM_Y				400 //SUBTITLES_Y_POS		// 999 indicates that the text should be formatted at the bottom of the screen


#endif

#endif
#define TEXT_START_FRAME	0
#define TEXT_END_FRAME			9999

/* the widget screen */
extern W_SCREEN* psWScreen;

/* Static variables ********************/
static SDWORD viewAngle;
static SDWORD viewHeight;
static UDWORD messageID;
static BOOL immediateMessage = FALSE;
static UWORD PSXSequencesCountdown;

//How many proximity messages are currently being displayed
//static UDWORD			numProxMsg;

//flags whether to open the Intel Screen with a message
static BOOL playCurrent;

/* functions declarations ****************/
static BOOL intAddMessageForm(BOOL playCurrent);
/*Displays the buttons used on the intelligence map */
static void intDisplayMessageButton(WIDGET* psWidget, UDWORD xOffset, UDWORD yOffset, UDWORD* pColours);
/* displays the 3D view for the current message */
//static void intDisplayMessageView(WIDGET *psWidget, UDWORD xOffset, UDWORD yOffset, 
//					  UDWORD *pColours);

/* Add the Proximity message buttons */
//static BOOL intAddProximityButton(MESSAGE *pMessage, UDWORD inc);

/*Displays the proximity messages used on the intelligence map */
//static void intDisplayProximityButton(WIDGET *psWidget, UDWORD xOffset, 
//							  UDWORD yOffset, UDWORD *pColours);

/*deal with the actual button press - proxMsg is set to true if a proximity 
  button has been pressed*/
static void intIntelButtonPressed(BOOL proxMsg, UDWORD id);

/*this sets the width and height for the Intel map surface so that it fill the 
appropriate sized image for the view*/
//static void setIntelBufferSize(UDWORD type);

/*sets the intel map surface back to the size it was created with */
//static void resetIntelBufferSize(void);

//static BOOL checkMessageOverlap(MESSAGE *psMessage, SWORD x, SWORD y);

/* draws the text message in the message window - only allows for one at the moment!*/
//static void displayIntelligenceMessage(MESSAGE *psMessage);

/* Remove the Message View from the Intelligence screen without animation*/
static void intRemoveMessageViewNoAnim(BOOL animated);

static void intDisplayPIEView(WIDGET* psWidget, UDWORD xOffset, UDWORD yOffset, UDWORD* pColours);
static void intDisplayFLICView(WIDGET* psWidget, UDWORD xOffset, UDWORD yOffset, UDWORD* pColours);
static void intDisplayTEXTView(WIDGET* psWidget, UDWORD xOffset, UDWORD yOffset, UDWORD* pColours);
static void addVideoText(SEQ_DISPLAY* psSeqDisplay, UDWORD sequence);

/*********************** VARIABLES ****************************/
// The current message being displayed
MESSAGE* psCurrentMsg = nullptr;

// The display stats for the current messages' text
TEXT_DISPLAY currentTextDisplay;

#ifdef WIN32

#define PAUSE_DISPLAY_CONDITION (!bMultiPlayer)
#define PAUSEMESSAGE_YOFFSET (0)

#else

#define PAUSE_DISPLAY_CONDITION (!bInTutorial)
#define PAUSEMESSAGE_YOFFSET (32)

#endif

/* Add the Intelligence Map widgets to the widget screen */
//BOOL intAddIntelMap(BOOL playCurrent)
BOOL _intAddIntelMap(void)
{
  W_FORMINIT sFormInit;
  W_LABINIT sLabInit;
  BOOL Animate = TRUE;

#ifdef PSX
	HideMissionTimer();
#endif

  //check playCurrent with psCurrentMsg
  if (psCurrentMsg == nullptr)
    playCurrent = FALSE;
  else
    playCurrent = TRUE;

  // Is the form already up?
  if (widgGetFromID(psWScreen,IDINTMAP_FORM) != nullptr)
  {
    intRemoveIntelMapNoAnim();
    Animate = FALSE;
  }
  else
    audio_StopAll();

  cdAudio_Pause();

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
        return FALSE;
    }

  //set pause states before putting the interface up
  setIntelligencePauseState();

  memset(&sFormInit, 0, sizeof(W_FORMINIT));

  // Add the main Intelligence Map form 
#ifdef PSX
	WidgSetOTIndex(OT2D_BACK);
#endif
  sFormInit.formID = 0;
  sFormInit.id = IDINTMAP_FORM;
  sFormInit.style = WFORM_PLAIN;
  sFormInit.x = static_cast<SWORD>(INTMAP_X);
  sFormInit.y = static_cast<SWORD>(INTMAP_Y);
  sFormInit.width = INTMAP_WIDTH;
  sFormInit.height = INTMAP_HEIGHT;
  // If the window was closed then do open animation.
  if (Animate)
  {
    sFormInit.pDisplay = intOpenPlainForm;
    sFormInit.disableChildren = TRUE;
  }
  else
  // otherwise just recreate it.
    sFormInit.pDisplay = intDisplayPlainForm;

  //sFormInit.pDisplay = intDisplayPlainForm;
  if (!widgAddForm(psWScreen, &sFormInit))
    return FALSE;

  //#ifdef PSX
  //	SetCurrentSnapFormID(&InterfaceSnap,sFormInit.id);
  ////	SetMouseFormPosition(&sFormInit);
  //#endif

  if (!intAddMessageForm(playCurrent))
    return FALSE;

#ifdef PSX
	if(GetControllerType(0) == CON_MOUSE) {
		intRemoveMouseInterface();
	}
#endif

  return TRUE;
}

/* Add the Message sub form */
static BOOL intAddMessageForm(BOOL playCurrent)
{
  W_FORMINIT sFormInit;
  W_FORMINIT sBFormInit;
  UDWORD numButtons, i;
  MESSAGE* psMessage;
  RESEARCH* psResearch;
  SDWORD BufferID;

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
    if (psMessage->type == MSG_PROXIMITY)
    {
      //intAddProximityButton(psMessage, numProxMsg);
      //numProxMsg++;
    }
    else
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
    return FALSE;

#ifdef PSX
	WidgSetOTIndex(OT2D_FARFORE);
#endif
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
    /*if (psMessage->type == MSG_TUTORIAL)
    {
      //tutorial cases should never happen
      Fatal("Tutorial message in Intelligence screen!"));
      continue;
    }*/
    if (psMessage->type == MSG_PROXIMITY)
      //ignore proximity messages here
      continue;

    /* Set the tip and add the button */
    switch (psMessage->type)
    {
      case MSG_RESEARCH:
#ifdef WIN32
        psResearch = getResearchForMsg((VIEWDATA*)psMessage->pViewData);
        if (psResearch) { sBFormInit.pTip = getStatName(psResearch); }
        else
#endif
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
      return FALSE;

    intSetCurrentCursorPosition(&InterfaceSnap, sBFormInit.id);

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
    if (psCurrentMsg->type == MSG_PROXIMITY)
    {
      //intIntelButtonPressed(TRUE, messageID);
    }
    else
      intIntelButtonPressed(FALSE, messageID);
  }
  return TRUE;
}

/*Add the 3D world view for the particular message (only research nmessages now) */
BOOL intAddMessageView(MESSAGE* psMessage)
{
  W_FORMINIT sFormInit;
  W_BUTINIT sButInit;
  W_LABINIT sLabInit;
  BOOL Animate = FALSE;
  RESEARCH* psResearch;

  ASSERT_TEXT(psMessage->type == MSG_RESEARCH, "intAddMessageView: invalid message type");

  // Is the form already up?
  if (widgGetFromID(psWScreen,IDINTMAP_MSGVIEW) != nullptr)
  {
    intRemoveMessageView(FALSE);
    Animate = FALSE;
  }

#ifdef PSX
	WidgSetOTIndex(OT2D_FORE);
#endif
  /* Add the base form */
  memset(&sFormInit, 0, sizeof(W_FORMINIT));
  sFormInit.formID = 0;
  sFormInit.id = IDINTMAP_MSGVIEW;
  sFormInit.style = WFORM_PLAIN;
  //size and position depends on the type of message - ONLY RESEARCH now
  sFormInit.width = INTMAP_RESEARCHWIDTH;
  sFormInit.height = INTMAP_RESEARCHHEIGHT;
  sFormInit.x = static_cast<SWORD>(INTMAP_RESEARCHX);
  sFormInit.y = static_cast<SWORD>(INTMAP_RESEARCHY);

  /*switch (type)
  {
  case MSG_RESEARCH:
    sFormInit.width = INTMAP_CAMPAIGNWIDTH;
    sFormInit.height = INTMAP_CAMPAIGNHEIGHT;
    sFormInit.x = INTMAP_CAMPAIGNX;
    sFormInit.y = INTMAP_CAMPAIGNY;
    break;
  //these are Full Screen FMV now
  case MSG_CAMPAIGN:
  case MSG_MISSION:
  //case MSG_TUTORIAL:
    sFormInit.width = INTMAP_MISSIONWIDTH;
    sFormInit.height = INTMAP_MISSIONHEIGHT;
    sFormInit.x = INTMAP_MISSIONX;
    sFormInit.y = INTMAP_MISSIONY;
    break;
  //these are no longer displayed in Intel Screen
  case MSG_PROXIMITY:
    sFormInit.width = INTMAP_PROXIMITYWIDTH;
    sFormInit.height = INTMAP_PROXIMITYHEIGHT;
    sFormInit.x = INTMAP_PROXIMITYX;
    sFormInit.y = INTMAP_PROXIMITYY;
    break;
  default:
    Fatal("Unknown message type"));
    return FALSE;
  }*/

  // If the window was closed then do open animation.
  if (Animate)
  {
    sFormInit.pDisplay = intOpenPlainForm;
    sFormInit.disableChildren = TRUE;
  }
  else
  // otherwise just display it.
    sFormInit.pDisplay = intDisplayPlainForm;

  if (!widgAddForm(psWScreen, &sFormInit))
    return FALSE;

#ifdef PSX
	WidgSetOTIndex(OT2D_FARFORE);
#endif
#ifdef WIN32
  /* Add the close box */
  memset(&sButInit, 0, sizeof(W_BUTINIT));
  sButInit.formID = IDINTMAP_MSGVIEW;
  sButInit.id = IDINTMAP_CLOSE;
  sButInit.style = WBUT_PLAIN;
  sButInit.x = static_cast<SWORD>(sFormInit.width - OPT_GAP - CLOSE_SIZE);
  sButInit.y = OPT_GAP;
  sButInit.width = CLOSE_SIZE;
  sButInit.height = CLOSE_SIZE;
  sButInit.pTip = strresGetString(psStringRes, STR_MISC_CLOSE);
  sButInit.pDisplay = intDisplayImageHilight;
  sButInit.pUserData = (void*)PACKDWORD_TRI(0, IMAGE_CLOSEHILIGHT, IMAGE_CLOSE);
  if (!widgAddButton(psWScreen, &sButInit))
    return FALSE;
#endif

  /*Add the Title box*/
  /*memset(&sFormInit, 0, sizeof(W_FORMINIT));
  sFormInit.formID = IDINTMAP_MSGVIEW;
  sFormInit.id = IDINITMAP_TITLEVIEW;
  sFormInit.style = WFORM_PLAIN;
  sFormInit.x = INTMAP_TITLEX;
  sFormInit.y = INTMAP_TITLEY;
  sFormInit.width = INTMAP_TITLEWIDTH;
  sFormInit.height = INTMAP_TITLEHEIGHT;
  sFormInit.pDisplay = intDisplayPlainForm;
  if (!widgAddForm(psWScreen, &sFormInit))
  {
    return FALSE;
  }*/

#ifdef WIN32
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
    return FALSE;
#endif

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
    return FALSE;

#ifdef WIN32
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
    return FALSE;
#endif

  /*Add the text box*/
  memset(&sFormInit, 0, sizeof(W_FORMINIT));
#ifdef WIN32
  sFormInit.formID = IDINTMAP_MSGVIEW;
#else
	sFormInit.formID = 0;	//IDINTMAP_MSGVIEW;
#endif
  sFormInit.id = IDINTMAP_TEXTVIEW;
  sFormInit.style = WFORM_PLAIN;
  sFormInit.x = INTMAP_TEXTX;
  sFormInit.y = INTMAP_TEXTY;
  sFormInit.width = INTMAP_TEXTWIDTH;
  sFormInit.height = INTMAP_TEXTHEIGHT;
  sFormInit.pDisplay = intDisplayTEXTView;
  sFormInit.pUserData = static_cast<void*>(psMessage);
  if (!widgAddForm(psWScreen, &sFormInit))
    return FALSE;

  return TRUE;
}

/* Process return codes from the Intelligence Map */
void intProcessIntelMap(UDWORD id)
{
  if (id >= IDINTMAP_MSGSTART && id <= IDINTMAP_MSGEND)
    intIntelButtonPressed(FALSE, id);
    /*else if (id >= IDINTMAP_PROXSTART && id <= IDINTMAP_PROXEND)
	{
		intIntelButtonPressed(TRUE, id);
	}*/
#ifdef WIN32
  else if (id == IDINTMAP_CLOSE)
  {
    //if close button pressed on 3D View then close the view only
    psCurrentMsg = nullptr;
    //initTextDisplay(psCurrentMsg, WFont, 255);
    intRemoveMessageView(TRUE);
  }
#endif
}

// Add all the Video Sequences for a message ... works on PC &  PSX
void StartMessageSequences(MESSAGE* psMessage, BOOL Start)
{
  BOOL bLoop = FALSE;
  //should never have a proximity message here
  if (psMessage->type == MSG_PROXIMITY)
    return;

  
  if (((VIEWDATA*)psMessage->pViewData)->type == VIEW_RPL)
  {
    VIEW_REPLAY* psViewReplay;
    UDWORD Sequence;

    // Surely we don't need to set up psCurrentMsg when we pass the message into this routine ... tim
    //		psViewReplay = (VIEW_REPLAY *)((VIEWDATA *)psCurrentMsg->pViewData)->pData;
    psViewReplay = static_cast<VIEW_REPLAY*>(((VIEWDATA*)psMessage->pViewData)->pData);

    seq_ClearSeqList();
#ifdef PSX
	{
		STRING String[256];
		sprintf(String,"%d sequences to be played\n",psViewReplay->numSeq);
		prnt(1,String,0,0);
	}
#endif
    //add any sequences to the list to be played when the first one is finished
    for (Sequence = 0; Sequence < psViewReplay->numSeq; Sequence++)
    {
      if (psViewReplay->pSeqList[Sequence].flag == 1)
        bLoop = TRUE;
      else
        bLoop = FALSE;

      seq_AddSeqToList(psViewReplay->pSeqList[Sequence].sequenceName, psViewReplay->pSeqList[Sequence].pAudio, nullptr, bLoop, Sequence);

      //	{
      //		STRING String[256];
      //		sprintf(String,"seqadded %d of %d [%s]\n",Sequence,psViewReplay->numSeq,psViewReplay->pSeqList[Sequence].sequenceName);
      //		prnt(1,String,0,0);
      //	}
      DBPRINTF(("sequence=%d\n",Sequence));
      addVideoText(&psViewReplay->pSeqList[Sequence], Sequence);
    }
    //play first full screen video
    if (Start == TRUE)
      seq_StartNextFullScreenVideo();
  }
#ifdef WIN32	// No research movies on PSX.
  else if (((VIEWDATA*)psMessage->pViewData)->type == VIEW_RES)
  {
    VIEW_RESEARCH* psViewReplay;
    //UDWORD Sequence;

    psViewReplay = static_cast<VIEW_RESEARCH*>(((VIEWDATA*)psCurrentMsg->pViewData)->pData);

    seq_ClearSeqList();
    seq_AddSeqToList(psViewReplay->sequenceName, psViewReplay->pAudio, nullptr, FALSE, 0);
    //play first full screen video
    if (Start == TRUE)
      seq_StartNextFullScreenVideo();
  }
#endif
}

UDWORD ButtonPresses = 0;

#ifdef DBG_RESEARCH_ENTRY

MESSAGE TimsMessage=
{
	MSG_RESEARCH,NULL,NULL,FALSE,0
};
#endif

/* 
deal with the actual button press - proxMsg is set to true if a proximity 
button has been pressed
*/
void _intIntelButtonPressed(BOOL proxMsg, UDWORD id)
{
  MESSAGE* psMessage;
  UDWORD currID;//, i;
  //	char aAudioName[MAX_STR_LENGTH];	// made static to reduce stack usage.
  RESEARCH* psResearch;

  UNUSEDPARAMETER(proxMsg);

  ASSERT_TEXT(proxMsg = TRUE, "intIntelButtonPressed: Shouldn't be able to get a proximity message!");

  /* message button has been pressed - clear the old button and messageView*/
  if (messageID != 0)
  {
    widgSetButtonState(psWScreen, messageID, 0);
    intRemoveMessageView(FALSE);
    psCurrentMsg = nullptr;
    //initTextDisplay(psCurrentMsg, WFont, 255);
  }

  /* Lock the new button */
  // This means we can't click on the same movie button twice.
  //	widgSetButtonState(psWScreen, id, WBUT_LOCK);
  widgSetButtonState(psWScreen, id, WBUT_CLICKLOCK);
  messageID = id;

  //Find the message for the new button */
  currID = IDINTMAP_MSGSTART;
  for (psMessage = apsMessages[selectedPlayer]; psMessage; psMessage = psMessage->psNext)
    if (psMessage->type != MSG_PROXIMITY)
    {
      if (currID == id)
        break;
      currID++;
    }

#ifdef DBG_RESEARCH_ENTRY
#warning DEBUG MESSAGE CODE ADDED ---- REMOVE BEFORE FINAL BUILD !!!!!!
	ButtonPresses++;
	if (ButtonPresses>=2)	// 2nd time only !!!
	{
		psMessage=&TimsMessage;
		TimsMessage.pViewData= asResearch[DBG_RESEARCH_ENTRY].pViewData;
	}
#endif

  //deal with the message if one
  if (psMessage)
  {
    //set the current message
    psCurrentMsg = psMessage;
    //initTextDisplay(psCurrentMsg, WFont, 255);

    //set the read flag
    psCurrentMsg->read = TRUE;

    //this is for the deaf! - done in intDisplayMessageView()
    /*if (psMessage->pViewData->pTextMsg)
    {
      addGameMessage(psMessage->pViewData->pTextMsg, INTEL_TXT_LIFE, 
        TRUE);
    }*/

    //DBPRINTF(("Dealing with a new message !!! type=%d\n",psMessage->pViewData->type);
    //should never have a proximity message
    if (psMessage->type == MSG_PROXIMITY)
      return;
    // If its a video sequence then play it anyway
    if (((VIEWDATA*)psMessage->pViewData)->type == VIEW_RPL)
    {
#ifdef PSX
			// Need to unload the research strings because the movies need the memory.
			UnloadResearchStrings();
#endif
      StartMessageSequences(psMessage,TRUE);
#ifdef PSX
			// Wait for the movies to finish, this should do the trick.
			seq_WaitSequenceListEmpty();
//			while(videoLoop() != GAMECODE_CONTINUE);
			// Then reload the research strings.
			LoadResearchStrings();
#endif
    }
    else if (((VIEWDATA*)psMessage->pViewData)->type == VIEW_RES)
    {
#ifdef WIN32
      //this must be for the blind
      //with forsight this information was removed from the meassage text
      /*
            if (((VIEW_RESEARCH *)((VIEWDATA *)psMessage->pViewData)->pData)->pAudio != NULL)
            {
              ASSERT_TEXT(strlen(((VIEW_RESEARCH *)((VIEWDATA *)psMessage->pViewData)->
                pData)->pAudio)<244,"sequence path+name greater than max string"));
              strcpy(aAudioName,"sequenceAudio\\");
              strcat(aAudioName,((VIEW_RESEARCH *)((VIEWDATA *)psMessage->
                pViewData)->pData)->pAudio);
      
              audio_PlayStream(aAudioName, AUDIO_VOL_MAX, NULL);
            }
      */
      //This hack replaces it
      psResearch = getResearchForMsg((VIEWDATA*)psMessage->pViewData);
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
          //				default:
        }

#endif
      //and finally for the dumb?
      if (psMessage->pViewData)
        intAddMessageView(psMessage);
#ifdef PSX
		PSXSequencesCountdown=3;		// whilst this is >0 we dont start the sequences
#endif
    }
  }
}

void intCleanUpIntelMap(void)
{
  MESSAGE* psMessage,* psNext;

  //remove any research messages that have been read
  for (psMessage = apsMessages[selectedPlayer]; psMessage != nullptr; psMessage = psNext)
  {
    psNext = psMessage->psNext;
    if (psMessage->type == MSG_RESEARCH AND psMessage->read)
      removeMessage(psMessage, selectedPlayer);
  }
  resetIntelligencePauseState();
  immediateMessage = FALSE;

#ifdef PSX
	if(GetControllerType(0) == CON_MOUSE) {
		intAddMouseInterface();
	}
	UnloadResearchStrings();
	// Restart the CD audio.
	cdAudio_RestartTrack();
#else
  cdAudio_Resume();
#endif
}

/* Remove the Intelligence Map widgets from the screen */
void intRemoveIntelMap(void)
{
  //UDWORD buttonID;
  WIDGET* Widg;
  W_TABFORM* Form;
  //MESSAGE		*psMessage, *psNext;

  //remove each proximity button
  /*for (buttonID = 0; buttonID < numProxMsg; buttonID++)
  {
    widgDelete(psWScreen, IDINTMAP_PROXSTART + buttonID);
  }*/
  //remove 3dView if still there
  Widg = widgGetFromID(psWScreen,IDINTMAP_MSGVIEW);
  if (Widg)
    intRemoveMessageView(FALSE);

  // Start the window close animation.
  Form = (W_TABFORM*)widgGetFromID(psWScreen,IDINTMAP_FORM);
  Form->display = intClosePlainForm;
  Form->disableChildren = TRUE;
  Form->pUserData = static_cast<void*>(0);	// Used to signal when the close anim has finished.
  ClosingIntelMap = TRUE;
  //remove the text label
  widgDelete(psWScreen, IDINTMAP_PAUSELABEL);

  intCleanUpIntelMap();
#ifdef PSX
	RevealMissionTimer();
#endif

  //	//remove any research messages that have been read
  //	for (psMessage = apsMessages[selectedPlayer]; psMessage != NULL; psMessage = 
  //		psNext)
  //	{
  //		psNext = psMessage->psNext;
  //		if (psMessage->type == MSG_RESEARCH AND psMessage->read)
  //		{
  //			removeMessage(psMessage, selectedPlayer);
  //		}
  //	}
  //	resetIntelligencePauseState();
  //
  //	immediateMessage = FALSE;
}

/* Remove the Intelligence Map widgets from the screen */
void intRemoveIntelMapNoAnim(void)
{
  //UDWORD buttonID;
  WIDGET* Widg;

  //remove each proximity button
  /*for (buttonID = 0; buttonID < numProxMsg; buttonID++)
  {
    widgDelete(psWScreen, IDINTMAP_PROXSTART + buttonID);
  }*/
  //remove 3dView if still there
  Widg = widgGetFromID(psWScreen,IDINTMAP_MSGVIEW);
  if (Widg)
    intRemoveMessageView(FALSE);
  //remove main Intelligence screen
  widgDelete(psWScreen, IDINTMAP_FORM);
  //remove the text label
  widgDelete(psWScreen, IDINTMAP_PAUSELABEL);

  intCleanUpIntelMap();

#ifdef PSX
	RevealMissionTimer();
#endif
  //	resetIntelligencePauseState();
  //
  //	immediateMessage = FALSE;
}

/* Remove the Message View from the Intelligence screen */
void intRemoveMessageView(BOOL animated)
{
  W_TABFORM* Form;
  VIEW_RESEARCH* psViewResearch;

  //remove 3dView if still there
  Form = (W_TABFORM*)widgGetFromID(psWScreen,IDINTMAP_MSGVIEW);
  if (Form)
  {
#ifdef WIN32
    //stop the video
    psViewResearch = static_cast<VIEW_RESEARCH*>(Form->pUserData);
    seq_RenderVideoToBuffer(nullptr, psViewResearch->sequenceName, gameTime2, SEQUENCE_KILL);
#endif

    if (animated)
    {
#ifdef WIN32
      widgDelete(psWScreen, IDINTMAP_CLOSE);
#endif
#ifdef PSX
			widgDelete(psWScreen, IDINTMAP_TEXTVIEW);
#endif
      // Start the window close animation.
      Form->display = intClosePlainForm;
      Form->disableChildren = TRUE;
      Form->pUserData = static_cast<void*>(0);	// Used to signal when the close anim has finished.
      ClosingMessageView = TRUE;
    }
    else
    {
      //remove without the animating close window
      widgDelete(psWScreen, IDINTMAP_MSGVIEW);
#ifdef PSX
			widgDelete(psWScreen, IDINTMAP_TEXTVIEW);
#endif
    }
  }
}

/*Displays the buttons used on the intelligence map */
void intDisplayMessageButton(WIDGET* psWidget, UDWORD xOffset, UDWORD yOffset, UDWORD* pColours)
{
  auto psButton = (W_CLICKFORM*)psWidget;
  auto psBuffer = static_cast<RENDERED_BUTTON*>(psButton->pUserData);
  MESSAGE* psMsg;
  BOOL Hilight = FALSE;
  UDWORD Down = 0, IMDType = 0, compID;
  SDWORD image = -1;
  RESEARCH* pResearch = nullptr;
  BASE_STATS* psResGraphic = nullptr;
  BOOL MovieButton = FALSE;

  pColours;

  OpenButtonRender(static_cast<UWORD>(xOffset + psButton->x), static_cast<UWORD>(yOffset + psButton->y), psButton->width, psButton->height);

  Down = psButton->state & (WBUTS_DOWN | WBUTS_CLICKLOCK);
  Hilight = psButton->state & WBUTS_HILITE;

  // Get the object associated with this widget.
  psMsg = static_cast<MESSAGE*>(psBuffer->Data);
  //shouldn't have any proximity messages here...
  if (psMsg->type == MSG_PROXIMITY)
    return;
  //set the graphic for the button
  switch (psMsg->type)
  {
    case MSG_RESEARCH:
      pResearch = getResearchForMsg((VIEWDATA*)psMsg->pViewData);
    //IMDType = IMDTYPE_RESEARCH;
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
          compID = StatIsComponent(pResearch->psStat);
          if (compID != COMP_UNKNOWN)
          {
            //this defines how the button is drawn
            IMDType = IMDTYPE_COMPONENT;
            psResGraphic = pResearch->psStat;
          }
          else
          {
            Fatal("intDisplayMessageButton: invalid stat");
            IMDType = IMDTYPE_RESEARCH;
            psResGraphic = (BASE_STATS*)pResearch;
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
      MovieButton = TRUE;
      break;
    case MSG_MISSION:
      image = IMAGE_INTEL_MISSION;
      MovieButton = TRUE;
      break;
    default: DBERROR(("Unknown message type"));
      return;
  }

  //if research message
  if (pResearch)
  {
    if (pResearch->iconID != NO_RESEARCH_ICON)
      image = pResearch->iconID;

    //do we have the same icon for the top right hand corner?
    if (image > 0)
      //RenderToButton(IntImages,(UWORD)image,pResearch,selectedPlayer,psBuffer,Down,
      //				IMDType,TOPBUTTON);											// ajl, changed from 0 to selectedPLayer
      RenderToButton(IntImages, static_cast<UWORD>(image), psResGraphic, selectedPlayer, psBuffer, Down, IMDType,TOPBUTTON);
    else
      RenderToButton(nullptr, 0, pResearch, selectedPlayer, psBuffer, Down, IMDType,TOPBUTTON); //ajl, changed from 0 to selectedPlayer
  }
  else
  //draw buttons for mission and general messages
  {
    if (image > 0)
    {
#ifdef WIN32
      if (MovieButton)
        // draw the button with the relevant image, don't add Down to the image ID if it's
        // a movie button.
        RenderImageToButton(IntImages, static_cast<UWORD>(image), psBuffer, Down,TOPBUTTON);
      else
        //draw the button with the relevant image
        RenderImageToButton(IntImages, static_cast<UWORD>(image + Down), psBuffer, Down,TOPBUTTON);
#else
			SetImagePalMode(PALMODE_NORMAL);
			if(!Down) {
				SetImagePalMode(PALMODE_DARKER);
			}
			//draw the button with the relevant image
			RenderImageToButton(IntImages,(UWORD)image,psBuffer,Down,TOPBUTTON);
#endif
    }
  }

  // Draw the button.
  RenderButton(psWidget, psBuffer, xOffset + psButton->x, yOffset + psButton->y, TOPBUTTON, Down);
#ifdef PSX
	AddCursorSnap(&InterfaceSnap,
					xOffset+psButton->x+psButton->width/2,
					yOffset+psButton->y+psButton->height/2,
					psWidget->formID,psWidget->id,NULL);
#endif

  CloseButtonRender();

  if (Hilight)
  {
#ifdef PSX
		iV_SetOTIndex_PSX(iV_GetOTIndex_PSX()-1);
#endif
    iV_DrawTransImage(IntImages, IMAGE_BUT_HILITE, xOffset + psButton->x, yOffset + psButton->y);
  }

#ifdef PSX
	SetImagePalMode(PALMODE_NORMAL);
#endif
}

/* displays the PIE view for the current message */
void intDisplayPIEView(WIDGET* psWidget, UDWORD xOffset, UDWORD yOffset, UDWORD* pColours)
{
  auto Form = (W_TABFORM*)psWidget;
  auto psMessage = static_cast<MESSAGE*>(Form->pUserData);
  UDWORD x0, y0, x1, y1;
  VIEW_RESEARCH* psViewResearch;
  SWORD image = -1;
  //#ifdef WIN32
  RESEARCH* psResearch;
  //#endif
#ifdef PSX
	RECT			DrawArea;
	UWORD			OTIndex;
#endif
  UNUSEDPARAMETER(pColours);

  //shouldn't have any proximity messages here...
  if (psMessage->type == MSG_PROXIMITY)
    return;

  if (psMessage AND psMessage->pViewData)
  {
    x0 = xOffset + Form->x;
    y0 = yOffset + Form->y;
    x1 = x0 + Form->width;
    y1 = y0 + Form->height;

#ifdef WIN32
    //moved from after close render
    RenderWindowFrame(&FrameNormal, x0 - 1, y0 - 1, x1 - x0 + 2, y1 - y0 + 2);
#endif

    OpenButtonRender(static_cast<UWORD>(xOffset + Form->x), static_cast<UWORD>(yOffset + Form->y), Form->width, Form->height);
    //OpenButtonRender(Form->x, Form->y,Form->width, Form->height);

    if (((VIEWDATA*)psMessage->pViewData)->type != VIEW_RES)
    {
      Fatal("intDisplayPIEView: Invalid message type");
      return;
    }

    //render an object
    psViewResearch = static_cast<VIEW_RESEARCH*>(((VIEWDATA*)psCurrentMsg->pViewData)->pData);

#ifdef WIN32
    // 3DFX version does it straight to the display.
    psResearch = getResearchForMsg((VIEWDATA*)psCurrentMsg->pViewData);
    //renderIMDToBuffer(pIntelMapSurface, psViewResearch->pIMD, 
    //	psViewResearch->pIMD2, x0, y0, x0+(x1-x0)/2, y0+(y1-y0)/2);
    renderResearchToBuffer(pIntelMapSurface, psResearch, x0 + (x1 - x0) / 2, y0 + (y1 - y0) / 2);
    //add the contents to the window - this is only done in software now
    renderMapSurface(pIntelMapSurface, x0, y0, Form->width, Form->height);
#else
		psResearch = getResearchForMsg((VIEWDATA *)psCurrentMsg->pViewData);
        renderResearchToBuffer(pIntelMapSurface, psResearch, x0+(x1-x0)/2, y0+(y1-y0)/2);
#endif

    CloseButtonRender();

#ifdef PSX
		{
			int x;
			char *Name = getStatName(psResearch);

			if(Name != NULL) {
				x = 320-iV_GetTextWidth(Name)/2;
				iV_DrawText(Name, x, y0 - 16);
			}
		}
#endif

    //draw image icon in top left of window
    image = static_cast<SWORD>(getResearchForMsg((VIEWDATA*)psMessage->pViewData)->iconID);
    if (image > 0)
      iV_DrawTransImage(IntImages, image, x0, y0);

    //#ifdef PSX
    //		RenderWindowFrame(&FrameNormal,x0-1,y0-1,x1-x0+2,y1-y0+2);
    //#endif
  }
}

/* displays the FLIC view for the current message */
void intDisplayFLICView(WIDGET* psWidget, UDWORD xOffset, UDWORD yOffset, UDWORD* pColours)
{
#ifdef WIN32
  auto Form = (W_TABFORM*)psWidget;
  auto psMessage = static_cast<MESSAGE*>(Form->pUserData);
  UDWORD x0, y0, x1, y1;
  VIEW_RESEARCH* psViewResearch;
  //#ifdef PSX
  //	RECT			DrawArea;
  //	UWORD			OTIndex;
  //#endif
  UNUSEDPARAMETER(pColours);

  //shouldn't have any proximity messages here...
  if (psMessage->type == MSG_PROXIMITY)
    return;

  if (psMessage AND psMessage->pViewData)
  {
    OpenButtonRender(static_cast<UWORD>(xOffset + Form->x), static_cast<UWORD>(yOffset + Form->y), Form->width, Form->height);

    x0 = xOffset + Form->x;
    y0 = yOffset + Form->y;
    x1 = x0 + Form->width;
    y1 = y0 + Form->height;

    if (((VIEWDATA*)psMessage->pViewData)->type != VIEW_RES)
    {
      Fatal("intDisplayFLICView: Invalid message type");
      return;
    }
    //render a frame of the current movie
    psViewResearch = static_cast<VIEW_RESEARCH*>(((VIEWDATA*)psCurrentMsg->pViewData)->pData);
    //#ifdef WIN32
    seq_RenderVideoToBuffer(nullptr, psViewResearch->sequenceName, gameTime2, SEQUENCE_HOLD);
    //download to screen now
    seq_BlitBufferToScreen((SBYTE*)rendSurface.buffer, rendSurface.scantable[1], x0, y0);
    //#else
    //	// PSXSequencesCountdown is the time until the playstation research seq. starts
    //	// ... This gives the rest of the display a chance to have a head start.
    //	//  ... avoiding screen flickers 
    //		if (PSXSequencesCountdown>0) PSXSequencesCountdown--;
    //		if (PSXSequencesCountdown==1)
    //		{
    //			StartMessageSequences(psMessage,FALSE);	// PSX Version just starts the sequences
    //			loop_SetVideoPlaybackMode();		// set so that the main loop plays the video !
    //			
    //		}
    //#endif
    CloseButtonRender();
  }
#endif
}

/* displays the TEXT view for the current message */
void intDisplayTEXTView(WIDGET* psWidget, UDWORD xOffset, UDWORD yOffset, UDWORD* pColours)
{
  auto Form = (W_TABFORM*)psWidget;
  auto psMessage = static_cast<MESSAGE*>(Form->pUserData);
  UDWORD x0, y0, x1, y1, i, linePitch;
  UDWORD ty;
  UNUSEDPARAMETER(pColours);

  x0 = xOffset + Form->x;
  y0 = yOffset + Form->y;
  x1 = x0 + Form->width;
  y1 = y0 + Form->height;
  ty = y0;

#ifdef WIN32
  RenderWindowFrame(&FrameNormal, x0, y0, x1 - x0, y1 - y0);
#endif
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
    for (i = 0; i < ((VIEWDATA*)psMessage->pViewData)->numText; i++)
    {
      //displayIntelligenceMessage(psMessage);
      //check haven't run out of room first!
      if (i * linePitch > Form->height)
      {
        Fatal("intDisplayTEXTView: Run out of room!");
        return;
      }
      //need to check the string will fit!
      iV_DrawText(((VIEWDATA*)psMessage->pViewData)->ppTextMsg[i], x0 + TEXT_XINDENT, (ty + TEXT_YINDENT * 3) + (i * linePitch));
    }
  }
}

#ifdef WIN32

//adds text to full screen video		
void addVideoText(SEQ_DISPLAY* psSeqDisplay, UDWORD sequence)
{
  UDWORD i, x, y;

  if (psSeqDisplay->numText > 0)
  {
    DBPRINTF(("avt seq=%d [%s]\n",sequence,psSeqDisplay->ppTextMsg[0]));
    //add each message, first at the top
    x = VIDEO_TEXT_TOP_X;
    y = VIDEO_TEXT_TOP_Y;

    seq_AddTextForVideo(psSeqDisplay->ppTextMsg[0], x, y, TEXT_START_FRAME, TEXT_END_FRAME, FALSE, sequence); //startframe endFrame

    //add each message, the rest at the bottom
    x = VIDEO_TEXT_BOTTOM_X;
    y = VIDEO_TEXT_BOTTOM_Y;
    i = 1;
    while (i < psSeqDisplay->numText)
    {
      seq_AddTextForVideo(psSeqDisplay->ppTextMsg[i], x, y, TEXT_START_FRAME, TEXT_END_FRAME, FALSE, sequence); //startframe endFrame
      //initialise after the first setting
      x = y = 0;
      i++;
    }
  }
}
#else

//adds text to full screen video		
void addVideoText(SEQ_DISPLAY *psSeqDisplay, UDWORD sequence)
{
	UDWORD	i, x, y;
	UBYTE *TextString;

	if (psSeqDisplay->numText > 0)
	{
		DBPRINTF(("avt seq=%d [%x]\n",sequence,psSeqDisplay->ppTextMsg[0]));
		//add each message, first at the top
		x = VIDEO_TEXT_TOP_X;
		y = VIDEO_TEXT_TOP_Y;


// On the playstation we store in hashstring in ppTextMsg[xx]  (releated to researchstrings.txt loading )


		TextString= strresGetString(psStringRes,(UDWORD)psSeqDisplay->ppTextMsg[0]);

		DBPRINTF(("[%s] hash=%x\n",TextString ,psSeqDisplay->ppTextMsg[0]));

		seq_AddTextForVideo(TextString , x, y, TEXT_START_FRAME, TEXT_END_FRAME, FALSE, sequence); //startframe endFrame

		//add each message, the rest at the bottom
		x = VIDEO_TEXT_BOTTOM_X;
		y = VIDEO_TEXT_BOTTOM_Y;
		i = 1;
		while (i < psSeqDisplay->numText)
		{

		TextString= strresGetString(psStringRes,(UDWORD)psSeqDisplay->ppTextMsg[i]);
DBPRINTF(("[%s]\n",TextString));

			seq_AddTextForVideo(TextString, x, y, TEXT_START_FRAME, TEXT_END_FRAME, FTEXT_CENTRE, sequence); //startframe endFrame
			//initialise after the first setting
			x = y = 0;
			i++;
		}
	}
}
#endif

/*sets psCurrentMsg for the Intelligence screen*/
void setCurrentMsg(void)
{
  MESSAGE* psMsg,* psLastMsg;

  psLastMsg = nullptr;
  for (psMsg = apsMessages[selectedPlayer]; psMsg != nullptr; psMsg = psMsg->psNext)
    if (psMsg->type != MSG_PROXIMITY)
      psLastMsg = psMsg;
  psCurrentMsg = psLastMsg;
}

/*sets which states need to be paused when the intelligence screen is up*/
void setIntelligencePauseState(void)
{
#ifdef WIN32
  if (!bMultiPlayer)
  {
#endif
    gameTimeStop();
    setGameUpdatePause(TRUE);
    if (!bInTutorial)
    {	// Don't pause the scripts or the console if the tutorial is running.
      setScriptPause(TRUE);
      setConsolePause(TRUE);
    }
    setScrollPause(TRUE);

#ifdef WIN32
  }
#endif
}

/*resets the pause states */
void resetIntelligencePauseState(void)
{
#ifdef WIN32
  if (!bMultiPlayer)
  {
#endif
    setGameUpdatePause(FALSE);
    if (!bInTutorial)
      setScriptPause(FALSE);
    setScrollPause(FALSE);
    setConsolePause(FALSE);
    gameTimeStart();

#ifdef WIN32
  }
#endif
}

void _displayImmediateMessage(MESSAGE* psMessage)
{
  /*
    This has to be changed to support a script calling a message in the intellegence screen

  */

  DBPRINTF(("\n\n\n\n\n\nDisplayImmedMessage\n\n\n\n\n"));

  // Need to unload the research strings because the movies need the memory.

  StartMessageSequences(psMessage,TRUE);
}

void displayImmediateMessage(MESSAGE* psMessage)
{
  _displayImmediateMessage(psMessage);
}

// return whether a message is immediate
BOOL messageIsImmediate(void) { return immediateMessage; }

/*sets the flag*/
void setMessageImmediate(BOOL state) { immediateMessage = state; }

BOOL intAddIntelMap(void)
{
  return _intAddIntelMap();
}

void intIntelButtonPressed(BOOL proxMsg, UDWORD id)
{
  _intIntelButtonPressed(proxMsg, id);
}