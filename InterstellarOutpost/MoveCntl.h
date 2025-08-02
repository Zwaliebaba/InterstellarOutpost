#pragma once

#define TRAVELSIZE			100

typedef struct PATH_POINT
{
  UBYTE x, y;
} PATH_POINT;

typedef struct MOVE_CONTROL
{
  UBYTE Status;						// Inactive, Navigating or moving point to point status
  UBYTE Mask;						// Mask used for the creation of this path	
  UBYTE Position;	   				// Position in asPath
  UBYTE numPoints;					// number of points in asPath

  PATH_POINT asPath[TRAVELSIZE];		// Pointer to list of block X,Y coordinates.
  // When initialised list is terminated by (0xffff,0xffff)
  // Values prefixed by 0x8000 are pixel coordinates instead of
  // block coordinates
  SDWORD DestinationX;				// DestinationX,Y should match objects current X,Y
  SDWORD DestinationY;				//		location for this movement to be complete.
  SDWORD srcX, srcY, targetX, targetY;

  /* Stuff for John's movement update */
  FRACT fx, fy;						// droid location as a fract
  FRACT speed;						// Speed of motion
  SWORD boundX, boundY;				// Vector for the end of path boundary
  SWORD dir;						// direction of motion (not the direction the droid is facing)

  SWORD bumpDir;					// direction at last bump
  UDWORD bumpTime;					// time of first bump with something
  UWORD lastBump;					// time of last bump with a droid - relative to bumpTime
  UWORD pauseTime;					// when MOVEPAUSE started - relative to bumpTime
  UWORD bumpX, bumpY;				// position of last bump

  UDWORD shuffleStart;				// when a shuffle started

  struct _formation* psFormation;			// formation the droid is currently a member of

  /* vtol movement - GJ */
  SWORD iVertSpeed;
  UWORD iAttackRuns;

  // added for vtol movement
  FRACT fz;
} MOVE_CONTROL;
