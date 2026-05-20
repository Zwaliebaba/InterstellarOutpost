#ifndef _difficulty_h
#define _difficulty_h

#include "MathCommon.h"

using DIFFICULTY_LEVEL = enum _difficulty_level
{
  DL_EASY,
  DL_NORMAL,
  DL_HARD,
  DL_TOUGH,
  DL_KILLER
};

void setDifficultyLevel(DIFFICULTY_LEVEL lev);
DIFFICULTY_LEVEL getDifficultyLevel(void);
int32_t modifyForDifficultyLevel(int32_t basicVal, bool IsPlayer);
void setModifiers(FRACT Player, FRACT Enemy);

#endif
