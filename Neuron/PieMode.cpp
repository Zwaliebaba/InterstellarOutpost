#include "pch.h"
#include "Pieclip.h"
#include "Screen.h"
#include "d3dmode.h"
#include "pieBlitFunc.h"
#include "pieFunc.h"
#include "pieMatrix.h"
#include "pieMode.h"
#include "piePalette.h"
#include "pieState.h"
#include "rendmode.h"
#include "tex.h"

static SDWORD d3dActive = 0;

BOOL pie_Initialize(SDWORD mode)
{
  pie_InitMaths();
  pie_TexInit();
  pie_MatInit();

  _TEX_INDEX = 0;

  //mode specific initialisation
  pie_SetRenderEngine(ENGINE_D3D);
  rendSurface.usr = mode;

  if (_mode_D3D_HAL())
  {
    pie_SetDefaultStates();
    pal_Init();
  }
  else
  {
    iV_ShutDown();
    DBERROR(("Initialize videomode failed"));
  }
  return TRUE;
}

void pie_ShutDown(void)
{
  _close_D3D();
  pie_SetRenderEngine(ENGINE_UNDEFINED);
}

void pie_ScreenFlip(CLEAR_MODE clearMode)
{
  pie_D3DRenderForFlip();

  switch (clearMode)
  {
    case CLEAR_OFF:
    case CLEAR_OFF_AND_NO_BUFFER_DOWNLOAD:
      screenFlip(FALSE);
      break;
    case CLEAR_FOG:
      if (pie_GetFogEnabled())
        screen_SetFogColour(pie_GetFogColour());
      else
        screen_SetFogColour(0);
      screenFlip(TRUE);
      break;
    case CLEAR_BLACK: default:
      screen_SetFogColour(0);
      screenFlip(TRUE);
      break;
  }
}

void pie_GlobalRenderBegin()
{
  if (d3dActive == 0)
  {
    d3dActive = 1;
    _renderBegin_D3D();
  }
}

void pie_GlobalRenderEnd()
{
  if (d3dActive != 0)
  {
    d3dActive = 0;
    _renderEnd_D3D();
  }
}

UDWORD pie_GetResScalingFactor()
{
  //n.b. resolution width implies resolution height...!
  switch (pie_GetVideoBufferWidth())
  {
    case 640:
      return 100;		// game runs in 640, so scale factor is 100 (normal)
    case 800:
      return 125;
    case 960:
      return 150;
    case 1024:
      return 160;
    case 1152:
      return 180;
    case 1280:
      return 200;
    default:
      Fatal("Unsupported resolution");
  }
}
