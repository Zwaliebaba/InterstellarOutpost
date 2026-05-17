#pragma once

#include "ivisdef.h"

/* DX9 Transformed and Lit Vertex (replaces D3DTLVERTEX) */
struct D3D9TLVERTEX
{
  float x, y, z, rhw;
  D3DCOLOR color;
  D3DCOLOR specular;
  float tu, tv;
};

#define D3D9_FVF_TLVERTEX (D3DFVF_XYZRHW | D3DFVF_DIFFUSE | D3DFVF_SPECULAR | D3DFVF_TEX1)

/*
 *	Global Definitions (CONSTANTS)
 */

//=============================================================================
// Angle System
// Legacy: 65536 units = 360 degrees (kept for backward compatibility)
// Modern: Use radians directly with std::sin/std::cos
//=============================================================================

// Legacy angle constants (65536 = 360�)
#define DEG_360	65536
#define DEG_1	(DEG_360/360)
#define DEG(X)	(DEG_1 * (X))

// Radian constants
constexpr float PI_F = 3.14159265358979323846f;
constexpr float TWO_PI_F = 6.28318530717958647692f;
constexpr float HALF_PI_F = 1.57079632679489661923f;

// Conversion: Legacy angle (65536=360�) <-> Radians
#define ANGLE_TO_RAD(a)    ((static_cast<float>(a) / 65536.0f) * TWO_PI_F)
#define RAD_TO_ANGLE(r)    (static_cast<int32>((r) / TWO_PI_F * 65536.0f))

// Conversion: Degrees (360=360�) <-> Radians
#define DEGREES_TO_RAD(d)  ((d) * (PI_F / 180.0f))
#define RAD_TO_DEGREES(r)  ((r) * (180.0f / PI_F))

// Direct radian trig (for new code - calls std:: functions directly)
#define SIN_RAD(r)    std::sin(r)
#define COS_RAD(r)    std::cos(r)
#define TAN_RAD(r)    std::tan(r)
#define ASIN_RAD(v)   std::asin(v)
#define ACOS_RAD(v)   std::acos(v)
#define ATAN2_RAD(y,x) std::atan2(y, x)

// Depth/projection constants
#define	MAX_Z					(32000.0f)
#define	INV_MAX_Z				(0.00003125f)			//1/32000
#define MIN_STRETCHED_Z			4						// Minimum depth before vertex is rejected (d3dz = rz/4, so rz < 16 is rejected)
#define	LONG_WAY				(1<<15)
#define	LONG_TEST				(1<<14)
#define INTERFACE_DEPTH			(MAX_Z - 1.0f)
#define BUTTON_DEPTH			(2000)

#define TEXTURE_SIZE			(256.0f)
#define INV_TEX_SIZE			(0.00390625f)

#define MAX_FILE_PATH		256
#define pie_MAX_POLY_SIZE	16

//Effects
#define pie_MAX_BRIGHT_LEVEL 255
#define pie_DROID_BRIGHT_LEVEL 192

//Render style flags for all pie draw functions
#define pie_FLAG_MASK			0xffff
#define pie_TRANSLUCENT			0x2
#define pie_ADDITIVE			0x4
#define pie_NO_BILINEAR			0x8
#define pie_HEIGHT_SCALED		0x10
#define pie_RAISE				0x20
#define pie_BUTTON				0x40

#define pie_RAISE_SCALE			256

#define pie_BAND_BLUE			0xc0

#define pie_DRAW_DISC			0x800
#define pie_DRAW_DISC_RED		0x900
#define pie_DRAW_DISC_GREEN		0xa00
#define pie_DRAW_DISC_YELLOW	0xb00
#define pie_DRAW_DISC_BLUE		0xc00

#define pie_GLOW				0x8000
#define pie_GLOW_RED			0x9000
#define pie_GLOW_GREEN			0xa000
#define pie_GLOW_YELLOW			0xb000
#define pie_GLOW_BLUE			0xc000
#define pie_GLOW_STRENGTH		63

#define pie_MAX_POINTS	256
#define pie_MAX_POLYS	256
#define pie_MAX_POLY_VERTS 10

#define pie_FILLRED 16
#define pie_FILLGREEN 16
#define pie_FILLBLUE 128
#define pie_FILLTRANS 128

#define MAX_UB_LIGHT		((uint8_t)255)
#define MIN_UB_LIGHT		((uint8_t)0)
#define MAX_LIGHT 0xffffffff

/*
 *	Global Definitions (MACROS)
 */

#define pie_MIN(a,b)	(((a) < (b)) ? (a) : (b))
#define pie_MAX(a,b)	(((a) > (b)) ? (a) : (b))
#define pie_ABS(a)		(((a) < 0) ? (-(a)) : (a))

#define pie_ADDLIGHT(l,x)						\
(((l)->byte.r > (MAX_UB_LIGHT - (x))) ? ((l)->byte.r = MAX_UB_LIGHT) : ((l)->byte.r +=(x)));		\
(((l)->byte.g > (MAX_UB_LIGHT - (x))) ? ((l)->byte.g = MAX_UB_LIGHT) : ((l)->byte.g +=(x)));		\
(((l)->byte.b > (MAX_UB_LIGHT - (x))) ? ((l)->byte.b = MAX_UB_LIGHT) : ((l)->byte.b +=(x)));

/*
 *	Global Definitions (STRUCTURES)
 */

struct PIELIGHTBYTES
{
  uint8_t b, g, r, a;
}; //for byte fields in a DWORD

union PIELIGHT
{
  PIELIGHTBYTES byte;
  uint32_t argb;
};

struct PIEVERTEX
{
  int32_t sx, sy, sz;
  uint16_t tu, tv;
  PIELIGHT light, specular;
};

struct PIEPIXEL
{
  float d3dx, d3dy, d3dz;
};

struct PIERECT
{
  int16_t x, y, w, h;
}; //screen rectangle

struct PIEIMAGE
{
  int32_t texPage;
  int16_t tu, tv, tw, th;
}; //an area of texture

struct PIESTYLE
{
  uint32_t pieFlag;
  PIELIGHT colour, specular;
  uint8_t light, trans, scale, height;
}; //render style for pie draw functions

using fixed = int32;

// This is the new resource loaded structure (TEXPAGE)
struct TEXTUREPAGE
{
  IDirect3DTexture9* NativeTexture;
};

struct PIED3DPOLY
{
  uint32_t flags;
  int32_t nVrts;
  D3D9TLVERTEX* pVrts;
  iTexAnim* pTexAnim;
};

struct PIEPOLY
{
  uint32_t flags;
  int32_t nVrts;
  PIEVERTEX* pVrts;
  iTexAnim* pTexAnim;
};

/*
 *	Global Variables
 */

/*
 *	Global ProtoTypes
 */

void pie_Draw3DShape(iIMDShape* shape, int frame, int team, uint32_t colour, uint32_t specular, int pieFlag, int pieData);
void pie_DrawImage(PIEIMAGE* image, PIERECT* dest, PIESTYLE* style);
void pie_DrawImage270(PIEIMAGE* image, PIERECT* dest, PIESTYLE* style);

//PIEVERTEX line draw for all hardware modes
void pie_DrawLine(int32_t x0, int32_t y0, int32_t x1, int32_t y1, uint32_t colour, bool bclip);
//iVetrex triangle draw for software modes
void pie_DrawTriangle(iVertex* pv, uint32_t renderFlags, iPoint* offset);
//PIEVERTEX poly draw for all hardware modes
void pie_DrawPoly(int32_t numVrts, PIEVERTEX* aVrts, int32_t texPage, void* psEffects);

void pie_GetResetCounts(int32_t* pPieCount, int32_t* pTileCount, int32_t* pPolyCount, int32_t* pStateCount);

void SetBSPObjectPos(int32_t x, int32_t y, int32_t z);
void SetBSPCameraPos(int32_t x, int32_t y, int32_t z);

//piedraw functions used in piefunc.c 
void pie_D3DPoly(PIED3DPOLY* poly);
