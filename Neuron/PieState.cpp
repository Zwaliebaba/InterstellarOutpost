#include "pch.h"
#include "pieState.h"
#include "d3dRender.h"
#include "dx6TexMan.h"
#include "piedef.h"
#include "Renderer.h"
#include "DX9Backend.h"

/*
 *	Global Variables
 */

int32_t pieStateCount = 0;
bool bSwirls = false;
bool bWave = false;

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
  bool translucent;
  bool additive;
  FOG_CAP fogCap;
  bool fogEnabled;
  TEX_CAP texCap;
  int32_t texPage;
  REND_MODE rendMode;
  bool bilinearOn;
  bool keyingOn;
  COLOUR_MODE colourCombine;
  TEX_MODE texCombine;
  ALPHA_MODE alphaCombine;
  TRANSLUCENCY_MODE transMode;
  uint32_t colour;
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
  rendStates.fogEnabled = false;// capability gate stays in PIE
  pie_SetFogStatus(false);
  pie_SetFogColour(0x00000000);//nicks colour

  //depth Buffer on
  rendStates.depthBuffer = DEPTH_CMP_LEQ_WRT_ON;//to force reset to true
  pie_SetDepthBufferStatus(DEPTH_CMP_LEQ_WRT_ON);

  // Set initial texture page to -1 (none) so that first set (usually 0) is applied
  rendStates.texPage = -1;

  //set render mode
  pie_SetTranslucent(true);
  pie_SetAdditive(true);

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
  rendStates.keyingOn = false;//to force reset to true
  pie_SetColourKeyedBlack(true);

  //bilinear filtering
  rendStates.bilinearOn = false;//to force reset to true
  pie_SetBilinear(true);
}

void pie_ResetStates(void)//Sets all states
{
  int32_t temp;

  // Re-apply current fog status through the Renderer so the hardware state
  // matches the gameplay-facing capability gate.
  pie_SetFogStatus(rendStates.fogEnabled);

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

    DX9Backend* backend = Renderer::GetDX9Backend();
    if (backend == nullptr)
      return;

    switch (depthMode)
    {
      case DEPTH_CMP_LEQ_WRT_ON:
        backend->SetLegacyDepthState(D3DCMP_LESSEQUAL, true);
        break;
      case DEPTH_CMP_ALWAYS_WRT_ON:
        backend->SetLegacyDepthState(D3DCMP_ALWAYS, true);
        break;
      case DEPTH_CMP_LEQ_WRT_OFF:
        backend->SetLegacyDepthState(D3DCMP_LESSEQUAL, false);
        break;
      case DEPTH_CMP_ALWAYS_WRT_OFF:
        backend->SetLegacyDepthState(D3DCMP_ALWAYS, false);
        break;
      default:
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

void pie_SetTranslucent(bool val) { rendStates.translucent = val; }

bool pie_Translucent(void) { return rendStates.translucent; }

//***************************************************************************
//
// pie_SetAdditive(BOOL val);
//
// Global enable/disable Additive effects 
//
//***************************************************************************

void pie_SetAdditive(bool val) { rendStates.additive = val; }

bool pie_Additive(void) { return rendStates.additive; }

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

void pie_EnableFog(bool val)
{
  if (rendStates.fogCap == FOG_CAP_NO)
    val = false;
  if (rendStates.fogEnabled != val)
  {
    rendStates.fogEnabled = val;
    if (val == true)
      //			pie_SetFogColour(0x0078684f);//(nicks colour + 404040)/2
      pie_SetFogColour(0x00B08f5f);//nicks colour
    else
      pie_SetFogColour(0x00000000);//clear background to black
  }
}

bool pie_GetFogEnabled(void) { return rendStates.fogEnabled; }

//***************************************************************************
//
// pie_SetFogStatus(BOOL val)
//
// Toggle fog on and off for rendering objects inside or outside the 3D world.
// Forwards to Renderer::SetFogEnabled after applying the PIE capability gate.
//
//***************************************************************************

void pie_SetFogStatus(bool val)
{
  if (!rendStates.fogEnabled)
    val = false;
  Renderer::SetFogEnabled(val);
}

bool pie_GetFogStatus(void) { return Renderer::IsFogEnabled(); }

void pie_SetFogColour(uint32_t colour) { Renderer::SetFogColor(colour); }

uint32_t pie_GetFogColour(void) { return Renderer::GetFogColor(); }

void pie_SetTexturePage(int32_t num)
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

int32_t pie_GetTexturePage(void)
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
      default:
        pie_SetColourCombine(COLOUR_TEX_ITERATED);
        pie_SetTexCombine(TEX_LOCAL);
        pie_SetAlphaCombine(ALPHA_CONSTANT);
        pie_SetTranslucencyMode(TRANS_DECAL);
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

void pie_SetColourKeyedBlack(bool keyingOn)
{
  if (keyingOn != rendStates.keyingOn)
  {
    rendStates.keyingOn = keyingOn;
    pieStateCount++;

    DX9Backend* backend = Renderer::GetDX9Backend();
    if (backend != nullptr)
      backend->SetLegacyColorKeying(keyingOn != false, true);

    // SetLegacyColorKeying writes D3DRS_ALPHATESTENABLE directly, which the
    // translucency path also owns. Force that path to re-issue its state.
    pie_DirtyTranslucencyCache();
  }
}

void pie_SetBilinear(bool bilinearOn)
{
  if (bilinearOn != rendStates.bilinearOn)
  {
    rendStates.bilinearOn = bilinearOn;
    pieStateCount++;
      dx6_SetBilinear(bilinearOn);
  }
}

bool pie_GetBilinear(void)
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

void pie_SetGammaValue(float val) { pieStateCount++; }

void pie_DrawMouse(int32_t x, int32_t y)
{
}

uint16_t presentMouseID;

void pie_SetMouse(IMAGEFILE* psImageFile, uint16_t ImageID)
{
  presentMouseID = ImageID;
}

uint32_t pie_GetMouseID(void) { return (presentMouseID); }

bool pie_SwirlyBoxes(void) { return (bSwirls); }

void pie_SetSwirlyBoxes(bool val) { bSwirls = val; }

bool pie_WaveBlit(void) { return (bWave); }

void pie_SetWaveBlit(bool val) { bWave = val; }

//=============================================================================
// New Simplified Blend Mode API
//=============================================================================
//
// pie_SetBlendMode and pie_SetRendMode/pie_SetTranslucencyMode are two
// entry points that ultimately drive the same DX9 blend / alpha-test state
// in D3DSetTranslucencyMode. Use rendStates.transMode as the single source
// of truth so the two paths can't desync (a previously cached
// g_currentBlendMode could early-out and leave alpha-test in the wrong
// state, which made DDS billboards render as opaque quads).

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
    D3DSetTranslucencyMode(transMode);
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
  // Force the next pie_SetBlendMode / pie_SetTranslucencyMode to re-issue the
  // device state even if the logical mode looks unchanged.
  rendStates.transMode = TRANS_UNKNOWN;
}
