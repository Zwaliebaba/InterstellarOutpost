#include "pch.h"
#include "FindPath.h"

#define TURN_RATE 220

/* Return the difference in directions */
uint32_t dirDiff(int32_t start, int32_t end)
{
  int32_t retval, diff;

  diff = end - start;

  if (diff > 0)
  {
    if (diff < 180)
      retval = diff;
    else
      retval = 360 - diff;
  }
  else
  {
    if (diff > -180)
      retval = - diff;
    else
      retval = 360 + diff;
  }

  ASSERT_TEXT(retval >=0 && retval <=180, "dirDiff: result out of range");

  return retval;
}
