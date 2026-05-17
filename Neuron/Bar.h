#pragma once

#include "Widget.h"

struct W_BARGRAPH : public WIDGET
{
  uint16_t barPos;				// Orientation of the bar on the widget
  uint16_t majorSize;			// Percentage of the main bar that is filled
  uint16_t minorSize;			// Percentage of the minor bar if there is one
  uint16_t iRange;				// Maximum range
  uint16_t iValue;				// Current value
  uint32_t majorCol;			// Colour for the major bar (ARGB)
  uint32_t minorCol;			// Colour for the minor bar (ARGB)
  char* pTip;				// The tool tip for the graph
};

/* Create a barGraph widget data structure */
bool barGraphCreate(W_BARGRAPH** ppsWidget, W_BARINIT* psInit);

/* Free the memory used by a barGraph */
void barGraphFree(W_BARGRAPH* psWidget);

/* Initialize a barGraph widget before running it */
void barGraphInitialize(W_BARGRAPH* psWidget);

/* Respond to a mouse moving over a barGraph */
void barGraphHiLite(W_BARGRAPH* psWidget, W_CONTEXT* psContext);

/* Respond to the mouse moving off a barGraph */
void barGraphHiLiteLost(W_BARGRAPH* psWidget);

/* The bar graph display function */
void barGraphDisplay(WIDGET* psWidget, uint32_t xOffset, uint32_t yOffset, uint32_t* pColours);

/* The double bar graph display function */
void barGraphDisplayDouble(WIDGET* psWidget, uint32_t xOffset, uint32_t yOffset, uint32_t* pColours);

/* The trough bar graph display function */
void barGraphDisplayTrough(WIDGET* psWidget, uint32_t xOffset, uint32_t yOffset, uint32_t* pColours);
