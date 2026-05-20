#pragma once

#include "MathCommon.h"

/* The number of ticks per second for the game clock */
#define GAME_TICKS_PER_SEC		1000

// The maximum time for one frame (stops the clock running away when debugging)
// changed to /6 by ajl. if this needs to go back to ticks/10 then tell me. 
#define GTIME_MAXFRAME	(GAME_TICKS_PER_SEC/6)

/* The current time in the game world */
extern uint32_t gameTime;

/* The time for the last frame */
extern uint32_t frameTime;

/* The current time in the game world */
extern uint32_t gameTime2;	// Never stops.

/* The time for the last frame */
extern uint32_t frameTime2;	// Never stops.

/* Initialize the game clock */
bool gameTimeInit(void);

/* Call this each loop to update the game timer */
void gameTimeUpdate(void);

/* Call this to stop the game timer */
void gameTimeStop(void);

/* Call this to restart the game timer after a call to gameTimeStop */
void gameTimeStart(void);

/*Call this to reset the game timer*/
void gameTimeReset(uint32_t time);

// reset the game time modifiers
void gameTimeResetMod(void);
// set the time modifier
void gameTimeSetMod(FRACT mod);
// get the current time modifier
void gameTimeGetMod(FRACT* pMod);

/* Useful for periodical stuff */
/* Will return a number that climbs over tickFrequency game ticks and ends up in the required range. */
/*	
	For instance getTimeValueRange(4096,256) will return a number that cycles through
	the values 0..256 every 4.096 seconds...
	Ensure that the first is an integer multiple of the second 
*/
uint32_t getTimeValueRange(uint32_t tickFrequency, uint32_t requiredRange);
uint32_t getStaticTimeValueRange(uint32_t tickFrequency, uint32_t requiredRange);

void getTimeComponents(uint32_t time, uint32_t* hours, uint32_t* minutes, uint32_t* seconds);

