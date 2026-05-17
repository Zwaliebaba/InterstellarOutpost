/*
 * Formation.h
 *
 * Control units moving in formation.
 *
 */
#ifndef _formation_h
#define _formation_h

#include "FormationDef.h"

using FORMATION_TYPE = enum _formation_type
{
  FT_LINE,
  FT_COLUMN,
};

// Initialize the formation system
bool formationInitialize(void);

// Shutdown the formation system
void formationShutDown(void);

// Create a new formation
bool formationNew(FORMATION** ppsFormation, FORMATION_TYPE type, int32_t x, int32_t y, int32_t dir);

// Try and find a formation near to a location
bool formationFind(FORMATION** ppsFormation, int32_t x, int32_t y);

// Associate a unit with a formation
void formationJoin(FORMATION* psFormation, BASE_OBJECT* psObj);

// Remove a unit from a formation
void formationLeave(FORMATION* psFormation, BASE_OBJECT* psObj);

// remove all the members from a formation and release it
void formationReset(FORMATION* psFormation);

// re-insert all the units in the formation
void formationReorder(FORMATION* psFormation);

// get a target position to move into a formation
bool formationGetPos(FORMATION* psFormation, BASE_OBJECT* psObj, int32_t* pX, int32_t* pY, bool bCheckLOS);

// See if a unit is a member of a formation (i.e. it has a position assigned)
bool formationMember(FORMATION* psFormation, BASE_OBJECT* psObj);

int32_t formationObjRadius(BASE_OBJECT* psObj);

int32_t formationGetSpeed(FORMATION* psFormation);

#endif
