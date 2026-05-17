#include "pch.h"
#include "Action.h"
#include "Combat.h"
#include "Findpath.h"
#include "Formation.h"
#include "GTime.h"
#include "Geometry.h"
#include "HCI.h"
#include "IntDisplay.h"
#include "Map.h"
#include "Objects.h"
#include "Order.h"
#include "Research.h"
#include "Script.h"
#include "ScriptTabs.h"
#include "Transporter.h"
#include "Visibility.h"
#include "audio_id.h"
#include "mission.h"
#include "multiplay.h"
#include "projectile.h"

/* attack run distance */
#define	VTOL_ATTACK_LENGTH		1000
#define	VTOL_ATTACK_WIDTH		200
#define VTOL_ATTACK_TARDIST		400
#define VTOL_ATTACK_RETURNDIST	700

// turret rotation limits
#define VTOL_TURRET_RLIMIT		315
#define VTOL_TURRET_LLIMIT		45

// time to pause before a droid blows up
#define  ACTION_DESTRUCT_TIME	2000
//#define PITCH_UPPER_LIMIT	60
//#define PITCH_LOWER_LIMIT	-15

#define ACTION_TURRET_ROTATION_RATE 180
#define REPAIR_PITCH_LOWER		30
#define	REPAIR_PITCH_UPPER		-15

//how long to follow a damaged droid around before giving up if don't get near
#define KEEP_TRYING_REPAIR	10000
//how far away the repair droid can be from the damaged droid to function
#define REPAIR_RANGE		(TILE_UNITS * TILE_UNITS * 4)

//how many tiles to pull back
#define PULL_BACK_DIST		10

// data required for any action
struct DROID_ACTION_DATA
{
  DROID_ACTION action;
  uint32_t x, y;
  BASE_OBJECT* psObj;
  BASE_STATS* psStats;
};

// Check if a droid has stoped moving
#define DROID_STOPPED(psDroid) \
	(psDroid->sMove.Status == MOVEINACTIVE || psDroid->sMove.Status == MOVEHOVER || \
	 psDroid->sMove.Status == MOVESHUFFLE)

#define NUM_DIR		8
// Convert a direction into an offset
// dir 0 => x = 0, y = -1
static POINT aDirOffset[NUM_DIR] = {0, 1, -1, 1, -1, 0, -1, -1, 0, -1, 1, -1, 1, 0, 1, 1,};

// choose a landing position for a VTOL when it goes to rearm
bool actionVTOLLandingPos(DROID* psDroid, uint32_t* px, uint32_t* py);

/* Check if a target is at correct range to attack */
bool actionInAttackRange(DROID* psDroid, BASE_OBJECT* psObj)
{
  int32_t rangeSq;
  int32_t longRange;
  SECONDARY_STATE state;

  //if (psDroid->numWeaps == 0)
  if (psDroid->asWeaps[0].nStat == 0)
    return false;

  WEAPON_STATS* psStats = &asWeaponStats[psDroid->asWeaps[0].nStat];

  int32_t dx = static_cast<int32_t>(psDroid->x) - static_cast<int32_t>(psObj->x);
  int32_t dy = static_cast<int32_t>(psDroid->y) - static_cast<int32_t>(psObj->y);
  int32_t dz = static_cast<int32_t>(psDroid->z) - static_cast<int32_t>(psObj->z);

  int32_t radSq = dx * dx + dy * dy;

  if ((psDroid->order == DORDER_ATTACKTARGET) && secondaryGetState(psDroid, DSO_HALTTYPE, &state) && (state == DSS_HALT_HOLD))
  {
    longRange = proj_GetLongRange(psStats, dz);
    rangeSq = longRange * longRange;
  }
  else
  {
    switch (psDroid->secondaryOrder & DSS_ARANGE_MASK)
    {
    case DSS_ARANGE_DEFAULT:
      //if (psStats->shortHit > psStats->longHit)
      if (weaponShortHit(psStats, psDroid->player) > weaponLongHit(psStats, psDroid->player))
        rangeSq = psStats->shortRange * psStats->shortRange;
      else
      {
        longRange = proj_GetLongRange(psStats, dz);
        rangeSq = longRange * longRange;
      }
      break;
    case DSS_ARANGE_SHORT:
      rangeSq = psStats->shortRange * psStats->shortRange;
      break;
    case DSS_ARANGE_LONG:
      longRange = proj_GetLongRange(psStats, dz);
      rangeSq = longRange * longRange;
      break;
    default:
      Fatal("actionInAttackRange: unknown attack range order");
      longRange = proj_GetLongRange(psStats, dz);
      rangeSq = longRange * longRange;
      break;
    }
  }

  /* check max range */
  if (radSq <= rangeSq)
  {
    /* check min range */
    rangeSq = psStats->minRange * psStats->minRange;
    if (radSq >= rangeSq || !proj_Direct(psStats))
      return true;
    return false;
  }

  return false;
}

// check if a target is within weapon range
bool actionInRange(DROID* psDroid, BASE_OBJECT* psObj)
{
  //if (psDroid->numWeaps == 0)
  if (psDroid->asWeaps[0].nStat == 0)
    return false;

  WEAPON_STATS* psStats = &asWeaponStats[psDroid->asWeaps[0].nStat];

  int32_t dx = static_cast<int32_t>(psDroid->x) - static_cast<int32_t>(psObj->x);
  int32_t dy = static_cast<int32_t>(psDroid->y) - static_cast<int32_t>(psObj->y);
  int32_t dz = static_cast<int32_t>(psDroid->z) - static_cast<int32_t>(psObj->z);

  int32_t radSq = dx * dx + dy * dy;

  int32_t longRange = proj_GetLongRange(psStats, dz);
  int32_t rangeSq = longRange * longRange;

  /* check max range */
  if (radSq <= rangeSq)
  {
    /* check min range */
    rangeSq = psStats->minRange * psStats->minRange;
    if (radSq >= rangeSq || !proj_Direct(psStats))
      return true;
    return false;
  }

  return false;
}

// check if a target is inside minimum weapon range
bool actionInsideMinRange(DROID* psDroid, BASE_OBJECT* psObj)
{
  //if (psDroid->numWeaps == 0)
  if (psDroid->asWeaps[0].nStat == 0)
    return false;

  WEAPON_STATS* psStats = &asWeaponStats[psDroid->asWeaps[0].nStat];

  int32_t dx = static_cast<int32_t>(psDroid->x) - static_cast<int32_t>(psObj->x);
  int32_t dy = static_cast<int32_t>(psDroid->y) - static_cast<int32_t>(psObj->y);
  int32_t dz = static_cast<int32_t>(psDroid->z) - static_cast<int32_t>(psObj->z);

  int32_t radSq = dx * dx + dy * dy;

  int32_t minRange = psStats->minRange;
  int32_t rangeSq = minRange * minRange;

  // check min range
  if (radSq <= rangeSq)
    return true;

  return false;
}

// Realign turret
void actionAlignTurret(BASE_OBJECT* psObj)
{
  uint16_t tRot, tPitch, nearest = 0;
  //get the maximum rotation this frame

  //rotation = (psDroid->turretRotRate * frameTime) / (4 * GAME_TICKS_PER_SEC);
  uint32_t rotation = (ACTION_TURRET_ROTATION_RATE * frameTime) / (4 * GAME_TICKS_PER_SEC);
  if (rotation == 0)
    rotation = 1;

  switch (psObj->type)
  {
  case OBJ_DROID:
    tRot = ((DROID*)psObj)->turretRotation;
    tPitch = ((DROID*)psObj)->turretPitch;
    break;
  case OBJ_STRUCTURE:
    tRot = ((STRUCTURE*)psObj)->turretRotation;
    tPitch = ((STRUCTURE*)psObj)->turretPitch;

    // now find the nearest 90 degree angle
    nearest = static_cast<uint16_t>(((tRot + 45) / 90) * 90);
    tRot = static_cast<uint16_t>(((tRot + 360) - nearest) % 360);
    break;
  default:
    Fatal("actionAlignTurret: invalid object type");
    return;
    break;
  }

  if (rotation > 180) //crop to 180 degrees, no point in turning more than all the way round
    rotation = 180;
  if (tRot < 180) // +ve angle 0 - 179 degrees
  {
    if (tRot > rotation)
      tRot = static_cast<uint16_t>(tRot - rotation);
    else
      tRot = 0;
  }
  else //angle greater than 180 rotate in opposite direction
  {
    if (tRot < (360 - rotation))
      tRot = static_cast<uint16_t>(tRot + rotation);
    else
      tRot = 0;
  }
  tRot %= 360;

  // align the turret pitch
  if (tPitch < 180) // +ve angle 0 - 179 degrees
  {
    if (tPitch > rotation / 2)
      tPitch = static_cast<uint16_t>(tPitch - rotation / 2);
    else
      tPitch = 0;
  }
  else // -ve angle rotate in opposite direction
  {
    if (tPitch < (360 - static_cast<int32_t>(rotation) / 2))
      tPitch = static_cast<uint16_t>(tPitch + rotation / 2);
    else
      tPitch = 0;
  }
  tPitch %= 360;

  switch (psObj->type)
  {
  case OBJ_DROID:
    ((DROID*)psObj)->turretRotation = tRot;
    ((DROID*)psObj)->turretPitch = tPitch;
    break;
  case OBJ_STRUCTURE:
    // now adjust back to the nearest 90 degree angle
    tRot = static_cast<uint16_t>((tRot + nearest) % 360);

    ((STRUCTURE*)psObj)->turretRotation = tRot;
    ((STRUCTURE*)psObj)->turretPitch = tPitch;
    break;
  default:
    Fatal("actionAlignTurret: invalid object type");
    break;
  }
}

#define HEAVY_WEAPON_WEIGHT     50000

/* returns true if on target */

//BOOL actionTargetTurret(BASE_OBJECT *psAttacker, BASE_OBJECT *psTarget, UDWORD *pRotation,
//		UDWORD *pPitch, SDWORD rotRate, SDWORD pitchRate, BOOL bDirectFire, BOOL bInvert)
//BOOL actionTargetTurret(BASE_OBJECT *psAttacker, BASE_OBJECT *psTarget, UWORD *pRotation,
//		UWORD *pPitch, SWORD rotRate, SWORD pitchRate, BOOL bDirectFire, BOOL bInvert)
bool actionTargetTurret(BASE_OBJECT* psAttacker, BASE_OBJECT* psTarget, uint16_t* pRotation, uint16_t* pPitch, WEAPON_STATS* psWeapStats,
                        bool bInvert)
{
  int32_t targetPitch;
  int32_t pitchError;
  bool onTarget = false;
  int32_t pitchUpperLimit;
  DROID* psDroid = nullptr;
  //	iVector	muzzle;

  //these are constants now and can be set up at the start of the function
  int16_t rotRate = ACTION_TURRET_ROTATION_RATE;
  int16_t pitchRate = ACTION_TURRET_ROTATION_RATE / 2;

  //added for 22/07/99 upgrade - AB
  if (psWeapStats)
  {
    //extra heavy weapons on some structures need to rotate and pitch more slowly
    if (psWeapStats->weight > HEAVY_WEAPON_WEIGHT)
    {
      rotRate = static_cast<int16_t>((ACTION_TURRET_ROTATION_RATE / 2 - (100 * (psWeapStats->weight - HEAVY_WEAPON_WEIGHT) / psWeapStats->
        weight)));
      pitchRate = static_cast<int16_t>(rotRate / 2);
    }
  }

  int16_t tRotation = *pRotation;
  int16_t tPitch = *pPitch;

  //set the pitch limits based on the weapon stats of the attacker
  int32_t pitchLowerLimit = pitchUpperLimit = 0;
  if (psAttacker->type == OBJ_STRUCTURE)
  {
    pitchLowerLimit = asWeaponStats[((STRUCTURE*)psAttacker)->asWeaps[0].nStat].minElevation;
    pitchUpperLimit = asWeaponStats[((STRUCTURE*)psAttacker)->asWeaps[0].nStat].maxElevation;
  }
  else if (psAttacker->type == OBJ_DROID)
  {
    psDroid = (DROID*)psAttacker;
    if ((psDroid->droidType == DROID_WEAPON) || (psDroid->droidType == DROID_TRANSPORTER) || (psDroid->droidType == DROID_COMMAND) || (
      psDroid->droidType == DROID_CYBORG) || (psDroid->droidType == DROID_CYBORG_SUPER))
    {
      pitchLowerLimit = asWeaponStats[psDroid->asWeaps[0].nStat].minElevation;
      pitchUpperLimit = asWeaponStats[psDroid->asWeaps[0].nStat].maxElevation;
    }
    else if (psDroid->droidType == DROID_REPAIR)
    {
      pitchLowerLimit = REPAIR_PITCH_LOWER;
      pitchUpperLimit = REPAIR_PITCH_UPPER;
    }
  }

  //get the maximum rotation this frame
  rotRate = static_cast<int16_t>(rotRate * frameTime / GAME_TICKS_PER_SEC);
  if (rotRate > 180) //crop to 180 degrees, no point in turning more than all the way round
    rotRate = 180;
  if (rotRate <= 0)
    rotRate = 1;
  pitchRate = static_cast<int16_t>(pitchRate * frameTime / GAME_TICKS_PER_SEC);
  if (pitchRate > 180) //crop to 180 degrees, no point in turning more than all the way round
    pitchRate = 180;
  if (pitchRate <= 0)
    pitchRate = 1;

  //and point the turret at target
  int32_t targetRotation = calcDirection(psAttacker->x, psAttacker->y, psTarget->x, psTarget->y);

  DBP1(("att: rotrate=%d framTime=%d target=%d   startrot=%d ", ACTION_TURRET_ROTATION_RATE,frameTime, targetRotation,tRotation));

  int32_t rotationError = targetRotation - (tRotation + psAttacker->direction);
  //restrict rotationerror to =/- 180 degrees
  while (rotationError > 180) { rotationError -= 360; }

  while (rotationError < -180) { rotationError += 360; }

  if (-rotationError > static_cast<int32_t>(rotRate))
  {
    // subtract rotation
    if (tRotation < rotRate)
      tRotation = static_cast<int16_t>(tRotation + 360 - rotRate);
    else
      tRotation = static_cast<int16_t>(tRotation - rotRate);
  }
  else if (rotationError > static_cast<int32_t>(rotRate))
  {
    // add rotation
    tRotation = static_cast<int16_t>(tRotation + rotRate);
    tRotation %= 360;
  }
  else //roughly there so lock on and fire
  {
    if (static_cast<int32_t>(psAttacker->direction) > targetRotation)
      tRotation = static_cast<int16_t>(targetRotation + 360 - psAttacker->direction);
    else
      tRotation = static_cast<int16_t>(targetRotation - psAttacker->direction);
    DBP1(("locked on target...\n"));
    onTarget = true;
  }
  tRotation %= 360;

  if ((psAttacker->type == OBJ_DROID) && vtolDroid((DROID*)psAttacker))
  {
    // limit the rotation for vtols
    if ((tRotation <= 180) && (tRotation > VTOL_TURRET_LLIMIT))
      tRotation = VTOL_TURRET_LLIMIT;
    else if ((tRotation > 180) && (tRotation < VTOL_TURRET_RLIMIT))
      tRotation = VTOL_TURRET_RLIMIT;
  }

  /* set muzzle pitch if direct fire */
  //	if ( asWeaponStats[psAttacker->asWeaps->nStat].direct == TRUE )
  if (psWeapStats != nullptr && (proj_Direct(psWeapStats) || ((psAttacker->type == OBJ_DROID) && !proj_Direct(psWeapStats) &&
    actionInsideMinRange(psDroid, psDroid->psActionTarget))))
  {
    // difference between muzzle position and droid origin is unlikely to affect aiming
    // particularly as target origin is used
    int32_t dx = psTarget->x - psAttacker->x; //muzzle.x;
    int32_t dy = psTarget->y - psAttacker->y; //muzzle.y;
    int32_t dz = psTarget->z - psAttacker->z; //muzzle.z;

    /* get target distance */
    FRACT fR = sqrt(dx * dx + dy * dy);

    targetPitch = static_cast<int32_t>((RAD_TO_DEG(atan2(dz, fR))));
    if (tPitch > 180)
      tPitch -= 360;

    /* invert calculations for bottom-mounted weapons (i.e. for vtols) */
    if (bInvert)
    {
      tPitch = static_cast<int16_t>(-tPitch);
      targetPitch = -targetPitch;
    }

    pitchError = targetPitch - tPitch;

    if (pitchError < -pitchRate)
    {
      // move down
      tPitch = static_cast<int16_t>(tPitch - pitchRate);
      onTarget = false;
    }
    else if (pitchError > pitchRate)
    {
      // add rotation
      tPitch = static_cast<int16_t>(tPitch + pitchRate);
      onTarget = false;
    }
    else //roughly there so lock on and fire
      tPitch = static_cast<int16_t>(targetPitch);

    /* re-invert result for bottom-mounted weapons (i.e. for vtols) */
    if (bInvert)
      tPitch = static_cast<int16_t>(-tPitch);

    if (tPitch < pitchLowerLimit)
    {
      // move down
      tPitch = static_cast<int16_t>(pitchLowerLimit);
      onTarget = false;
    }
    else if (tPitch > pitchUpperLimit)
    {
      // add rotation
      tPitch = static_cast<int16_t>(pitchUpperLimit);
      onTarget = false;
    }

    if (tPitch < 0)
      tPitch += 360;
  }

  *pRotation = tRotation;
  *pPitch = tPitch;

  DBP1(("endrot=%d\n",tRotation));

  return onTarget;
}

// return whether a droid can see a target to fire on it
bool actionVisibleTarget(DROID* psDroid, BASE_OBJECT* psTarget)
{
  //if (psDroid->numWeaps == 0)
  if ((psDroid->asWeaps[0].nStat == 0) || vtolDroid(psDroid))
    return visibleObject((BASE_OBJECT*)psDroid, psTarget);

  WEAPON_STATS* psStats = &asWeaponStats[psDroid->asWeaps[0].nStat];
  if (proj_Direct(psStats))
  {
    if (visibleObjWallBlock((BASE_OBJECT*)psDroid, psTarget))
      return true;
  }
  else
  {
    // indirect can only attack things they can see unless attacking
    // through a sensor droid - see DORDER_FIRESUPPORT
    if (orderState(psDroid, DORDER_FIRESUPPORT))
    {
      if (psTarget->visible[psDroid->player])
        return true;
    }
    else
    {
      if (visibleObject((BASE_OBJECT*)psDroid, psTarget))
        return true;
    }
  }

  return false;
}

void actionAddVtolAttackRun(DROID* psDroid)
{
  FRACT_D fA;
  int32_t iVNx, iVNy, iA, iX, iY;
  BASE_OBJECT* psTarget;

  if (psDroid->psActionTarget != nullptr)
    psTarget = psDroid->psActionTarget;
  else if (psDroid->psTarget != nullptr)
    psTarget = psDroid->psTarget;
  else
    return;

  /* get normal vector from droid to target */
  iVNx = psTarget->x - psDroid->x;
  iVNy = psTarget->y - psDroid->y;

  /* get magnitude of normal vector */
  fA = sqrt(iVNx * iVNx + iVNy * iVNy);
  iA = MAKEINT(fA);

  /* add waypoint behind target attack length away*/
  iX = psTarget->x + (iVNx * VTOL_ATTACK_LENGTH / iA);
  iY = psTarget->y + (iVNy * VTOL_ATTACK_LENGTH / iA);
  //	orderAddWayPoint( psDroid, iX, iY );

  if (iX <= 0 || iY <= 0 || iX > static_cast<int32_t>(GetWidthOfMap() << TILE_SHIFT) || iY > static_cast<int32_t>(GetHeightOfMap() <<
    TILE_SHIFT))
    DebugTrace("*** actionAddVtolAttackRun: run off map! ***\n");
  else
    moveDroidToDirect(psDroid, iX, iY);

  /* update attack run count - done in projectile.c now every time a bullet is fired*/
  //psDroid->sMove.iAttackRuns++;
}

void actionUpdateVtolAttack(DROID* psDroid)
{
  WEAPON_STATS* psWeapStats = nullptr;

  /* don't do attack runs whilst returning to base */
  if (psDroid->order == DORDER_RTB)
    return;

  //if (psDroid->numWeaps > 0)
  if (psDroid->asWeaps[0].nStat > 0)
    psWeapStats = &asWeaponStats[psDroid->asWeaps[0].nStat];

  /* order back to base after fixed number of attack runs */
  if (psWeapStats != nullptr)
  {
    //if ( psDroid->sMove.iAttackRuns >= psWeapStats->vtolAttackRuns )
    if (vtolEmpty(psDroid))
    {
      moveToRearm(psDroid);
      return;
    }
  }

  /* circle around target if hovering and not cyborg */
  if (psDroid->sMove.Status == MOVEHOVER &&
    //psDroid->droidType != DROID_CYBORG    )
    !cyborgDroid(psDroid))
    actionAddVtolAttackRun(psDroid);
}

void actionUpdateTransporter(DROID* psDroid)
{
  //check if transporter has arrived
  if (updateTransporter(psDroid))
  {
    // Got to destination
    psDroid->action = DACTION_NONE;
    return;
  }

  //check the target hasn't become one the same player ID - Electronic Warfare
  if (psDroid->psActionTarget != nullptr && psDroid->player == psDroid->psActionTarget->player)
    psDroid->psActionTarget = nullptr;

  /* check for weapon */
  //if ( psDroid->numWeaps > 0 )
  if (psDroid->asWeaps[0].nStat > 0)
  {
    if (psDroid->psActionTarget == nullptr)
      aiNearestTarget(psDroid, &psDroid->psActionTarget);

    if (psDroid->psActionTarget != nullptr)
    {
      if (visibleObject((BASE_OBJECT*)psDroid, psDroid->psActionTarget))
      {
        /*if (actionTargetTurret((BASE_OBJECT*)psDroid, psDroid->psActionTarget,
          &(psDroid->turretRotation), &(psDroid->turretPitch),
          psDroid->turretRotRate, (SWORD)(psDroid->turretRotRate/2),
          //asWeaponStats[psDroid->asWeaps->nStat].direct))
          proj_Direct(&asWeaponStats[psDroid->asWeaps->nStat]),
          TRUE))*/
        if (actionTargetTurret((BASE_OBJECT*)psDroid, psDroid->psActionTarget, &(psDroid->turretRotation), &(psDroid->turretPitch),
                               &asWeaponStats[psDroid->asWeaps->nStat], true))
          // In range - fire !!!
          combFire(psDroid->asWeaps, (BASE_OBJECT*)psDroid, psDroid->psActionTarget);
      }
      else
      // lost the target
        psDroid->psActionTarget = nullptr;
    }
  }
}

// calculate a position for units to pull back to if they
// need to increase the range between them and a target
void actionCalcPullBackPoint(BASE_OBJECT* psObj, BASE_OBJECT* psTarget, int32_t* px, int32_t* py)
{
  // get the vector from the target to the object
  int32_t xdiff = static_cast<int32_t>(psObj->x) - static_cast<int32_t>(psTarget->x);
  int32_t ydiff = static_cast<int32_t>(psObj->y) - static_cast<int32_t>(psTarget->y);
  int32_t len = static_cast<int32_t>(iSQRT(xdiff*xdiff + ydiff*ydiff));

  if (len == 0)
  {
    xdiff = TILE_UNITS;
    ydiff = TILE_UNITS;
  }
  else
  {
    xdiff = (xdiff * TILE_UNITS) / len;
    ydiff = (ydiff * TILE_UNITS) / len;
  }

  // create the position
  *px = static_cast<int32_t>(psObj->x) + xdiff * PULL_BACK_DIST;
  *py = static_cast<int32_t>(psObj->y) + ydiff * PULL_BACK_DIST;
}

// check whether a droid is in the neighboring tile to a build position
bool actionReachedBuildPos(DROID* psDroid, int32_t x, int32_t y, BASE_STATS* psStats)
{
  int32_t width, breadth;

  // do all calculations in half tile units so that
  // the droid moves to within half a tile of the target
  // NOT ANY MORE - JOHN
  int32_t dx = psDroid->x >> TILE_SHIFT;
  int32_t dy = psDroid->y >> TILE_SHIFT;

  if (StatIsStructure(psStats))
  {
    width = static_cast<STRUCTURE_STATS*>(psStats)->baseWidth;
    breadth = static_cast<STRUCTURE_STATS*>(psStats)->baseBreadth;
  }
  else
  {
    width = static_cast<FEATURE_STATS*>(psStats)->baseWidth;
    breadth = static_cast<FEATURE_STATS*>(psStats)->baseBreadth;
  }

  int32_t tx = x >> (TILE_SHIFT);
  int32_t ty = y >> (TILE_SHIFT);

  // move the x,y to the top left of the structure
  tx -= width / 2;
  ty -= breadth / 2;

  if ((dx == (tx - 1)) || (dx == (tx + width)))
  {
    // droid could be at either the left or the right
    if ((dy >= (ty - 1)) && (dy <= (ty + breadth)))
      return true;
  }
  else if ((dy == (ty - 1)) || (dy == (ty + breadth)))
  {
    // droid could be at either the top or the bottom
    if ((dx >= (tx - 1)) && (dx <= (tx + width)))
      return true;
  }

  return false;
}

// check if a droid is on the foundations of a new building
bool actionDroidOnBuildPos(DROID* psDroid, int32_t x, int32_t y, BASE_STATS* psStats)
{
  int32_t width, breadth;

  int32_t dx = psDroid->x >> TILE_SHIFT;
  int32_t dy = psDroid->y >> TILE_SHIFT;
  if (StatIsStructure(psStats))
  {
    width = static_cast<STRUCTURE_STATS*>(psStats)->baseWidth;
    breadth = static_cast<STRUCTURE_STATS*>(psStats)->baseBreadth;
  }
  else
  {
    width = static_cast<FEATURE_STATS*>(psStats)->baseWidth;
    breadth = static_cast<FEATURE_STATS*>(psStats)->baseBreadth;
  }

  int32_t tx = (x >> (TILE_SHIFT)) - (width / 2);
  int32_t ty = (y >> (TILE_SHIFT)) - (breadth / 2);

  if ((dx >= tx) && (dx < tx + width) && (dy >= ty) && (dy < ty + breadth))
    return true;

  return false;
}

// return the position of a players home base
void actionHomeBasePos(int32_t player, int32_t* px, int32_t* py)
{
  ASSERT_TEXT(player >= 0 && player < MAX_PLAYERS, "actionHomeBasePos: invalide player number");

  for (STRUCTURE* psStruct : apsStructLists[player])
  {
    if (psStruct->pStructureType->type == REF_HQ)
    {
      *px = static_cast<int32_t>(psStruct->x);
      *py = static_cast<int32_t>(psStruct->y);
      return;
    }
  }

  *px = getLandingX(player);
  *py = getLandingY(player);
}

// tell the action system of a potential location for walls blocking routing
bool actionRouteBlockingPos(DROID* psDroid, int32_t tx, int32_t ty)
{
  if (vtolDroid(psDroid) || ((psDroid->order != DORDER_MOVE) && (psDroid->order != DORDER_SCOUT)))
    return false;

  // see if there is a wall to attack around the location
  STRUCTURE* psWall = nullptr;
  for (int32_t i = tx - 1; i <= tx + 1; i++)
  {
    for (int32_t j = ty - 1; j <= ty + 1; j++)
    {
      if (tileOnMap(i, j))
      {
        MAPTILE* psTile = mapTile(i, j);
        if (psTile->tileInfoBits & BITS_WALL)
        {
          psWall = getTileStructure(i, j);
          if (psWall->player != psDroid->player)
            goto done;
          psWall = nullptr;
        }
      }
    }
  }

done:
  if (psWall != nullptr)
  {
    if (psDroid->order == DORDER_MOVE)
      psDroid->order = DORDER_MOVE_ATTACKWALL;
    else if (psDroid->order == DORDER_SCOUT)
      psDroid->order = DORDER_SCOUT_ATTACKWALL;
    psDroid->psTarget = (BASE_OBJECT*)psWall;
    return true;
  }

  return false;
}

#define	VTOL_ATTACK_AUDIO_DELAY		(3*GAME_TICKS_PER_SEC)

// Update the action state for a droid 
void actionUpdateDroid(DROID* psDroid)
{
  //	UDWORD				structX,structY;
  uint32_t droidX, droidY;
  uint32_t tlx, tly;
  STRUCTURE* psStruct;
  STRUCTURE_STATS* psStructStats;
  BASE_OBJECT* psTarget = psDroid->psTarget; //, *psObj;
  WEAPON_STATS* psWeapStats;
  int32_t dirDiff, pbx, pby;
  int32_t xdiff;
  int32_t ydiff;
  int32_t rangeSq;
  SECONDARY_STATE state;
  PROPULSION_STATS* psPropStats;
  bool bChaseBloke, bInvert;
  FEATURE* psNextWreck;
  bool (*actionUpdateFunc)(DROID* psDroid) = nullptr;
  int32_t moveAction;
#ifdef DEBUG_GROUP0
  DROID_ACTION prevAction;
#endif
  bool bDoHelpBuild;
  MAPTILE* psTile;

  psPropStats = &asPropulsionStats[psDroid->asBits[COMP_PROPULSION].nStat];

  ASSERT_TEXT(psDroid->turretRotation < 360, "turretRotation out of range");
  ASSERT_TEXT(psDroid->direction < 360, "unit direction out of range");

  /* check whether turret inverted for actionTargetTurret */
  //if ( psDroid->droidType != DROID_CYBORG &&
  if (!cyborgDroid(psDroid) && psPropStats->propulsionType == LIFT)
    bInvert = true;
  else
    bInvert = false;

  // clear the target if it has died
  if (psDroid->psActionTarget && psDroid->psActionTarget->died)
  {
    psDroid->psActionTarget = nullptr;
    if ((psDroid->action != DACTION_MOVEFIRE) && (psDroid->action != DACTION_TRANSPORTIN) && (psDroid->action != DACTION_TRANSPORTOUT))
    {
      psDroid->action = DACTION_NONE;
      //if Vtol - return to rearm pad
      if (vtolDroid(psDroid))
        moveToRearm(psDroid);
    }
  }

  //if the droid has been attacked by an EMP weapon, it is temporarily disabled
  if (psDroid->lastHitWeapon == WSC_EMP)
  {
    if (gameTime - psDroid->timeLastHit > EMP_DISABLE_TIME)
    {
      //the actionStarted time needs to be adjusted
      psDroid->actionStarted += (gameTime - psDroid->timeLastHit);
      //reset the lastHit parameters
      psDroid->timeLastHit = 0;
      psDroid->lastHitWeapon = UINT32_MAX;
    }
    else
    //get out without updating
      return;
  }

  //if (psDroid->numWeaps > 0)
  if (psDroid->asWeaps[0].nStat > 0)
    psWeapStats = &asWeaponStats[psDroid->asWeaps[0].nStat];
  else
    psWeapStats = nullptr;

#ifdef DEBUG_GROUP0
  prevAction = psDroid->action;
#endif
  switch (psDroid->action)
  {
  case DACTION_NONE:
  case DACTION_WAITFORREPAIR:
    // doing nothing
    //since not doing anything, see if need to self repair
    if (selfRepairEnabled(psDroid->player))
    {
      //wait for 1 second to give the repair facility a chance to do the repair work
      if (gameTime - psDroid->actionStarted > GAME_TICKS_PER_SEC)
        droidSelfRepair(psDroid);
    }
    break;
  case DACTION_WAITDURINGREPAIR:
    // don't want to be in a formation for this move
    if (psDroid->sMove.psFormation != nullptr)
    {
      formationLeave(psDroid->sMove.psFormation, (BASE_OBJECT*)psDroid);
      psDroid->sMove.psFormation = nullptr;
    }
    // move back to the repair facility if necessary
    if (DROID_STOPPED(psDroid) && !actionReachedBuildPos(psDroid, psDroid->psTarget->x, psDroid->psTarget->y,
                                                         ((STRUCTURE*)psDroid->psTarget)->pStructureType))
      moveDroidToNoFormation(psDroid, psDroid->psTarget->x, psDroid->psTarget->y);
    break;
  case DACTION_TRANSPORTWAITTOFLYIN:
    //if we're moving droids to safety and currently waiting to fly back in, see if time is up
    if (psDroid->player == selectedPlayer && getDroidsToSafetyFlag())
    {
      if (static_cast<int32_t>(mission.ETA - (gameTime - missionGetReinforcementTime())) <= 0)
      {
        if (!droidRemove(psDroid, mission.apsDroidLists))
          Fatal("actionUpdate: Unable to remove transporter from mission list");
        addDroid(psDroid, apsDroidLists);
        //set the x/y up since they were set to INVALID_XY when moved offWorld
        missionGetTransporterExit(selectedPlayer, (uint16_t*)&droidX, (uint16_t*)&droidY);
        psDroid->x = static_cast<uint16_t>(droidX);
        psDroid->y = static_cast<uint16_t>(droidY);
        //fly Transporter back to get some more droids
        orderDroidLoc(psDroid, DORDER_TRANSPORTIN, getLandingX(selectedPlayer), getLandingY(selectedPlayer));
      }
      else
      {
        /*if we're currently moving units to safety and waiting to fly 
        back in - check there is something to fly back for!*/
        if (!missionDroidsRemaining(selectedPlayer))
          //the script can call startMission for this callback for offworld missions
          eventFireCallbackTrigger(static_cast<TRIGGER_TYPE>(CALL_START_NEXT_LEVEL));
      }
    }
    break;

  case DACTION_MOVE:
    // moving to a location
    if (DROID_STOPPED(psDroid))
      // Got to destination
      psDroid->action = DACTION_NONE;
      //if vtol and offworld and empty - 'magic' it back home!
      /*			alternatively - lets not - John.
      if (vtolEmpty(psDroid) && missionIsOffworld())
      {
        //check has reached LZ
        xdiff = (SDWORD)psDroid->x - (SDWORD)psDroid->actionX;
        ydiff = (SDWORD)psDroid->y - (SDWORD)psDroid->actionY;
        if (xdiff*xdiff + ydiff*ydiff <= TILE_UNITS*TILE_UNITS)
        {
          //magic! - take droid out of list and add to one back at home base
          if (droidRemove(psDroid, apsDroidLists))
                    {
                        //only add to mission lists if successfully removed from current droid lists
              addDroid(psDroid, mission.apsDroidLists);
              //make sure fully armed etc by time back at home
              mendVtol(psDroid);
              addConsoleMessage("VTOL MAGIC!",DEFAULT_JUSTIFY);
                    }
                    //else the droid should be dead!
        }
        else
        {
          //re-order the droid back to the LZ
          orderDroidLoc(psDroid, DORDER_MOVE, getLandingX(psDroid->player), 
            getLandingY(psDroid->player));
        }
      }*/

      /*		else if(secondaryGetState(psDroid, DSO_HALTTYPE, &state) && (state == DSS_HALT_HOLD))
    {
      psDroid->action = DACTION_NONE;		// hold is set, stop moving.
      moveStopDroid(psDroid);
    }*/

      /*		else if ((psDroid->order == DORDER_SCOUT) &&
               aiNearestTarget(psDroid, &psObj))
          {
            if (psDroid->numWeaps > 0)
            {
              orderDroidObj(psDroid, DORDER_ATTACK, psObj);
            }
            else
            {
              orderDroid(psDroid, DORDER_STOP);
            }
          }*/

      //else if (psDroid->numWeaps > 0 &&
    else if (!vtolDroid(psDroid) && psDroid->asWeaps[0].nStat > 0 && psWeapStats->rotate && psWeapStats->fireOnMove != FOM_NO &&
      aiNearestTarget(psDroid, &psDroid->psActionTarget))
    {
      if (secondaryGetState(psDroid, DSO_ATTACK_LEVEL, &state))
      {
        if (state == DSS_ALEV_ALWAYS)
          psDroid->action = DACTION_MOVEFIRE;
      }
      else
        psDroid->action = DACTION_MOVEFIRE;
    }
    break;
  case DACTION_RETURNTOPOS:
  case DACTION_FIRESUPPORT_RETREAT:
    if (DROID_STOPPED(psDroid))
      // Got to destination
      psDroid->action = DACTION_NONE;
    /*		else if(secondaryGetState(psDroid, DSO_HALTTYPE, &state) && (state == DSS_HALT_HOLD))
      {
        psDroid->action = DACTION_NONE;		// hold is set, stop moving.
        moveStopDroid(psDroid);
      }*/
    break;
  case DACTION_TRANSPORTIN:
  case DACTION_TRANSPORTOUT:
    actionUpdateTransporter(psDroid);
    break;
  case DACTION_MOVEFIRE:
    //check if vtol that its armed
    if (vtolEmpty(psDroid))
      moveToRearm(psDroid);
    // firing on something while moving
    if (DROID_STOPPED(psDroid))
      // Got to desitination
      psDroid->action = DACTION_NONE;
    else if ((psDroid->psActionTarget == nullptr) || !validTarget((BASE_OBJECT*)psDroid, psDroid->psActionTarget) || (
      secondaryGetState(psDroid, DSO_ATTACK_LEVEL, &state) && (state != DSS_ALEV_ALWAYS)))
      // Target lost
      psDroid->action = DACTION_MOVE;
      //if Vtol - return to rearm pad
      /*if (vtolDroid(psDroid))
            {
          moveToRearm(psDroid);
            }*/
      //check the target hasn't become one the same player ID - Electronic Warfare
    else if (electronicDroid(psDroid) && (psDroid->player == psDroid->psActionTarget->player))
    {
      psDroid->psActionTarget = nullptr;
      psDroid->action = DACTION_NONE;
    }
    else
    {
      if (visibleObject((BASE_OBJECT*)psDroid, psDroid->psActionTarget))
      {
        /*if (actionTargetTurret((BASE_OBJECT*)psDroid, psDroid->psActionTarget,
                    &(psDroid->turretRotation), &(psDroid->turretPitch),
                    psDroid->turretRotRate, (SWORD)(psDroid->turretRotRate/2),
                    //asWeaponStats[psDroid->asWeaps->nStat].direct))
                    proj_Direct(&asWeaponStats[psDroid->asWeaps->nStat]),
                    bInvert))*/
        if (actionTargetTurret((BASE_OBJECT*)psDroid, psDroid->psActionTarget, &(psDroid->turretRotation), &(psDroid->turretPitch),
                               &asWeaponStats[psDroid->asWeaps->nStat], bInvert))
          // In range - fire !!!
          combFire(psDroid->asWeaps, (BASE_OBJECT*)psDroid, psDroid->psActionTarget);
      }
      else
      {
        // lost the target
        psDroid->action = DACTION_MOVE;
        psDroid->psActionTarget = nullptr;
      }
    }

    //check its a VTOL unit since adding Transporter's into multiPlayer
    /* check vtol attack runs */
    //if ( psPropStats->propulsionType == LIFT )
    if (vtolDroid(psDroid))
      actionUpdateVtolAttack(psDroid);

    break;

  case DACTION_ATTACK: ASSERT_TEXT(psDroid->psActionTarget != NULL, "actionUpdateUnit: target is NULL while attacking");

    // don't wan't formations for this one
    if (psDroid->sMove.psFormation)
    {
      formationLeave(psDroid->sMove.psFormation, (BASE_OBJECT*)psDroid);
      psDroid->sMove.psFormation = nullptr;
    }

    //check the target hasn't become one the same player ID - Electronic Warfare
    if ((electronicDroid(psDroid) && (psDroid->player == psDroid->psActionTarget->player)) || !validTarget((BASE_OBJECT*)psDroid,
      psDroid->psActionTarget)) // ||
    //			(secondaryGetState(psDroid, DSO_ATTACK_LEVEL, &state) && (state != DSS_ALEV_ALWAYS)))
    {
      psDroid->psActionTarget = nullptr;
      psDroid->action = DACTION_NONE;
    }
    else if (actionVisibleTarget(psDroid, psDroid->psActionTarget) && actionInAttackRange(psDroid, psDroid->psActionTarget))
    {
      if (!psWeapStats->rotate)
      {
        int32_t targetDir;
        // no rotating turret - need to check aligned with target
        targetDir = calcDirection(psDroid->x, psDroid->y, psDroid->psActionTarget->x, psDroid->psActionTarget->y);
        dirDiff = labs(targetDir - static_cast<int32_t>(psDroid->direction));
      }
      else
        dirDiff = 0;
      if (dirDiff > FIXED_TURRET_DIR)
      {
        if (psDroid->sMove.Status != MOVESHUFFLE)
        {
          psDroid->action = DACTION_ROTATETOATTACK;
          moveTurnDroid(psDroid, psDroid->psActionTarget->x, psDroid->psActionTarget->y);
        }
      }
      else if (!psWeapStats->rotate ||
        /*actionTargetTurret((BASE_OBJECT*)psDroid, psDroid->psActionTarget,
                  &(psDroid->turretRotation), &(psDroid->turretPitch),
                  psDroid->turretRotRate, (SWORD)(psDroid->turretRotRate/2),
                  //asWeaponStats[psDroid->asWeaps->nStat].direct))
                  proj_Direct(&asWeaponStats[psDroid->asWeaps->nStat]),
                  bInvert))*/
        actionTargetTurret((BASE_OBJECT*)psDroid, psDroid->psActionTarget, &(psDroid->turretRotation), &(psDroid->turretPitch),
                           &asWeaponStats[psDroid->asWeaps->nStat], bInvert))
        /* In range - fire !!! */
        combFire(psDroid->asWeaps, (BASE_OBJECT*)psDroid, psDroid->psActionTarget);
    }
    else
    {
      if (((psDroid->order == DORDER_ATTACKTARGET || psDroid->order == DORDER_FIRESUPPORT) &&
        secondaryGetState(psDroid, DSO_HALTTYPE, &state) && (state == DSS_HALT_HOLD)) || (!vtolDroid(psDroid) &&
        orderStateObj(psDroid, DORDER_FIRESUPPORT, &psTarget) && (psTarget->type == OBJ_STRUCTURE)))
        // don't move if on hold or firesupport for a sensor tower
        psDroid->action = DACTION_NONE; // holding, cancel the order.
      else
        psDroid->action = DACTION_MOVETOATTACK; // out of range - chase it
    }

    break;

  case DACTION_VTOLATTACK:
    //check if vtol that its armed
    if ((vtolEmpty(psDroid)) || (psDroid->psActionTarget == nullptr) ||
      //check the target hasn't become one the same player ID - Electronic Warfare
      (electronicDroid(psDroid) && (psDroid->player == psDroid->psActionTarget->player)) || !validTarget((BASE_OBJECT*)psDroid,
        psDroid->psActionTarget)) // ||
    //			 (secondaryGetState(psDroid, DSO_ATTACK_LEVEL, &state) && (state != DSS_ALEV_ALWAYS)))
    {
      moveToRearm(psDroid);
      break;
    }

    if (actionVisibleTarget(psDroid, psDroid->psActionTarget))
    {
      if (actionInRange(psDroid, psDroid->psActionTarget))
      {
#ifndef COVERMOUNT
        if (psDroid->player == selectedPlayer)
          audio_QueueTrackMinDelay(ID_SOUND_COMMENCING_ATTACK_RUN2, VTOL_ATTACK_AUDIO_DELAY);
#endif

        if (actionTargetTurret((BASE_OBJECT*)psDroid, psDroid->psActionTarget, &(psDroid->turretRotation), &(psDroid->turretPitch),
                               &asWeaponStats[psDroid->asWeaps->nStat], bInvert))
          // In range - fire !!!
          combFire(psDroid->asWeaps, (BASE_OBJECT*)psDroid, psDroid->psActionTarget);
      }
      else
      {
        actionTargetTurret((BASE_OBJECT*)psDroid, psDroid->psActionTarget, &(psDroid->turretRotation), &(psDroid->turretPitch),
                           &asWeaponStats[psDroid->asWeaps->nStat], bInvert);
      }
    }
    /*		else
        {
          // lost the target
          psDroid->action = DACTION_MOVETOATTACK;
          moveDroidTo(psDroid, psDroid->psActionTarget->x, psDroid->psActionTarget->y);
        }*/

    /* check vtol attack runs */
    //		actionUpdateVtolAttack( psDroid );

    /* circle around target if hovering and not cyborg */
    if (DROID_STOPPED(psDroid))
      actionAddVtolAttackRun(psDroid);
    else
    {
      // if the vtol is close to the target, go around again
      xdiff = static_cast<int32_t>(psDroid->x) - static_cast<int32_t>(psDroid->psActionTarget->x);
      ydiff = static_cast<int32_t>(psDroid->y) - static_cast<int32_t>(psDroid->psActionTarget->y);
      rangeSq = xdiff * xdiff + ydiff * ydiff;
      if (rangeSq < (VTOL_ATTACK_TARDIST * VTOL_ATTACK_TARDIST))
      {
        // don't do another attack run if already moving away from the target
        xdiff = psDroid->sMove.DestinationX - static_cast<int32_t>(psDroid->psActionTarget->x);
        ydiff = psDroid->sMove.DestinationY - static_cast<int32_t>(psDroid->psActionTarget->y);
        if ((xdiff * xdiff + ydiff * ydiff) < (VTOL_ATTACK_TARDIST * VTOL_ATTACK_TARDIST))
          actionAddVtolAttackRun(psDroid);
      }
      // if the vtol is far enough away head for the target again
      //			else if (rangeSq > (VTOL_ATTACK_RETURNDIST*VTOL_ATTACK_RETURNDIST))
      else if (rangeSq > static_cast<int32_t>(psWeapStats->longRange * psWeapStats->longRange))
      {
        // don't do another attack run if already heading for the target
        xdiff = psDroid->sMove.DestinationX - static_cast<int32_t>(psDroid->psActionTarget->x);
        ydiff = psDroid->sMove.DestinationY - static_cast<int32_t>(psDroid->psActionTarget->y);
        if ((xdiff * xdiff + ydiff * ydiff) > (VTOL_ATTACK_TARDIST * VTOL_ATTACK_TARDIST))
          moveDroidToDirect(psDroid, psDroid->psActionTarget->x, psDroid->psActionTarget->y);
      }
    }
    break;

  case DACTION_MOVETOATTACK: DBP1(("MOVETOATTACK - %x\n",psDroid));

    // don't wan't formations for this one
    if (psDroid->sMove.psFormation)
    {
      formationLeave(psDroid->sMove.psFormation, (BASE_OBJECT*)psDroid);
      psDroid->sMove.psFormation = nullptr;
    }

    // send vtols back to rearm
    if (vtolDroid(psDroid) && vtolEmpty(psDroid))
    {
      moveToRearm(psDroid);
      break;
    }

    //check the target hasn't become one the same player ID - Electronic Warfare
    if ((electronicDroid(psDroid) && (psDroid->player == psDroid->psActionTarget->player)) || !validTarget((BASE_OBJECT*)psDroid,
      psDroid->psActionTarget)) // ||
    //			(secondaryGetState(psDroid, DSO_ATTACK_LEVEL, &state) && (state != DSS_ALEV_ALWAYS)))
    {
      psDroid->psActionTarget = nullptr;
      psDroid->action = DACTION_NONE;
    }
    else
    {
      if (actionVisibleTarget(psDroid, psDroid->psActionTarget))
      {
        if (psWeapStats->rotate)
        {
          /*actionTargetTurret((BASE_OBJECT*)psDroid, psDroid->psActionTarget,
                      &(psDroid->turretRotation), &(psDroid->turretPitch),
                      psDroid->turretRotRate, (SWORD)(psDroid->turretRotRate/2),
                      //asWeaponStats[psDroid->asWeaps->nStat].direct);
                      proj_Direct(&asWeaponStats[psDroid->asWeaps->nStat]),
                      bInvert);*/
          actionTargetTurret((BASE_OBJECT*)psDroid, psDroid->psActionTarget, &(psDroid->turretRotation), &(psDroid->turretPitch),
                             &asWeaponStats[psDroid->asWeaps->nStat], bInvert);
        }

        bChaseBloke = false;
        if (!vtolDroid(psDroid) && psDroid->psActionTarget->type == OBJ_DROID && ((DROID*)psDroid->psActionTarget)->droidType ==
          DROID_PERSON && psWeapStats->fireOnMove != FOM_NO)
          bChaseBloke = true;

        if (actionInAttackRange(psDroid, psDroid->psActionTarget) && !bChaseBloke)
        {
          /* Stop the droid moving any closer */
          //				    ASSERT_TEXT(psDroid->x != 0 && psDroid->y != 0,
          //						"moveUpdateUnit: Unit at (0,0)"));

          /* init vtol attack runs count if necessary */
          if (psPropStats->propulsionType == LIFT)
            psDroid->action = DACTION_VTOLATTACK;
          //actionAddVtolAttackRun( psDroid );
          //actionUpdateVtolAttack( psDroid );
          else
          {
            moveStopDroid(psDroid);

            if (psWeapStats->rotate)
              psDroid->action = DACTION_ATTACK;
            else
            {
              psDroid->action = DACTION_ROTATETOATTACK;
              moveTurnDroid(psDroid, psDroid->psActionTarget->x, psDroid->psActionTarget->y);
            }
          }
        }
        else if (actionInRange(psDroid, psDroid->psActionTarget))
          // fire while closing range
          combFire(psDroid->asWeaps, (BASE_OBJECT*)psDroid, psDroid->psActionTarget);
      }
      else
      {
        if ((psDroid->turretRotation != 0) || (psDroid->turretPitch != 0))
          actionAlignTurret((BASE_OBJECT*)psDroid);
      }
      if (DROID_STOPPED(psDroid) && psDroid->action != DACTION_ATTACK)
      {
        /* Stopped moving but haven't reached the target - possibly move again */

        if ((psDroid->order == DORDER_ATTACKTARGET) && secondaryGetState(psDroid, DSO_HALTTYPE, &state) && (state == DSS_HALT_HOLD))
          psDroid->action = DACTION_NONE; // on hold, give up.
        else if (actionInsideMinRange(psDroid, psDroid->psActionTarget))
        {
          if (proj_Direct(psWeapStats))
          {
            // try and extend the range
            actionCalcPullBackPoint((BASE_OBJECT*)psDroid, psDroid->psActionTarget, &pbx, &pby);
            moveDroidTo(psDroid, pbx, pby);
          }
          else
          {
            if (psWeapStats->rotate)
              psDroid->action = DACTION_ATTACK;
            else
            {
              psDroid->action = DACTION_ROTATETOATTACK;
              moveTurnDroid(psDroid, psDroid->psActionTarget->x, psDroid->psActionTarget->y);
            }
          }
        }
        else
        // try to close the range
          moveDroidTo(psDroid, psDroid->psActionTarget->x, psDroid->psActionTarget->y);
      }
    }
    break;

  case DACTION_SULK:
    // unable to route to target ... don't do anything aggressive until time is up
    // we need to do something defensive at this point ???
    //if (gameTime>psDroid->actionHeight)				// actionHeight is used here for the ending time for this action

    //hmmm, hope this doesn't cause any problems!
    if (gameTime > psDroid->actionStarted)
    {
      DBP0(("sulk over.. %p\n",psDroid));
      psDroid->action = DACTION_NONE;
      // Sulking is over lets get back to the action ... is this all I need to do to get it back into the action?
    }
    break;

  case DACTION_ROTATETOATTACK:
    //		if (DROID_STOPPED(psDroid))
    if (psDroid->sMove.Status != MOVETURNTOTARGET)
      psDroid->action = DACTION_ATTACK;
    break;
  case DACTION_MOVETOBUILD:
    // The droid cannot be in a formation
    if (psDroid->sMove.psFormation != nullptr)
    {
      formationLeave(psDroid->sMove.psFormation, (BASE_OBJECT*)psDroid);
      psDroid->sMove.psFormation = nullptr;
    }

    // moving to a location to build a structure
    if (actionReachedBuildPos(psDroid, psDroid->orderX, psDroid->orderY, psDroid->psTarStats) && !actionDroidOnBuildPos(
      psDroid, psDroid->orderX, psDroid->orderY, psDroid->psTarStats))
    {
      moveStopDroid(psDroid);
      /*			xdiff = (SDWORD)psDroid->x - (SDWORD)psDroid->actionX;
            ydiff = (SDWORD)psDroid->y - (SDWORD)psDroid->actionY;
            if ( xdiff*xdiff + ydiff*ydiff >= TILE_UNITS*TILE_UNITS )
            {
              DBP2(("DACTION_MOVETOBUILD: new location\n"));
              // Couldn't reach destination - try and find a new one
              if (actionNewBuildPos(psDroid, &droidX,&droidY))
              {
                psDroid->actionX = droidX;
                psDroid->actionY = droidY;
                moveDroidTo(psDroid, droidX,droidY);	
              }
              else
              {
                DBP2(("DACTION_MOVETOBUILD: giving up\n"));
                psDroid->action = DACTION_NONE;
              }
            }
            else*/
      {
        bDoHelpBuild = false;

        // Got to destination - start building
        psStructStats = static_cast<STRUCTURE_STATS*>(psDroid->psTarStats);
        if (psDroid->order == DORDER_BUILD && (psDroid->psTarget == nullptr))
        //					&&  ( 
        //					psStructStats->type != REF_WALL || 
        //					psStructStats->type != REF_WALLCORNER))
        //psDroid->order == DORDER_LINEBUILD)
        {
          // Starting a new structure
          // calculate the top left of the structure
          tlx = static_cast<int32_t>(psDroid->orderX) - static_cast<int32_t>(psStructStats->baseWidth * TILE_UNITS) / 2;
          tly = static_cast<int32_t>(psDroid->orderY) - static_cast<int32_t>(psStructStats->baseBreadth * TILE_UNITS) / 2;
          //					tlx = tlx >> TILE_UNITS;
          //					tly = tly >> TILE_UNITS;

          //need to check if something has already started building here?
          //unless its a module!
          if (IsStatExpansionModule(psStructStats))
          {
            DBP2(("DACTION_MOVETOBUILD: setUpBuildModule\n"));
            setUpBuildModule(psDroid);
          }
          else if (TILE_HAS_STRUCTURE(mapTile(psDroid->orderX >> TILE_SHIFT, psDroid->orderY >> TILE_SHIFT)))
          {
            // structure on the build location - see if it is the same type
            psStruct = getTileStructure(psDroid->orderX >> TILE_SHIFT, psDroid->orderY >> TILE_SHIFT);
            if (psStruct->pStructureType == static_cast<STRUCTURE_STATS*>(psDroid->psTarStats))
            {
              // same type - do a help build
              psDroid->psTarget = (BASE_OBJECT*)psStruct;
              bDoHelpBuild = true;
            }
            else if ((psStruct->pStructureType->type == REF_WALL || psStruct->pStructureType->type == REF_WALLCORNER) && static_cast<
              STRUCTURE_STATS*>(psDroid->psTarStats)->type == REF_DEFENSE)
            {
              // building a gun tower over a wall - OK
              if (droidStartBuild(psDroid))
              {
                DBP2(("DACTION_MOVETOBUILD: start foundation\n"));
                psDroid->action = DACTION_BUILD;
              }
              else
                psDroid->action = DACTION_NONE;
            }
            else
              psDroid->action = DACTION_NONE;
          }
          else if (!validLocation(psDroid->psTarStats,
                                  //						psDroid->orderX >> TILE_SHIFT, psDroid->orderY >> TILE_SHIFT))
                                  tlx >> TILE_SHIFT, tly >> TILE_SHIFT, psDroid->player, false))
          {
            DBP2(("DACTION_MOVETOBUILD: !validLocation\n"));
            psDroid->action = DACTION_NONE;
          }
          else if (droidStartFoundation(psDroid))
          {
            DBP2(("DACTION_MOVETOBUILD: start foundation\n"));
            psDroid->action = DACTION_BUILD_FOUNDATION;
          }
          else
          {
            DBP2(("DACTION_MOVETOBUILD: giving up (2)\n"));
            psDroid->action = DACTION_NONE;
          }
        }
        else if ((psDroid->order == DORDER_LINEBUILD || psDroid->order == DORDER_BUILD) && (psStructStats->type == REF_WALL || psStructStats
          ->type == REF_WALLCORNER || psStructStats->type == REF_DEFENSE))
        {
          // building a wall.
          psTile = mapTile(psDroid->orderX >> TILE_SHIFT, psDroid->orderY >> TILE_SHIFT);
          if ((psDroid->psTarget == nullptr) && (TILE_HAS_STRUCTURE(psTile) || TILE_HAS_FEATURE(psTile)))
          {
            if (TILE_HAS_STRUCTURE(psTile))
            {
              // structure on the build location - see if it is the same type
              psStruct = getTileStructure(psDroid->orderX >> TILE_SHIFT, psDroid->orderY >> TILE_SHIFT);
              if (psStruct->pStructureType == static_cast<STRUCTURE_STATS*>(psDroid->psTarStats))
              {
                // same type - do a help build
                psDroid->psTarget = (BASE_OBJECT*)psStruct;
                bDoHelpBuild = true;
              }
              else if ((psStruct->pStructureType->type == REF_WALL || psStruct->pStructureType->type == REF_WALLCORNER) && static_cast<
                STRUCTURE_STATS*>(psDroid->psTarStats)->type == REF_DEFENSE)
              {
                // building a gun tower over a wall - OK
                if (droidStartBuild(psDroid))
                {
                  DBP2(("DACTION_MOVETOBUILD: start foundation\n"));
                  psDroid->action = DACTION_BUILD;
                }
                else
                  psDroid->action = DACTION_NONE;
              }
              else
                psDroid->action = DACTION_NONE;
            }
            else
              psDroid->action = DACTION_NONE;
          }
          else if (droidStartBuild(psDroid))
          {
            psDroid->action = DACTION_BUILD;
            intBuildStarted(psDroid);
          }
          else
            psDroid->action = DACTION_NONE;
        }
        else
          bDoHelpBuild = true;

        if (bDoHelpBuild)
        {
          // continuing a partially built structure (order = helpBuild)
          if (droidStartBuild(psDroid))
          {
            DBP2(("DACTION_MOVETOBUILD: starting help build\n"));
            psDroid->action = DACTION_BUILD;
            intBuildStarted(psDroid);
          }
          else
          {
            DBP2(("DACTION_MOVETOBUILD: giving up (3)\n"));
            psDroid->action = DACTION_NONE;
          }
        }
      }
    }
    else if (DROID_STOPPED(psDroid))
    {
      if (actionDroidOnBuildPos(psDroid, psDroid->orderX, psDroid->orderY, psDroid->psTarStats))
      {
        actionHomeBasePos(psDroid->player, &pbx, &pby);
        moveDroidToNoFormation(psDroid, pbx, pby);
      }
      else
        moveDroidToNoFormation(psDroid, psDroid->actionX, psDroid->actionY);
    }
    break;
  case DACTION_BUILD:
    // The droid cannot be in a formation
    if (psDroid->sMove.psFormation != nullptr)
    {
      formationLeave(psDroid->sMove.psFormation, (BASE_OBJECT*)psDroid);
      psDroid->sMove.psFormation = nullptr;
    }

    if (DROID_STOPPED(psDroid) && !actionReachedBuildPos(psDroid, psDroid->orderX, psDroid->orderY, psDroid->psTarStats))
      //			psDroid->action = DACTION_MOVETOBUILD;
      moveDroidToNoFormation(psDroid, psDroid->actionX, psDroid->actionY);
    else if (!DROID_STOPPED(psDroid) && psDroid->sMove.Status != MOVETURNTOTARGET && psDroid->sMove.Status != MOVESHUFFLE &&
      actionReachedBuildPos(psDroid, psDroid->orderX, psDroid->orderY, psDroid->psTarStats))
      moveStopDroid(psDroid);
    if (droidUpdateBuild(psDroid))
    {
      /*			if ( (psDroid->psTarget) && (psDroid->sMove.Status != MOVESHUFFLE) )
      {
           moveTurnDroid(psDroid,psDroid->psTarget->x,psDroid->psTarget->y);
      }*/
      actionTargetTurret((BASE_OBJECT*)psDroid, psDroid->psActionTarget, &(psDroid->turretRotation), &(psDroid->turretPitch), nullptr,
                         false);
    }
    else
    {
      DBP2(("DACTION_BUILD: done\n"));
      psDroid->action = DACTION_NONE;
    }
    break;
  case DACTION_MOVETODEMOLISH:
  case DACTION_MOVETOREPAIR:
  case DACTION_MOVETOCLEAR:
  case DACTION_MOVETORESTORE:
    {
      // The droid cannot be in a formation
      if (psDroid->sMove.psFormation != nullptr)
      {
        formationLeave(psDroid->sMove.psFormation, (BASE_OBJECT*)psDroid);
        psDroid->sMove.psFormation = nullptr;
      }

      // see if the droid is at the edge of what it is moving to
      if (actionReachedBuildPos(psDroid, psDroid->actionX, psDroid->actionY, psDroid->psTarStats) && !actionDroidOnBuildPos(
        psDroid, psDroid->actionX, psDroid->actionY, psDroid->psTarStats))
      {
        moveStopDroid(psDroid);

        // got to the edge - start doing whatever it was meant to do
        switch (psDroid->action)
        {
        case DACTION_MOVETODEMOLISH:
          psDroid->action = droidStartDemolishing(psDroid) ? DACTION_DEMOLISH : DACTION_NONE;
          break;
        case DACTION_MOVETOREPAIR:
          psDroid->action = droidStartRepair(psDroid) ? DACTION_REPAIR : DACTION_NONE;
          break;
        case DACTION_MOVETOCLEAR:
          psDroid->action = droidStartClearing(psDroid) ? DACTION_CLEARWRECK : DACTION_NONE;
          break;
        case DACTION_MOVETORESTORE:
          psDroid->action = droidStartRestore(psDroid) ? DACTION_RESTORE : DACTION_NONE;
          break;
        default:
          break;
        }
      }
      else if (DROID_STOPPED(psDroid))
      {
        if (actionDroidOnBuildPos(psDroid, psDroid->actionX, psDroid->actionY, psDroid->psTarStats))
        {
          actionHomeBasePos(psDroid->player, &pbx, &pby);
          moveDroidToNoFormation(psDroid, pbx, pby);
        }
        else
          moveDroidToNoFormation(psDroid, psDroid->actionX, psDroid->actionY);
      }
      break;
    }
  case DACTION_DEMOLISH:
  case DACTION_REPAIR:
  case DACTION_CLEARWRECK:
  case DACTION_RESTORE:
    // set up for the specific action
    switch (psDroid->action)
    {
    case DACTION_DEMOLISH:
      moveAction = DACTION_MOVETODEMOLISH;
      actionUpdateFunc = droidUpdateDemolishing;
      break;
    case DACTION_REPAIR:
      moveAction = DACTION_MOVETOREPAIR;
      actionUpdateFunc = droidUpdateRepair;
      break;
    case DACTION_CLEARWRECK:
      moveAction = DACTION_MOVETOCLEAR;
      actionUpdateFunc = droidUpdateClearing;
      break;
    case DACTION_RESTORE:
      moveAction = DACTION_MOVETORESTORE;
      actionUpdateFunc = droidUpdateRestore;
      break;
    default:
      break;
    }

    // now do the action update
    if (DROID_STOPPED(psDroid) && !actionReachedBuildPos(psDroid, psDroid->actionX, psDroid->actionY, psDroid->psTarStats))
      moveDroidToNoFormation(psDroid, psDroid->actionX, psDroid->actionY);
    else if (!DROID_STOPPED(psDroid) && psDroid->sMove.Status != MOVETURNTOTARGET && psDroid->sMove.Status != MOVESHUFFLE &&
      actionReachedBuildPos(psDroid, psDroid->actionX, psDroid->actionY, psDroid->psTarStats))
      moveStopDroid(psDroid);
    else if (actionUpdateFunc(psDroid))
    {
      actionTargetTurret((BASE_OBJECT*)psDroid, psDroid->psActionTarget, &(psDroid->turretRotation), &(psDroid->turretPitch), nullptr,
                         false);
    }
    else if (psDroid->action == DACTION_CLEARWRECK)
    {
      //see if there is any other wreckage in the area
      psDroid->action = DACTION_NONE;
      psNextWreck = checkForWreckage(psDroid);
      if (psNextWreck)
        orderDroidObj(psDroid, DORDER_CLEARWRECK, (BASE_OBJECT*)psNextWreck);
    }
    else
      psDroid->action = DACTION_NONE;
    break;

  case DACTION_MOVETOREARMPOINT:
    /* moving to rearm pad */
    if (DROID_STOPPED(psDroid))
      psDroid->action = DACTION_WAITDURINGREARM;
    break;
  case DACTION_MOVETOREPAIRPOINT:
    // don't want to be in a formation for this move
    if (psDroid->sMove.psFormation != nullptr)
    {
      formationLeave(psDroid->sMove.psFormation, (BASE_OBJECT*)psDroid);
      psDroid->sMove.psFormation = nullptr;
    }
    if (actionReachedBuildPos(psDroid, psDroid->psActionTarget->x, psDroid->psActionTarget->y,
                              ((STRUCTURE*)psDroid->psActionTarget)->pStructureType))
    {
      moveStopDroid(psDroid);
      psDroid->action = DACTION_WAITDURINGREPAIR;
    }
    else if (DROID_STOPPED(psDroid))
      moveDroidToNoFormation(psDroid, psDroid->psActionTarget->x, psDroid->psActionTarget->y);
    break;
  case DACTION_BUILD_FOUNDATION:
    //building a structure's foundation - flattening the ground for now
    if (droidUpdateFoundation(psDroid)) {}
    else
    {
      psTile = mapTile(psDroid->orderX >> TILE_SHIFT, psDroid->orderY >> TILE_SHIFT);
      psStructStats = static_cast<STRUCTURE_STATS*>(psDroid->psTarStats);
      tlx = static_cast<int32_t>(psDroid->orderX) - static_cast<int32_t>(psStructStats->baseWidth * TILE_UNITS) / 2;
      tly = static_cast<int32_t>(psDroid->orderY) - static_cast<int32_t>(psStructStats->baseBreadth * TILE_UNITS) / 2;
      if ((psDroid->psTarget == nullptr) && (TILE_HAS_STRUCTURE(psTile) || TILE_HAS_FEATURE(psTile)))
      {
        if (TILE_HAS_STRUCTURE(psTile))
        {
          // structure on the build location - see if it is the same type
          psStruct = getTileStructure(psDroid->orderX >> TILE_SHIFT, psDroid->orderY >> TILE_SHIFT);
          if (psStruct->pStructureType == static_cast<STRUCTURE_STATS*>(psDroid->psTarStats))
            // same type - do a help build
            psDroid->psTarget = (BASE_OBJECT*)psStruct;
          else
            psDroid->action = DACTION_NONE;
        }
        else if (!validLocation(psDroid->psTarStats, tlx >> TILE_SHIFT, tly >> TILE_SHIFT, psDroid->player, false))
          psDroid->action = DACTION_NONE;
      }

      //ready to start building the structure
      if (psDroid->action != DACTION_NONE && droidStartBuild(psDroid))
      {
        DBP2(("DACTION_BUILD_FOUNDATION: start build\n"));
        psDroid->action = DACTION_BUILD;
      }
      else
      {
        DBP2(("DACTION_BUILD_FOUNDATION: giving up\n"));
        psDroid->action = DACTION_NONE;
      }
    }
    break;
  case DACTION_OBSERVE:
    // align the turret
    actionTargetTurret((BASE_OBJECT*)psDroid, psDroid->psActionTarget, &(psDroid->turretRotation), &(psDroid->turretPitch), nullptr,false);

    if (cbSensorDroid(psDroid))
    // don't move to the target, just make sure it is visible
    // Anyone commenting this out will get a knee capping from John.
    // You have been warned!!
      psDroid->psActionTarget->visible[psDroid->player] = UINT8_MAX;
    else
    {
      // make sure the target is within sensor range
      xdiff = static_cast<int32_t>(psDroid->x) - static_cast<int32_t>(psDroid->psActionTarget->x);
      ydiff = static_cast<int32_t>(psDroid->y) - static_cast<int32_t>(psDroid->psActionTarget->y);
      rangeSq = static_cast<int32_t>(psDroid->sensorRange);
      rangeSq = rangeSq * rangeSq;
      if (!visibleObject((BASE_OBJECT*)psDroid, psDroid->psActionTarget) || xdiff * xdiff + ydiff * ydiff >= rangeSq)
      {
        psDroid->action = DACTION_MOVETOOBSERVE;
        moveDroidTo(psDroid, psDroid->psActionTarget->x, psDroid->psActionTarget->y);
      }
    }
    break;
  case DACTION_MOVETOOBSERVE:
    // align the turret
    actionTargetTurret((BASE_OBJECT*)psDroid, psDroid->psActionTarget, &(psDroid->turretRotation), &(psDroid->turretPitch), nullptr,false);

    if (visibleObject((BASE_OBJECT*)psDroid, psDroid->psActionTarget))
    {
      // make sure the target is within sensor range
      xdiff = static_cast<int32_t>(psDroid->x) - static_cast<int32_t>(psDroid->psActionTarget->x);
      ydiff = static_cast<int32_t>(psDroid->y) - static_cast<int32_t>(psDroid->psActionTarget->y);
      rangeSq = static_cast<int32_t>(psDroid->sensorRange);
      rangeSq = rangeSq * rangeSq;
      if ((xdiff * xdiff + ydiff * ydiff < rangeSq) && !DROID_STOPPED(psDroid))
      {
        psDroid->action = DACTION_OBSERVE;
        moveStopDroid(psDroid);
      }
    }
    if (DROID_STOPPED(psDroid) && psDroid->action == DACTION_MOVETOOBSERVE)
      moveDroidTo(psDroid, psDroid->psActionTarget->x, psDroid->psActionTarget->y);
    break;
  case DACTION_FIRESUPPORT:
    //can be either a droid or a structure now - AB 7/10/98
    ASSERT_TEXT(
      (psDroid->psTarget->type == OBJ_DROID || psDroid->psTarget->type == OBJ_STRUCTURE) && (psDroid->psTarget->player == psDroid -> player
      ), "DACTION_FIRESUPPORT: incorrect target type");
    {
      //don't move VTOL's
      // also don't move closer to sensor towers
      if (!vtolDroid(psDroid) && (psDroid->psTarget->type != OBJ_STRUCTURE))
      {
        //move droids to within short range of the sensor now!!!!
        xdiff = static_cast<int32_t>(psDroid->x) - static_cast<int32_t>(psDroid->psTarget->x);
        ydiff = static_cast<int32_t>(psDroid->y) - static_cast<int32_t>(psDroid->psTarget->y);
        // make sure the weapon droid is within 2/3 weapon range of the sensor
        //rangeSq = 2 * proj_GetLongRange(asWeaponStats + psDroid->asWeaps[0].nStat, 0) / 3;
        rangeSq = asWeaponStats[psDroid->asWeaps[0].nStat].shortRange;
        rangeSq = rangeSq * rangeSq;
        if (xdiff * xdiff + ydiff * ydiff < rangeSq)
        {
          if (!DROID_STOPPED(psDroid))
            moveStopDroid(psDroid);
        }
        else
        {
          if (!DROID_STOPPED(psDroid))
          {
            xdiff = static_cast<int32_t>(psDroid->psTarget->x) - psDroid->sMove.DestinationX;
            ydiff = static_cast<int32_t>(psDroid->psTarget->y) - psDroid->sMove.DestinationY;
          }

          if (DROID_STOPPED(psDroid) || (xdiff * xdiff + ydiff * ydiff > rangeSq))
          {
            if (secondaryGetState(psDroid, DSO_HALTTYPE, &state) && (state == DSS_HALT_HOLD))
              // droid on hold, don't allow moves.
              psDroid->action = DACTION_NONE;
            else
              // move in range
              moveDroidTo(psDroid, psDroid->psTarget->x, psDroid->psTarget->y);
          }
        }
      }
    }
    break;
  case DACTION_DESTRUCT:
    if ((psDroid->actionStarted + ACTION_DESTRUCT_TIME) < gameTime)
    {
      if (psDroid->droidType == DROID_PERSON)
        droidBurn(psDroid);
      else
        destroyDroid(psDroid);
    }
    break;
  case DACTION_MOVETODROIDREPAIR:
    // moving to repair a droid
    xdiff = static_cast<int32_t>(psDroid->x) - static_cast<int32_t>(psDroid->psActionTarget->x);
    ydiff = static_cast<int32_t>(psDroid->y) - static_cast<int32_t>(psDroid->psActionTarget->y);
    if (xdiff * xdiff + ydiff * ydiff < REPAIR_RANGE)
    {
      if (actionTargetTurret((BASE_OBJECT*)psDroid, psDroid->psActionTarget, &(psDroid->turretRotation), &(psDroid->turretPitch), nullptr,
                             false))
      {
        if (droidStartDroidRepair(psDroid))
          psDroid->action = DACTION_DROIDREPAIR;
        else
          psDroid->action = DACTION_NONE;
      }
    }
    if (DROID_STOPPED(psDroid))
    {
      psDroid->actionX = psDroid->psActionTarget->x;
      psDroid->actionY = psDroid->psActionTarget->y;
      moveDroidTo(psDroid, psDroid->actionX, psDroid->actionY);
    }
    break;
  case DACTION_DROIDREPAIR:
    //if not doing self-repair
    if (psDroid->psActionTarget != (BASE_OBJECT*)psDroid)
    {
      actionTargetTurret((BASE_OBJECT*)psDroid, psDroid->psActionTarget, &(psDroid->turretRotation), &(psDroid->turretPitch), nullptr,
                         false);
    }

    //check still next to the damaged droid
    xdiff = static_cast<int32_t>(psDroid->x) - static_cast<int32_t>(psDroid->psActionTarget->x);
    ydiff = static_cast<int32_t>(psDroid->y) - static_cast<int32_t>(psDroid->psActionTarget->y);
    if (xdiff * xdiff + ydiff * ydiff > REPAIR_RANGE)
    {
      // damaged droid has moved off - follow!
      psDroid->actionX = psDroid->psActionTarget->x;
      psDroid->actionY = psDroid->psActionTarget->y;
      psDroid->action = DACTION_MOVETODROIDREPAIR;
      moveDroidTo(psDroid, psDroid->actionX, psDroid->actionY);
    }
    else
    {
      if (!droidUpdateDroidRepair(psDroid))
      {
        psDroid->action = DACTION_NONE;
        //if the order is RTR then resubmit order so that the unit will go to repair facility point
        if (orderState(psDroid, DORDER_RTR))
          orderDroid(psDroid, DORDER_RTR);
      }
      else
      {
        // don't let the target for a repair shuffle
        if (((DROID*)psDroid->psActionTarget)->sMove.Status == MOVESHUFFLE)
          moveStopDroid((DROID*)psDroid->psActionTarget);
      }
    }
    break;
  case DACTION_WAITFORREARM:
    // wait here for the rearm pad to ask the vtol to move
    if (psDroid->psActionTarget == nullptr)
    {
      // rearm pad destroyed - move to another
      moveToRearm(psDroid);
      break;
    }
    if (DROID_STOPPED(psDroid) && vtolHappy(psDroid))
      // don't actually need to rearm so just sit next to the rearm pad
      psDroid->action = DACTION_NONE;
    break;
  case DACTION_CLEARREARMPAD:
    if (DROID_STOPPED(psDroid))
      psDroid->action = DACTION_NONE;
    break;
  case DACTION_WAITDURINGREARM:
    // this gets cleared by the rearm pad
    break;
  case DACTION_MOVETOREARM:
    if (psDroid->psActionTarget == nullptr)
    {
      // base destroyed - find another
      moveToRearm(psDroid);
      break;
    }

    if (visibleObject((BASE_OBJECT*)psDroid, psDroid->psActionTarget))
    {
      // got close to the rearm pad - now find a clear one
      DBP4(("Unit %d: seen rearm pad\n", psDroid->id));
      psStruct = findNearestReArmPad(psDroid, (STRUCTURE*)psDroid->psActionTarget, true);
      if (psStruct != nullptr)
      {
        // found a clear landing pad - go for it
        DBP4(("Found clear rearm pad\n"));
        psDroid->psActionTarget = (BASE_OBJECT*)psStruct;
      }

      psDroid->action = DACTION_WAITFORREARM;
    }

    if (DROID_STOPPED(psDroid) || (psDroid->action == DACTION_WAITFORREARM))
    {
      droidX = psDroid->psActionTarget->x;
      droidY = psDroid->psActionTarget->y;
      if (!actionVTOLLandingPos(psDroid, &droidX, &droidY))
      {
        // totally bunged up - give up
        DebugTrace("DACTION_MOVETOREARM: couldn't find a clear tile near rearm pad - RTB\n");
        orderDroid(psDroid, DORDER_RTB);
        break;
      }
      moveDroidToDirect(psDroid, droidX, droidY);
    }
    break;
  default:
    Fatal("actionUpdateUnit: unknown action");
    break;
  }

  if (psDroid->action != DACTION_MOVEFIRE && psDroid->action != DACTION_ATTACK && psDroid->action != DACTION_MOVETOATTACK && psDroid->action
    != DACTION_MOVETODROIDREPAIR && psDroid->action != DACTION_DROIDREPAIR && psDroid->action != DACTION_BUILD && psDroid->action !=
    DACTION_OBSERVE && psDroid->action != DACTION_MOVETOOBSERVE)
  {
    if ((psDroid->turretRotation != 0) || (psDroid->turretPitch != 0))
      actionAlignTurret((BASE_OBJECT*)psDroid);
  }

#ifdef DEBUG_GROUP0
  if (psDroid->player == selectedPlayer && prevAction != psDroid->action)
  {
    DBP0(("actionChanged: droid id %d, player %d, action %d -> %d\n", psDroid->id, psDroid->player, prevAction, psDroid->action));
  }
#endif
}

/* Overall action function that is called by the specific action functions */
static void actionDroidBase(DROID* psDroid, DROID_ACTION_DATA* psAction)
{
  SECONDARY_STATE state;
  int32_t pbx, pby;
  WEAPON_STATS* psWeapStats;
  uint32_t droidX, droidY;
  BASE_OBJECT* psTarget;

  ASSERT_TEXT(psDroid->type == OBJ_DROID, "actionUnitBase: Unit pointer does not reference a unit");

#ifdef DEBUG_GROUP0
  if (psDroid->player == selectedPlayer)
  {
    DBP0(("actionUnitBase: unit id %d, player %d, action %d\n", psDroid->id, psDroid->player, psAction->action));
  }
#endif

#ifdef DEBUG_GROUP3
  DBP3(("  D %d P %d at (%d,%d) A %d: (%d,%d)", psDroid->id, psDroid->player, psDroid->x, psDroid->y, psAction->action, psAction->x,
    psAction->y)); if (psAction->psObj != NULL)
  {
    DBP3((" T: "));
    switch (psAction->psObj->type)
    {
    case OBJ_DROID:
      DBP3((" D %d P %d", psAction->psObj->id, psAction->psObj->player));
      break;
    case OBJ_STRUCTURE:
      DBP3((" S %d P %d", psAction->psObj->id, psAction->psObj->player));
      break;
    case OBJ_FEATURE:
      DBP3((" F %d P %d", psAction->psObj->id, psAction->psObj->player));
      break;
    }
  } if (psAction->psStats != NULL)
  {
    if (psAction->psStats->pName != NULL) { DBP3((" TS: %s", psAction->psStats->pName)); }
    else { DBP3((" TS: %d", psAction->psStats->ref)); }
  } DBP3(("\n"));
#endif

  switch (psAction->action)
  {
  case DACTION_NONE:
    // Clear up what ever the droid was doing before if necessary
    if (!DROID_STOPPED(psDroid))
      moveStopDroid(psDroid);
    psDroid->action = DACTION_NONE;
    psDroid->actionX = 0;
    psDroid->actionY = 0;
    psDroid->actionStarted = 0;
    psDroid->actionPoints = 0;
    psDroid->powerAccrued = 0;
    psDroid->psActionTarget = nullptr;
    break;

  case DACTION_TRANSPORTWAITTOFLYIN:
    psDroid->action = DACTION_TRANSPORTWAITTOFLYIN;
    break;

  case DACTION_ATTACK:
    // can't attack without a weapon
    // or yourself
    if ((psDroid->asWeaps[0].nStat == 0) || (psDroid->droidType == DROID_TRANSPORTER) || (psAction->psObj == (BASE_OBJECT*)psDroid))
      return;

    //check electronic droids only attack structures - not so anymore!
    if (electronicDroid(psDroid))
    {
      //check for low or zero resistance - just zero resistance!
      if (psAction->psObj->type == OBJ_STRUCTURE && (!validStructResistance((STRUCTURE*)psAction->psObj)))
      {
        //structure is low resistance already so don't attack
        psDroid->action = DACTION_NONE;
        break;
      }
      //in multiPlayer cannot electronically attack a tranporter
      if (bMultiPlayer && psAction->psObj->type == OBJ_DROID && ((DROID*)psAction->psObj)->droidType == DROID_TRANSPORTER)
      {
        psDroid->action = DACTION_NONE;
        break;
      }
    }

    // note the droid's current pos so that scout & patrol orders know how far the
    // droid has gone during an attack
    // slightly strange place to store this I know, but I didn't want to add any more to the droid
    psDroid->actionX = psDroid->x;
    psDroid->actionY = psDroid->y;

    psDroid->psActionTarget = psAction->psObj;
    if (((psDroid->order == DORDER_ATTACKTARGET || psDroid->order == DORDER_FIRESUPPORT) && secondaryGetState(psDroid, DSO_HALTTYPE, &state)
      && (state == DSS_HALT_HOLD)) || (!vtolDroid(psDroid) && orderStateObj(psDroid, DORDER_FIRESUPPORT, &psTarget) && (psTarget->type ==
      OBJ_STRUCTURE)))
    {
      psDroid->action = DACTION_ATTACK; // holding, try attack straightaway 
      psDroid->psActionTarget = psAction->psObj;
    }
    else if (actionInsideMinRange(psDroid, psAction->psObj))
    {
      psWeapStats = &asWeaponStats[psDroid->asWeaps[0].nStat];
      if (!proj_Direct(psWeapStats))
      {
        if (psWeapStats->rotate)
          psDroid->action = DACTION_ATTACK;
        else
        {
          psDroid->action = DACTION_ROTATETOATTACK;
          moveTurnDroid(psDroid, psDroid->psActionTarget->x, psDroid->psActionTarget->y);
        }
      }
      else
      {
        /* direct fire - try and extend the range */
        psDroid->action = DACTION_MOVETOATTACK;
        actionCalcPullBackPoint((BASE_OBJECT*)psDroid, psAction->psObj, &pbx, &pby);

        turnOffMultiMsg(true);
        moveDroidTo(psDroid, pbx, pby);
        turnOffMultiMsg(false);
      }
    }
    else
    {
      psDroid->action = DACTION_MOVETOATTACK;

      turnOffMultiMsg(true);
      moveDroidTo(psDroid, psAction->psObj->x, psAction->psObj->y);
      turnOffMultiMsg(false);
    }
    break;

  case DACTION_MOVETOREARM:
    psDroid->action = DACTION_MOVETOREARM;
    psDroid->actionX = psAction->psObj->x;
    psDroid->actionY = psAction->psObj->y;
    psDroid->actionStarted = gameTime;
    psDroid->psActionTarget = psAction->psObj;
    droidX = psDroid->psActionTarget->x;
    droidY = psDroid->psActionTarget->y;
    if (!actionVTOLLandingPos(psDroid, &droidX, &droidY))
    {
      // totally bunged up - give up
      orderDroid(psDroid, DORDER_RTB);
      break;
    }
    moveDroidToDirect(psDroid, droidX, droidY);
    break;
  case DACTION_CLEARREARMPAD: DBP4(("Unit %d clearing rearm pad\n", psDroid->id));
    psDroid->action = DACTION_CLEARREARMPAD;
    psDroid->psActionTarget = psAction->psObj;
    droidX = psDroid->psActionTarget->x;
    droidY = psDroid->psActionTarget->y;
    if (!actionVTOLLandingPos(psDroid, &droidX, &droidY))
    {
      // totally bunged up - give up
      orderDroid(psDroid, DORDER_RTB);
      break;
    }
    moveDroidToDirect(psDroid, droidX, droidY);
    break;
  case DACTION_MOVE:
  case DACTION_TRANSPORTIN:
  case DACTION_TRANSPORTOUT:
  case DACTION_RETURNTOPOS:
  case DACTION_FIRESUPPORT_RETREAT:
    psDroid->action = psAction->action;
    psDroid->actionX = psAction->x;
    psDroid->actionY = psAction->y;
    psDroid->actionStarted = gameTime;
    psDroid->psActionTarget = psAction->psObj;
    moveDroidTo(psDroid, psAction->x, psAction->y);
    break;

  case DACTION_BUILD: ASSERT(
    (psDroid->order == DORDER_BUILD || psDroid->order == DORDER_HELPBUILD || psDroid->order == DORDER_LINEBUILD ,
      "actionUnitBase: cannot start build action without a build order"));
    psDroid->action = DACTION_MOVETOBUILD;
    psDroid->actionX = psAction->x;
    psDroid->actionY = psAction->y;
    if (actionDroidOnBuildPos(psDroid, psDroid->orderX, psDroid->orderY, psDroid->psTarStats))
    {
      actionHomeBasePos(psDroid->player, &pbx, &pby);
      moveDroidToNoFormation(psDroid, pbx, pby);
    }
    else
      moveDroidToNoFormation(psDroid, psDroid->actionX, psDroid->actionY);
    break;
  case DACTION_DEMOLISH: ASSERT(
      (psDroid->order == DORDER_DEMOLISH, "actionUnitBase: cannot start demolish action without a demolish order"));
    psDroid->action = DACTION_MOVETODEMOLISH;
    psDroid->actionX = psAction->x;
    psDroid->actionY = psAction->y;
    ASSERT_TEXT((psDroid->psTarget != NULL) && (psDroid->psTarget->type == OBJ_STRUCTURE),
                "actionUnitBase: invalid target for demolish order");
    psDroid->psTarStats = static_cast<BASE_STATS*>(((STRUCTURE*)psDroid->psTarget)->pStructureType);
    psDroid->psActionTarget = psAction->psObj;
    moveDroidTo(psDroid, psAction->x, psAction->y);
    break;
  case DACTION_REPAIR:
    psDroid->action = DACTION_MOVETOREPAIR;
    psDroid->actionX = psAction->x;
    psDroid->actionY = psAction->y;
    //this needs setting so that automatic repair works
    psDroid->psActionTarget = psAction->psObj;
    ASSERT_TEXT((psDroid->psActionTarget != NULL) && (psDroid->psActionTarget->type == OBJ_STRUCTURE),
                "actionUnitBase: invalid target for demolish order");
    psDroid->psTarStats = static_cast<BASE_STATS*>(((STRUCTURE*)psDroid->psActionTarget)->pStructureType);
    moveDroidTo(psDroid, psAction->x, psAction->y);
    break;
  case DACTION_OBSERVE:
    psDroid->psActionTarget = psAction->psObj;
    psDroid->actionX = psDroid->x;
    psDroid->actionY = psDroid->y;
    if (cbSensorDroid(psDroid))
      psDroid->action = DACTION_OBSERVE;
    else
    {
      psDroid->action = DACTION_MOVETOOBSERVE;
      moveDroidTo(psDroid, psDroid->psActionTarget->x, psDroid->psActionTarget->y);
    }
    break;
  case DACTION_FIRESUPPORT:
    psDroid->action = DACTION_FIRESUPPORT;
    if (!vtolDroid(psDroid) && !(secondaryGetState(psDroid, DSO_HALTTYPE, &state) && (state == DSS_HALT_HOLD)) && // check hold
      (psDroid->psTarget->type != OBJ_STRUCTURE))
      moveDroidTo(psDroid, psDroid->psTarget->x, psDroid->psTarget->y); // movetotarget.

    break;
  case DACTION_SULK: DBP0(("Go with sulk ... %p\n",psDroid));
    psDroid->action = DACTION_SULK;
    psDroid->actionStarted = gameTime + MIN_SULK_TIME + (rand() % (MAX_SULK_TIME - MIN_SULK_TIME));
    break;
  case DACTION_DESTRUCT:
    psDroid->action = DACTION_DESTRUCT;
    psDroid->actionStarted = gameTime;
    break;
  case DACTION_WAITFORREPAIR:
    psDroid->action = DACTION_WAITFORREPAIR;
    //set the time so we can tell whether the start the self repair or not
    psDroid->actionStarted = gameTime;
    break;
  case DACTION_MOVETOREPAIRPOINT:
    psDroid->action = psAction->action;
    psDroid->actionX = psAction->x;
    psDroid->actionY = psAction->y;
    psDroid->actionStarted = gameTime;
    psDroid->psActionTarget = psAction->psObj;
    moveDroidToNoFormation(psDroid, psAction->x, psAction->y);
    break;
  case DACTION_WAITDURINGREPAIR:
    psDroid->action = DACTION_WAITDURINGREPAIR;
    break;
  case DACTION_MOVETOREARMPOINT: DBP4(("Unit %d moving to rearm point\n", psDroid->id));
    psDroid->action = psAction->action;
    psDroid->actionX = psAction->x;
    psDroid->actionY = psAction->y;
    psDroid->actionStarted = gameTime;
    psDroid->psActionTarget = psAction->psObj;
    moveDroidToDirect(psDroid, psAction->x, psAction->y);

    // make sure there arn't any other VTOLs on the rearm pad
    ensureRearmPadClear((STRUCTURE*)psAction->psObj, psDroid);
    break;
  case DACTION_DROIDREPAIR:
    psDroid->action = DACTION_MOVETODROIDREPAIR;
    psDroid->actionX = psAction->x;
    psDroid->actionY = psAction->y;
    psDroid->psActionTarget = psAction->psObj;
    //initialise the action points
    psDroid->actionPoints = 0;
    moveDroidTo(psDroid, psAction->x, psAction->y);
    break;
  case DACTION_RESTORE: ASSERT_TEXT(psDroid->order == DORDER_RESTORE,
                                    "actionUnitBase: cannot start restore action without a restore order");
    psDroid->action = DACTION_MOVETORESTORE;
    psDroid->actionX = psAction->x;
    psDroid->actionY = psAction->y;
    ASSERT_TEXT((psDroid->psTarget != NULL) && (psDroid->psTarget->type == OBJ_STRUCTURE),
                "actionUnitBase: invalid target for restore order");
    psDroid->psTarStats = static_cast<BASE_STATS*>(((STRUCTURE*)psDroid->psTarget)->pStructureType);
    psDroid->psActionTarget = psAction->psObj;
    moveDroidTo(psDroid, psAction->x, psAction->y);
    break;
  case DACTION_CLEARWRECK: ASSERT_TEXT(psDroid->order == DORDER_CLEARWRECK,
                                       "actionUnitBase: cannot start clear action without a clear order");
    psDroid->action = DACTION_MOVETOCLEAR;
    psDroid->actionX = psAction->x;
    psDroid->actionY = psAction->y;
    ASSERT_TEXT((psDroid->psTarget != NULL) && (psDroid->psTarget->type == OBJ_FEATURE),
                "actionUnitBase: invalid target for demolish order");
    psDroid->psTarStats = static_cast<BASE_STATS*>(((FEATURE*)psDroid->psTarget)->psStats);
    psDroid->psActionTarget = psDroid->psTarget;
    moveDroidTo(psDroid, psAction->x, psAction->y);
    break;
  default:
    Fatal("actionUnitBase: unknown action");
    break;
  }
}

/* Give a droid an action */
void actionDroid(DROID* psDroid, DROID_ACTION action)
{
  DROID_ACTION_DATA sAction;

  memset(&sAction, 0, sizeof(DROID_ACTION_DATA));
  sAction.action = action;
  actionDroidBase(psDroid, &sAction);
}

/* Give a droid an action with a location target */
void actionDroidLoc(DROID* psDroid, DROID_ACTION action, uint32_t x, uint32_t y)
{
  DROID_ACTION_DATA sAction;

  memset(&sAction, 0, sizeof(DROID_ACTION_DATA));
  sAction.action = action;
  sAction.x = x;
  sAction.y = y;
  actionDroidBase(psDroid, &sAction);
}

/* Give a droid an action with an object target */
void actionDroidObj(DROID* psDroid, DROID_ACTION action, BASE_OBJECT* psObj)
{
  DROID_ACTION_DATA sAction;

  memset(&sAction, 0, sizeof(DROID_ACTION_DATA));
  sAction.action = action;
  sAction.psObj = psObj;
  sAction.x = psObj->x;
  sAction.y = psObj->y;
  actionDroidBase(psDroid, &sAction);
}

/* Give a droid an action with an object target and a location */
void actionDroidObjLoc(DROID* psDroid, DROID_ACTION action, BASE_OBJECT* psObj, uint32_t x, uint32_t y)
{
  DROID_ACTION_DATA sAction;

  memset(&sAction, 0, sizeof(DROID_ACTION_DATA));
  sAction.action = action;
  sAction.psObj = psObj;
  sAction.x = x;
  sAction.y = y;
  actionDroidBase(psDroid, &sAction);
}

/*send the vtol droid back to the nearest rearming pad - if one otherwise
return to base*/
// IF YOU CHANGE THE ORDER/ACTION RESULTS TELL ALEXL!!!! && recvvtolrearm
void moveToRearm(DROID* psDroid)
{
  uint8_t chosen = 0;

  // IF YOU CHANGE THE ORDER/ACTION RESULTS TELL ALEXL!!!! && recvvtolrearm

  if (!vtolDroid(psDroid))
    return;

  //if droid is already returning - ignore
  if (vtolRearming(psDroid))
    return;

  //get the droid to fly back to a ReArming Pad
  // don't worry about finding a clear one for the minute
  STRUCTURE* psStruct = findNearestReArmPad(psDroid, psDroid->psBaseStruct, false);
  if (psStruct)
  {
    // note a base rearm pad if the vtol doesn't have one
    if (psDroid->psBaseStruct == nullptr)
      psDroid->psBaseStruct = psStruct;

    //return to re-arming pad
    if (psDroid->order == DORDER_NONE)
    {
      // no order set - use the rearm order to ensure the unit goes back
      // to the landing pad
      orderDroidObj(psDroid, DORDER_REARM, (BASE_OBJECT*)psStruct);
      chosen = 1;
    }
    else
    {
      actionDroidObj(psDroid, DACTION_MOVETOREARM, (BASE_OBJECT*)psStruct);
      chosen = 2;
    }
  }
  else
  {
    //return to base un-armed
    orderDroid(psDroid, DORDER_RTB);
    chosen = 3;
  }
  if (bMultiPlayer)
    sendVtolRearm(psDroid, psStruct, chosen);
}

// whether a tile is suitable for a vtol to land on
bool vtolLandingTile(int32_t x, int32_t y)
{
  if (x < 0 || x >= static_cast<int32_t>(mapWidth) || y < 0 || y >= static_cast<int32_t>(mapHeight))
    return false;

  MAPTILE* psTile = mapTile(x, y);

  if ((psTile->tileInfoBits & BITS_FPATHBLOCK) || (TILE_OCCUPIED(psTile)) || (TERRAIN_TYPE(psTile) == TER_CLIFFFACE) || (
    TERRAIN_TYPE(psTile) == TER_WATER))
    return false;
  return true;
}

// choose a landing position for a VTOL when it goes to rearm
bool actionVTOLLandingPos(DROID* psDroid, uint32_t* px, uint32_t* py)
{
  int32_t endX, endY, tx, ty;

  //	ASSERT_TEXT((psDroid->psActionTarget != NULL),
  //		"actionVTOLLandingPos: no rearm pad set for the VTOL"));

  /* Initial box dimensions and set iteration count to zero */
  //	startX = endX = (SDWORD)psDroid->psActionTarget->x >> TILE_SHIFT;
  //	startY = endY = (SDWORD)psDroid->psActionTarget->y >> TILE_SHIFT;
  int32_t startX = endX = static_cast<int32_t>(*px) >> TILE_SHIFT;
  int32_t startY = endY = static_cast<int32_t>(*py) >> TILE_SHIFT;
  uint32_t passes = 0;

  // set blocking flags for all the other droids
  for (DROID* psCurr : apsDroidLists[psDroid->player])
  {
    if (DROID_STOPPED(psCurr))
    {
      tx = psCurr->x >> TILE_SHIFT;
      ty = psCurr->y >> TILE_SHIFT;
    }
    else
    {
      tx = psCurr->sMove.DestinationX >> TILE_SHIFT;
      ty = psCurr->sMove.DestinationY >> TILE_SHIFT;
    }
    if (psCurr != psDroid)
    {
      if (tileOnMap(tx, ty))
        mapTile(tx, ty)->tileInfoBits |= BITS_FPATHBLOCK;
    }
  }

  /* Keep going until we get a tile or we exceed distance */
  bool result = false;
  while (passes < 20)
  {
    /* Process whole box */
    for (int32_t i = startX; i <= endX; i++)
    {
      for (int32_t j = startY; j <= endY; j++)
      {
        /* Test only perimeter as internal tested previous iteration */
        if (i == startX || i == endX || j == startY || j == endY)
        {
          /* Good enough? */
          if (vtolLandingTile(i, j))
          {
            /* Set exit conditions and get out NOW */
            DBP4(("Unit %d landing pos (%d,%d)\n",psDroid->id, i,j));
            *px = (i << TILE_SHIFT) + TILE_UNITS / 2;
            *py = (j << TILE_SHIFT) + TILE_UNITS / 2;
            result = true;
            goto exit;
          }
        }
      }
    }
    /* Expand the box out in all directions - off map handled by tileAcceptable */
    startX--;
    startY--;
    endX++;
    endY++;
    passes++;
  }

exit:

  // clear blocking flags for all the other droids
  for (DROID* psCurr : apsDroidLists[psDroid->player])
  {
    if (DROID_STOPPED(psCurr))
    {
      tx = psCurr->x >> TILE_SHIFT;
      ty = psCurr->y >> TILE_SHIFT;
    }
    else
    {
      tx = psCurr->sMove.DestinationX >> TILE_SHIFT;
      ty = psCurr->sMove.DestinationY >> TILE_SHIFT;
    }
    if (tileOnMap(tx, ty))
      mapTile(tx, ty)->tileInfoBits &= ~BITS_FPATHBLOCK;
  }

  return result;
}
