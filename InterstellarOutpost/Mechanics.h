/*
 * Mechanics.h
 *
 * Game world mechanics.
 *
 */
#ifndef _mechanics_h
#define _mechanics_h

#include "Combat.h"
#include "FindPath.h"
#include "Function.h"
#include "GTime.h"
#include "Map.h"
#include "Mechanics.h"
#include "Move.h"
#include "Research.h"
#include "Stats.h"
#include "Visibility.h"

/* Initialize the mechanics system */
//extern BOOL mechInitialize(void);

/* Shutdown the mechanics system */
bool mechShutdown(void);

// Allocate the list for a component
bool allocComponentList(COMPONENT_TYPE type, int32_t number);

// release all the component lists
void freeComponentLists(void);

//allocate the space for the Players' structure lists
bool allocStructLists(void);

// release the structure lists
void freeStructureLists(void);

//TEST FUNCTION - MAKE EVERYTHING AVAILABLE
void makeAllAvailable(void);

#endif
