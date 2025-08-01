#pragma once

#include "DroidDef.h"

// the maximum number of command droids per side
#define MAX_CMDDROIDS	5

typedef struct COMMAND_DROID
{
  COMPONENT_STATS;		// define the command droid as a COMPONENT
  // so it fits into the design screen

  UDWORD died;
  SWORD aggression;
  SWORD survival;
  SWORD nWeapStat;
  UWORD kills;
  DROID* psDroid;
} COMMAND_DROID;
