#pragma once

#include "Deliverance.h"
#include "DisplayDef.h"

#define TURRET_ROTATION_RATE    360

enum OBJECT_TYPE
{
  OBJ_DROID,		// Droids
  OBJ_STRUCTURE,	// All Buildings
  OBJ_FEATURE,	// Things like roads, trees, bridges, fires
  OBJ_BULLET,		// Comes out of guns, stupid :-)
  OBJ_TARGET,		// for the camera tracking
};

#define BASE_ELEMENTS1(pointerType) \
	OBJECT_TYPE			type;		/* The type of object */ \
	UDWORD				id;			/* ID number of the object */ \
	UWORD				x,y,z;		/* Object's location */ \
	UWORD				direction;	/* Object's direction +ve rotation about y axis*/ \
	SWORD				pitch;		/* Object's pitch +ve nose up*/ \
	SWORD				roll		/* Object's roll +ve left up, right down */

#define BASE_ELEMENTS2(pointerType) \
	SCREEN_DISP_DATA	sDisplay;	/* screen coordinate details */ \
	uint8_t				player;		/* Which player the object belongs to */ \
	uint8_t				group;		/* Which group selection is the droid currently in? */ \
	uint8_t				selected;	/* Whether the object is selected */ \
									/* might want this elsewhere */ \
	uint8_t				cluster;	/* Which cluster the object is a member of */ \
	uint8_t				visible[MAX_PLAYERS];	/* Whether object is visible to specific player */	\
	UDWORD				died;		/* When an object was destroyed, if 0 still alive */ \
	UDWORD				lastEmission;	/* when did it last puff out smoke? */ \
	/* Data for fire damage */ \
	BOOL				inFire;		/* TRUE if the object is in a fire */ \
	UDWORD				burnStart;	/* When the object entered the fire */ \
	UDWORD				burnDamage /* How much damage has been done since the object */ \
									/* entered the fire */

#define NEXTOBJ(pointerType) \
	pointerType			*psNext	/* Pointer to next object in list */

#define PREVOBJ(pointerType) \
	pointerType			*psPrev	/* Pointer to previois object in list */

#define	BASE_ELEMENTS(pointerType)	\
	BASE_ELEMENTS1(pointerType);	\
	NEXTOBJ(pointerType);			\
	BASE_ELEMENTS2(pointerType)

#define SIMPLE_ELEMENTS(pointerType)	\
	BASE_ELEMENTS1(pointerType);		\
	NEXTOBJ(pointerType)

struct BASE_OBJECT
{
  BASE_ELEMENTS(BASE_OBJECT);
};

struct SIMPLE_OBJECT
{
  SIMPLE_ELEMENTS(SIMPLE_OBJECT);
};

