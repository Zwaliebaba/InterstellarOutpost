#pragma once

#include "imd.h"

#ifndef MAX_STR
#define	MAX_STR			255
#endif

#define	ANIM_DELAYED	0xFFFE
#define	NO_ANIM			0xFFFD
#define	NO_IMD			0xFFFC

enum
{
  ANIM_2D,
  ANIM_3D_FRAMES,
  ANIM_3D_TRANS
};

struct ANIM_STATE;
struct BASEANIM;

#define ANIM_BASE_ELEMENTS						\
	char				szFileName[MAX_STR];	\
	char				animType;				\
	uint16_t				uwID;					\
	uint16_t				uwFrameRate;			\
	uint16_t				uwStates;				\
	uint16_t				uwObj;					\
	uint16_t				uwAnimTime;				\
	uint8_t				ubType;					\
	struct ANIM_STATE	*psStates;				\
	struct BASEANIM		*psNext;

/* ensure ANIM2D/3D structs same size */
#define ANIM_2D_ELEMENTS						\
	ANIM_BASE_ELEMENTS							\
	iSprite		*psFrames;						\
	uint16_t		uwBmapWidth;	/* width of container bitmap */

/* ensure ANIM2D/3D structs same size */
#define ANIM_3D_ELEMENTS						\
	ANIM_BASE_ELEMENTS							\
	iIMDShape	*psFrames;						\
	iIMDShape	**apFrame;

struct VECTOR3D
{
  int32_t x, y, z;
};

struct ANIM_STATE
{
  uint16_t uwFrame;		/* frame to play           */
  VECTOR3D vecPos;
  VECTOR3D vecAngle;
  VECTOR3D vecScale;
};

struct BASEANIM
{
  ANIM_BASE_ELEMENTS
};

struct ANIM2D
{
  ANIM_2D_ELEMENTS
};

struct ANIM3D
{
  ANIM_3D_ELEMENTS
};

using GETSHAPEFUNC = void* (*)(const char* pStr);

struct ANIMGLOBALS
{
  BASEANIM* psAnimList;
  uint16_t uwCurObj, uwCurState;
  GETSHAPEFUNC pGetShapeFunc;
};

bool anim_Init(GETSHAPEFUNC);
bool anim_Shutdown(void);
BASEANIM* anim_LoadFromBuffer(const char* pBuffer, uint32_t size);
void anim_ReleaseAnim(const BASEANIM* psAnim);
bool anim_Create3D(char szPieFileName[], uint16_t uwFrames, uint16_t uwFrameRate, uint16_t uwObj, uint8_t ubType, uint16_t uwID);
void anim_BeginScript(void);
bool anim_EndScript(void);
bool anim_AddFrameToAnim(int iFrame, VECTOR3D vecPos, VECTOR3D vecRot, VECTOR3D vecScale);
BASEANIM* anim_GetAnim(uint16_t uwAnimID);

uint16_t anim_GetFrame3D(ANIM3D* psAnim, uint16_t uwObj, uint32_t udwGameTime, uint32_t udwStartTime, uint32_t udwStartDelay, VECTOR3D* psVecPos,
                      VECTOR3D* psVecRot, VECTOR3D* psVecScale);
void anim_SetVals(char szFileName[], uint16_t uwAnimID);
