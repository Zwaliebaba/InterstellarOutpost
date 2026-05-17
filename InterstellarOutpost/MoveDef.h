#pragma once

#define TRAVELSIZE			100

struct PATH_POINT
{
  //	SDWORD		XCoordinate,YCoordinate;
  uint8_t x, y;
};

struct MOVE_CONTROL
{
  uint8_t Status;						// Inactive, Navigating or moving point to point status
  uint8_t Mask;						// Mask used for the creation of this path	
  //	int8_t	Direction;					// Direction object should be moving (0-7) 0=Up,1=Up-Right
  //	SDWORD	Speed;						// Speed at which object moves along the movement list
  uint8_t Position;	   				// Position in asPath
  uint8_t numPoints;					// number of points in asPath
  //	PATH_POINT	MovementList[TRAVELSIZE];
  PATH_POINT asPath[TRAVELSIZE];		// Pointer to list of block X,Y coordinates.
  // When initialised list is terminated by (0xffff,0xffff)
  // Values prefixed by 0x8000 are pixel coordinates instead of
  // block coordinates
  int32_t DestinationX;				// DestinationX,Y should match objects current X,Y
  int32_t DestinationY;				//		location for this movement to be complete.
  //   	UDWORD	Direction3D;				// *** not necessary
  //	UDWORD	TargetDir;					// *** not necessary Direction the object should be facing
  //	SDWORD	Gradient;					// Gradient of line
  //	SDWORD	DeltaX;						// Distance from start to end position of current movement X
  //	SDWORD	DeltaY;						// Distance from start to end position of current movement Y
  //	SDWORD	XStep;						// Adjustment to the characters X position each movement
  //	SDWORD	YStep;						// Adjustment to the characters Y position each movement
  //	SDWORD	DestPixelX;					// Pixel coordinate destination for pixel movement (NOT the final X)
  //	SDWORD	DestPixelY;					// Pixel coordiante destination for pixel movement (NOT the final Y)
  int32_t srcX, srcY, targetX, targetY;

  /* Stuff for John's movement update */
  FRACT fx, fy;						// droid location as a fract
  //	FRACT	dx,dy;						// x and y change for current direction
  // NOTE: this is supposed to replace Speed
  FRACT speed;						// Speed of motion
  int16_t boundX, boundY;				// Vector for the end of path boundary
  int16_t dir;						// direction of motion (not the direction the droid is facing)

  int16_t bumpDir;					// direction at last bump
  uint32_t bumpTime;					// time of first bump with something
  uint16_t lastBump;					// time of last bump with a droid - relative to bumpTime
  uint16_t pauseTime;					// when MOVEPAUSE started - relative to bumpTime
  uint16_t bumpX, bumpY;				// position of last bump

  uint32_t shuffleStart;				// when a shuffle started

  struct FORMATION* psFormation;			// formation the droid is currently a member of

  /* vtol movement - GJ */
  int16_t iVertSpeed;
  uint16_t iAttackRuns;

  // added for vtol movement
  FRACT fz;

  /* Only needed for Alex's movement update ? */
  //	UDWORD	timeStarted;
  //	UDWORD	arrivalTime;
  //	UDWORD	pathStarted;
  //	BOOL	startedMoving;
  //	UDWORD	lastTime;
  //	BOOL	speedChange;
};
