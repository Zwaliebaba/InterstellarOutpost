#ifndef _difficulty_h
#define _difficulty_h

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
SDWORD modifyForDifficultyLevel(SDWORD basicVal, BOOL IsPlayer);
void setModifiers(FRACT Player, FRACT Enemy);

#endif
