/*
 * Loop.h
 *
 * Interface to the main game loop routine.
 *
 */
#ifndef _loop_h
#define _loop_h

using GAMECODE = enum
{
  GAMECODE_CONTINUE,
  GAMECODE_RESTARTGAME,
  GAMECODE_QUITGAME,
  GAMECODE_NEWLEVEL,
  GAMECODE_FASTEXIT,
  GAMECODE_LOADGAME,
};

// the states the loop goes through before starting a new level
using LOOP_MISSION_STATE = enum
{
  LMS_NORMAL,			// normal state of the loop
  LMS_SETUPMISSION,	// make the call to set up mission
  LMS_SAVECONTINUE,	// the save/continue box is up between missions
  LMS_NEWLEVEL,		// start a new level
  LMS_LOADGAME,		// load a savegame
  LMS_CLEAROBJECTS,	// make the call to destroy objects
};
extern LOOP_MISSION_STATE loopMissionState;

// this is set by scrStartMission to say what type of new level is to be started
extern SDWORD nextMissionType;

extern BOOL display3D;

extern SDWORD loopPieCount;
extern SDWORD loopTileCount;
extern SDWORD loopPolyCount;
extern SDWORD loopStateChanges;

GAMECODE gameLoop(void);
BOOL gamePaused(void);
void setGamePauseStatus(BOOL val);
void loopFastExit(void);

BOOL gameUpdatePaused(void);
BOOL audioPaused(void);
BOOL scriptPaused(void);
BOOL scrollPaused(void);
BOOL consolePaused(void);

void setGameUpdatePause(BOOL state);
void setAudioPause(BOOL state);
void setScriptPause(BOOL state);
void setScrollPause(BOOL state);
void setConsolePause(BOOL state);
//set all the pause states to the state value
void setAllPauseStates(BOOL state);

// Number of units in the current list.
UDWORD getNumDroids(UDWORD player);
// Number of units on transporters.
UDWORD getNumTransporterDroids(UDWORD player);
// Number of units in the mission list.
UDWORD getNumMissionDroids(UDWORD player);
UDWORD getNumCommandDroids(UDWORD player);
UDWORD getNumConstructorDroids(UDWORD player);
// increase the droid counts - used by update factory to keep the counts in sync
void incNumDroids(UDWORD player);
void incNumCommandDroids(UDWORD player);
void incNumConstructorDroids(UDWORD player);

#endif
