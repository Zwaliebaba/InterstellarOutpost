#include "pch.h"
#include "TextDraw.h"
#include <algorithm>
#include "BitImage.h"
#include "ivisdef.h"
#include "ivispatch.h"
#include "pieBlitFunc.h"
#include "pieState.h"
#include "pieclip.h"
#include "Renderer.h"

extern void pie_DrawTextNew(unsigned char* string, int x, int y);
extern int32_t DisplayXFactor;


#define MAX_IVIS_FONTS	8

struct IVIS_FONT
{
  IMAGEFILE* FontFile;	// The image data that contains the font.
  int FontAbove;			// Max pixels above the base line.
  int FontBelow;			// Max pixels below the base line.
  int FontLineSize;		// Pixel spacing used for new lines.
  int FontSpaceSize;		// Pixel spacing used for spaces.
  uint32 FontColourIndex;	// The text colour (ARGB).
  uint16_t* AsciiTable;
};

/*
 *	Local Variables
 */

static uint32 TextColourIndex;
static int NumFonts;
static int ActiveFontID;
static IVIS_FONT iVFonts[MAX_IVIS_FONTS];

void pie_BeginTextRender(uint32 colour);
void pie_TextRender(IMAGEFILE* ImageFile, uint16_t ID, int x, int y);
void pie_TextRender270(IMAGEFILE* ImageFile, uint16_t ImageID, int x, int y);//prototype

void iV_ClearFonts(void)
{
  NumFonts = 0;
  ActiveFontID = -1;
}

// Create a font using an ascii lookup table.
//
// IMAGEFILE *ImageFile		Image file containing the font graphics.
// UWORD *AsciiTable		Array of 256 Ascii to ImageID lookups.
// int SpaceSize			Pixel size of a space.
// BOOL bInGame				Specifies that the font is used in game (WHY?)
//
int iV_CreateFontIndirect(IMAGEFILE* ImageFile, uint16_t* AsciiTable, int SpaceSize)
{
  ASSERT(NumFonts < MAX_IVIS_FONTS-1);

  IVIS_FONT* Font = &iVFonts[NumFonts];

  Font->FontFile = ImageFile;
  Font->AsciiTable = AsciiTable;
  Font->FontSpaceSize = SpaceSize;
  Font->FontLineSize = 0;
  Font->FontAbove = 0;
  Font->FontBelow = 0;

  // Initialize the font metrics.
  for (uint16_t c = 0; c < 256; c++)
  {
    uint16_t Index = AsciiTable[c];
    int Above = iV_GetImageYOffset(Font->FontFile, Index);
    int Below = Above + iV_GetImageHeight(Font->FontFile, Index);
    int Height = abs(Above) + abs(Below);

    Font->FontAbove = std::min(Above, Font->FontAbove);
    Font->FontBelow = std::max(Below, Font->FontBelow);
    Font->FontLineSize = std::max(Height, Font->FontLineSize);
  }

  ActiveFontID = NumFonts;

  NumFonts++;

  return NumFonts - 1;
}

void iV_SetFont(int FontID)
{
  ASSERT(FontID < NumFonts);
  ActiveFontID = FontID;
}

int iV_GetTextLineSize(void)
{
  IVIS_FONT* Font = &iVFonts[ActiveFontID];
  return abs(Font->FontAbove) + abs(Font->FontBelow);
}

int iV_GetTextAboveBase(void)
{
  IVIS_FONT* Font = &iVFonts[ActiveFontID];
  return Font->FontAbove;
}

int iV_GetTextBelowBase(void)
{
  IVIS_FONT* Font = &iVFonts[ActiveFontID];
  return Font->FontBelow;
}

int iV_GetTextWidth(const char* String)
{
  int MaxX = 0;
  IVIS_FONT* Font = &iVFonts[ActiveFontID];

  while (*String != 0)
  {
    int Index = *String;

    if (Index != ASCII_COLOURMODE)
    {
      if (Index != ASCII_SPACE)
      {
        uint16_t ImageID = Font->AsciiTable[Index];
        MaxX += iV_GetImageWidth(Font->FontFile, ImageID) + 1;
      }
      else
        MaxX += Font->FontSpaceSize;
    }
    String++;
  }

  return MaxX;
}

bool iV_GetTextDetails(char Char, uint16_t* Width, uint16_t* Height, int16_t* YOffset, uint8_t* U, uint8_t* V, uint16_t* TpageID)
{
  IVIS_FONT* Font = &iVFonts[ActiveFontID];

  int Index = Char;

  if (Index != ASCII_COLOURMODE)
  {
    if (Index != ASCII_SPACE)
    {
      uint16_t ImageID = Font->AsciiTable[Index];

      *Width = iV_GetImageWidth(Font->FontFile, ImageID);
      *Height = iV_GetImageHeight(Font->FontFile, ImageID);
      *YOffset = iV_GetImageYOffset(Font->FontFile, ImageID);
      return true;
    }
    *Width = Font->FontSpaceSize;
    *Height = 0;
    *YOffset = 0;
    return true;
  }
  *Width = 0;
  *Height = 0;
  *YOffset = 0;

  return true;
}

int iV_GetCharWidth(char Char)
{
  int Width = 0;
  IVIS_FONT* Font = &iVFonts[ActiveFontID];

  int Index = Char;

  if (Index != ASCII_COLOURMODE)
  {
    if (Index != ASCII_SPACE)
    {
      uint16_t ImageID = Font->AsciiTable[Index];

      Width = iV_GetImageWidth(Font->FontFile, ImageID) + 1;
    }
    else
    {
      Width = Font->FontSpaceSize;
    }
  }

  return Width;
}

void iV_SetTextColour(uint32 colour)
{
  IVIS_FONT* Font = &iVFonts[ActiveFontID];
  Font->FontColourIndex = colour;
}

enum
{
  EXTENTS_NONE,
  EXTENTS_START,
  EXTENTS_END
};

static char FString[256];		// Must do something about these wastefull static arrays.
static char FWord[256];
static int LastX;				// Cursor position after last draw.
static int LastY;
static int LastTWidth;			// Pixel width of the last string draw.
static uint32_t FFlags = FTEXTF_SKIP_TRAILING_SPACES | FTEXTF_INSERT_SPACE_ON_APPEND;
static int RecordExtents = EXTENTS_NONE;
static int ExtentsStartX;
static int ExtentsStartY;
static int ExtentsEndX;
static int ExtentsEndY;

static RENDERTEXT_CALLBACK Indirect_pie_DrawText = pie_DrawText;

#define EXTENTS_USEMAXWIDTH (0)
#define EXTENTS_USELASTX (1)
//uint8_t ExtentsMode=EXTENTS_USEMAXWIDTH;

uint8_t ExtentsMode = EXTENTS_USEMAXWIDTH;

void SetExtentsMode_USELAST(void) { ExtentsMode = EXTENTS_USELASTX; }

void SetExtentsMode_USEMAX(void) { ExtentsMode = EXTENTS_USEMAXWIDTH; }

uint32_t pie_DrawFormattedText(const char* String, uint32_t x, uint32_t y, uint32_t Width, uint32_t Justify, bool DrawBack)
{
  int Len = strlen(String);
  int jx = x;		// Default to left justify.
  int jy = y;
  int WWidth;
  bool AddLeadingSpace = 0;

  int si = 0;

  while (si < Len)
  {
    // Remove leading spaces, usefull when doing centre justify.
    if (FFlags & FTEXTF_SKIP_LEADING_SPACES)
    {
      while ((si < strlen(String)) && (String[si] == ' '))
        si++;
    }

    FString[0] = 0;

    if (Justify == FTEXT_LEFTJUSTIFYAPPEND)
    {
      WWidth = LastTWidth;
      if (FFlags & FTEXTF_INSERT_SPACE_ON_APPEND)
        AddLeadingSpace = true;
    }
    else
    {
      WWidth = 0;
      AddLeadingSpace = false;
    }

    bool GotSpace = false;
    bool NewLine = false;

    // Parse through the string, adding words until width is achieved.
    while ((si < strlen(String)) && (WWidth <= Width) && (!NewLine))
    {
      int osi = si;
      //DBPRINTF(("[%s] si=%d wwidth=%d width=%d factor=%d\n",FWord,si,WWidth,Width,DisplayXFactor));

      // Get the next word.
      int i = 0;
#ifdef TESTBED
      memset(FWord, 0, 256);
#endif
      if (AddLeadingSpace)
      {
        WWidth += iV_GetCharWidth(' ');
        if (WWidth <= Width)
        {
          FWord[i] = ' ';
          i++;
          GotSpace = true;
          AddLeadingSpace = false;
        }
      }

      while ((String[si] != 0) && (String[si] != ' ') && (WWidth <= Width))
      {
        // Check for new line character.
        if (String[si] == ASCII_COLOURMODE)
        {	// If it's a colour mode toggle char then just add it to the word.
          FWord[i] = String[si];
          i++;
          si++;
        }
        else
        {
          // Update this lines pixel width.
          WWidth += iV_GetCharWidth(String[si]);

          // If width ok then add this character to the current word.
          if (WWidth <= Width)
          {
            FWord[i] = String[si];
            i++;
            si++;
          }
        }
      }

      // Don't forget the space.
      if (String[si] == ' ')
      {
        WWidth += iV_GetCharWidth(' ');
        if (WWidth <= Width)
        {
          FWord[i] = ' ';
          i++;
          si++;
          GotSpace = true;
        }
      }

      // If we've passed a space and the word goes past the width then rewind
      // to that space and finish this line.
      if (GotSpace)
      {
        if ((WWidth >= Width))
        {
          if (FWord[i - 1] == ' ')
            FWord[i] = 0;
          else
          {
            si = osi;
            break;
          }
        }
      }

      // Terminate the word.
      FWord[i] = 0;

      // And add it to the output string.
      strcat(FString, FWord);
    }

    // Remove trailing spaces, usefull when doing centre justify.
    if (FFlags & FTEXTF_SKIP_TRAILING_SPACES)
    {
      for (int t = strlen(FString) - 1; t >= 0; t--)
      {
        if (FString[t] != ' ')
          break;
        FString[t] = 0;
      }
    }

    int TWidth = iV_GetTextWidth(FString);

    // Do justify.
    switch (Justify)
    {
      case FTEXT_CENTRE:
        jx = x + (Width - TWidth) / 2;
        break;

      case FTEXT_RIGHTJUSTIFY:

        jx = x + Width - TWidth;
        break;

      case FTEXT_LEFTJUSTIFY:
        jx = x;
        break;

      case FTEXT_LEFTJUSTIFYAPPEND:
        jx = LastX;
        jy = LastY;
        Justify = FTEXT_LEFTJUSTIFY;
        break;
    }

    // draw the text.
    // This is an indirect routine
    if (Indirect_pie_DrawText)
      Indirect_pie_DrawText(FString, jx, jy);

    /* callback type for resload display callback*/
    // remember where we were..
    LastX = jx + TWidth;
    LastY = jy;
    LastTWidth = TWidth;

    if (ExtentsMode == EXTENTS_USELASTX)
    {
      if (RecordExtents == EXTENTS_START)
      {
        // 
        ExtentsStartY = y + iV_GetTextAboveBase();
        ExtentsEndY = jy - iV_GetTextLineSize() + iV_GetTextBelowBase();

        RecordExtents = EXTENTS_END;
        ExtentsStartX = jx;
        ExtentsEndX = LastX;
      }
      else
      {
        if (jx < ExtentsStartX)
          ExtentsStartX = jx;

        if (LastX > ExtentsEndX)
          ExtentsEndX = LastX;
      }
    }

    // and move down a line.
    jy += iV_GetTextLineSize();
  }

  if (RecordExtents == EXTENTS_START)
  {
    RecordExtents = EXTENTS_END;

    ExtentsStartY = y + iV_GetTextAboveBase();
    ExtentsEndY = jy - iV_GetTextLineSize() + iV_GetTextBelowBase();

    if (ExtentsMode == EXTENTS_USEMAXWIDTH)
    {
      ExtentsStartX = x;	// Was jx, but this broke the console centre justified text background.
      //			ExtentsEndX = jx + TWidth;
      ExtentsEndX = x + Width;
    }
    else
    {
      if (jx < ExtentsStartX)
        ExtentsStartX = jx;
      if (LastX > ExtentsEndX)
        ExtentsEndX = LastX;
    }
  }
  else if (RecordExtents == EXTENTS_END)
  {
    ExtentsEndY = jy - iV_GetTextLineSize() + iV_GetTextBelowBase();

    if (ExtentsMode == EXTENTS_USEMAXWIDTH)
      ExtentsEndX = x + Width;
  }

  return jy;
}

static uint32 OldTextColourIndex = PIE_TEXT_WHITE;

void pie_DrawText(const char* string, uint32_t x, uint32_t y)
{
  IVIS_FONT* Font = &iVFonts[ActiveFontID];

  /* Colour selection */
  pie_BeginTextRender(Font->FontColourIndex);

  while (*string != 0)
  {
    int Index = *string;

    // Toggle colour mode? (swaps the active colour with the saved one)
    if (Index == ASCII_COLOURMODE)
    {
      uint32 prev = TextColourIndex;
      TextColourIndex = OldTextColourIndex;
      OldTextColourIndex = prev;
    }
    else if (Index == ASCII_SPACE)
    {
      x += Font->FontSpaceSize;
    }
    else
    {
      uint16_t ImageID = Font->AsciiTable[Index];
      pie_TextRender(Font->FontFile, ImageID, x, y);

      x += iV_GetImageWidth(Font->FontFile, ImageID) + 1;
    }

    // Don't use this any more, If the text needs to wrap then use
    // pie_DrawFormattedText() defined above.
    /* New bit to make text wrap */
    if (x > (pie_GetVideoBufferWidth() - Font->FontSpaceSize))
    {
      /* Drop it to the next line if we hit screen edge */
      x = 0;
      y += iV_GetTextLineSize();
    }
    string++;
  }
}


void pie_DrawText270(const char* String, int XPos, int YPos)
{
  int Index;
  uint16_t ImageID;
  IVIS_FONT* Font = &iVFonts[ActiveFontID];

    YPos += iV_GetImageWidth(Font->FontFile, Font->AsciiTable[33]) + 1;

  pie_BeginTextRender(Font->FontColourIndex);

  while (*String != 0)
  {
    Index = *String;

    if (Index != ASCII_SPACE)
    {
      ImageID = Font->AsciiTable[Index];
      pie_TextRender270(Font->FontFile, ImageID, XPos, YPos);

      YPos -= (iV_GetImageWidth(Font->FontFile, ImageID) + 1);
    }
    else
      YPos -= (Font->FontSpaceSize);
    String++;
  }
}


void pie_BeginTextRender(uint32 colour)
{
  TextColourIndex = colour;
  pie_SetBlendMode(BlendMode::Opaque);
  pie_SetBilinear(false);
}

void pie_TextRender(IMAGEFILE* ImageFile, uint16_t ID, int x, int y)
{
  if (Renderer::GetRenderMode() == Renderer::RenderMode::DX12)
  {
    // Glyphs are sub-images of the font's texture page; draw through the
    // facade modulated by the current text colour.
    Renderer::DrawImage(ImageFile, ID, x, y, TextColourIndex);
    return;
  }

  pie_SetColour(TextColourIndex);
  pie_SetColourKeyedBlack(true);
  pie_DrawImageFileID(ImageFile, ID, x, y);
}

void pie_TextRender270(IMAGEFILE* ImageFile, uint16_t ImageID, int x, int y)
{
  if (Renderer::GetRenderMode() == Renderer::RenderMode::DX12)
  {
    // 270-rotated text is drawn upright for now; rotation is a refinement.
    const uint32 colour = (TextColourIndex == PIE_TEXT_WHITE) ? (PIE_TEXT_WHITE & 0x80ffffff) : TextColourIndex;
    Renderer::DrawImage(ImageFile, ImageID, x, y, colour);
    return;
  }

  PIEIMAGE pieImage;
  PIERECT dest;
  PIESTYLE rendStyle;

  IMAGEDEF* Image = &(ImageFile->ImageDefs[ImageID]);
  if (TextColourIndex == PIE_TEXT_WHITE)
  {
    pie_SetColour(PIE_TEXT_WHITE & 0x80ffffff);//special case semi transparent for rotated text
    pie_SetBlendMode(BlendMode::Alpha);
  }
  else
    pie_SetColour(TextColourIndex);
  pie_SetColourKeyedBlack(true);
  pieImage.texPage = ImageFile->TPageIDs[Image->TPageID];
  pieImage.tu = Image->Tu;
  pieImage.tv = Image->Tv;
  pieImage.tw = Image->Width;
  pieImage.th = Image->Height;
  dest.x = x + Image->YOffset;
  dest.y = y + Image->XOffset - Image->Width;
  dest.w = Image->Width;
  dest.h = Image->Height;
  pie_DrawImage270(&pieImage, &dest, &rendStyle);
}
