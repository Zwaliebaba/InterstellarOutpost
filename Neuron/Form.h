#pragma once

#include "Widget.h"

/* The standard form */
struct W_FORM : WIDGET
{
  bool disableChildren;
  uint16_t Ax0, Ay0, Ax1, Ay1;
  uint32_t animCount;
  uint32_t startTime;
  int32_t aColours[WCOL_MAX];
  WIDGET* psLastHiLite;
  WIDGET* psWidgets;
};

/* Information for a minor tab */
struct W_MINORTAB
{
  /* Graphics data for the tab will go here */
  WIDGET* psWidgets;			// Widgets on the tab
  char* pTip;				// Tool tip
};

/* Information for a major tab */
struct W_MAJORTAB
{
  /* Graphics data for the tab will go here */
  uint16_t lastMinor;					// Store which was the last selected minor tab
  uint16_t numMinor;
  W_MINORTAB asMinor[WFORM_MAXMINOR];	// Minor tab information
  char* pTip;
};

/* The tabbed form data structure */
struct W_TABFORM : W_FORM
{
  uint16_t majorPos, minorPos;		// Position of the tabs on the form
  uint16_t majorSize, minorSize;	// the size of tabs horizontally and vertically
  uint16_t tabMajorThickness;			// The thickness of the tabs
  uint16_t tabMinorThickness;			// The thickness of the tabs
  uint16_t tabMajorGap;					// The gap between tabs
  uint16_t tabMinorGap;					// The gap between tabs
  int16_t tabVertOffset;				// Tab form overlap offset.
  int16_t tabHorzOffset;				// Tab form overlap offset.
  int16_t majorOffset;			// Tab start offset.
  int16_t minorOffset;			// Tab start offset.
  uint16_t majorT, minorT;			// which tab is selected
  uint16_t state;					// Current state of the widget
  uint16_t tabHiLite;				// which tab is hilited.
  /* NOTE: If tabHiLite is (UWORD)(-1) then there is no hilite.  A bit of a hack I know */
  /*       but I don't really have the energy to change it.  (Don't design stuff after  */
  /*       beers at lunch-time :-)                                                      */

  uint16_t numMajor;				// The number of major tabs
  W_MAJORTAB asMajor[WFORM_MAXMAJOR];	// The major tab information
  TAB_DISPLAY pTabDisplay;			// Optional callback for display tabs.
  WIDGET_DISPLAY pFormDisplay;		// Optional callback to display the form.
};

/* Button states for a clickable form */
#define WCLICK_NORMAL		0x0000
#define WCLICK_DOWN			0x0001		// Button is down
#define WCLICK_GREY			0x0002		// Button is disabled
#define WCLICK_HILITE		0x0004		// Button is hilited
#define WCLICK_LOCKED		0x0008		// Button is locked down
#define WCLICK_CLICKLOCK	0x0010		// Button is locked but clickable
#define WCLICK_FLASH		0x0020		// Button flashing is enabled
#define WCLICK_FLASHON		0x0040		// Button is flashing

/* The clickable form data structure */
struct W_CLICKFORM : W_FORM
{
  uint32_t state;					// Button state of the form
  char* pTip;					// Tip for the form
  int16_t HilightAudioID;				// Audio ID for form clicked sound
  int16_t ClickedAudioID;				// Audio ID for form hilighted sound
  WIDGET_AUDIOCALLBACK AudioCallback;	// Pointer to audio callback function
};

/* Create a form widget data structure */
bool formCreate(W_FORM** ppsWidget, W_FORMINIT* psInit);

/* Free the memory used by a form */
void formFree(W_FORM* psWidget);

/* Add a widget to a form */
bool formAddWidget(W_FORM* psForm, WIDGET* psWidget, W_INIT* psInit);

/* Initialize a form widget before running it */
void formInitialize(W_FORM* psWidget);

/* Return the widgets currently displayed by a form */
WIDGET* formGetWidgets(W_FORM* psWidget);

/* Return the origin on the form from which button locations are calculated */
void formGetOrigin(W_FORM* psWidget, int32_t* pXOrigin, int32_t* pYOrigin);

/* Variables for the formGetAllWidgets functions */
struct W_FORMGETALL
{
  WIDGET* psGAWList;
  W_TABFORM* psGAWForm;
  W_MAJORTAB* psGAWMajor;
  uint32_t GAWMajor, GAWMinor;
};

/* Initialize the formGetAllWidgets function */
void formInitGetAllWidgets(W_FORM* psWidget, W_FORMGETALL* psCtrl);

/* Repeated calls to this function will return widget lists
 * until all widgets in a form have been returned.
 * When a NULL list is returned, all widgets have been seen.
 */
WIDGET* formGetAllWidgets(W_FORMGETALL* psCtrl);

/* Get the button state of a click form */
uint32_t formGetClickState(W_CLICKFORM* psForm);

void formSetFlash(W_FORM* psWidget);

/* Set the button state of a click form */
void formSetClickState(W_CLICKFORM* psForm, uint32_t state);

/* Run a form widget */
void formRun(W_FORM* psWidget, W_CONTEXT* psContext);

/* Respond to a mouse click */
void formClicked(W_FORM* psWidget, uint32_t key);

/* Respond to a mouse form up */
void formReleased(W_FORM* psWidget, uint32_t key, W_CONTEXT* psContext);

/* Respond to a mouse moving over a form */
void formHiLite(W_FORM* psWidget, W_CONTEXT* psContext);

/* Respond to the mouse moving off a form */
void formHiLiteLost(W_FORM* psWidget, W_CONTEXT* psContext);

/* Display function prototypes */
void formDisplay(WIDGET* psWidget, uint32_t xOffset, uint32_t yOffset, uint32_t* pColours);
void formDisplayClickable(WIDGET* psWidget, uint32_t xOffset, uint32_t yOffset, uint32_t* pColours);
void formDisplayTabbed(WIDGET* psWidget, uint32_t xOffset, uint32_t yOffset, uint32_t* pColours);
