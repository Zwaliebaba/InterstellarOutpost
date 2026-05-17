#pragma once

#include "DroidDef.h"
#include "StatsDef.h"

// The number of available command droids for each player
//extern SWORD	numCommandDroids[MAX_PLAYERS];

// The command droids for each player
//extern COMMAND_DROID	asCommandDroids[MAX_PLAYERS][MAX_CMDDROIDS];

// Initialize the command droids
bool cmdDroidInit(void);

// ShutDown the command droids
void cmdDroidShutDown(void);

// Make new command droids available
void cmdDroidAvailable(BRAIN_STATS* psBrainStats, int32_t player);

// create a command droid
//extern BOOL buildCommandDroid(SDWORD player, SDWORD droid, DROID *psDroid);

// destroy a command droid
//extern void destroyCommandDroid(SDWORD player, SDWORD droid);

// update the command droids
void cmdDroidUpdate(void);

// add a droid to a command group
void cmdDroidAddDroid(DROID* psCommander, DROID* psDroid);

// return the current target designator for a player
DROID* cmdDroidGetDesignator(uint32_t player);

// set the current target designator for a player
void cmdDroidSetDesignator(DROID* psDroid);

// set the current target designator for a player
void cmdDroidClearDesignator(uint32_t player);

// get the index of the command droid
int32_t cmdDroidGetIndex(DROID* psCommander);

// get the experience level of a command droid
int32_t cmdDroidGetLevel(DROID* psCommander);

// get the maximum group size for a command droid
int32_t cmdDroidMaxGroup(DROID* psCommander);

// update the kills of a command droid if psKiller is in a command group
void cmdDroidUpdateKills(DROID* psKiller);

// get the to hit modifier for a droid due to command droids
int32_t cmdDroidHitMod(DROID* psDroid);

// get the evasion modifier for a droid due to command droids
int32_t cmdDroidEvasionMod(DROID* psDroid);

// get the level of a droids commander, if any
int32_t cmdGetCommanderLevel(DROID* psDroid);

// Select all droids assigned to the passed in command droids
void cmdSelectSubDroids(DROID* psDroid);

// note that commander experience should be increased
void cmdDroidMultiExpBoost(bool bDoit);

