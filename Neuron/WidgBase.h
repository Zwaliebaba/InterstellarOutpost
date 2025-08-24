/*
 * WidgBase.h
 *
 * Definitions for the basic widget types.
 */
#ifndef _widgbase_h
#define _widgbase_h

struct WIDGET;

/* The different base types of widget */
using WIDGET_TYPE = enum _widget_type
{
  WIDG_FORM,
  WIDG_LABEL,
  WIDG_BUTTON,
  WIDG_EDITBOX,
  WIDG_BARGRAPH,
  WIDG_SLIDER,
};

/* Button colours */
#define WBUTC_TEXT		0			// Colour for button text
#define WBUTC_BKGRND	1			// Colour for button background
#define WBUTC_BORDER1	2			// Colour for button border
#define WBUTC_BORDER2	3			// 2nd border colour
#define	WBUTC_HILITE	4			// Hilite colour

/* The display function prototype */
using WIDGET_DISPLAY = void(*)(WIDGET* psWidget, UDWORD xOffset, UDWORD yOffset, UDWORD* pColours);

/* The optional user callback function */
struct W_CONTEXT;
using WIDGET_CALLBACK = void(*)(WIDGET* psWidget, struct W_CONTEXT* psContext);

using WIDGET_AUDIOCALLBACK = void(*)(int AudioID);

/* The common widget data */
#define WIDGET_BASE \
	UDWORD			formID;			/* ID of the widgets base form. */ \
	UDWORD			id;				/* The user set ID number for the widget */ \
									/* This is returned when e.g. a button is pressed */ \
	WIDGET_TYPE		type;			/* The widget type */ \
	UDWORD			style;			/* The style of the widget */ \
	SWORD			x,y;			/* The location of the widget */ \
	UWORD			width,height;	/* The size of the widget */ \
	WIDGET_DISPLAY	display;		/* Display the widget */\
	WIDGET_CALLBACK	callback;		/* User callback (if any) */\
	void			*pUserData;		/* Pointer to a user data block (if any) */\
	UDWORD			UserData;		/* User data (if any) */\
	\
	WIDGET	*psNext			/* Pointer to the next widget in the screen list */

/* The base widget data type */
struct WIDGET
{
  /* The common widget data */
  WIDGET_BASE;
};

/* The screen structure which stores all info for a widget screen */
using W_SCREEN = struct _w_screen
{
  WIDGET* psForm;			// The root form of the screen
  WIDGET* psFocus;			// The widget that has keyboard focus
  //	PROP_FONT	*psTipFont;			// The font for tool tips
  int TipFontID;			// ID of the IVIS font to use for tool tips.
};

#endif
