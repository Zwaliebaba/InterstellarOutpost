#pragma once

#include "WidgBase.h"

/* Initialize the tool tip module */
void tipInitialize(void);

/*
 * Setup a tool tip.
 * The tip module will then wait until the correct points to
 * display and then remove the tool tip.
 * i.e. The tip will not be displayed immediately.
 * Calling this while another tip is being displayed will restart
 * the tip system.
 * psSource is the widget that started the tip.
 * x,y,width,height - specify the position of the button to place the
 * tip by.
 */
void TipStart(WIDGET* psSource, const char* pTip, int NewFontID, uint32_t* pColours, int32_t x, int32_t y, uint32_t width, uint32_t height);

/* Stop a tool tip (e.g. if the hilite is lost on a button).
 * psSource should be the same as the widget that started the tip.
 */
void tipStop(WIDGET* psSource);

/* Update and possibly display the tip */
void tipDisplay(void);
