#pragma once

#include "WidgBase.h"

/* Context information to pass into the widget functions */
struct W_CONTEXT
{
  W_SCREEN* psScreen;			// Parent screen of the widget
  struct W_FORM* psForm;			// Parent form of the widget
  int32_t xOffset, yOffset;	// Screen offset of the parent form
  int32_t mx, my;				// mouse position on the form
};

/* Set the id number for widgRunScreen to return */
void widgSetReturn(WIDGET* psWidget);

/* Find a widget in a screen from its ID number */
WIDGET* widgGetFromID(W_SCREEN* psScreen, uint32_t id);

/* Get a string from the string heap */
bool widgAllocString(char** ppStr);

/* Get a string from the heap and copy in some data.
 * The string to copy will be truncated if it is too long.
 */
bool widgAllocCopyString(char** ppDest, char* pSrc);

/* Copy one string to another
 * The string to copy will be truncated if it is longer than WIDG_MAXSTR.
 */
void widgCopyString(char* pDest, const char* pSrc);

/* Return a string to the string heap */
void widgFreeString(char* pStr);

/* Release a list of widgets */
void widgReleaseWidgetList(WIDGET* psWidgets);

/* Call the correct function for mouse over */
void widgHiLite(WIDGET* psWidget, W_CONTEXT* psContext);

/* Call the correct function for mouse moving off */
void widgHiLiteLost(WIDGET* psWidget, W_CONTEXT* psContext);

/* Call the correct function for loss of focus */
void widgFocusLost(WIDGET* psWidget);

/* Set the keyboard focus for the screen */
void screenSetFocus(W_SCREEN* psScreen, WIDGET* psWidget);

/* Clear the keyboard focus */
void screenClearFocus(W_SCREEN* psScreen);
