#include "pch.h"
#include "IntImage.h"
#include "BitImage.h"
#include "ivisdef.h"
#include "vid.h"
#include "Renderer.h"      // New unified API
#include "pieBlitFunc.h"

#define TRANSRECT

static bool EnableLocks = true;
static int32_t LockRefs = 0;

IMAGEFILE *IntImages;

// Form frame definitions.
IMAGEFRAME FrameNormal = {0, 0, 0, 0, IMAGE_FRAME_C0, IMAGE_FRAME_C1, IMAGE_FRAME_C3, IMAGE_FRAME_C2, IMAGE_FRAME_HT, FR_SOLID, IMAGE_FRAME_VR, FR_SOLID, IMAGE_FRAME_HB, FR_SOLID, IMAGE_FRAME_VL, FR_SOLID, {{FR_FRAME, 0, 1, 0, -1, 0xFF006600u}, {FR_IGNORE, 0, 0, 0, 0, 0}, {FR_IGNORE, 0, 0, 0, 0, 0}, {FR_IGNORE, 0, 0, 0, 0, 0}, {FR_IGNORE, 0, 0, 0, 0, 0}},};

IMAGEFRAME FrameRadar = {0, 0, 0, 0, IMAGE_FRAME_C0, IMAGE_FRAME_C1, IMAGE_FRAME_C3, IMAGE_FRAME_C2, IMAGE_FRAME_HT, FR_SOLID, IMAGE_FRAME_VR, FR_SOLID, IMAGE_FRAME_HB, FR_SOLID, IMAGE_FRAME_VL, FR_SOLID, {{FR_IGNORE, 0, 0, 0, 0, 0}, {FR_IGNORE, 0, 0, 0, 0, 0}, {FR_IGNORE, 0, 0, 0, 0, 0}, {FR_IGNORE, 0, 0, 0, 0, 0}, {FR_IGNORE, 0, 0, 0, 0, 0}},};

// Tab definitions, defines graphics to use for major and minor tabs.
TABDEF StandardTab = {IMAGE_TAB1,// Major tab normal.
                      IMAGE_TAB1DOWN,// Major tab clicked.
                      IMAGE_TABHILIGHT,// Major tab hilighted by mouse.
                      IMAGE_TABSELECTED,// Major tab currently selected.

                      IMAGE_TAB1,// Minor tab tab Normal.
                      IMAGE_TAB1DOWN,// Minor tab clicked.
                      IMAGE_TABHILIGHT,// Minor tab hilighted by mouse.
                      IMAGE_TABSELECTED,// Minor tab currently selected.
};
TABDEF SystemTab = {IMAGE_DES_WEAPONS, IMAGE_DES_WEAPONSDOWN, IMAGE_DES_EXTRAHI, IMAGE_DES_WEAPONSDOWN,

                    /*IMAGE_TAB1,
                    IMAGE_TAB1DOWN,
                    IMAGE_TABHILIGHT,
                    IMAGE_TABSELECTED,*/
                    IMAGE_SIDETAB, IMAGE_SIDETABDOWN, IMAGE_SIDETABHI, IMAGE_SIDETABSEL,};

TABDEF SmallTab = {IMAGE_TAB1_SM,// Major tab normal.
                   IMAGE_TAB1DOWN_SM,// Major tab clicked.
                   IMAGE_TABHILIGHT_SM,// Major tab hilighted by mouse.
                   IMAGE_TAB1SELECTED_SM,// Major tab currently selected.

                   IMAGE_TAB1_SM,// Minor tab tab Normal.
                   IMAGE_TAB1DOWN_SM,// Minor tab clicked.
                   IMAGE_TABHILIGHT_SM,// Minor tab hilighted by mouse.
                   IMAGE_TAB1SELECTED_SM,// Minor tab currently selected.
};

// Read bitmaps used by the interface.
//
bool imageInitBitmaps(void)
{
  IntImages = static_cast<IMAGEFILE *>(resGetData("IMG", "intfac.img"));
  return true;
}

void imageDeleteBitmaps(void) {}

void DrawEnableLocks(bool Enable) { EnableLocks = Enable; }

void DrawBegin(void) { if (EnableLocks) LockRefs++; }

void DrawEnd(void)
{
  if (EnableLocks)
  {
    LockRefs--;

    ASSERT_TEXT(LockRefs >= 0, "Inbalanced DrawEnd()");
  }
}

void RenderWindowFrame(IMAGEFRAME *Frame, uint32_t x, uint32_t y, uint32_t Width, uint32_t Height) { RenderWindow(Frame, x, y, Width, Height,false); }

void RenderOpaqueWindow(IMAGEFRAME *Frame, uint32_t x, uint32_t y, uint32_t Width, uint32_t Height) { RenderWindow(Frame, x, y, Width, Height,true); }

// Render a window frame.
//
void RenderWindow(IMAGEFRAME *Frame, uint32_t x, uint32_t y, uint32_t Width, uint32_t Height, bool Opaque)
{
  int16_t WTopRight = 0;
  int16_t WTopLeft = 0;
  int16_t WBottomRight = 0;
  int16_t WBottomLeft = 0;
  int16_t HTopRight = 0;
  int16_t HTopLeft = 0;
  int16_t HBottomRight = 0;
  int16_t HBottomLeft = 0;
  bool Masked = false;

  x += Frame->OffsetX0;
  y += Frame->OffsetY0;
  Width -= Frame->OffsetX1 + Frame->OffsetX0;
  Height -= Frame->OffsetY1 + Frame->OffsetY0;

  for (uint16_t RectI = 0; RectI < 5; RectI++)
  {
    FRAMERECT *Rect = &Frame->FRect[RectI];

    switch (Rect->Type)
    {
      case FR_FRAME:
        if (Opaque == false)
        {
          if (Masked == false)
          {
            Width &= 0xfffc;// Software transboxfill needs to be a multiple of 4 pixels.
            Masked = true;
          }

          iV_TransBoxFill(x + Rect->TLXOffset, y + Rect->TLYOffset, x + Width + Rect->BRXOffset, y + Height + Rect->BRYOffset);
        }
        else { Renderer::DrawFilledBoxIndex(x + Rect->TLXOffset, y + Rect->TLYOffset, x + Width + Rect->BRXOffset, y + Height + Rect->BRYOffset, Rect->ColourIndex); }
        break;

      case FR_LEFT:
        if (Opaque == false)
        {
          if (Masked == false)
          {
            Width &= 0xfffc;// Software transboxfill needs to be a multiple of 4 pixels.
            Masked = true;
          }
          iV_TransBoxFill(x + Rect->TLXOffset, y + Rect->TLYOffset, x + Rect->BRXOffset, y + Height + Rect->BRYOffset);
        }
        else
          iV_BoxFill(x + Rect->TLXOffset, y + Rect->TLYOffset, x + Rect->BRXOffset, y + Height + Rect->BRYOffset, Rect->ColourIndex);
        break;

      case FR_RIGHT:
        if (Opaque == false)
        {
          if (Masked == false)
          {
            Width &= 0xfffc;// Software transboxfill needs to be a multiple of 4 pixels.
            Masked = true;
          }
          iV_TransBoxFill(x + Width + Rect->TLXOffset, y + Rect->TLYOffset, x + Width + Rect->BRXOffset, y + Height + Rect->BRYOffset);
        }
        else { iV_BoxFill(x + Width + Rect->TLXOffset, y + Rect->TLYOffset, x + Width + Rect->BRXOffset, y + Height + Rect->BRYOffset, Rect->ColourIndex); }
        break;

      case FR_TOP:
        if (Opaque == false)
        {
          if (Masked == false)
          {
            Width &= 0xfffc;// Software transboxfill needs to be a multiple of 4 pixels.
            Masked = true;
          }
          iV_TransBoxFill(x + Rect->TLXOffset, y + Rect->TLYOffset, x + Width + Rect->BRXOffset, y + Rect->BRYOffset);
        }
        else
          iV_BoxFill(x + Rect->TLXOffset, y + Rect->TLYOffset, x + Width + Rect->BRXOffset, y + Rect->BRYOffset, Rect->ColourIndex);
        break;

      case FR_BOTTOM:
        if (Opaque == false)
        {
          if (Masked == false)
          {
            Width &= 0xfffc;// Software transboxfill needs to be a multiple of 4 pixels.
            Masked = true;
          }
          iV_TransBoxFill(x + Rect->TLXOffset, y + Height + Rect->TLYOffset, x + Width + Rect->BRXOffset, y + Height + Rect->BRYOffset);
        }
        else { iV_BoxFill(x + Rect->TLXOffset, y + Height + Rect->TLYOffset, x + Width + Rect->BRXOffset, y + Height + Rect->BRYOffset, Rect->ColourIndex); }
        break;
    }
  }

  DrawBegin();

  if (Frame->TopLeft >= 0)
  {
    WTopLeft = static_cast<int16_t>(iV_GetImageWidth(IntImages, Frame->TopLeft));
    HTopLeft = static_cast<int16_t>(iV_GetImageHeight(IntImages, Frame->TopLeft));
    iV_DrawTransImage(IntImages, Frame->TopLeft, x, y);
  }

  if (Frame->TopRight >= 0)
  {
    WTopRight = static_cast<int16_t>(iV_GetImageWidth(IntImages, Frame->TopRight));
    HTopRight = static_cast<int16_t>(iV_GetImageHeight(IntImages, Frame->TopRight));
    iV_DrawTransImage(IntImages, Frame->TopRight, x + Width - WTopRight, y);
  }

  if (Frame->BottomRight >= 0)
  {
    WBottomRight = static_cast<int16_t>(iV_GetImageWidth(IntImages, Frame->BottomRight));
    HBottomRight = static_cast<int16_t>(iV_GetImageHeight(IntImages, Frame->BottomRight));
    iV_DrawTransImage(IntImages, Frame->BottomRight, x + Width - WBottomRight, y + Height - HBottomRight);
  }

  if (Frame->BottomLeft >= 0)
  {
    WBottomLeft = static_cast<int16_t>(iV_GetImageWidth(IntImages, Frame->BottomLeft));
    HBottomLeft = static_cast<int16_t>(iV_GetImageHeight(IntImages, Frame->BottomLeft));
    iV_DrawTransImage(IntImages, Frame->BottomLeft, x, y + Height - HBottomLeft);
  }

  if (Frame->TopEdge >= 0)
  {
    if (Frame->TopType == FR_SOLID) { iV_DrawImageRect(IntImages, Frame->TopEdge, x + iV_GetImageWidth(IntImages, Frame->TopLeft), y, 0, 0, Width - WTopLeft - WTopRight, iV_GetImageHeight(IntImages, Frame->TopEdge)); }
    else { iV_DrawTransImageRect(IntImages, Frame->TopEdge, x + iV_GetImageWidth(IntImages, Frame->TopLeft), y, 0, 0, Width - WTopLeft - WTopRight, iV_GetImageHeight(IntImages, Frame->TopEdge)); }
  }

  if (Frame->BottomEdge >= 0)
  {
    if (Frame->BottomType == FR_SOLID) { iV_DrawImageRect(IntImages, Frame->BottomEdge, x + WBottomLeft, y + Height - iV_GetImageHeight(IntImages, Frame->BottomEdge), 0, 0, Width - WBottomLeft - WBottomRight, iV_GetImageHeight(IntImages, Frame->BottomEdge)); }
    else { iV_DrawTransImageRect(IntImages, Frame->BottomEdge, x + WBottomLeft, y + Height - iV_GetImageHeight(IntImages, Frame->BottomEdge), 0, 0, Width - WBottomLeft - WBottomRight, iV_GetImageHeight(IntImages, Frame->BottomEdge)); }
  }

  if (Frame->LeftEdge >= 0)
  {
    if (Frame->LeftType == FR_SOLID) { iV_DrawImageRect(IntImages, Frame->LeftEdge, x, y + HTopLeft, 0, 0, iV_GetImageWidth(IntImages, Frame->LeftEdge), Height - HTopLeft - HBottomLeft); }
    else { iV_DrawTransImageRect(IntImages, Frame->LeftEdge, x, y + HTopLeft, 0, 0, iV_GetImageWidth(IntImages, Frame->LeftEdge), Height - HTopLeft - HBottomLeft); }
  }

  if (Frame->RightEdge >= 0)
  {
    if (Frame->RightType == FR_SOLID) { iV_DrawImageRect(IntImages, Frame->RightEdge, x + Width - iV_GetImageWidth(IntImages, Frame->RightEdge), y + HTopRight, 0, 0, iV_GetImageWidth(IntImages, Frame->RightEdge), Height - HTopRight - HBottomRight); }
    else { iV_DrawTransImageRect(IntImages, Frame->RightEdge, x + Width - iV_GetImageWidth(IntImages, Frame->RightEdge), y + HTopRight, 0, 0, iV_GetImageWidth(IntImages, Frame->RightEdge), Height - HTopRight - HBottomRight); }
  }

  DrawEnd();
}
