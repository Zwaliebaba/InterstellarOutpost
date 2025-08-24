#pragma once

#include "WidgBase.h"
#include "Widget.h"
#include "WidgInt.h"

/* The widget heaps */
extern OBJ_HEAP* psLabHeap;

// label states.
#define WLABEL_HILITE	0x0004		// label is hilited

struct W_LABEL : public WIDGET
{
  UDWORD state;					// The current button state
  STRING aText[WIDG_MAXSTR];		// Text on the label
  int FontID;
  STRING* pTip;					// The tool tip for the button
};

/* Create a button widget data structure */
BOOL labelCreate(W_LABEL** ppsWidget, W_LABINIT* psInit);

/* Free the memory used by a button */
void labelFree(W_LABEL* psWidget);

/* label display function */
void labelDisplay(WIDGET* psWidget, UDWORD xOffset, UDWORD yOffset, UDWORD* pColours);

/* Respond to a mouse moving over a label */
void labelHiLite(W_LABEL * psWidget, W_CONTEXT * psContext);

/* Respond to the mouse moving off a label */
void labelHiLiteLost(W_LABEL* psWidget);

