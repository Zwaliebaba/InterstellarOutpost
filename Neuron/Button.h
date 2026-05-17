#pragma once

#include "WidgInt.h"
#include "Widget.h"

/* Button states */
#define WBUTS_NORMAL	0x0000
#define WBUTS_DOWN		0x0001		// Button is down
#define WBUTS_GREY		0x0002		// Button is disabled
#define WBUTS_HILITE	0x0004		// Button is hilited
#define WBUTS_LOCKED	0x0008		// Button is locked down
#define WBUTS_CLICKLOCK	0x0010		// Button is locked but clickable
#define WBUTS_FLASH		0x0020		// Button flashing is enabled
#define WBUTS_FLASHON	0x0040		// Button is flashing

struct W_BUTTON : public WIDGET
{
  uint32_t state;				// The current button state
  const char* pText;				// The text for the button
  const char* pTip;				// The tool tip for the button
  int16_t HilightAudioID;				// Audio ID for form clicked sound
  int16_t ClickedAudioID;				// Audio ID for form hilighted sound
  WIDGET_AUDIOCALLBACK AudioCallback;	// Pointer to audio callback function
  //	PROP_FONT	*psFont;			// button font
  int FontID;
};

/* Create a button widget data structure */
bool buttonCreate(W_BUTTON** ppsWidget, W_BUTINIT* psInit);

/* Free the memory used by a button */
void buttonFree(W_BUTTON* psWidget);

/* Initialize a button widget before running it */
void buttonInitialize(W_BUTTON* psWidget);

/* Run a button widget */
void buttonRun(W_BUTTON* psWidget);

/* Respond to a mouse click */
void buttonClicked(W_BUTTON* psWidget, uint32_t key);

/* Respond to a mouse button up */
void buttonReleased(W_BUTTON* psWidget, uint32_t key);

/* Respond to a mouse moving over a button */
void buttonHiLite(W_BUTTON* psWidget, W_CONTEXT* psContext);

/* Respond to the mouse moving off a button */
void buttonHiLiteLost(W_BUTTON* psWidget);

/* Get a button's state */
uint32_t buttonGetState(W_BUTTON* psButton);

/* Set a button's state */
void buttonSetState(W_BUTTON* psWidget, uint32_t state);

void buttonSetFlash(W_BUTTON* psButton);
void buttonClearFlash(W_BUTTON* psButton);

/* The button display function */
void buttonDisplay(WIDGET* psWidget, uint32_t xOffset, uint32_t yOffset, uint32_t* pColours);
