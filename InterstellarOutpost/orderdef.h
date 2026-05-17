#pragma once

#include "Base.h"
#include "DroidDef.h"
#include "StatsDef.h"

// data for barbarians retreating
struct RUN_DATA
{
  POINT sPos;		 // position to retreat to
  uint8_t forceLevel;	 // number of units below which might run
  uint8_t healthLevel; // %health value below which to turn and run - FOR GROUPS ONLY
  uint8_t leadership;	 // basic chance to run
};

struct DROID_ORDER_DATA
{
  int32_t order;
  //UDWORD			x,y;
  //UDWORD			x2,y2;
  uint16_t x, y;
  uint16_t x2, y2;
  BASE_OBJECT* psObj;
  BASE_STATS* psStats;
};

extern RUN_DATA asRunData[MAX_PLAYERS];	// retreat positions for the players
void orderDroidBase(DROID* psDroid, DROID_ORDER_DATA* psOrder);
