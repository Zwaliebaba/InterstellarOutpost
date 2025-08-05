#pragma once

#include "BaseObj.h"
#include "Deliverance.h"
#include "DroidDef.h"
#include "StatsDef.h"

// data for barbarians retreating
typedef struct RUN_DATA
{
  POINT sPos;		 // position to retreat to
  UBYTE forceLevel;	 // number of units below which might run
  UBYTE healthLevel; // %health value below which to turn and run - FOR GROUPS ONLY
  UBYTE leadership;	 // basic chance to run
} RUN_DATA;

typedef struct DROID_ORDER_DATA
{
  SDWORD order;
  UWORD x, y;
  UWORD x2, y2;
  BASE_OBJECT* psObj;
  BASE_STATS* psStats;
} DROID_ORDER_DATA;

extern RUN_DATA asRunData[MAX_PLAYERS];	// retreat positions for the players
extern void orderDroidBase(DROID* psDroid, DROID_ORDER_DATA* psOrder);
