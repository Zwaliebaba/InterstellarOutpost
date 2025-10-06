#include "pch.h"
#include "TextDraw.h"
#include <algorithm>
#include <ddraw.h>
#include "BitImage.h"
#include "ivisdef.h"
#include "ivispatch.h"
#include "pieBlitFunc.h"
#include "piePalette.h"
#include "pieState.h"
#include "pieclip.h"

extern void pie_DrawTextNew(unsigned char* string, int x, int y);
extern SDWORD DisplayXFactor;

#ifndef PIETOOL	// if we are in the pie tool then don't compile any of this

#define MAX_IVIS_FONTS	8

using IVIS_FONT = struct
{
  IMAGEFILE* FontFile;	// The image data that contains the font.
  int FontAbove;			// Max pixels above the base line.
  int FontBelow;			// Max pixels below the base line.
  int FontLineSize;		// Pixel spacing used for new lines.
  int FontSpaceSize;		// Pixel spacing used for spaces.
  SWORD FontColourIndex;	// The colour index to use.
  UWORD* AsciiTable;
};

/*
 *	Local Variables
 */

static SWORD TextColourIndex;
static int NumFonts;
static int ActiveFontID;
static IVIS_FONT iVFonts[MAX_IVIS_FONTS];

void pie_BeginTextRender(SWORD ColourIndex);
void pie_TextRender(IMAGEFILE* ImageFile, UWORD ID, int x, int y);
void pie_TextRender270(IMAGEFILE* ImageFile, UWORD ImageID, int x, int y);//prototype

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
int iV_CreateFontIndirect(IMAGEFILE* ImageFile, UWORD* AsciiTable, int SpaceSize)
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
  for (UWORD c = 0; c < 256; c++)
  {
    UWORD Index = AsciiTable[c];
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
        UWORD ImageID = Font->AsciiTable[Index];
        MaxX += iV_GetImageWidth(Font->FontFile, ImageID) + 1;
      }
      else
        MaxX += Font->FontSpaceSize;
    }
    String++;
  }

  return MaxX;
}

BOOL iV_GetTextDetails(char Char, UWORD* Width, UWORD* Height, SWORD* YOffset, uint8_t* U, uint8_t* V, UWORD* TpageID)
{
  IVIS_FONT* Font = &iVFonts[ActiveFontID];

  int Index = Char;

  if (Index != ASCII_COLOURMODE)
  {
    if (Index != ASCII_SPACE)
    {
      UWORD ImageID = Font->AsciiTable[Index];

#ifdef _WIN32
      *Width = iV_GetImageWidth(Font->FontFile, ImageID);
      *Height = iV_GetImageHeight(Font->FontFile, ImageID);
      *YOffset = iV_GetImageYOffset(Font->FontFile, ImageID);
#else
      {
        IMAGEDEF* Image;
        Image = &(Font->FontFile->ImageDefs[ImageID]);
        *Width = Image->Width;
        *Height = Image->Height;
        *YOffset = Image->YOffset;
        *U = Image->Tu;
        *V = Image->Tv;
        *TpageID = Image->TPageID;
      }
#endif
      return TRUE;
    }
    *Width = Font->FontSpaceSize;
    *Height = 0;
    *YOffset = 0;
    return TRUE;
  }
  *Width = 0;
  *Height = 0;
  *YOffset = 0;

  return TRUE;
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
      UWORD ImageID = Font->AsciiTable[Index];

#ifdef _WIN32
      Width = iV_GetImageWidth(Font->FontFile, ImageID) + 1;
#else
      Width = iV_GetImageWidth(Font->FontFile, ImageID) + 2;
#endif
    }
    else
    {
#ifdef _WIN32
      Width = Font->FontSpaceSize;
#else
      Width = PSXToWidth(Font->FontSpaceSize);
#endif
    }
  }

  return Width;
}

void iV_SetTextColour(SWORD Index)
{
  IVIS_FONT* Font = &iVFonts[ActiveFontID];
  Font->FontColourIndex = Index;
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
static UDWORD FFlags = FTEXTF_SKIP_TRAILING_SPACES | FTEXTF_INSERT_SPACE_ON_APPEND;
static int RecordExtents = EXTENTS_NONE;
static int ExtentsStartX;
static int ExtentsStartY;
static int ExtentsEndX;
static int ExtentsEndY;

void pie_SetFormattedTextFlags(UDWORD Flags) { FFlags = Flags; }

UDWORD pie_GetFormattedTextFlags(void) { return FFlags; }

static RENDERTEXT_CALLBACK Indirect_pie_DrawText = pie_DrawText;

void SetIndirectDrawTextCallback(const RENDERTEXT_CALLBACK routine) { Indirect_pie_DrawText = routine; }

RENDERTEXT_CALLBACK GetIndirectDrawTextCallback(void) { return Indirect_pie_DrawText; }

#define EXTENTS_USEMAXWIDTH (0)
#define EXTENTS_USELASTX (1)
//uint8_t ExtentsMode=EXTENTS_USEMAXWIDTH;

uint8_t ExtentsMode = EXTENTS_USEMAXWIDTH;

void SetExtentsMode_USELAST(void) { ExtentsMode = EXTENTS_USELASTX; }

void SetExtentsMode_USEMAX(void) { ExtentsMode = EXTENTS_USEMAXWIDTH; }

UDWORD pie_DrawFormattedText(const char* String, UDWORD x, UDWORD y, UDWORD Width, UDWORD Justify, BOOL DrawBack)
{
  int Len = strlen(String);
  int jx = x;		// Default to left justify.
  int jy = y;
  int WWidth;
  BOOL AddLeadingSpace;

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
        AddLeadingSpace = TRUE;
    }
    else
    {
      WWidth = 0;
      AddLeadingSpace = FALSE;
    }

    BOOL GotSpace = FALSE;
    BOOL NewLine = FALSE;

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
          GotSpace = TRUE;
          AddLeadingSpace = FALSE;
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
          GotSpace = TRUE;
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

static SWORD OldTextColourIndex = -1;

void pie_DrawText(const char* string, UDWORD x, UDWORD y)
{
  IVIS_FONT* Font = &iVFonts[ActiveFontID];

  /* Colour selection */
  pie_BeginTextRender(Font->FontColourIndex);

  while (*string != 0)
  {
    int Index = *string;

    // Toggle colour mode?
    if (Index == ASCII_COLOURMODE)
    {
      if (TextColourIndex >= 0)
      {
        OldTextColourIndex = TextColourIndex;
        TextColourIndex = -1;
      }
      else
      {
        if (OldTextColourIndex >= 0)
          TextColourIndex = OldTextColourIndex;
      }
    }
    else if (Index == ASCII_SPACE)
    {
#ifdef _WIN32
      x += Font->FontSpaceSize;
#else
      x += PSXToWidth(Font->FontSpaceSize);

#endif
    }
    else
    {
      UWORD ImageID = Font->AsciiTable[Index];
      pie_TextRender(Font->FontFile, ImageID, x, y);

#ifdef _WIN32
      x += iV_GetImageWidth(Font->FontFile, ImageID) + 1;
#else
      x += iV_GetImageWidth(Font->FontFile, ImageID) + 2;
#endif
    }

    // Don't use this any more, If the text needs to wrap then use
    // pie_DrawFormattedText() defined above.
#ifdef _WIN32
    /* New bit to make text wrap */
    if (x > (pie_GetVideoBufferWidth() - Font->FontSpaceSize))
    {
      /* Drop it to the next line if we hit screen edge */
      x = 0;
      y += iV_GetTextLineSize();
    }
#endif
    string++;
  }
}

void pie_RenderCharToSurface(UDWORD* lpSurface, SDWORD pitch, IMAGEFILE* ImageFile, UWORD ID, int x, int y, UWORD colour)
{
  ASSERT(ID < ImageFile->Header.NumImages);
  IMAGEDEF* Image = &ImageFile->ImageDefs[ID];

  UDWORD Modulus = ImageFile->TexturePages[Image->TPageID].width;
  iBitmap* bmp = ImageFile->TexturePages[Image->TPageID].bmp;

  bmp += static_cast<UDWORD>(Image->Tu) + static_cast<UDWORD>(Image->Tv) * Modulus;

  x = x + Image->XOffset;
  y = y + Image->YOffset;
  int w = Image->Width;
  int h = Image->Height;
  int ow = Modulus;

  //word pitch
  pitch /= 2;

  UWORD* bp = (UWORD*)lpSurface + x + y * pitch;

  int lineb_w = pitch - w;
  for (int i = 0; i < h; i++)
  {
    for (int j = 0; j < w; j++)
    {
      /*
      if(*bmp++)
      {
        *bp = colour;
      }
      */
      if (*bmp)
        *bp = palette16Bit[*bmp];
      bmp++;
      bp++;
      //			bp++;
    }
    bmp += (ow - w);
    bp += lineb_w;
    //		bp += lineb_w;
  }
}

void pie_DrawTextToSurface(LPDIRECTDRAWSURFACE4 lpDDSF, char* String, int XPos, int YPos)
{
  IVIS_FONT* Font = &iVFonts[ActiveFontID];
  DDSURFACEDESC2 DD_sd;

  //	pie_BeginTextRender(Font->FontColourIndex);
  // We lock the surface before blitting video to it.
  DD_sd.dwSize = sizeof(DD_sd);
  if (lpDDSF->GetSurfaceDesc(&DD_sd) != DD_OK)
  {
    DBERROR(("Sequence player text GetSurfaceDesc failed:"));
    return;
  }

  HRESULT hRes = lpDDSF->Lock(nullptr, &DD_sd,DDLOCK_WAIT, nullptr);
  if (hRes != DD_OK)
  {
    DBERROR(("Sequence player text draw buffer lock failed:({})", hRes));
    return;
  }

  if (DD_sd.ddpfPixelFormat.dwRGBBitCount != 16)
  {
    // We can unlock the suurface now as we have finished with it, 
    // until the next decode is required
    lpDDSF->Unlock(nullptr);
    return;
  }

  auto lpSurface = static_cast<UDWORD*>(DD_sd.lpSurface);

  while (*String != 0)
  {
    int Index = *String;
    if (Index != ASCII_SPACE)
    {
      UWORD ImageID = Font->AsciiTable[Index];
      pie_RenderCharToSurface(lpSurface, DD_sd.lPitch, Font->FontFile, ImageID, XPos, YPos, 0xffff);
      XPos += iV_GetImageWidth(Font->FontFile, ImageID) + 1;
    }
    else
      XPos += Font->FontSpaceSize;

    String++;
  }
  // We can unlock the suurface now as we have finished with it, 
  // until the next decode is required
  lpDDSF->Unlock(nullptr);
}
#endif

#if defined(_WIN32) || defined(ROTATEDTEXT)

void pie_DrawText270(const char* String, int XPos, int YPos)
{
  int Index;
  UWORD ImageID;
  IVIS_FONT* Font = &iVFonts[ActiveFontID];

#ifdef _WIN32
  if (pie_Hardware())
#endif
    YPos += iV_GetImageWidth(Font->FontFile, Font->AsciiTable[33]) + 1;

  pie_BeginTextRender(Font->FontColourIndex);

  while (*String != 0)
  {
    Index = *String;

    if (Index != ASCII_SPACE)
    {
      ImageID = Font->AsciiTable[Index];
      pie_TextRender270(Font->FontFile, ImageID, XPos, YPos);

#ifdef _WIN32
      YPos -= (iV_GetImageWidth(Font->FontFile, ImageID) + 1);
#else
      YPos -= (iV_GetImageWidth(Font->FontFile, ImageID) + 2);
#endif
    }
    else
      YPos -= (Font->FontSpaceSize);
    String++;
  }
}

#endif

void pie_BeginTextRender(SWORD ColourIndex)
{
  TextColourIndex = ColourIndex;
  pie_SetRendMode(REND_TEXT);
  pie_SetBilinear(FALSE);
}

void pie_TextRender(IMAGEFILE* ImageFile, UWORD ID, int x, int y)
{
  UDWORD Alpha = MAX_UB_LIGHT;

  if ((TextColourIndex == PIE_TEXT_WHITE) || (TextColourIndex == 255))
  {
    pie_SetColour(MAX_LIGHT);
    pie_SetColourKeyedBlack(TRUE);
    pie_DrawImageFileID(ImageFile, ID, x, y);
  }
  else
  {
    if (TextColourIndex == PIE_TEXT_WHITE)
      pie_SetColour(PIE_TEXT_WHITE_COLOUR);
    else if (TextColourIndex == PIE_TEXT_LIGHTBLUE)
      pie_SetColour(PIE_TEXT_LIGHTBLUE_COLOUR);
    else if (TextColourIndex == PIE_TEXT_DARKBLUE)
      pie_SetColour(PIE_TEXT_DARKBLUE_COLOUR);
    else
    {
      iColour* psPalette = pie_GetGamePal();
      UDWORD Red = psPalette[TextColourIndex].r;
      UDWORD Green = psPalette[TextColourIndex].g;
      UDWORD Blue = psPalette[TextColourIndex].b;
      pie_SetColour(((Alpha << 24) | (Red << 16) | (Green << 8) | Blue));
    }
    pie_SetColourKeyedBlack(TRUE);
    pie_DrawImageFileID(ImageFile, ID, x, y);
  }
}

void pie_TextRender270(IMAGEFILE* ImageFile, UWORD ImageID, int x, int y)
{
  UDWORD Alpha = MAX_UB_LIGHT;
  PIEIMAGE pieImage;
  PIERECT dest;
  PIESTYLE rendStyle;

  IMAGEDEF* Image = &(ImageFile->ImageDefs[ImageID]);
  //not coloured yet
  if (TextColourIndex == PIE_TEXT_WHITE)
  {
    pie_SetColour(PIE_TEXT_WHITE_COLOUR & 0x80ffffff);//special case semi transparent for rotated text
    pie_SetRendMode(REND_ALPHA_TEXT);
  }
  else if (TextColourIndex == PIE_TEXT_LIGHTBLUE)
    pie_SetColour(PIE_TEXT_LIGHTBLUE_COLOUR);
  else if (TextColourIndex == PIE_TEXT_DARKBLUE)
    pie_SetColour(PIE_TEXT_DARKBLUE_COLOUR);
  else
  {
    iColour* psPalette = pie_GetGamePal();
    UDWORD Red = psPalette[TextColourIndex].r;
    UDWORD Green = psPalette[TextColourIndex].g;
    UDWORD Blue = psPalette[TextColourIndex].b;
    pie_SetColour(((Alpha << 24) | (Red << 16) | (Green << 8) | Blue));
  }
  pie_SetColourKeyedBlack(TRUE);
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
