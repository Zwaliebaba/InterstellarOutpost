#pragma once

#include "anim.h"

#define	ANIM_MAX_COMPONENTS		10

/* forward struct declarations */

struct ANIM_OBJECT;
struct COMPONENT_OBJECT;

/* typedefs */

using ANIMOBJDONEFUNC = void(*)(struct ANIM_OBJECT* psObj);
using ANIMOBJDIEDTESTFUNC = bool(*)(void* psParent);

/* struct member macros */

#define	COMPONENT_ELEMENTS(pointerType)		\
	VECTOR3D	position;					\
	VECTOR3D	orientation;				\
	void		*psParent;					\
	iIMDShape	*psShape;

#define	ANIM_OBJECT_ELEMENTS(pointerType)					\
	uint16_t				uwID;								\
	ANIM3D				*psAnim;							\
	void				*psParent;							\
	uint32_t				udwStartTime;						\
	uint32_t				udwStartDelay;						\
	uint16_t				uwCycles;							\
	bool				bVisible;							\
	ANIMOBJDONEFUNC		pDoneFunc;							\
	/* this must be the last entry in this structure */		\
	COMPONENT_OBJECT	apComponents[ANIM_MAX_COMPONENTS];

struct COMPONENT_OBJECT
{
  COMPONENT_ELEMENTS(struct COMPONENT_OBJECT)
};

struct ANIM_OBJECT
{
  struct ANIM_OBJECT* psNext;

  /* this must be the last entry in this structure */
  ANIM_OBJECT_ELEMENTS(struct ANIM_OBJECT)
};

bool animObj_Init(ANIMOBJDIEDTESTFUNC pDiedFunc);
void animObj_Update(void);
bool animObj_Shutdown(void);
void animObj_SetDoneFunc(ANIM_OBJECT* psObj, ANIMOBJDONEFUNC pDoneFunc);

/* uwCycles=0 for infinite looping */
ANIM_OBJECT* animObj_Add(void* pParentObj, int iAnimID, uint32_t udwStartDelay, uint16_t uwCycles);
bool animObj_Remove(ANIM_OBJECT** ppsObj, int iAnimID);

ANIM_OBJECT* animObj_Find(void* pParentObj, int iAnimID);
uint16_t animObj_GetFrame3D(ANIM_OBJECT* psObj, uint16_t uwObj, VECTOR3D* psPos, VECTOR3D* psVecRot, VECTOR3D* psVecScale);
