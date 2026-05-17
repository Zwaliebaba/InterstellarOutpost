#pragma once

#include "WidgBase.h"
#include "Widget.h"
#include "WidgInt.h"

// label states.
#define WLABEL_HILITE	0x0004		// label is hilited

struct W_LABEL : public WIDGET
{
  uint32_t state;					// The current button state
  char aText[WIDG_MAXSTR];		// Text on the label
  int FontID;
  char* pTip;					// The tool tip for the button
};

/* Create a button widget data structure */
bool labelCreate(W_LABEL** ppsWidget, W_LABINIT* psInit);

/* Free the memory used by a button */
void labelFree(W_LABEL* psWidget);

/* label display function */
void labelDisplay(WIDGET* psWidget, uint32_t xOffset, uint32_t yOffset, uint32_t* pColours);

/* Respond to a mouse moving over a label */
void labelHiLite(W_LABEL * psWidget, W_CONTEXT * psContext);

/* Respond to the mouse moving off a label */
void labelHiLiteLost(W_LABEL* psWidget);

