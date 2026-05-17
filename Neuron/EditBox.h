#pragma once

#include "Widget.h"
#include "WidgInt.h"

/* Edit Box states */
#define WEDBS_FIXED		0x0001		// No editing is going on
#define WEDBS_INSERT	0x0002		// Insertion editing
#define WEDBS_OVER		0x0003		// Overwrite editing
#define WEDBS_MASK		0x000f		// 
#define WEDBS_HILITE	0x0010		//
#define WEDBS_DISABLE   0x0020		// disable button from selection

struct W_EDITBOX : public WIDGET
{
  uint32_t state;						// The current edit box state
  char aText[WIDG_MAXSTR];			// The text in the edit box
  //	PROP_FONT	*psFont;					// The font for the edit box
  int FontID;
  uint16_t insPos;						// The insertion point in the buffer
  uint16_t printStart;					// Where in the string appears at the far left of the box
  uint16_t printChars;					// The number of characters appearing in the box
  uint16_t printWidth;					// The pixel width of the characters in the box
  WIDGET_DISPLAY pBoxDisplay;			// Optional callback to display the edit box background.
    // Optional callback to display a string.
  int16_t HilightAudioID;					// Audio ID for form clicked sound
  int16_t ClickedAudioID;					// Audio ID for form hilighted sound
  WIDGET_AUDIOCALLBACK AudioCallback;		// Pointer to audio callback function
};

/* Create an edit box widget data structure */
bool editBoxCreate(W_EDITBOX** ppsWidget, W_EDBINIT* psInit);

/* Free the memory used by an edit box */
void editBoxFree(W_EDITBOX* psWidget);

/* Initialize an edit box widget */
void editBoxInitialize(W_EDITBOX* psWidget);

/* Set the current string for the edit box */
void editBoxSetString(W_EDITBOX* psWidget, const char* pText);

/* Respond to loss of focus */
void editBoxFocusLost(W_EDITBOX* psWidget);

/* Run an edit box widget */
void editBoxRun(W_EDITBOX * psWidget, W_CONTEXT * psContext);

/* Respond to a mouse click */
void editBoxClicked(W_EDITBOX * psWidget, W_CONTEXT * psContext);

/* Respond to a mouse button up */
void editBoxReleased(W_EDITBOX* psWidget);

/* Respond to a mouse moving over an edit box */
void editBoxHiLite(W_EDITBOX* psWidget);

/* Respond to the mouse moving off an edit box */
void editBoxHiLiteLost(W_EDITBOX* psWidget);

/* The edit box display function */
void editBoxDisplay(WIDGET* psWidget, uint32_t xOffset, uint32_t yOffset, uint32_t* pColours);

/* set state of edit box */
void editBoxSetState(W_EDITBOX* psEditBox, uint32_t state);
