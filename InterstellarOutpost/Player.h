#pragma once

#include "DroidDef.h"

/* Initialize the player AI system */
bool playerInitialize(void);

/* Reset the player AI after a load game */
void playerReset(void);

/* Shutdown the player AI system */
void playerShutDown(void);

/* Update the AI for a player */
void playerUpdate(uint32_t player);

/* deal with a new droid being built by a factory */
void playerNewDroid(DROID* psDroid);

/* Get a player to start manufacturing droids */
//extern void playerStartManufacture(UDWORD player);

/*sets the point new droids go to - x/y in world coords*/
//extern void setAssemblyPoint(UDWORD x, UDWORD y, UDWORD player);

/* sends players droids to attack a specified x/y */
void attackLocation(uint32_t x, uint32_t y, uint32_t player);

