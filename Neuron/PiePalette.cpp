#include "pch.h"
#include "Screen.h"
#include "piePalette.h"
#include "pieState.h"

#define RED_CHROMATICITY	1
#define GREEN_CHROMATICITY	1
#define BLUE_CHROMATICITY	1

uint8 pal_GetNearestColour(uint8 r, uint8 g, uint8 b);
void pie_SetColourDefines(void);

iColour* psGamePal = nullptr;
int bPaletteInitialized = FALSE;
uint8 colours[16];
UWORD palette16Bit[PALETTE_SIZE];	//16 bit version of the present palette

BOOL pal_Make16BitPalette(void)
{
  /* DX9: Use 565 RGB format for 16-bit palette */
  BYTE rp = 11, rc = 5, gp = 5, gc = 6, bp = 0, bc = 5;

  iColour* psPal = pie_GetGamePal();
  if (psPal == nullptr)
    return FALSE;

  UWORD alpha = 0;

  for (UDWORD i = 0; i < PALETTE_SIZE; i++)
  {
    //alpha = 0 when i = 0
    UWORD red = psPal[i].r;
    UWORD green = psPal[i].g;
    UWORD blue = psPal[i].b;

    red >>= (8 - rc);
    green >>= (8 - gc);
    blue >>= (8 - bc);

    red <<= rp;
    green <<= gp;
    blue <<= bp;

    palette16Bit[i] = red + green + blue;
    alpha = 0xff;//alpha = 0xff when i > 0
  }
  return (TRUE);
}

//*************************************************************************
//*** add a new palette
//*
//* params	pal = pointer to palette to add
//*
//* returns slot number of added palette or -1 if error
//*
//******

BOOL pal_AddNewPalette(iColour* pal)
{
  bPaletteInitialized = TRUE;
  if (psGamePal == nullptr)
  {
    psGamePal = static_cast<iColour*>(MALLOC(PALETTE_SIZE * sizeof(iColour)));
    if (psGamePal == nullptr)
    {
      Fatal("pal_AddNewPalette - Out of memory");
      return FALSE;
    }
  }
  iColour* p = psGamePal;

  for (int i = 0; i < PALETTE_SIZE; i++)
  {
    p[i].r = pal[i].r;
    p[i].g = pal[i].g;
    p[i].b = pal[i].b;
  }

  pie_SetColourDefines();
  pal_Make16BitPalette();
  return 0;
}

//*************************************************************************
//***
//*
//******

//*************************************************************************
//*** calculate primary colours for current palette (store in COL_ ..
//*
//* on exit	_iVCOLS[0..15] contain colour values matched
//*			COL_.. below access _iVCOLS[0..15]
//******

void pie_SetColourDefines(void)
{
  COL_BLACK = pal_GetNearestColour(1, 1, 1);
  COL_RED = pal_GetNearestColour(128, 0, 0);
  COL_GREEN = pal_GetNearestColour(0, 128, 0);
  COL_BLUE = pal_GetNearestColour(0, 0, 128);
  COL_CYAN = pal_GetNearestColour(0, 128, 128);
  COL_MAGENTA = pal_GetNearestColour(128, 0, 128);
  COL_BROWN = pal_GetNearestColour(128, 64, 0);
  COL_DARKGREY = pal_GetNearestColour(32, 32, 32);
  COL_GREY = pal_GetNearestColour(128, 128, 128);
  COL_LIGHTRED = pal_GetNearestColour(255, 0, 0);
  COL_LIGHTGREEN = pal_GetNearestColour(0, 255, 0);
  COL_LIGHTBLUE = pal_GetNearestColour(0, 0, 255);
  COL_LIGHTCYAN = pal_GetNearestColour(0, 255, 255);
  COL_LIGHTMAGENTA = pal_GetNearestColour(255, 0, 255);
  COL_YELLOW = pal_GetNearestColour(255, 255, 0);
  COL_WHITE = pal_GetNearestColour(255, 255, 255);
}

//*************************************************************************
//*** init palette (sets default palette and calc primary colours)
//*
//* on exit	psCurrentPalette = pointer to default palette (palette 0)
//******

void pal_Init(void) {}

void pal_ShutDown(void)
{
  if (bPaletteInitialized)
  {
    bPaletteInitialized = FALSE;
    FREE(psGamePal);
  }
}

uint8 pal_GetNearestColour(uint8 r, uint8 g, uint8 b)
{
  int32 distance_r, distance_g, distance_b, squared_distance;
  int32 best_colour;

  ASSERT_TEXT(bPaletteInitialized,"pal_GetNearestColour, palette not initialised.");

  int32 best_squared_distance = 0x10000;

  for (int c = 0; c < PALETTE_SIZE; c++)
  {
#if(0)
		distance_r = r - (int32) ((float) psGamePal[c].r * RED_CHROMATICITY);
		distance_g = g - (int32) ((float) psGamePal[c].g * GREEN_CHROMATICITY);
		distance_b = b - (int32) ((float) psGamePal[c].b * BLUE_CHROMATICITY);
#else
    distance_r = r - psGamePal[c].r;
    distance_g = g - psGamePal[c].g;
    distance_b = b - psGamePal[c].b;
#endif

    squared_distance = distance_r * distance_r + distance_g * distance_g + distance_b * distance_b;

    if (squared_distance < best_squared_distance)
    {
      best_squared_distance = squared_distance;
      best_colour = c;
    }
  }
  if (best_colour == 0)
    best_colour = 1;
  return static_cast<uint8>(best_colour);
}


iColour* pie_GetGamePal(void)
{
  ASSERT_TEXT(bPaletteInitialized,"pie_GetGamePal, palette not initialised");
  return psGamePal;
}
