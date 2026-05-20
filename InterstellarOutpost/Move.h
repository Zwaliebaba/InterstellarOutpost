/*
 * Move.h
 *
 * Interface for the unit movement system
 *
 */
#ifndef _move_h
#define _move_h

#include "LegacyAudio.h"
#include "MathCommon.h"
#include "ObjectDef.h"

/* The base movement speed */
extern FRACT baseSpeed;

// The next object that should get the router when a lot of units are
// in a MOVEROUTE state
extern DROID* psNextRouteDroid;

/* Initialize the movement system */
bool moveInitialize(void);

/* Update the base speed for all movement */
void moveUpdateBaseSpeed(void);

/* Set a target location for a droid to move to  - returns a BOOL based on if there is a path to the destination (TRUE if there is a path)*/
bool moveDroidTo(DROID* psDroid, uint32_t x, uint32_t y);

/* Set a target location for a droid to move to  - returns a BOOL based on if there is a path to the destination (TRUE if there is a path)*/
// the droid will not join a formation when it gets to the location
bool moveDroidToNoFormation(DROID* psDroid, uint32_t x, uint32_t y);

// move a droid directly to a location (used by vtols only)
void moveDroidToDirect(DROID* psDroid, uint32_t x, uint32_t y);

// Get a droid to turn towards a locaton
void moveTurnDroid(DROID* psDroid, uint32_t x, uint32_t y);

/* Stop a droid */
void moveStopDroid(DROID* psDroid);

/*Stops a droid dead in its tracks - doesn't allow for any little skidding bits*/
void moveReallyStopDroid(DROID* psDroid);

/* Get a droid to do a frame's worth of moving */
void moveUpdateDroid(DROID* psDroid);

/* Frame update for the movement of a tracked droid */
void moveUpdateTracked(DROID* psDroid);

void fillNewBlocks(DROID* psDroid);
void fillInitialView(DROID* psDroid);

/* update body and turret to local slope */
void updateDroidOrientation(DROID* psDroid);

void moveSetFormationSpeedLimiting(bool);
void moveToggleFormationSpeedLimiting(void);
bool moveFormationSpeedLimitingOn(void);

/* audio callback used to kill movement sounds */
bool moveCheckDroidMovingAndVisible(AUDIO_SAMPLE* psSample);
// set a vtol to be hovering in the air
void moveMakeVtolHover(DROID* psDroid);

int32_t moveCalcDroidSpeed(DROID* psDroid);

#endif
