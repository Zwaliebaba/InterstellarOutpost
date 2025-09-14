#pragma once

// the maximum number of command droids per side
#define MAX_CMDDROIDS	5

struct COMMAND_DROID : COMP_BASE_STATS
{
  UDWORD died;
  SWORD aggression;
  SWORD survival;
  SWORD nWeapStat;
  UWORD kills;
  DROID* psDroid;
};
