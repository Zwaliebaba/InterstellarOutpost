#pragma once

#include "piedef.h"
#include "RenderTypes.h"

//=============================================================================
// Legacy REND_MODE - kept for backward compatibility
// New code should use BlendMode directly
//=============================================================================
using REND_MODE = enum REND_MODE
{
  REND_GOURAUD_TEX,     // BlendMode::Opaque + texture
  REND_ALPHA_TEX,       // BlendMode::Alpha + texture
  REND_ADDITIVE_TEX,    // BlendMode::Additive + texture
  REND_TEXT,            // BlendMode::Opaque + constant color
  REND_ALPHA_TEXT,      // BlendMode::Alpha + constant color
  REND_FLAT,            // BlendMode::Opaque, no texture
  REND_ALPHA_FLAT,      // BlendMode::Alpha, no texture
  REND_ALPHA_ITERATED,  // BlendMode::Additive, iterated alpha
  REND_FILTER_FLAT,     // (deprecated) - use BlendMode::Alpha
  REND_FILTER_ITERATED  // (deprecated) - use BlendMode::Alpha
};

using DEPTH_MODE = enum DEPTH_MODE
{
  DEPTH_UNKNOWN = -1,
  DEPTH_CMP_LEQ_WRT_ON,
  DEPTH_CMP_ALWAYS_WRT_ON,
  DEPTH_CMP_LEQ_WRT_OFF,
  DEPTH_CMP_ALWAYS_WRT_OFF
};

// Legacy translucency modes - mapped to BlendMode internally
enum TRANSLUCENCY_MODE
{
  TRANS_UNKNOWN = -1,
  TRANS_DECAL,          // BlendMode::Opaque
  TRANS_DECAL_FOG,      // BlendMode::Opaque (with fog)
  TRANS_FILTER,         // BlendMode::Alpha (deprecated filter effect)
  TRANS_ALPHA,          // BlendMode::Alpha
  TRANS_ADDITIVE        // BlendMode::Additive
};

using FOG_CAP = enum FOG_CAP
{
  FOG_CAP_NO,
  FOG_CAP_GREY,
  FOG_CAP_COLOURED,
  FOG_CAP_UNDEFINED
};

using TEX_CAP = enum TEX_CAP
{
  TEX_CAP_2M,
  TEX_CAP_8BIT,
  TEX_CAP_FULL,
  TEX_CAP_UNDEFINED
};

#define RADAR_TEXPAGE_D3D 31

/*
 *	Global Variables
 */

extern int32_t pieStateCount;

/*
 *	New Simplified API (preferred for new code)
 */

// Set blend mode directly (replaces pie_SetRendMode for simple cases)
void pie_SetBlendMode(BlendMode mode);
BlendMode pie_GetBlendMode(void);

// Invalidate the cached translucency state so the next pie_SetBlendMode /
// pie_SetTranslucencyMode re-issues blend / alpha-test to the device. Used
// when another path (the modern PipelineState API) has written those render
// states directly, leaving this cache stale.
void pie_DirtyTranslucencyCache(void);

/*
 *	Legacy API (kept for backward compatibility)
 */

void pie_SetDefaultStates();//Sets all states
void pie_SetDepthBufferStatus(DEPTH_MODE depthMode);
void pie_SetGammaValue(float val);
void pie_SetDirectDrawDeviceName(char* pDDDeviceName);
char* pie_GetDirectDrawDeviceName(void);
void pie_SetDirect3DDeviceName(const char* pD3DDeviceName);
char* pie_GetDirect3DDeviceName(void);
//renderer capability
void pie_SetTranslucent(bool val);
bool pie_Translucent(void);
void pie_SetAdditive(bool val);
bool pie_Additive(void);
void pie_SetFogCap(FOG_CAP val);
FOG_CAP pie_GetFogCap(void);
void pie_SetTexCap(TEX_CAP val);
TEX_CAP pie_GetTexCap(void);
//fog available
void pie_EnableFog(bool val);
bool pie_GetFogEnabled(void);
//fog currently on
void pie_SetFogStatus(bool val);
bool pie_GetFogStatus(void);
void pie_SetFogColour(uint32_t colour);
uint32_t pie_GetFogColour(void);
//render states
void pie_SetTexturePage(int32_t num);
int32_t pie_GetTexturePage(void);
void pie_SetBilinear(bool bilinearOn);
bool pie_GetBilinear(void);

// DEPRECATED: Use pie_SetBlendMode() instead
// Kept for backward compatibility only
void pie_SetColourKeyedBlack(bool keyingOn);
void pie_SetRendMode(REND_MODE rendMode);

void pie_SetColour(uint32_t val);
uint32_t pie_GetColour(void);
//mouse states
void pie_DrawMouse(int x, int y);
void pie_SetMouse(IMAGEFILE* ImageFile, uint16_t ImageID);
uint32_t pie_GetMouseID(void);
bool pie_SwirlyBoxes(void);
void pie_SetSwirlyBoxes(bool val);
bool pie_WaveBlit(void);
void pie_SetWaveBlit(bool val);
void pie_ResetStates(void);//Sets all states
