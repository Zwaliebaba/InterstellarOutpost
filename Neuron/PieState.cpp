#include "pch.h"
#include "pieState.h"
#include "d3dRender.h"
#include "dx6TexMan.h"
#include "piedef.h"
#include "Renderer.h"

/*
 *	Global Variables
 */

SDWORD pieStateCount = 0;
BOOL bSwirls = FALSE;
BOOL bWave = FALSE;

/*
 *	Local Definitions
 */

enum COLOUR_MODE
{
  COLOUR_UNKNOWN = -1,
  COLOUR_FLAT_CONSTANT,
  COLOUR_FLAT_ITERATED,
  COLOUR_TEX_ITERATED,
  COLOUR_TEX_CONSTANT
};

enum TEX_MODE
{
  TEX_UNKNOWN = -1,
  TEX_LOCAL,
  TEX_NONE
};

enum ALPHA_MODE
{
  ALPHA_UNKNOWN = -1,
  ALPHA_ITERATED,
  ALPHA_CONSTANT
};

struct RENDER_STATE
{
  DEPTH_MODE depthBuffer;
  BOOL translucent;
  BOOL additive;
  FOG_CAP fogCap;
  BOOL fogEnabled;
  BOOL fog;
  UDWORD fogColour;
  TEX_CAP texCap;
  SDWORD texPage;
  REND_MODE rendMode;
  BOOL bilinearOn;
  BOOL keyingOn;
  COLOUR_MODE colourCombine;
  TEX_MODE texCombine;
  ALPHA_MODE alphaCombine;
  TRANSLUCENCY_MODE transMode;
  UDWORD colour;
  char DDrawDriverName[256];
  char D3DDriverName[256];
};

/*
 *	Local Variables
 */

RENDER_STATE rendStates;

/*
 *	Local ProtoTypes
 */

static void pie_SetColourCombine(COLOUR_MODE colCombMode);
static void pie_SetTexCombine(TEX_MODE texCombMode);
static void pie_SetAlphaCombine(ALPHA_MODE alphaCombMode);
static void pie_SetTranslucencyMode(TRANSLUCENCY_MODE transMode);

/*
 *	Source
 */

void pie_SetDefaultStates(void)//Sets all states
{
  //fog off
  rendStates.fogEnabled = FALSE;// enable fog before renderer
  rendStates.fog = FALSE;//to force reset to false
  pie_SetFogStatus(FALSE);
  pie_SetFogColour(0x00000000);//nicks colour

  //depth Buffer on
  rendStates.depthBuffer = DEPTH_CMP_LEQ_WRT_ON;//to force reset to true
  pie_SetDepthBufferStatus(DEPTH_CMP_LEQ_WRT_ON);

  // Set initial texture page to -1 (none) so that first set (usually 0) is applied
  rendStates.texPage = -1;

  //set render mode
  pie_SetTranslucent(TRUE);
  pie_SetAdditive(TRUE);

  //basic gouraud textured rendering
  rendStates.texCombine = TEX_NONE;//to force reset to GOURAUD_TEX
  pie_SetTexCombine(TEX_LOCAL);
  rendStates.colourCombine = COLOUR_FLAT_CONSTANT;//to force reset to GOURAUD_TEX
  pie_SetColourCombine(COLOUR_TEX_ITERATED);
  rendStates.alphaCombine = ALPHA_ITERATED;//to force reset to GOURAUD_TEX
  pie_SetAlphaCombine(ALPHA_CONSTANT);
  rendStates.transMode = TRANS_ALPHA;//to force reset to DECAL
  pie_SetTranslucencyMode(TRANS_DECAL);

  //chroma keying on black
  rendStates.keyingOn = FALSE;//to force reset to true
  pie_SetColourKeyedBlack(TRUE);

  //bilinear filtering
  rendStates.bilinearOn = FALSE;//to force reset to true
  pie_SetBilinear(TRUE);
}

void pie_ResetStates(void)//Sets all states
{
  SDWORD temp;

  //		pie_SetFogColour(0x00B08f5f);//nicks colour
  rendStates.fog = !rendStates.fog;//to force reset
  pie_SetFogStatus(!rendStates.fog);

  //depth Buffer on
  temp = rendStates.depthBuffer;
  rendStates.depthBuffer = DEPTH_UNKNOWN;//to force reset
  pie_SetDepthBufferStatus(static_cast<DEPTH_MODE>(temp));

  //basic gouraud textured rendering
  temp = rendStates.texCombine;
  rendStates.texCombine = TEX_UNKNOWN;//to force reset
  pie_SetTexCombine(static_cast<TEX_MODE>(temp));

  temp = rendStates.colourCombine;
  rendStates.colourCombine = COLOUR_UNKNOWN;//to force reset
  pie_SetColourCombine(static_cast<COLOUR_MODE>(temp));

  temp = rendStates.alphaCombine;
  rendStates.alphaCombine = ALPHA_UNKNOWN;//to force reset
  pie_SetAlphaCombine(static_cast<ALPHA_MODE>(temp));

  temp = rendStates.transMode;
  rendStates.transMode = TRANS_UNKNOWN;//to force reset
  pie_SetTranslucencyMode(static_cast<TRANSLUCENCY_MODE>(temp));

  //chroma keying on black
  temp = rendStates.keyingOn;
  rendStates.keyingOn = -1;//to force reset
  pie_SetColourKeyedBlack(temp);

  //bilinear filtering
  temp = rendStates.bilinearOn;
  rendStates.bilinearOn = -1;//to force reset
  pie_SetBilinear(temp);
}

void pie_SetDirectDrawDeviceName(char* pDDDeviceName)
{
  ASSERT_TEXT(strlen(pDDDeviceName) < 255,"DirectDraw device string exceeds max string length.");
  if (strlen(pDDDeviceName) >= 255)
    pDDDeviceName[255] = 0;
  strcpy(rendStates.DDrawDriverName, pDDDeviceName);
}

char* pie_GetDirectDrawDeviceName(void) { return rendStates.DDrawDriverName; }

void pie_SetDirect3DDeviceName(const char* pD3DDeviceName)
{
  ASSERT_TEXT(strlen(pD3DDeviceName) < 255,"Direct3D device string exceeds max string length.");
  strncpy_s(rendStates.D3DDriverName, pD3DDeviceName, 255);
}

char* pie_GetDirect3DDeviceName(void) { return rendStates.D3DDriverName; }

void pie_SetDepthBufferStatus(DEPTH_MODE depthMode)
{
  if (rendStates.depthBuffer != depthMode)
  {
    rendStates.depthBuffer = depthMode;
      switch (depthMode)
      {
        case DEPTH_CMP_LEQ_WRT_ON:
          D3DSetDepthCompare(D3DCMP_LESSEQUAL);
          D3DSetDepthWrite(TRUE);
          break;
        case DEPTH_CMP_ALWAYS_WRT_ON:
          D3DSetDepthCompare(D3DCMP_ALWAYS);
          D3DSetDepthWrite(TRUE);
          break;
        case DEPTH_CMP_LEQ_WRT_OFF:
          D3DSetDepthCompare(D3DCMP_LESSEQUAL);
          D3DSetDepthWrite(FALSE);
          break;
        case DEPTH_CMP_ALWAYS_WRT_OFF:
          D3DSetDepthCompare(D3DCMP_ALWAYS);
          D3DSetDepthWrite(FALSE);
          break;
      }
  }
}

//***************************************************************************
//
// pie_SetTranslucent(BOOL val);
//
// Global enable/disable Translucent effects 
//
//***************************************************************************

void pie_SetTranslucent(BOOL val) { rendStates.translucent = val; }

BOOL pie_Translucent(void) { return rendStates.translucent; }

//***************************************************************************
//
// pie_SetAdditive(BOOL val);
//
// Global enable/disable Additive effects 
//
//***************************************************************************

void pie_SetAdditive(BOOL val) { rendStates.additive = val; }

BOOL pie_Additive(void) { return rendStates.additive; }

//***************************************************************************
//
// pie_SetCaps(BOOL val);
//
// HIGHEST LEVEL enable/disable modes 
//
//***************************************************************************

void pie_SetFogCap(FOG_CAP val) { rendStates.fogCap = val; }

FOG_CAP pie_GetFogCap(void) { return rendStates.fogCap; }

void pie_SetTexCap(TEX_CAP val) { rendStates.texCap = val; }

TEX_CAP pie_GetTexCap(void) { return rendStates.texCap; }

//***************************************************************************
//
// pie_EnableFog(BOOL val)
//
// Global enable/disable fog to allow fog to be turned of ingame 
//
//***************************************************************************

void pie_EnableFog(BOOL val)
{
  if (rendStates.fogCap == FOG_CAP_NO)
    val = FALSE;
  if (rendStates.fogEnabled != val)
  {
    rendStates.fogEnabled = val;
    if (val == TRUE)
      //			pie_SetFogColour(0x0078684f);//(nicks colour + 404040)/2
      pie_SetFogColour(0x00B08f5f);//nicks colour
    else
      pie_SetFogColour(0x00000000);//clear background to black
  }
}

BOOL pie_GetFogEnabled(void) { return rendStates.fogEnabled; }

//***************************************************************************
//
// pie_SetFogStatus(BOOL val)
//
// Toggle fog on and off for rendering objects inside or outside the 3D world
//
//***************************************************************************

void pie_SetFogStatus(BOOL val)
{
  if (rendStates.fogEnabled)
  {
    //fog enabled so toggle if required 
    if (rendStates.fog != val)
      rendStates.fog = val;
  }
  else
  {
    //fog disabled so turn it off if not off already 
    if (rendStates.fog != FALSE)
      rendStates.fog = FALSE;
  }

  // Keep hardware fog state in sync with the legacy fog status cache.
  Renderer::SetFogEnabled(rendStates.fog);
}

BOOL pie_GetFogStatus(void) { return rendStates.fog; }

void pie_SyncFogStatusFromRenderer(BOOL val)
{
  if (rendStates.fogEnabled)
    rendStates.fog = val;
  else
    rendStates.fog = FALSE;
}

void pie_SetFogColour(UDWORD colour)
{
  UDWORD grey;
  if (rendStates.fogCap == FOG_CAP_GREY)
  {
    grey = colour & 0xff;
    colour >>= 8;
    grey += (colour & 0xff);
    colour >>= 8;
    grey += (colour & 0xff);
    grey /= 3;
    grey &= 0xff;//check only
    colour = grey + (grey << 8) + (grey << 16);
    rendStates.fogColour = colour;
  }
  else if (rendStates.fogCap == FOG_CAP_NO)
    rendStates.fogColour = 0;
  else
    rendStates.fogColour = colour;

  // Push fog colour changes to the active backend so fixed-function fog uses the same value.
  Renderer::SetFogColor(rendStates.fogColour);
}

UDWORD pie_GetFogColour(void) { return rendStates.fogColour; }

void pie_SyncFogColourFromRenderer(UDWORD colour)
{
  rendStates.fogColour = colour;
}

void pie_SetTexturePage(SDWORD num)
{
  if (num != rendStates.texPage)
  {
    rendStates.texPage = num;
    if (num < 0)
    {
        dtm_SetTexturePage(-1);
    }
    else
    {
        dtm_SetTexturePage(num);
    }
  }
}

SDWORD pie_GetTexturePage(void)
{
  return rendStates.texPage;
}

void pie_SetRendMode(REND_MODE rendMode)
{
  if (rendMode != rendStates.rendMode)
  {
    rendStates.rendMode = rendMode;
    switch (rendMode)
    {
      case REND_GOURAUD_TEX:
        pie_SetColourCombine(COLOUR_TEX_ITERATED);
        pie_SetTexCombine(TEX_LOCAL);
        pie_SetAlphaCombine(ALPHA_CONSTANT);
        pie_SetTranslucencyMode(TRANS_DECAL);
        break;
      case REND_ALPHA_TEX:
        pie_SetColourCombine(COLOUR_TEX_ITERATED);
        pie_SetTexCombine(TEX_LOCAL);
        pie_SetAlphaCombine(ALPHA_ITERATED);
        pie_SetTranslucencyMode(TRANS_ALPHA);
        break;
      case REND_ADDITIVE_TEX:
        pie_SetColourCombine(COLOUR_TEX_ITERATED);
        pie_SetTexCombine(TEX_LOCAL);
        pie_SetAlphaCombine(ALPHA_ITERATED);
        pie_SetTranslucencyMode(TRANS_ADDITIVE);
        break;
      case REND_TEXT:
        pie_SetColourCombine(COLOUR_TEX_CONSTANT);
        pie_SetTexCombine(TEX_LOCAL);
        pie_SetAlphaCombine(ALPHA_CONSTANT);
        pie_SetTranslucencyMode(TRANS_DECAL);
        break;
      case REND_ALPHA_TEXT:
        pie_SetColourCombine(COLOUR_TEX_CONSTANT);
        pie_SetTexCombine(TEX_LOCAL);
        pie_SetAlphaCombine(ALPHA_CONSTANT);
        pie_SetTranslucencyMode(TRANS_ALPHA);
        break;
      case REND_ALPHA_FLAT:
        pie_SetColourCombine(COLOUR_FLAT_CONSTANT);
        pie_SetTexCombine(TEX_LOCAL);
        pie_SetAlphaCombine(ALPHA_CONSTANT);
        pie_SetTranslucencyMode(TRANS_ALPHA);
        break;
      case REND_ALPHA_ITERATED:
        pie_SetColourCombine(COLOUR_FLAT_ITERATED);
        pie_SetTexCombine(TEX_LOCAL);
        pie_SetAlphaCombine(ALPHA_ITERATED);
        pie_SetTranslucencyMode(TRANS_ADDITIVE);
        break;
      case REND_FILTER_FLAT:
        pie_SetColourCombine(COLOUR_FLAT_CONSTANT);
        pie_SetTexCombine(TEX_LOCAL);
        pie_SetAlphaCombine(ALPHA_CONSTANT);
        pie_SetTranslucencyMode(TRANS_FILTER);
        break;
      case REND_FILTER_ITERATED:
        pie_SetColourCombine(COLOUR_FLAT_CONSTANT);
        pie_SetTexCombine(TEX_LOCAL);
        pie_SetAlphaCombine(ALPHA_ITERATED);
        pie_SetTranslucencyMode(TRANS_ALPHA);
        break;
      case REND_FLAT:
        pie_SetColourCombine(COLOUR_FLAT_CONSTANT);
        pie_SetTexCombine(TEX_LOCAL);
        pie_SetAlphaCombine(ALPHA_CONSTANT);
        pie_SetTranslucencyMode(TRANS_DECAL);
      default:
        break;
    }
  }
}

/*
BOOL pie_GetTranslucent(void)
{
	if (rendStates.transMode == TRANS_DECAL)
	{
		return FALSE;
	}
	return TRUE;

}
*/

void pie_SetColourKeyedBlack(BOOL keyingOn)
{
  if (keyingOn != rendStates.keyingOn)
  {
    rendStates.keyingOn = keyingOn;
    pieStateCount++;
      D3DSetColourKeying(keyingOn);
  }
}

void pie_SetBilinear(BOOL bilinearOn)
{
  if (bilinearOn != rendStates.bilinearOn)
  {
    rendStates.bilinearOn = bilinearOn;
    pieStateCount++;
      dx6_SetBilinear(bilinearOn);
  }
}

BOOL pie_GetBilinear(void)
{
  return rendStates.bilinearOn;
}

static void pie_SetColourCombine(COLOUR_MODE colCombMode)
{

  if (colCombMode != rendStates.colourCombine)
  {
    rendStates.colourCombine = colCombMode;
    pieStateCount++;
      switch (colCombMode)
      {
        case COLOUR_TEX_CONSTANT:
          break;
        case COLOUR_FLAT_CONSTANT:
        case COLOUR_FLAT_ITERATED:
          pie_SetTexturePage(-1);
          break;
        case COLOUR_TEX_ITERATED: default:
          break;
      }
  }
}

static void pie_SetTexCombine(TEX_MODE texCombMode)
{
  if (texCombMode != rendStates.texCombine)
  {
    rendStates.texCombine = texCombMode;
    pieStateCount++;
    switch (texCombMode)
    {
      case TEX_LOCAL:
      case TEX_NONE: default:
        break;
    }
  }
}

static void pie_SetAlphaCombine(ALPHA_MODE alphaCombMode)
{
  if (alphaCombMode != rendStates.alphaCombine)
  {
    rendStates.alphaCombine = alphaCombMode;
    pieStateCount++;
  }
}

static void pie_SetTranslucencyMode(TRANSLUCENCY_MODE transMode)
{
  if (transMode != rendStates.transMode)
  {
    rendStates.transMode = transMode;
    pieStateCount++;
    D3DSetTranslucencyMode(transMode);
    rendStates.transMode = transMode;
  }
}

// set the constant colour used in text and flat render modes

void pie_SetColour(UDWORD colour)
{
  if (colour != rendStates.colour)
  {
    rendStates.colour = colour;
    pieStateCount++;
  }
}

// get the constant colour used in text and flat render modes

UDWORD pie_GetColour(void) { return rendStates.colour; }

void pie_SetGammaValue(float val) { pieStateCount++; }

void pie_DrawMouse(SDWORD x, SDWORD y)
{
}

UWORD presentMouseID;

void pie_SetMouse(IMAGEFILE* psImageFile, UWORD ImageID)
{
  presentMouseID = ImageID;
}

UDWORD pie_GetMouseID(void) { return (presentMouseID); }

BOOL pie_SwirlyBoxes(void) { return (bSwirls); }

void pie_SetSwirlyBoxes(BOOL val) { bSwirls = val; }

BOOL pie_WaveBlit(void) { return (bWave); }

void pie_SetWaveBlit(BOOL val) { bWave = val; }

//=============================================================================
// New Simplified Blend Mode API
//=============================================================================

static BlendMode g_currentBlendMode = BlendMode::Opaque;

void pie_SetBlendMode(BlendMode mode)
{
  if (g_currentBlendMode != mode)
  {
    g_currentBlendMode = mode;
    pieStateCount++;
    
    // Map to legacy translucency mode for D3D9
    TRANSLUCENCY_MODE transMode;
    switch (mode)
    {
      case BlendMode::Alpha:
        transMode = TRANS_ALPHA;
        break;
      case BlendMode::Additive:
        transMode = TRANS_ADDITIVE;
        break;
      case BlendMode::Filter:
        transMode = TRANS_FILTER;
        break;
      case BlendMode::Opaque:
      default:
        transMode = TRANS_DECAL;
        break;
    }
    
    D3DSetTranslucencyMode(transMode);
    rendStates.transMode = transMode;
  }
}

BlendMode pie_GetBlendMode(void)
{
  return g_currentBlendMode;
}
