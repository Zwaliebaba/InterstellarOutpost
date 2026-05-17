#pragma once

#include "WidgBase.h"

/***********************************************************************************
 *
 * Widget style definitions - these control how the basic widget appears on screen
 */

#define WIDG_HIDDEN			0x8000		// The widget is initially hidden

/************ Form styles ****************/

/* Plain form */
#define WFORM_PLAIN			0

/* Tabbed form */
#define WFORM_TABBED		1

/* Invisible (i.e. see through) form - 
 * can be used in conjunction with WFORM_PLAIN or WFORM_TABBED.
 */
#define WFORM_INVISIBLE		2

/* Clickable form - return form id when the form is clicked */
#define WFORM_CLICKABLE		4

/* Disable movement on a clickable form. */
#define	WFORM_NOCLICKMOVE	8

/* Control whether the primary or secondary buttons work on a clickable form */
#define WFORM_NOPRIMARY		0x10		// Primary works by default - this turns it off
#define WFORM_SECONDARY		0x20

/************ Label styles ***************/

#define WLAB_PLAIN			0			// Plain text only label
#define WLAB_ALIGNLEFT		1			// Align the text at the left of the box
#define WLAB_ALIGNCENTRE	2			// Center the text
#define WLAB_ALIGNRIGHT		4			// Align the text at the right of the box

/************ Button styles **************/

#define WBUT_PLAIN			0			// Plain button (text with a box around it)

/* Disable movement on a button */
#define	WBUT_NOCLICKMOVE	8

/* Control whether the primary or secondary buttons work on a button */
#define WBUT_NOPRIMARY		0x10		// Primary works by default - this turns it off
#define WBUT_SECONDARY		0x20

#define WBUT_TXTCENTRE		64			// text only buttons. centre the text?
/*********** Edit Box styles *************/

#define WEDB_PLAIN		0			// Plain edit box (text with a box around it)
#define WEDB_DISABLED   1			// Disabled. Displayed but never gets focus.

/*********** Bar Graph styles ************/

#define WBAR_PLAIN		0			// Plain bar graph
#define WBAR_TROUGH		1			// Bar graph with a trough showing empty percentage
#define WBAR_DOUBLE		2			// Double bar graph, one on top of other

/*********** Slider styles ***************/

#define WSLD_PLAIN		0			// Plain slider

/***********************************************************************************/

/* Generic widget colour */
struct W_COLOURDEF
{
  uint8_t red;
  uint8_t green;
  uint8_t blue;
  uint8_t alpha;
};

/* Basic initialisation entries common to all widgets */
#define WINIT_BASE \
	uint32_t				formID;			/* ID number of form to put widget on */ \
										/* ID == 0 specifies the default form for the screen */ \
	uint16_t				majorID,minorID;	/* Which major and minor tab to put the widget */ \
										/* on for a tabbed form */ \
	uint32_t				id;				/* Unique id number (chosen by user) */ \
	uint32_t				style;			/* widget style */ \
	int16_t				x,y;			/* screen location */ \
	uint16_t				width,height;	/* widget size */\
	WIDGET_DISPLAY		pDisplay;		/* Optional display function */\
	WIDGET_CALLBACK		pCallback;		/* Optional callback function */\
	void				*pUserData;		/* Optional user data pointer */\
	uint32_t				UserData		/* User data (if any) */

/* The basic initialisation structure */
struct W_INIT
{
  WINIT_BASE;
};

/* Flags for controlling where the tabs appear on a form - 
 * used in the majorPos and minorPos entries of the W_FORMINIT struct
 */
#define	WFORM_TABNONE		0		// No tab
#define WFORM_TABTOP		1
#define WFORM_TABLEFT		2
#define WFORM_TABRIGHT		3
#define WFORM_TABBOTTOM		4

/* Upper limits for major and minor tabs on a tab form.
 * Not the best way to do it I know, but it keeps the memory
 * management MUCH simpler.
 */

#define WFORM_MAXMAJOR		9	   //15		// Maximum number of major tabs on a tab form
#define WFORM_MAXMINOR		5	   //15		// Maximum number of minor tabs off a major

#define TAB_MINOR 0	// Tab types passed into tab display callbacks.
#define TAB_MAJOR 1

using TAB_DISPLAY = void(*)(WIDGET* psWidget, uint32_t TabType, uint32_t Position, uint32_t Number, bool Selected, bool Hilight, uint32_t x, uint32_t y,
                            uint32_t Width, uint32_t Height);
using FONT_DISPLAY = void(*)(uint32_t x, uint32_t y, char* String);

/* Form initialisation structure */
struct W_FORMINIT
{
  /* The basic init entries */
  WINIT_BASE;

  /* Data for a tabbed form */
  bool disableChildren;
  uint16_t majorPos, minorPos;			// Position of the tabs on the form
  uint16_t majorSize, minorSize;		// Size of the tabs (in pixels)
  int16_t majorOffset, minorOffset;	// Tab start offset.
  int16_t tabVertOffset;					// Tab form overlap offset.
  int16_t tabHorzOffset;					// Tab form overlap offset.
  uint16_t tabMajorThickness;				// The thickness of the tabs
  uint16_t tabMinorThickness;				// The thickness of the tabs
  uint16_t tabMajorGap;						// The space between tabs
  uint16_t tabMinorGap;						// The space between tabs
  uint16_t numMajor;					// Number of major tabs
  uint16_t aNumMinors[WFORM_MAXMAJOR];	// Number of minor tabs for each major
  char* pTip;						// Tool tip for the form itself
  char* apMajorTips[WFORM_MAXMAJOR];	// Tool tips for the major tabs
  char* apMinorTips[WFORM_MAXMAJOR][WFORM_MAXMINOR];
  // Tool tips for the minor tabs
  TAB_DISPLAY pTabDisplay;		// Optional callback for displaying a tab.
  WIDGET_DISPLAY pFormDisplay;		// Optional callback to display the form.
};

/* Label initialisation structure */
struct W_LABINIT
{
  /* The basic init entries */
  WINIT_BASE;

  const char* pText;
  char* pTip;
  int FontID;
};

/* Button initialisation structure */
struct W_BUTINIT
{
  /* The basic init entries */
  WINIT_BASE;

  const char* pText;
  const char* pTip;
  int FontID;
};

/* Edit box initialisation structure */
struct W_EDBINIT
{
  /* The basic init entries */
  WINIT_BASE;

  const char* pText;			// initial contents of the edit box
  int FontID;			// ID of the IVIS font to use for this widget.
  WIDGET_DISPLAY pBoxDisplay;		// Optional callback to display the form.
  FONT_DISPLAY pFontDisplay;	// Optional callback to display a string.
};

/* Orientation flags for the bar graph */
#define WBAR_LEFT		0x0001		// Bar graph fills from left to right
#define WBAR_RIGHT		0x0002		// Bar graph fills from right to left
#define WBAR_TOP		0x0003		// Bar graph fills from top to bottom
#define WBAR_BOTTOM		0x0004		// Bar graph fills from bottom to top

/* Bar Graph initialisation structure */
struct W_BARINIT
{
  /* The basic init entries */
  WINIT_BASE;

  uint16_t orientation;	// Orientation of the bar on the widget
  uint16_t size;			// Initial percentage of the graph that is filled
  uint16_t minorSize;		// Percentage of second bar graph if there is one
  uint16_t iRange;			// Maximum range
  W_COLOURDEF sCol;			// Bar colour
  W_COLOURDEF sMinorCol;		// Minor bar colour
  char* pTip;			// Tool tip text
};

/* Orientation of the slider */
#define WSLD_LEFT		0x0001		// Slider is horizontal and starts at left
#define WSLD_RIGHT		0x0002		// Slider is horizontal and starts at the right
#define WSLD_TOP		0x0003		// Slider is vertical and starts at the top
#define WSLD_BOTTOM		0x0004		// Slider is vertical and starts at the bottom

/* Slider initialisation structure */
struct W_SLDINIT
{
  /* The basic init entries */
  WINIT_BASE;

  uint16_t orientation;	// Orientation of the slider
  uint16_t numStops;		// Number of stops on the slider
  uint16_t barSize;		// Size of the bar
  uint16_t pos;			// Initial position of the slider bar
  char* pTip;			// Tip string
};

/***********************************************************************************/

/* The maximum lenth of strings for the widget system */
#define WIDG_MAXSTR		80
/* The maximum value for bar graph size */
#define WBAR_SCALE		100

/* Structure to specify the heap sizes for the widget library */
struct W_HEAPINIT
{
  uint32_t barInit, barExt;		// bar graph heap
  uint32_t butInit, butExt;		// button heap
  uint32_t edbInit, edbExt;		// edit box heap
  uint32_t formInit, formExt;		// form heap
  uint32_t cFormInit, cFormExt;	// clicable form heap
  uint32_t tFormInit, tFormExt;	// tab form heap
  uint32_t labInit, labExt;		// label heap
  uint32_t sldInit, sldExt;		// slider heap
};

/* Initialize the widget module */
bool widgInitialize(W_HEAPINIT* psInit);

/* Reset the widget module */
void widgReset(void);

/* Shut down the widget module */
void widgShutDown(void);

/* Create an empty widget screen */
bool widgCreateScreen(W_SCREEN** ppsScreen);

/* Release a screen and all its associated data */
void widgReleaseScreen(W_SCREEN* psScreen);

/* Set the tool tip font for a screen */
void widgSetTipFont(W_SCREEN* psScreen, int FontID);

/* Add a form to the widget screen */
bool widgAddForm(W_SCREEN* psScreen, W_FORMINIT* psInit);

/* Add a label to the widget screen */
bool widgAddLabel(W_SCREEN* psScreen, W_LABINIT* psInit);

/* Add a button to a form */
bool widgAddButton(W_SCREEN* psScreen, W_BUTINIT* psInit);

/* Add an edit box to a form */
bool widgAddEditBox(W_SCREEN* psScreen, W_EDBINIT* psInit);

/* Add a bar graph to a form */
bool widgAddBarGraph(W_SCREEN* psScreen, W_BARINIT* psInit);

/* Add a slider to a form */
bool widgAddSlider(W_SCREEN* psScreen, W_SLDINIT* psInit);

/* Delete a widget from the screen */
void widgDelete(W_SCREEN* psScreen, uint32_t id);

/* Hide a widget */
void widgHide(W_SCREEN* psScreen, uint32_t id);

/* Reveal a widget */
void widgReveal(W_SCREEN* psScreen, uint32_t id);

/* Return a pointer to a buffer containing the current string of a widget if any.
 * This will always return a valid string pointer.
 * NOTE: The string must be copied out of the buffer
 */
char* widgGetString(W_SCREEN* psScreen, uint32_t id);

/* Set the text in a widget */
void widgSetString(W_SCREEN* psScreen, uint32_t id, const char* pText);

/* Set the current tabs for a tab form */
void widgSetTabs(W_SCREEN* psScreen, uint32_t id, uint16_t major, uint16_t minor);

/* Get the current tabs for a tab form */
void widgGetTabs(W_SCREEN* psScreen, uint32_t id, uint16_t* pMajor, uint16_t* pMinor);

/* Get the current position of a widget */
void widgGetPos(W_SCREEN* psScreen, uint32_t id, int16_t* pX, int16_t* pY);

/* Get the current position of a slider bar */
uint32_t widgGetSliderPos(W_SCREEN* psScreen, uint32_t id);

/* Set the current position of a slider bar */
void widgSetSliderPos(W_SCREEN* psScreen, uint32_t id, uint16_t pos);

/* Set the current size of a bar graph */
void widgSetBarSize(W_SCREEN* psScreen, uint32_t id, uint32_t size);

/* Set the current size of a minor bar on a double graph */
void widgSetMinorBarSize(W_SCREEN* psScreen, uint32_t id, uint32_t size);

/* Return the ID of the widget the mouse was over this frame */
uint32_t widgGetMouseOver(W_SCREEN* psScreen);

/* Return the user data for a widget */
void* widgGetUserData(W_SCREEN* psScreen, uint32_t id);

/* Set the user data for a widget */
void widgSetUserData(W_SCREEN* psScreen, uint32_t id, void* UserData);

/* Return the user data for a widget */
uint32_t widgGetUserData2(W_SCREEN* psScreen, uint32_t id);

/* Set the user data for a widget */
void widgSetUserData2(W_SCREEN* psScreen, uint32_t id, uint32_t UserData);

/* Return the user data for the returned widget */
void* widgGetLastUserData(W_SCREEN* psScreen);

/* Get widget structure */
WIDGET* widgGetFromID(W_SCREEN* psScreen, uint32_t id);

/* Set tip string for a widget */
void widgSetTip(W_SCREEN* psScreen, uint32_t id, char* pTip);

/* Colour numbers */
enum _w_colour
{
  WCOL_BKGRND,	// Background colours
  WCOL_TEXT,		// Text colour
  WCOL_LIGHT,		// Light colour for 3D effects
  WCOL_DARK,		// Dark colour for 3D effects
  WCOL_HILITE,	// Hilite colour
  WCOL_CURSOR,	// Edit Box cursor colour
  WCOL_TIPBKGRND,	// Background for the tool tip window
  WCOL_DISABLE,	// Text colour on a disabled button

  WCOL_MAX,		// all colour numbers are less than this
};

/* Set a colour on a form */
void widgSetColour(W_SCREEN* psScreen, uint32_t id, uint32_t colour, uint8_t red, uint8_t green, uint8_t blue);

// Set the global toop tip text colour.
void widgSetTipColour(W_SCREEN* psScreen, uint8_t red, uint8_t green, uint8_t blue);

/* Possible states for a button */
#define WBUT_DISABLE	0x0001		// Disable (grey out) a button
#define WBUT_LOCK		0x0002		// Fix a button down
#define WBUT_CLICKLOCK	0x0004		// Fix a button down but it is still clickable
#define WBUT_FLASH		0x0008		// Make a button flash.

void widgSetButtonFlash(W_SCREEN* psScreen, uint32_t id);
void widgClearButtonFlash(W_SCREEN* psScreen, uint32_t id);

/* Get a button or clickable form's state */
uint32_t widgGetButtonState(W_SCREEN* psScreen, uint32_t id);

/* Set a button or clickable form's state */
void widgSetButtonState(W_SCREEN* psScreen, uint32_t id, uint32_t state);

/* The keys that can be used to press a button */
#define WKEY_NONE			0
#define WKEY_PRIMARY		1
#define WKEY_SECONDARY		2

/* Return which key was used to press the last returned widget */
uint32_t widgGetButtonKey(W_SCREEN* psScreen);

/* Initialize the set of widgets that make up a screen.
 * Call this once before calling widgRunScreen and widgDisplayScreen.
 * This should only be called once before calling Run and Display as many times
 * as is required.
 */
void widgStartScreen(W_SCREEN* psScreen);

/* Clean up after a screen has been run.
 * Call this after the widgRunScreen / widgDisplayScreen cycle.
 */
void widgEndScreen(W_SCREEN* psScreen);

/* Execute a set of widgets for one cycle.
 * Return the id of the widget that was activated, or 0 for none.
 */
uint32_t widgRunScreen(W_SCREEN* psScreen);

/* Display the screen's widgets in their current state
 * (Call after calling widgRunScreen, this allows the input
 *  processing to be seperated from the display of the widgets).
 */
void widgDisplayScreen(W_SCREEN* psScreen);

// Set the current audio callback function and audio id's.
void WidgSetAudio(WIDGET_AUDIOCALLBACK Callback, int16_t HilightID, int16_t ClickedID);

// Get pointer to current audio callback function.
WIDGET_AUDIOCALLBACK WidgGetAudioCallback(void);

// Get current audio ID for hilight.
int16_t WidgGetHilightAudioID(void);

// Get current audio ID for clicked.
int16_t WidgGetClickedAudioID(void);

void sliderEnableDrag(bool Enable);

void setWidgetsStatus(bool var);
bool getWidgetsStatus(void);
