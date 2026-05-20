#include "pch.h"
#include "OptimisePath.h"
#include "DroidDef.h"
#include "MathCommon.h"
#include "PieTypes.h"

// -------------------------------------------------------------------------
/* Where to slide a path point according to bisecting angle */
signed char markerSteps[8][2] = {{0, 0}, {1, -1}, {1, 0}, {1, 1}, {0, 1}, {-1, 1}, {-1, 0}, {-1, -1}};

// -------------------------------------------------------------------------
/* Returns the index into the above table for a given angle */
uint32_t getStepIndexFromAngle(uint32_t angle);

/*
	Attempts to make the droid's path more 'followable' by moving
	waypoints away from the nearest blocking tile. The direction
	in which the waypoint is moved is dependant on where the previous
	and next way points lie. Essentially, the angle that bisects the two
	vectors to the previous and next waypoint is found. We then
	calculate which way to make this angle (line) face. It needs to face into
	the larger of the two arcs, thereby moving _away_ from the blocking
	tile 
*/
void optimisePathForDroid(DROID* psDroid)
{
  UNUSEDPARAMETER(psDroid);
}

// -------------------------------------------------------------------------
/*	
	Gets the angle that bisects the given to angles. the angle
	is given such that it points into the larger arc. This is
	of course ambiguous in the case where the two given angles
	are 180 degrees apart
*/
uint32_t getBisectingDirectionAway(uint32_t angleA, uint32_t angleB)
{
  FRACT xVec, yVec;
  FRACT angle;
  uint32_t retVal;

  /* Get the component vectors */
  xVec = Math::SinDeg(angleA) + Math::SinDeg(angleB);
  yVec = Math::CosDeg(angleA) + Math::CosDeg(angleB);

  /* Get the angle between them */
  angle = Math::RadToDeg(atan2(xVec,yVec));
  angle += 360;
  /* Get it as an integer */
  retVal = (MAKEINT(angle)) % 360;

  /* And make it point the other way - into larger arc */
  retVal = (retVal + 180) % 360;
  ASSERT_TEXT(retVal<360,"Weird angle found");

  return (retVal);
}

// -------------------------------------------------------------------------
/*	
	A hack function - could be done by dividing the angle by 45 
	and establishing the right quadrant 
*/
uint32_t getStepIndexFromAngle(uint32_t angle)
{
  FRACT accA;
  uint32_t retVal;

  accA = MAKEFRACT(angle);

  ASSERT_TEXT(angle<360,"Angle's too big!!!");

  if (accA <= 22.5 || accA > 337.0)
    retVal = 0;
  else if (accA > 22.5 && accA <= 67.5)
    retVal = 1;
  else if (accA > 67.5 && accA <= 112.5)
    retVal = 2;
  else if (accA > 112.5 && accA <= 157.5)
    retVal = 3;
  else if (accA > 157.5 && accA <= 202.5)
    retVal = 4;
  else if (accA > 202.5 && accA <= 247.5)
    retVal = 5;
  else if (accA > 247.5 && accA <= 292.5)
    retVal = 6;

  else if (accA > 292.5 && accA <= 337.5)
    retVal = 7;

  return (retVal);
}

// -------------------------------------------------------------------------
