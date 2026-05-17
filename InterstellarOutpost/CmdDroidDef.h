#pragma once

// the maximum number of command droids per side
#define MAX_CMDDROIDS	5

struct COMMAND_DROID : COMP_BASE_STATS
{
  uint32_t died;
  int16_t aggression;
  int16_t survival;
  int16_t nWeapStat;
  uint16_t kills;
  DROID* psDroid;
};
