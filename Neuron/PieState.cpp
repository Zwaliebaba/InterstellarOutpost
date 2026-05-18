#include "pch.h"
#include "pieState.h"
#include "piedef.h"
#include "Renderer.h"

/*
 *	Global Variables
 */

int32_t pieStateCount = 0;

/*
 *	Local Definitions
 */

struct RENDER_STATE
{
  FOG_CAP fogCap;
  bool fogEnabled;
  int32_t texPage;
  bool bilinearOn;
  TRANSLUCENCY_MODE transMode;
  uint32_t colour;
};

/*
 *	Local Variables
 */

RENDER_STATE rendStates;

/*
 *	Source
 */

void pie_SetDefaultStates(void)//Sets all states
{
  //fog off
  rendStates.fogEnabled = false;// capability gate stays in PIE
  Renderer::SetFogEnabled(false);
  Renderer::SetFogColor(0x00000000);

  // Set initial texture page to -1 (none) so that first set (usually 0) is applied
  rendStates.texPage = -1;

  //bilinear filtering
  rendStates.bilinearOn = false;//to force reset to true
  pie_SetBilinear(true);
}

//***************************************************************************
//
// pie_SetCaps(BOOL val);
//
// HIGHEST LEVEL enable/disable modes
//
//***************************************************************************

void pie_SetFogCap(FOG_CAP val) { rendStates.fogCap = val; }

FOG_CAP pie_GetFogCap(void) { return rendStates.fogCap; }

//***************************************************************************
//
// pie_EnableFog(BOOL val)
//
// Global enable/disable fog to allow fog to be turned of ingame 
//
//***************************************************************************

void pie_EnableFog(bool val)
{
  if (rendStates.fogCap == FOG_CAP_NO)
    val = false;
  if (rendStates.fogEnabled != val)
  {
    rendStates.fogEnabled = val;
    if (val == true)
      //			Renderer::SetFogColor(0x0078684f);//(nicks colour + 404040)/2
      Renderer::SetFogColor(0x00B08f5f);//nicks colour
    else
      Renderer::SetFogColor(0x00000000);//clear background to black
  }
}

bool pie_GetFogEnabled(void) { return rendStates.fogEnabled; }

void pie_SetTexturePage(int32_t num)
{
  if (num != rendStates.texPage)
  {
    rendStates.texPage = num;
  }
}

int32_t pie_GetTexturePage(void)
{
  return rendStates.texPage;
}


void pie_SetBilinear(bool bilinearOn)
{
  if (bilinearOn != rendStates.bilinearOn)
  {
    rendStates.bilinearOn = bilinearOn;
    pieStateCount++;
  }
}

bool pie_GetBilinear(void)
{
  return rendStates.bilinearOn;
}

// set the constant colour used in text and flat render modes

void pie_SetColour(uint32_t colour)
{
  if (colour != rendStates.colour)
  {
    rendStates.colour = colour;
    pieStateCount++;
  }
}

// get the constant colour used in text and flat render modes

uint32_t pie_GetColour(void) { return rendStates.colour; }

//=============================================================================
// Blend Mode API
//=============================================================================

static TRANSLUCENCY_MODE BlendModeToTransMode(BlendMode mode)
{
  switch (mode)
  {
    case BlendMode::Alpha:    return TRANS_ALPHA;
    case BlendMode::Additive: return TRANS_ADDITIVE;
    case BlendMode::Filter:   return TRANS_FILTER;
    case BlendMode::Opaque:
    default:                  return TRANS_DECAL;
  }
}

void pie_SetBlendMode(BlendMode mode)
{
  TRANSLUCENCY_MODE transMode = BlendModeToTransMode(mode);
  if (transMode != rendStates.transMode)
  {
    rendStates.transMode = transMode;
    pieStateCount++;
  }
}

BlendMode pie_GetBlendMode(void)
{
  switch (rendStates.transMode)
  {
    case TRANS_ALPHA:    return BlendMode::Alpha;
    case TRANS_ADDITIVE: return BlendMode::Additive;
    case TRANS_FILTER:   return BlendMode::Filter;
    case TRANS_DECAL:
    case TRANS_DECAL_FOG:
    default:             return BlendMode::Opaque;
  }
}

void pie_DirtyTranslucencyCache(void)
{
  // Force the next pie_SetBlendMode to re-issue the
  // device state even if the logical mode looks unchanged.
  rendStates.transMode = TRANS_UNKNOWN;
}
