#pragma once

#include "WidgBase.h"
#include "Widget.h"

/* Slider state */
#define SLD_DRAG		0x0001		// Slider is being dragged
#define SLD_HILITE		0x0002		// Slider is hilited

struct W_SLIDER : public WIDGET
{
  uint16_t orientation;		// The orientation of the slider
  uint16_t numStops;			// Number of stop positions on the slider
  uint16_t barSize;			// Thickness of slider bar
  uint16_t pos;				// Current stop position of the slider
  uint16_t state;				// Slider state
  char* pTip;				// Tool tip
};

/* Create a slider widget data structure */
bool sliderCreate(W_SLIDER** ppsWidget, W_SLDINIT* psInit);

/* Free the memory used by a slider */
void sliderFree(W_SLIDER* psWidget);

/* Initialize a slider widget before running it */
void sliderInitialize(W_SLIDER* psWidget);

/* Run a slider widget */
void sliderRun(W_SLIDER* psWidget, W_CONTEXT* psContext);

/* Respond to a mouse click */
void sliderClicked(W_SLIDER* psWidget, W_CONTEXT* psContext);

/* Respond to a mouse up */
void sliderReleased(W_SLIDER* psWidget);

/* Respond to a mouse moving over a slider */
void sliderHiLite(W_SLIDER* psWidget);

/* Respond to the mouse moving off a slider */
void sliderHiLiteLost(W_SLIDER* psWidget);

/* The slider display function */
void sliderDisplay(WIDGET* psWidget, uint32_t xOffset, uint32_t yOffset, uint32_t* pColours);
