#include "pch.h"
#include "Pieclip.h"
#include "Screen.h"
#include "d3dmode.h"
#include "pieBlitFunc.h"
#include "pieFunc.h"
#include "Transform.h"
#include "pieMode.h"
#include "pieState.h"
#include "rendmode.h"
#include "Renderer.h"
#include "tex.h"

static SDWORD d3dActive = 0;

BOOL pie_Initialize(SDWORD mode)
{
  pie_InitMaths();
  pie_TexInit();
  Transform::Initialize();

  _TEX_INDEX = 0;

  //mode specific initialisation
  rendSurface.usr = mode;

  if (_mode_D3D())
  {
    pie_SetDefaultStates();
  }
  return TRUE;
}

void pie_ShutDown(void)
{
  _close_D3D();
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
  // The game world is authored against a 640-wide base resolution, so the
  // scale factor is simply the width expressed as a percentage of 640.
  // 640 -> 100, 800 -> 125, 1024 -> 160, 1280 -> 200, 1920 -> 300, etc.
  return pie_GetVideoBufferWidth() * 100 / 640;
}
