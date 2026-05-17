#ifndef _INCLUDED_TEXTDRAW_
#define _INCLUDED_TEXTDRAW_

#include "ivisdef.h"
#define iV_DrawText			pie_DrawText
#define iV_DrawText270		pie_DrawText270

#define PIE_TEXT_WHITE				(0xffffffff)
#define PIE_TEXT_LIGHTBLUE			(0xffa0a0ff)
#define PIE_TEXT_DARKBLUE			(0xff6060c0)

void iV_ClearFonts(void);
void iV_SetFont(int FontID);
int iV_CreateFontIndirect(IMAGEFILE* ImageFile, uint16_t* AsciiTable, int SpaceSize);

int iV_GetTextAboveBase(void);
int iV_GetTextBelowBase(void);
int iV_GetTextLineSize(void);
int iV_GetTextWidth(const char* String);
int iV_GetCharWidth(char Char);
void iV_SetTextColour(uint32 colour);

#define ASCII_SPACE			(32)
#define ASCII_NEWLINE		('@')
#define ASCII_COLOURMODE	('#')

// Valid values for "Justify" argument of pie_DrawFormattedText().

enum
{
  FTEXT_LEFTJUSTIFY,			// Left justify.
  FTEXT_CENTRE,				// Centre justify.
  FTEXT_RIGHTJUSTIFY,			// Right justify.
  FTEXT_LEFTJUSTIFYAPPEND,	// Start from end of last print and then left justify.
};

// Valid values for paramaters for pie_StFormattedTextFlags().

// Skip leading spaces at the start of each line of text. Improves centre justification
// but may result in unwanted word breaks.
#define	FTEXTF_SKIP_LEADING_SPACES		1
// Skip trailing spaces at the end of each line of text, improves centre justification.
#define	FTEXTF_SKIP_TRAILING_SPACES		2
// Inserts a space before the first word in the string, usefull when use FTEXT_LEFTJUSTIFYAPPEND
#define	FTEXTF_INSERT_SPACE_ON_APPEND	4

uint32_t pie_DrawFormattedText(const char* String, uint32_t x, uint32_t y, uint32_t Width, uint32_t Justify, bool DrawBack);

void pie_DrawText(const char* string, uint32_t x, uint32_t y);

void pie_DrawText270(const char* String, int XPos, int YPos);

using RENDERTEXT_CALLBACK = void(*)(const char* String, uint32_t X, uint32_t Y);

#endif
