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
extern int32_t nextMissionType;

extern bool display3D;

extern int32_t loopPieCount;
extern int32_t loopTileCount;
extern int32_t loopPolyCount;
extern int32_t loopStateChanges;

GAMECODE gameLoop(void);
bool gamePaused(void);
void setGamePauseStatus(bool val);
void loopFastExit(void);

bool gameUpdatePaused(void);
bool audioPaused(void);
bool scriptPaused(void);
bool scrollPaused(void);
bool consolePaused(void);

void setGameUpdatePause(bool state);
void setAudioPause(bool state);
void setScriptPause(bool state);
void setScrollPause(bool state);
void setConsolePause(bool state);
//set all the pause states to the state value
void setAllPauseStates(bool state);

// Number of units in the current list.
uint32_t getNumDroids(uint32_t player);
// Number of units on transporters.
uint32_t getNumTransporterDroids(uint32_t player);
// Number of units in the mission list.
uint32_t getNumMissionDroids(uint32_t player);
uint32_t getNumCommandDroids(uint32_t player);
uint32_t getNumConstructorDroids(uint32_t player);
// increase the droid counts - used by update factory to keep the counts in sync
void incNumDroids(uint32_t player);
void incNumCommandDroids(uint32_t player);
void incNumConstructorDroids(uint32_t player);

#endif
