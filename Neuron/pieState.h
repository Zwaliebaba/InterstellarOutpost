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

extern SDWORD pieStateCount;

/*
 *	New Simplified API (preferred for new code)
 */

// Set blend mode directly (replaces pie_SetRendMode for simple cases)
extern void pie_SetBlendMode(BlendMode mode);
extern BlendMode pie_GetBlendMode(void);

// Invalidate the cached translucency state so the next pie_SetBlendMode /
// pie_SetTranslucencyMode re-issues blend / alpha-test to the device. Used
// when another path (the modern PipelineState API) has written those render
// states directly, leaving this cache stale.
extern void pie_DirtyTranslucencyCache(void);

/*
 *	Legacy API (kept for backward compatibility)
 */

extern void pie_SetDefaultStates();//Sets all states
extern void pie_SetDepthBufferStatus(DEPTH_MODE depthMode);
extern void pie_SetGammaValue(float val);
extern void pie_SetDirectDrawDeviceName(char* pDDDeviceName);
extern char* pie_GetDirectDrawDeviceName(void);
extern void pie_SetDirect3DDeviceName(const char* pD3DDeviceName);
extern char* pie_GetDirect3DDeviceName(void);
//renderer capability
extern void pie_SetTranslucent(BOOL val);
extern BOOL pie_Translucent(void);
extern void pie_SetAdditive(BOOL val);
extern BOOL pie_Additive(void);
extern void pie_SetFogCap(FOG_CAP val);
extern FOG_CAP pie_GetFogCap(void);
extern void pie_SetTexCap(TEX_CAP val);
extern TEX_CAP pie_GetTexCap(void);
//fog available
extern void pie_EnableFog(BOOL val);
extern BOOL pie_GetFogEnabled(void);
//fog currently on
extern void pie_SetFogStatus(BOOL val);
extern BOOL pie_GetFogStatus(void);
extern void pie_SetFogColour(UDWORD colour);
extern UDWORD pie_GetFogColour(void);
//render states
extern void pie_SetTexturePage(SDWORD num);
extern SDWORD pie_GetTexturePage(void);
extern void pie_SetBilinear(BOOL bilinearOn);
extern BOOL pie_GetBilinear(void);

// DEPRECATED: Use pie_SetBlendMode() instead
// Kept for backward compatibility only
extern void pie_SetColourKeyedBlack(BOOL keyingOn);
extern void pie_SetRendMode(REND_MODE rendMode);

extern void pie_SetColour(UDWORD val);
extern UDWORD pie_GetColour(void);
//mouse states
extern void pie_DrawMouse(int x, int y);
extern void pie_SetMouse(IMAGEFILE* ImageFile, UWORD ImageID);
extern UDWORD pie_GetMouseID(void);
extern BOOL pie_SwirlyBoxes(void);
extern void pie_SetSwirlyBoxes(BOOL val);
extern BOOL pie_WaveBlit(void);
extern void pie_SetWaveBlit(BOOL val);
void pie_ResetStates(void);//Sets all states
