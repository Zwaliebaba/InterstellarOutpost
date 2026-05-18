#pragma once

#include "ivisdef.h"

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


// Depth/projection constants
#define	INV_MAX_Z				(0.00003125f)			//1/32000
#define MIN_STRETCHED_Z			4						// Minimum depth before vertex is rejected (d3dz = rz/4, so rz < 16 is rejected)
#define	LONG_WAY				(1<<15)
#define	LONG_TEST				(1<<14)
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

#define pie_MAX_POLY_VERTS 10

#define MAX_UB_LIGHT		((uint8_t)255)
#define MIN_UB_LIGHT		((uint8_t)0)
#define MAX_LIGHT 0xffffffff

/*
 *	Global Definitions (MACROS)
 */

#define pie_MIN(a,b)	(((a) < (b)) ? (a) : (b))
#define pie_MAX(a,b)	(((a) > (b)) ? (a) : (b))
#define pie_ABS(a)		(((a) < 0) ? (-(a)) : (a))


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

// Resource handle for a loaded texture page (TEXPAGE). The DX12 texture lives
// in the DX12DrawLayer registry; this struct is just the resource-system hook.
struct TEXTUREPAGE
{
  int unused;
};

/*
 *	Global Variables
 */

/*
 *	Global ProtoTypes
 */

void pie_Draw3DShape(iIMDShape* shape, int frame, int team, uint32_t colour, uint32_t specular, int pieFlag, int pieData);
void pie_DrawImage(PIEIMAGE* image, PIERECT* dest, PIESTYLE* style);

void SetBSPObjectPos(int32_t x, int32_t y, int32_t z);
void SetBSPCameraPos(int32_t x, int32_t y, int32_t z);
