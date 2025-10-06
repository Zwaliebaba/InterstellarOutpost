#pragma once

#include "Base.h"
#include "DroidDef.h"
#include "StatsDef.h"

// data for barbarians retreating
using RUN_DATA = struct _run_data
{
  POINT sPos;		 // position to retreat to
  uint8_t forceLevel;	 // number of units below which might run
  uint8_t healthLevel; // %health value below which to turn and run - FOR GROUPS ONLY
  uint8_t leadership;	 // basic chance to run
};

using DROID_ORDER_DATA = struct _droid_order_data
{
  SDWORD order;
  //UDWORD			x,y;
  //UDWORD			x2,y2;
  UWORD x, y;
  UWORD x2, y2;
  BASE_OBJECT* psObj;
  BASE_STATS* psStats;
};

extern RUN_DATA asRunData[MAX_PLAYERS];	// retreat positions for the players
extern void orderDroidBase(DROID* psDroid, DROID_ORDER_DATA* psOrder);
