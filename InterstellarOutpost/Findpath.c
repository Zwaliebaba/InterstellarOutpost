#include "pch.h"
#include "FindPath.h"

#define TURN_RATE 220

/* Return the difference in directions */
UDWORD dirDiff(const SDWORD start, const SDWORD end)
{
  SDWORD retval;

  SDWORD diff = end - start;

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
      retval = -diff;
    else
      retval = 360 + diff;
  }

  ASSERT_TEXT(retval >=0 && retval <=180, "dirDiff: result out of range");

  return retval;
}
