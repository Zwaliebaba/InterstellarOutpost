#pragma once

struct WIDGET;
struct W_CONTEXT;

/* The different base types of widget */
enum WIDGET_TYPE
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
using WIDGET_DISPLAY = void(*)(WIDGET* psWidget, uint32_t xOffset, uint32_t yOffset, uint32_t* pColours);

/* The optional user callback function */
using WIDGET_CALLBACK = void(*)(WIDGET* psWidget, W_CONTEXT* psContext);

using WIDGET_AUDIOCALLBACK = void(*)(int AudioID);

/* The base widget data type */
struct WIDGET
{
  uint32_t formID;
  uint32_t id;
  WIDGET_TYPE type;
  uint32_t style;
  int16_t x, y;
  uint16_t width, height;
  WIDGET_DISPLAY display;
  WIDGET_CALLBACK callback;
  void* pUserData;
  uint32_t UserData;
  WIDGET* psNext;
};

/* The screen structure which stores all info for a widget screen */
struct W_SCREEN
{
  WIDGET* psForm;			// The root form of the screen
  WIDGET* psFocus;			// The widget that has keyboard focus
  int TipFontID;			// ID of the IVIS font to use for tool tips.
};
