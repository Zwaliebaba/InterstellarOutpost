#include "pch.h"
#include "Formation.h"
#include "AStar.h"
#include "FPath.h"
#include "FormationDef.h"
#include "Geometry.h"
#include "Map.h"
#include "MathCommon.h"
#include "Objects.h"
#include <new>

// radius for the different body sizes
static int32_t fmLtRad = 80, fmMedRad = 100, fmHvyRad = 110;

// heap sizes
#define F_HEAPINIT		10
#define F_HEAPEXT		5

// default length of a formation line
#define F_DEFLENGTH		(4*fmLtRad)
//(3 * TILE_UNITS / 1)

// how close to the formation a unit has to be to receive a formation point
#define F_JOINRANGE		(TILE_UNITS * 3)

// how far apart to keep the ranks in a formation
#define RANK_DIST		(2*fmLtRad)
//(3*TILE_UNITS/2)

// maximum number of ranks for a line
#define MAX_RANK		15

// the distance for finding formations
#define FIND_RANGE		(TILE_UNITS/2)

#define FORMATION_SPEED_INIT	100000L

// The list of allocated formations
FORMATION* psFormationList;

int32_t formationObjRadius(BASE_OBJECT* psObj);

// Initialize the formation system
bool formationInitialize(void)
{
  psFormationList = nullptr;

  return true;
}

// Shutdown the formation system
void formationShutDown(void)
{
  while (psFormationList)
  {
    DebugTrace("formation with {} units still attached\n", psFormationList->refCount);
    FORMATION* psNext = psFormationList->psNext;
    delete psFormationList;
    psFormationList = psNext;
  }
}

// Create a new formation
bool formationNew(FORMATION** ppsFormation, FORMATION_TYPE type, int32_t x, int32_t y, int32_t dir)
{
  FORMATION* psNew;

  // get a heap structure
  psNew = new(std::nothrow) FORMATION();
  if (!psNew)
    return false;

  DBP0(("formationNew: type %d, at (%d,%d), dir %d\n", type, x,y, dir));

  // initialise it
  psNew->refCount = 0;
  psNew->size = static_cast<int16_t>(F_DEFLENGTH);
  psNew->rankDist = static_cast<int16_t>(RANK_DIST);
  psNew->dir = static_cast<int16_t>(dir);
  psNew->x = x;
  psNew->y = y;
  psNew->free = 0;
  psNew->iSpeed = FORMATION_SPEED_INIT;
  memset(psNew->asMembers, 0, sizeof(psNew->asMembers));
  for (int32_t i = 0; i < F_MAXMEMBERS; i++)
    psNew->asMembers[i].next = static_cast<int8_t>(i + 1);
  psNew->asMembers[F_MAXMEMBERS - 1].next = -1;

  // add the formation lines based on the formation type
  switch (type)
  {
    case FT_LINE:
      psNew->numLines = 2;
    // line to the left
      psNew->asLines[0].xoffset = 0;
      psNew->asLines[0].yoffset = 0;
      psNew->asLines[0].dir = static_cast<int16_t>(adjustDirection(dir, -110));
      psNew->asLines[0].member = -1;
    // line to the right
      psNew->asLines[1].xoffset = 0;
      psNew->asLines[1].yoffset = 0;
      psNew->asLines[1].dir = static_cast<int16_t>(adjustDirection(dir, 110));
      psNew->asLines[1].member = -1;
      break;
    case FT_COLUMN:
      psNew->numLines = 1;
    // line to the left
      psNew->asLines[0].xoffset = 0;
      psNew->asLines[0].yoffset = 0;
      psNew->asLines[0].dir = static_cast<int16_t>(adjustDirection(dir, 180));
      psNew->asLines[0].member = -1;
      break;
    default: ASSERT_TEXT(false,"fmNewFormation: unknown formation type");
      break;
  }

  psNew->psNext = psFormationList;
  psFormationList = psNew;

  *ppsFormation = psNew;

  return true;
}

// Try and find a formation near to a location
bool formationFind(FORMATION** ppsFormation, int32_t x, int32_t y)
{
  FORMATION* psCurr;

  for (psCurr = psFormationList; psCurr; psCurr = psCurr->psNext)
  {
    // see if the positioin is close to the formation
    int32_t xdiff = psCurr->x - x;
    int32_t ydiff = psCurr->y - y;
    int32_t distSq = xdiff * xdiff + ydiff * ydiff;
    if (distSq < FIND_RANGE * FIND_RANGE)
      break;
  }

  *ppsFormation = psCurr;

  return psCurr != nullptr;
}

// find formation speed (currently speed of slowest unit)
void formationUpdateSpeed(FORMATION* psFormation, BASE_OBJECT* psNew)
{
  DROID* psDroid;
  F_MEMBER* asMembers = psFormation->asMembers;

  if (psNew != nullptr && psNew->type == OBJ_DROID)
  {
    psDroid = (DROID*)psNew;
    psFormation->iSpeed = std::min(psFormation->iSpeed, psDroid->baseSpeed);
  }
  else
    psFormation->iSpeed = FORMATION_SPEED_INIT;

  for (int32_t iUnit = 0; iUnit < F_MAXMEMBERS; iUnit++)
    if (asMembers[iUnit].psObj && asMembers[iUnit].psObj->type == OBJ_DROID)
    {
      psDroid = (DROID*)asMembers[iUnit].psObj;
      psFormation->iSpeed = std::min(psFormation->iSpeed, psDroid->baseSpeed);
    }
}

// Associate a unit with a formation
void formationJoin(FORMATION* psFormation, BASE_OBJECT* psObj)
{
  DBP0(("formationJoin: %p, obj %d\n", psFormation, psObj->id));

  psFormation->refCount += 1;

  int32_t rankDist = formationObjRadius(psObj) * 2;
  if (psFormation->rankDist < rankDist)
    psFormation->rankDist = static_cast<int16_t>(rankDist);

  int32_t size = formationObjRadius(psObj) * 4;
  if (psFormation->size < size)
    psFormation->size = static_cast<int16_t>(size);

  /* update formation speed */
  formationUpdateSpeed(psFormation, psObj);
}

// Remove a unit from a formation
void formationLeave(FORMATION* psFormation, BASE_OBJECT* psObj)
{
  int32_t unit;

  ASSERT_TEXT(psFormation->refCount > 0, "formationLeave: refcount is zero");

  DBP0(("formationLeave: %p, obj %d\n", psFormation, psObj->id));

  F_MEMBER* asMembers = psFormation->asMembers;

  // see if the unit is a member
  for (unit = 0; unit < F_MAXMEMBERS; unit++)
    if (asMembers[unit].psObj == psObj)
      break;

  if (unit < F_MAXMEMBERS)
  {
    // remove the member from the members list
    F_LINE* asLines = psFormation->asLines;
    int32_t prev = -1;
    int32_t line = asMembers[unit].line;
    int32_t curr = asLines[line].member;
    while (curr != unit)
    {
      prev = curr;
      curr = asMembers[curr].next;
    }

    if (prev == -1)
      asLines[line].member = asMembers[unit].next;
    else
      asMembers[prev].next = asMembers[unit].next;
    asMembers[unit].next = psFormation->free;
    asMembers[unit].psObj = nullptr;
    psFormation->free = static_cast<int8_t>(unit);

    /* update formation speed */
    formationUpdateSpeed(psFormation, nullptr);
  }

  psFormation->refCount -= 1;
  if (psFormation->refCount == 0)
  {
    if (psFormation == psFormationList)
      psFormationList = psFormationList->psNext;
    else
    {
      FORMATION* psPrev = nullptr;
      for (FORMATION* psCurr = psFormationList; psCurr && psCurr != psFormation; psCurr = psCurr->psNext)
        psPrev = psCurr;
      psPrev->psNext = psFormation->psNext;
    }
    delete psFormation;
  }
}

// remove all the members from a formation and release it
void formationReset(FORMATION* psFormation)
{
  for (int32_t i = 0; i < F_MAXMEMBERS; i++)
  {
    BASE_OBJECT* psObj = psFormation->asMembers[i].psObj;
    if (psObj)
    {
      formationLeave(psFormation, psFormation->asMembers[i].psObj);
      switch (psObj->type)
      {
        case OBJ_DROID:
          ((DROID*)psObj)->sMove.psFormation = nullptr;
          break;
        default: Fatal("formationReset: unknown unit type");
          break;
      }
    }
  }
}

// calculate the coordinates of a position on a line
void formationCalcPos(FORMATION* psFormation, int32_t line, int32_t dist, int32_t* pX, int32_t* pY)
{
  int32_t rank = dist / psFormation->size;

  // calculate the offset of the line based on the rank
  int32_t dir = static_cast<int32_t>(adjustDirection(psFormation->dir, 180));
  int32_t xoffset = MAKEINT(Math::SinDeg(dir) * (psFormation->rankDist * rank)) + psFormation->asLines[line].xoffset;
  int32_t yoffset = MAKEINT(Math::CosDeg(dir) * (psFormation->rankDist * rank)) + psFormation->asLines[line].yoffset;

  // calculate the position of the gap
  dir = psFormation->asLines[line].dir;
  dist -= psFormation->size * rank;
  *pX = MAKEINT(Math::SinDeg(dir)*dist) + xoffset + psFormation->x;
  *pY = MAKEINT(Math::CosDeg(dir)*dist) + yoffset + psFormation->y;
}

// assign a unit to a free spot in the formation
void formationFindFree(FORMATION* psFormation, BASE_OBJECT* psObj, int32_t* pX, int32_t* pY)
{
  int32_t unit;
  F_LINE* asLines = psFormation->asLines;
  F_MEMBER* asMembers = psFormation->asMembers;
  int32_t x, y;

  if (psFormation->free == -1)
  {
    Fatal("formationFindFree: no members left to allocate");
  }

  int32_t objRadius = formationObjRadius(psObj);

  *pX = psFormation->x;
  *pY = psFormation->y;
  int32_t chosenLine = 0;
  int32_t chosenDist = 0;
  int32_t chosenPrev = -1;
  int32_t objDist = INT32_MAX;
  int32_t chosenRank = INT32_MAX;
  for (int32_t line = 0; line < psFormation->numLines; line++)
  {
    // find the first free position on this line
    int32_t currDist = 0;
    int32_t rank = 1;
    int32_t prev = -1;
    unit = asLines[line].member;
    bool found = false;
    while (!found && rank <= MAX_RANK)
    {
      ASSERT_TEXT(unit < F_MAXMEMBERS, "formationFindFree: unit out of range");

      if (unit != -1)
      {
        // See if the object can fit in the gap between this and the last unit
        int32_t radius = formationObjRadius(asMembers[unit].psObj);
        if (objRadius * 2 <= asMembers[unit].dist - radius - currDist)
          found = true;
        else
        {
          prev = unit;
          currDist = asMembers[unit].dist + radius;
          unit = asMembers[unit].next;

          // if this line is full move onto a rank behind it
          // reset the distance to the start of a rank
          if (currDist + objRadius >= psFormation->size * rank)
          {
            currDist = psFormation->size * rank;
            rank += 1;
          }
        }
      }
      else
        found = true;

      if (found)
      {
        // calculate the position on the line
        formationCalcPos(psFormation, line, currDist + objRadius, &x, &y);
        if (fpathBlockingTile(x >> TILE_SHIFT, y >> TILE_SHIFT))
        {
          // blocked, try the next rank
          found = false;
          currDist = psFormation->size * rank;
          rank += 1;
        }
      }
    }

    // see if this gap is closer to the unit than the previous one
    int32_t xdiff = x - static_cast<int32_t>(psObj->x);
    int32_t ydiff = y - static_cast<int32_t>(psObj->y);
    int32_t dist = xdiff * xdiff + ydiff * ydiff;

    if ((dist < objDist && rank == chosenRank) || rank < chosenRank)
    {
      // this gap is nearer
      objDist = dist;

      chosenLine = line;
      chosenDist = currDist + objRadius;
      chosenPrev = prev;
      chosenRank = rank;
      *pX = x;
      *pY = y;
    }
  }

  // initialise the member
  unit = psFormation->free;
  psFormation->free = asMembers[unit].next;
  asMembers[unit].line = static_cast<int8_t>(chosenLine);
  asMembers[unit].dist = static_cast<int16_t>(chosenDist);
  asMembers[unit].psObj = psObj;

  // insert the unit into the list
  if (chosenPrev == -1)
  {
    asMembers[unit].next = asLines[chosenLine].member;
    asLines[chosenLine].member = static_cast<int8_t>(unit);
  }
  else
  {
    asMembers[unit].next = asMembers[chosenPrev].next;
    asMembers[chosenPrev].next = static_cast<int8_t>(unit);
  }
}

// re-insert all the units in the formation
void formationReorder(FORMATION* psFormation)
{
  int32_t i;
  F_MEMBER asObjects[F_MAXMEMBERS];
  int32_t xdiff, ydiff;
  int32_t aDist[F_MAXMEMBERS];

  // first find all the units to insert
  F_MEMBER* asMembers = psFormation->asMembers;
  int32_t numObj = 0;
  for (i = 0; i < F_MAXMEMBERS; i++)
  {
    BASE_OBJECT* psObj = asMembers[i].psObj;
    if (psObj != nullptr)
    {
      asObjects[numObj].psObj = psObj;
      xdiff = static_cast<int32_t>(psObj->x) - psFormation->x;
      ydiff = static_cast<int32_t>(psObj->y) - psFormation->y;
      aDist[numObj] = xdiff * xdiff + ydiff * ydiff;
      numObj += 1;
    }
  }

  // create a list in distance order
  int32_t insert = -1;
  for (i = 0; i < numObj; i++)
    if (insert == -1)
    {
      // insert at the start of the list
      asObjects[i].next = -1;
      insert = i;
    }
    else
    {
      int32_t prev = -1;
      for (int32_t curr = insert; curr != -1; curr = asObjects[curr].next)
      {
        if (aDist[i] < aDist[curr])
          break;
        prev = curr;
      }
      if (prev == -1)
      {
        // insert at the start of the list
        asObjects[i].next = static_cast<int8_t>(insert);
        insert = i;
      }
      else
      {
        asObjects[i].next = asObjects[prev].next;
        asObjects[prev].next = static_cast<int8_t>(i);
      }
    }

  // reset the free list
  psFormation->free = 0;
  memset(psFormation->asMembers, 0, sizeof(psFormation->asMembers));
  for (i = 0; i < F_MAXMEMBERS; i++)
    psFormation->asMembers[i].next = static_cast<int8_t>(i + 1);
  psFormation->asMembers[F_MAXMEMBERS - 1].next = -1;
  for (i = 0; i < psFormation->numLines; i++)
    psFormation->asLines[i].member = -1;

  // insert each member again
  while (insert != -1)
  {
    formationFindFree(psFormation, asObjects[insert].psObj, &xdiff, &ydiff);
    insert = asObjects[insert].next;
  }
}

// get a target position to move into a formation
bool formationGetPos(FORMATION* psFormation, BASE_OBJECT* psObj, int32_t* pX, int32_t* pY, bool bCheckLOS)
{
  //,rangeSq;
  int32_t member, x, y;

  // see if the unit is already in the formation
  F_MEMBER* asMembers = psFormation->asMembers;
  for (member = 0; member < F_MAXMEMBERS; member++)
    if (asMembers[member].psObj == psObj)
      break;

  if (member < F_MAXMEMBERS)
    // the unit is already in the formation - return it's current position
    formationCalcPos(psFormation, asMembers[member].line, asMembers[member].dist, &x, &y);
  else if (psFormation->free != -1)
  {
    // add the new object to the members
    psFormation->asMembers[psFormation->free].psObj = psObj;
    psFormation->free = psFormation->asMembers[psFormation->free].next;
    formationReorder(psFormation);

    // find the object
    for (member = 0; member < F_MAXMEMBERS; member++)
      if (asMembers[member].psObj == psObj)
        break;

    // calculate its position
    formationCalcPos(psFormation, asMembers[member].line, asMembers[member].dist, &x, &y);
  }
  else
    return false;

  // check the unit can get to the formation position
  if (bCheckLOS && !fpathTileLOS(psObj->x >> TILE_SHIFT, psObj->y >> TILE_SHIFT, x >> TILE_SHIFT, y >> TILE_SHIFT))
    return false;

  *pX = x;
  *pY = y;

  return true;
}

// See if a unit is a member of a formation (i.e. it has a position assigned)
bool formationMember(FORMATION* psFormation, BASE_OBJECT* psObj)
{
  // see if the unit is already in the formation
  F_MEMBER* asMembers = psFormation->asMembers;
  for (int32_t member = 0; member < F_MAXMEMBERS; member++)
    if (asMembers[member].psObj == psObj)
      return true;

  return false;
}

int32_t formationObjRadius(BASE_OBJECT* psObj)
{
  int32_t radius;
  BODY_STATS* psBdyStats;

  switch (psObj->type)
  {
    case OBJ_DROID:
      radius = 3 * psObj->sDisplay.imd->radius / 2;
      psBdyStats = &asBodyStats[((DROID*)psObj)->asBits[COMP_BODY].nStat];
      switch (psBdyStats->size)
      {
        default: case SIZE_LIGHT:
          radius = fmLtRad;
          break;
        case SIZE_MEDIUM:
          radius = fmMedRad;
          break;
        case SIZE_HEAVY:
          radius = fmHvyRad;
          break;
        case SIZE_SUPER_HEAVY:
          radius = 500;
          break;
      }
      break;
    case OBJ_STRUCTURE:
      radius = psObj->sDisplay.imd->radius / 2;
      break;
    case OBJ_FEATURE:
      radius = psObj->sDisplay.imd->radius / 2;
      break;
    default: ASSERT_TEXT(false,"formationObjRadius: unknown object type");
      radius = 0;
      break;
  }

  return radius;
}
