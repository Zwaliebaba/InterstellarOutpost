#pragma once

#include "Widget.h"

struct W_BARGRAPH : public WIDGET
{
  UWORD barPos;				// Orientation of the bar on the widget
  UWORD majorSize;			// Percentage of the main bar that is filled
  UWORD minorSize;			// Percentage of the minor bar if there is one
  UWORD iRange;				// Maximum range
  UWORD iValue;				// Current value
  UDWORD majorCol;			// Colour for the major bar (ARGB)
  UDWORD minorCol;			// Colour for the minor bar (ARGB)
  char* pTip;				// The tool tip for the graph
};

/* Create a barGraph widget data structure */
BOOL barGraphCreate(W_BARGRAPH** ppsWidget, W_BARINIT* psInit);

/* Free the memory used by a barGraph */
void barGraphFree(W_BARGRAPH* psWidget);

/* Initialize a barGraph widget before running it */
void barGraphInitialize(W_BARGRAPH* psWidget);

/* Respond to a mouse moving over a barGraph */
void barGraphHiLite(W_BARGRAPH* psWidget, W_CONTEXT* psContext);

/* Respond to the mouse moving off a barGraph */
void barGraphHiLiteLost(W_BARGRAPH* psWidget);

/* The bar graph display function */
void barGraphDisplay(WIDGET* psWidget, UDWORD xOffset, UDWORD yOffset, UDWORD* pColours);

/* The double bar graph display function */
void barGraphDisplayDouble(WIDGET* psWidget, UDWORD xOffset, UDWORD yOffset, UDWORD* pColours);

/* The trough bar graph display function */
void barGraphDisplayTrough(WIDGET* psWidget, UDWORD xOffset, UDWORD yOffset, UDWORD* pColours);
