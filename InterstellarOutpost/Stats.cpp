#include "pch.h"
#include "Stats.h"
#include "Map.h"
#include "Objects.h"
#include "Text.h"
#include "WinMain.h"
#include "audio_id.h"
#include "projectile.h"

#define WEAPON_TIME		100

/* The stores for the different stats */
std::vector<BODY_STATS> asBodyStats;
std::vector<BRAIN_STATS> asBrainStats;
std::vector<PROPULSION_STATS> asPropulsionStats;
std::vector<SENSOR_STATS> asSensorStats;
std::vector<ECM_STATS> asECMStats;
std::vector<REPAIR_STATS> asRepairStats;
std::vector<WEAPON_STATS> asWeaponStats;
std::vector<CONSTRUCT_STATS> asConstructStats;

std::vector<PROPULSION_TYPES> asPropulsionTypes;
std::vector<TERRAIN_TABLE> asTerrainTable;
std::vector<SPECIAL_ABILITY> asSpecialAbility;

//used to hold the modifiers cross refd by weapon effect and propulsion type
WEAPON_MODIFIER asWeaponModifier[WE_NUMEFFECTS][NUM_PROP_TYPES];

//used to hold the current upgrade level per player per weapon subclass
WEAPON_UPGRADE asWeaponUpgrade[MAX_PLAYERS][NUM_WEAPON_SUBCLASS];
SENSOR_UPGRADE asSensorUpgrade[MAX_PLAYERS];
ECM_UPGRADE asECMUpgrade[MAX_PLAYERS];
REPAIR_UPGRADE asRepairUpgrade[MAX_PLAYERS];
CONSTRUCTOR_UPGRADE asConstUpgrade[MAX_PLAYERS];
BODY_UPGRADE asBodyUpgrade[MAX_PLAYERS][BODY_TYPE];

/* The number of different stats stored */
uint32_t numBodyStats;
uint32_t numBrainStats;
uint32_t numPropulsionStats;
uint32_t numSensorStats;
uint32_t numECMStats;
uint32_t numRepairStats;
uint32_t numProgramStats;
uint32_t numWeaponStats;
uint32_t numConstructStats;

uint32_t numSpecialAbility;

//the max values of the stats used in the design screen
uint32_t maxComponentWeight;
uint32_t maxBodyArmour;
uint32_t maxBodyPower;
uint32_t maxBodyPoints;
uint32_t maxSensorRange;
uint32_t maxSensorPower;
uint32_t maxECMPower;
uint32_t maxConstPoints;
uint32_t maxRepairPoints;
uint32_t maxWeaponRange;
uint32_t maxWeaponDamage;
uint32_t maxPropulsionSpeed;

//stores for each players component states - can be either UNAVAILABLE, FOUND or AVAILABLE
uint8_t* apCompLists[MAX_PLAYERS][COMP_NUMCOMPONENTS];

//store for each players Structure states
uint8_t* apStructTypeLists[MAX_PLAYERS];

static bool compareYes(const char* strToCompare, const char* strOwner);
static int32_t getMovementModel(const char* pMovement);

//Access functions for the max values to be used in the Design Screen
static void setMaxComponentWeight(uint32_t weight);
static void setMaxBodyArmour(uint32_t armour);
static void setMaxBodyPower(uint32_t power);
static void setMaxBodyPoints(uint32_t points);
static void setMaxSensorRange(uint32_t range);
static void setMaxSensorPower(uint32_t power);
static void setMaxECMPower(uint32_t power);
static void setMaxConstPoints(uint32_t points);
static void setMaxRepairPoints(uint32_t repair);
static void setMaxWeaponRange(uint32_t range);
static void setMaxWeaponDamage(uint32_t damage);
static void setMaxPropulsionSpeed(uint32_t speed);

//determine the effect this upgrade would have on the max values
static void updateMaxWeaponStats(uint16_t maxValue);
static void updateMaxSensorStats(uint16_t maxRange, uint16_t maxPower);
static void updateMaxRepairStats(uint16_t maxValue);
static void updateMaxECMStats(uint16_t maxValue);
static void updateMaxBodyStats(uint16_t maxBody, uint16_t maxPower, uint16_t maxArmour);
static void updateMaxConstStats(uint16_t maxValue);

#if (MAX_PLAYERS != 8)
static	char NotUsedString[50];	// Dummy area for scanf 
#endif

/*******************************************************************************
*		Generic stats macros/functions
*******************************************************************************/

/* Macro to allocate storage for a set of stats */
#define ALLOC_STATS(numEntries, list, listSize, type) \
	ASSERT_TEXT((numEntries) < REF_RANGE, \
	"allocStats: number of stats entries too large for " #type );\
	(list).assign((numEntries), type{}); \
	(listSize) = (numEntries); \
	return true

/*Macro to Deallocate stats*/
#define STATS_DEALLOC(list, listSize, type) \
	do { (list).clear(); (listSize) = 0; } while (0)

void statsInitVars(void)
{
  int i;

  asBodyStats.clear();
  asBrainStats.clear();
  asPropulsionStats.clear();
  asSensorStats.clear();
  asECMStats.clear();
  asRepairStats.clear();
  asWeaponStats.clear();
  asConstructStats.clear();
  asPropulsionTypes.clear();
  asTerrainTable.clear();
  asSpecialAbility.clear();

  /* The number of different stats stored */
  numBodyStats = 0;
  numBrainStats = 0;
  numPropulsionStats = 0;
  numSensorStats = 0;
  numECMStats = 0;
  numRepairStats = 0;
  numWeaponStats = 0;
  numConstructStats = 0;
  numSpecialAbility = 0;

  //stores for each players component states - can be either UNAVAILABLE, FOUND or AVAILABLE
  for (i = 0; i < MAX_PLAYERS; i++)
    for (int j = 0; j < COMP_NUMCOMPONENTS; j++)
      apCompLists[i][j] = nullptr;

  //store for each players Structure states
  for (i = 0; i < MAX_PLAYERS; i++)
    apStructTypeLists[i] = nullptr;

  //initialise the upgrade structures
  std::fill(&asWeaponUpgrade[0][0], &asWeaponUpgrade[0][0] + MAX_PLAYERS * NUM_WEAPON_SUBCLASS, WEAPON_UPGRADE{});
  std::fill(std::begin(asSensorUpgrade), std::end(asSensorUpgrade), SENSOR_UPGRADE{});
  std::fill(std::begin(asECMUpgrade), std::end(asECMUpgrade), ECM_UPGRADE{});
  std::fill(std::begin(asRepairUpgrade), std::end(asRepairUpgrade), REPAIR_UPGRADE{});
  std::fill(&asBodyUpgrade[0][0], &asBodyUpgrade[0][0] + MAX_PLAYERS * BODY_TYPE, BODY_UPGRADE{});

  //init the max values
  maxComponentWeight = maxBodyArmour = maxBodyPower = maxBodyPoints = maxSensorRange = maxSensorPower = maxECMPower = maxConstPoints = maxRepairPoints
      = maxWeaponRange = maxWeaponDamage = maxPropulsionSpeed = 0;
}

static bool allocateStatName(BASE_STATS* pStat, char* Name)
{
  return (allocateName(&pStat->pName, Name));
}

/* body stats need the extra list removing */
void deallocBodyStats(void)
{
  for (uint32_t inc = 0; inc < numBodyStats; inc++)
    delete[] asBodyStats[inc].ppIMDList;
  asBodyStats.clear();
  numBodyStats = 0;
}

/*Deallocate all the stats assigned from input data*/
bool statsShutDown(void)
{
  STATS_DEALLOC(asWeaponStats, numWeaponStats, WEAPON_STATS);
  deallocBodyStats();
  STATS_DEALLOC(asBrainStats, numBrainStats, BRAIN_STATS);
  STATS_DEALLOC(asPropulsionStats, numPropulsionStats, PROPULSION_STATS);
  STATS_DEALLOC(asSensorStats, numSensorStats, SENSOR_STATS);
  STATS_DEALLOC(asECMStats, numECMStats, ECM_STATS);
  STATS_DEALLOC(asRepairStats, numRepairStats, REPAIR_STATS);
  STATS_DEALLOC(asConstructStats, numConstructStats, CONSTRUCT_STATS);
  deallocPropulsionTypes();
  deallocTerrainTable();
  deallocSpecialAbility();

  return true;
}

/* Macro to set the stats for a particular ref
 * The macro uses the ref number in the stats structure to
 * index the correct array entry
 */
#define SET_STATS(stats, list, index, type, refStart) \
	ASSERT_TEXT( ((stats)->ref >= (refStart)) && ((stats)->ref < (refStart) + REF_RANGE), "setStats: Invalid " #type " ref number"); \
	memcpy(&(list)[(index)], (stats), sizeof(type))

/* Return the number of newlines in a file buffer */
uint32_t numCR(const uint8_t* pFileBuffer, uint32_t fileSize)
{
  uint32_t lines = 0;

  while (fileSize-- > 0)
    if (*pFileBuffer++ == '\n')
      lines++;

  return lines;
}

/*******************************************************************************
*		Allocate stats functions
*******************************************************************************/
/* Allocate Weapon stats */
bool statsAllocWeapons(uint32_t numStats)
{
  ALLOC_STATS(numStats, asWeaponStats, numWeaponStats, WEAPON_STATS);
}

/* Allocate Body Stats */
bool statsAllocBody(uint32_t numStats)
{
  ALLOC_STATS(numStats, asBodyStats, numBodyStats, BODY_STATS);
}

/* Allocate Brain Stats */
bool statsAllocBrain(uint32_t numStats)
{
  ALLOC_STATS(numStats, asBrainStats, numBrainStats, BRAIN_STATS);
}

/* Allocate Propulsion Stats */
bool statsAllocPropulsion(uint32_t numStats)
{
  ALLOC_STATS(numStats, asPropulsionStats, numPropulsionStats, PROPULSION_STATS);
}

/* Allocate Sensor Stats */
bool statsAllocSensor(uint32_t numStats)
{
  ALLOC_STATS(numStats, asSensorStats, numSensorStats, SENSOR_STATS);
}

/* Allocate Ecm Stats */
bool statsAllocECM(uint32_t numStats)
{
  ALLOC_STATS(numStats, asECMStats, numECMStats, ECM_STATS);
}

/* Allocate Repair Stats */
bool statsAllocRepair(uint32_t numStats)
{
  ALLOC_STATS(numStats, asRepairStats, numRepairStats, REPAIR_STATS);
}

/* Allocate Program Stats */
/*BOOL statsAllocProgram(UDWORD	numStats)
{
  ALLOC_STATS(numStats, asProgramStats, numProgramStats, PROGRAM_STATS);
}*/

/* Allocate Construct Stats */
bool statsAllocConstruct(uint32_t numStats)
{
  ALLOC_STATS(numStats, asConstructStats, numConstructStats, CONSTRUCT_STATS);
}

char* getStatName(void* Stat)
{
  auto psStats = static_cast<BASE_STATS*>(Stat);

  return (getName(psStats->pName));
}

/*******************************************************************************
*		Load stats functions
*******************************************************************************/
/*Load the weapon stats from the file exported from Access*/
bool loadWeaponStats(const char* pWeaponData, uint32_t bufferSize)
{
  //int8_t			*pData;
  WEAPON_STATS sStats,* psStats,* psStartStats;
  uint32_t NumWeapons = 0, i, rotate, maxElevation, surfaceToAir;
  int32_t minElevation;
  char WeaponName[MAX_NAME_SIZE], GfxFile[MAX_NAME_SIZE];
  char mountGfx[MAX_NAME_SIZE], flightGfx[MAX_NAME_SIZE], hitGfx[MAX_NAME_SIZE], missGfx[MAX_NAME_SIZE], waterGfx[MAX_NAME_SIZE], muzzleGfx[
           MAX_NAME_SIZE], trailGfx[MAX_NAME_SIZE], techLevel[MAX_NAME_SIZE];
  char fireOnMove[MAX_NAME_SIZE], weaponClass[MAX_NAME_SIZE], weaponSubClass[MAX_NAME_SIZE], weaponEffect[MAX_NAME_SIZE], movement[MAX_NAME_SIZE],
         facePlayer[MAX_NAME_SIZE], faceInFlight[MAX_NAME_SIZE], lightWorld[MAX_NAME_SIZE];
  uint32_t longRange, effectSize, numAttackRuns, designable;
  uint32_t numRounds;

  char* StatsName;

  //keep the start so we release it at the end
  //pData = pWeaponData;

  psStats = &sStats;
  /*	psStats = (WEAPON_STATS *)malloc(sizeof(WEAPON_STATS));
    if (psStats == NULL)
    {
      DBERROR(("Weapon Stats - Out of memory"));
      return FALSE;
    }*/
  //reserve the start of the data
  psStartStats = psStats;

  NumWeapons = numCR((uint8_t*)pWeaponData, bufferSize);
  if (!statsAllocWeapons(NumWeapons))
    return false;

  for (i = 0; i < NumWeapons; i++)
  {
    memset(psStats, 0, sizeof(WEAPON_STATS));

    WeaponName[0] = '\0';
    techLevel[0] = '\0';
    GfxFile[0] = '\0';
    mountGfx[0] = '\0';
    muzzleGfx[0] = '\0';
    flightGfx[0] = '\0';
    hitGfx[0] = '\0';
    missGfx[0] = '\0';
    waterGfx[0] = '\0';
    trailGfx[0] = '\0';
    fireOnMove[0] = '\0';
    weaponClass[0] = '\0';
    weaponSubClass[0] = '\0';
    movement[0] = '\0';
    weaponEffect[0] = '\0';
    facePlayer[0] = '\0';
    faceInFlight[0] = '\0';

    //read the data into the storage - the data is delimeted using comma's
    sscanf_s(pWeaponData, "%[^','],%[^','],%d,%d,%d,%d,%d,%d,%[^','],\
			%[^','],%[^','],%[^','],%[^','],%[^','],%[^','],%[^','],%d,\
			%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%[^','],\
			%[^','],%[^','],%[^','],%[^','],%d,%d,%d,%[^','],%[^','],%d,%d,\
			%[^','],%d,%d,%d,%d", (char*)&WeaponName, _countof(WeaponName), (char*)&techLevel, _countof(techLevel), &psStats->buildPower,
             &psStats->buildPoints, &psStats->weight, &psStats->hitPoints, &psStats->systemPoints, &psStats->body, (char*)&GfxFile, _countof(GfxFile),
             (char*)&mountGfx, _countof(mountGfx), (char*)&muzzleGfx, _countof(muzzleGfx), (char*)&flightGfx,_countof(flightGfx), (char*)&hitGfx,
             _countof(hitGfx), (char*)&missGfx, _countof(missGfx), (char*)&waterGfx,_countof(waterGfx), (char*)&trailGfx,_countof(trailGfx),
             &psStats->shortRange, &psStats->longRange, &psStats->shortHit, &psStats->longHit, &psStats->firePause, &psStats->numExplosions,
             &numRounds, &psStats->reloadTime, &psStats->damage, &psStats->radius, &psStats->radiusHit, &psStats->radiusDamage, &psStats->incenTime,
             &psStats->incenDamage, &psStats->incenRadius, &psStats->directLife, &psStats->radiusLife, &psStats->flightSpeed,
             &psStats->indirectHeight, (char*)&fireOnMove,_countof(fireOnMove), (char*)&weaponClass, _countof(weaponClass), (char*)&weaponSubClass,
             _countof(weaponSubClass), (char*)&movement, _countof(movement), (char*)&weaponEffect, _countof(weaponEffect), &rotate, &maxElevation,
             &minElevation, (char*)&facePlayer, _countof(facePlayer), (char*)&faceInFlight,_countof(faceInFlight), &psStats->recoilValue,
             &psStats->minRange, (char*)&lightWorld, _countof(lightWorld), &effectSize, &surfaceToAir, &numAttackRuns, &designable);

    psStats->numRounds = static_cast<uint8_t>(numRounds);

    //#ifdef _DEBUG
    // Hack to get the current stats working... a zero flight speed value will cause an assert in projectile.c line 957
    //  I'm not sure if this should be on debug only...
    //    ... the last thing we want is for a zero value to get through on release (with no asserts!)
    //
    // Anyway if anyone has a problem with this, take it up with Tim ... we have a frank and open discussion about it.
#define DEFAULT_FLIGHTSPEED (500)
    if (psStats->flightSpeed == 0)
    {
      DebugTrace("STATS: Zero Flightspeed for {} - using default of {}\n", WeaponName, DEFAULT_FLIGHTSPEED);
      psStats->flightSpeed = DEFAULT_FLIGHTSPEED;
    }

    if (!allocateStatName((BASE_STATS*)psStats, WeaponName))
      return false;

    psStats->ref = REF_WEAPON_START + i;

    //determine the tech level
    if (!setTechLevel((BASE_STATS*)psStats, techLevel))
      return false;

    //multiply time stats
    psStats->firePause *= WEAPON_TIME;
    psStats->incenTime *= WEAPON_TIME;
    psStats->directLife *= WEAPON_TIME;
    psStats->radiusLife *= WEAPON_TIME;
    psStats->reloadTime *= WEAPON_TIME;

    //get the IMD for the component
    if (strcmp(GfxFile, "0"))
    {
      psStats->pIMD = static_cast<iIMDShape*>(resGetData("IMD", GfxFile));
      if (psStats->pIMD == nullptr)
      {
        Fatal("Cannot find the weapon PIE for record {}", getStatName(psStats));
        return false;
      }
    }
    else
      psStats->pIMD = nullptr;
    //get the rest of the imd's
    if (strcmp(mountGfx, "0"))
    {
      psStats->pMountGraphic = static_cast<iIMDShape*>(resGetData("IMD", mountGfx));
      if (psStats->pMountGraphic == nullptr)
      {
        Fatal("Cannot find the mount PIE for record {}", getStatName(psStats));
        return false;
      }
    }
    else
      psStats->pMountGraphic = nullptr;

    if (GetGameMode() == GS_NORMAL)
    {
      psStats->pMuzzleGraphic = static_cast<iIMDShape*>(resGetData("IMD", muzzleGfx));
      if (psStats->pMuzzleGraphic == nullptr)
      {
        Fatal("Cannot find the muzzle PIE for record {}", getStatName(psStats));
        return false;
      }

      psStats->pInFlightGraphic = static_cast<iIMDShape*>(resGetData("IMD", flightGfx));
      if (psStats->pInFlightGraphic == nullptr)
      {
        Fatal("Cannot find the flight PIE for record {}", getStatName(psStats));
        return false;
      }

      psStats->pTargetHitGraphic = static_cast<iIMDShape*>(resGetData("IMD", hitGfx));
      if (psStats->pTargetHitGraphic == nullptr)
      {
        Fatal("Cannot find the target hit PIE for record {}", getStatName(psStats));
        return false;
      }

      psStats->pTargetMissGraphic = static_cast<iIMDShape*>(resGetData("IMD", missGfx));
      if (psStats->pTargetMissGraphic == nullptr)
      {
        Fatal("Cannot find the target miss PIE for record {}", getStatName(psStats));
        return false;
      }

      psStats->pWaterHitGraphic = static_cast<iIMDShape*>(resGetData("IMD", waterGfx));
      if (psStats->pWaterHitGraphic == nullptr)
      {
        Fatal("Cannot find the water hit PIE for record {}", getStatName(psStats));
        return false;
      }
      //trail graphic can be null
      if (strcmp(trailGfx, "0"))
      {
        psStats->pTrailGraphic = static_cast<iIMDShape*>(resGetData("IMD", trailGfx));
        if (psStats->pTrailGraphic == nullptr)
        {
          Fatal("Cannot find the trail PIE for record {}", getStatName(psStats));
          return false;
        }
      }
      else
        psStats->pTrailGraphic = nullptr;
    }

    //set the fireOnMove
    if (!strcmp(fireOnMove, "NO"))
      psStats->fireOnMove = FOM_NO;
    else if (!strcmp(fireOnMove, "PARTIAL"))
      psStats->fireOnMove = FOM_PARTIAL;
    else if (!strcmp(fireOnMove, "YES"))
      psStats->fireOnMove = FOM_YES;
    else
    {
      Fatal("Invalid fire on move flag for weapon {}", getStatName(psStats));
      return false;
    }

    //set the weapon class
    if (!strcmp(weaponClass, "KINETIC"))
      psStats->weaponClass = WC_KINETIC;
    else if (!strcmp(weaponClass, "EXPLOSIVE"))
      //psStats->weaponClass = WC_EXPLOSIVE;
      psStats->weaponClass = WC_KINETIC;
    else if (!strcmp(weaponClass, "HEAT"))
      psStats->weaponClass = WC_HEAT;
    else if (!strcmp(weaponClass, "MISC"))
    //psStats->weaponClass = WC_MISC;
      psStats->weaponClass = WC_HEAT;
    else
    {
      Fatal("Invalid weapon class for weapon {}", getStatName(psStats));
      return false;
    }

    //set the subClass
    psStats->weaponSubClass = static_cast<WEAPON_SUBCLASS>(getWeaponSubClass(weaponSubClass));
    if (psStats->weaponSubClass == INVALID_SUBCLASS)
      return false;

    //set the movement model
    psStats->movementModel = static_cast<MOVEMENT_MODEL>(getMovementModel(movement));
    if (psStats->movementModel == INVALID_MOVEMENT)
      return false;

    //set the weapon effect
    psStats->weaponEffect = static_cast<WEAPON_EFFECT>(getWeaponEffect(weaponEffect));
    if (psStats->weaponEffect == INVALID_WEAPON_EFFECT)
    {
      Fatal("loadWepaonStats: Invalid weapon effect for weapon {}", getStatName(psStats));
      return false;
    }

    StatsName = psStats->pName;

    //covered by the movement model now - AB 15/06/98
    //set the homing round
    /*if (compareYes(homingRound, StatsName))
    {
      psStats->homingRound = TRUE;
    }
    else
    {
      psStats->homingRound = FALSE;
    }*/

    //set the face Player value
    if (compareYes(facePlayer, StatsName))
      psStats->facePlayer = true;
    else
      psStats->facePlayer = false;

    //set the In flight face Player value
    if (compareYes(faceInFlight, StatsName))
      psStats->faceInFlight = true;
    else
      psStats->faceInFlight = false;

    //set the light world value
    if (compareYes(lightWorld, StatsName))
      psStats->lightWorld = true;
    else
      psStats->lightWorld = false;

    //set the effect size
    if (effectSize > UINT8_MAX)
    {
      Fatal("loadWeaponStats: effectSize is greater than 255 for weapon %s", getStatName(psStats));
      return false;
    }
    psStats->effectSize = static_cast<uint8_t>(effectSize);

    //set the rotate angle
    if (rotate > UINT8_MAX)
    {
      Fatal("loadWeaponStats: rotate is greater than 255 for weapon %s", getStatName(psStats));
      return false;
    }
    psStats->rotate = static_cast<uint8_t>(rotate);

    //set the minElevation
    if (minElevation > INT8_MAX || minElevation < INT8_MIN)
    {
      Fatal("loadWeaponStats: minElevation is outside of limits for weapon %s", getStatName(psStats));
      return false;
    }
    psStats->minElevation = static_cast<int8_t>(minElevation);

    //set the maxElevation
    if (maxElevation > UINT8_MAX)
    {
      Fatal("loadWeaponStats: maxElevation is outside of limits for weapon %s", getStatName(psStats));
      return false;
    }
    psStats->maxElevation = static_cast<uint8_t>(maxElevation);

    //set the surfaceAir 
    if (surfaceToAir > UINT8_MAX)
    {
      Fatal("loadWeaponStats: Surface to Air is outside of limits for weapon %s", getStatName(psStats));
      return false;
    }
    if (surfaceToAir == 0)
      psStats->surfaceToAir = static_cast<uint8_t>(SHOOT_ON_GROUND);
    else if (surfaceToAir <= 50)
      psStats->surfaceToAir = static_cast<uint8_t>(SHOOT_IN_AIR);
    else
      psStats->surfaceToAir = static_cast<uint8_t>((SHOOT_ON_GROUND | SHOOT_IN_AIR));

    //set the attackRuns for VTOLs
    if (numAttackRuns > UINT8_MAX)
    {
      Fatal("loadWeaponStats: num of attack runs is outside of limits for weapon %s", getStatName(psStats));
      return false;
    }
    psStats->vtolAttackRuns = static_cast<uint8_t>(numAttackRuns);

    //set design flag
    if (designable)
      psStats->design = true;
    else
      psStats->design = false;

    // error check the ranges
    if (psStats->flightSpeed > 0 && !proj_Direct(psStats))
      longRange = static_cast<uint32_t>(proj_GetLongRange(psStats, 0));
    else
      longRange = UINT32_MAX;
    if (psStats->shortRange > longRange)
      DebugTrace("{} flight speed is too low to reach short range (max range {})\n", WeaponName, longRange);
    else if (psStats->longRange > longRange)
      DebugTrace("{} flight speed is too low to reach long range (max range {})\n", WeaponName, longRange);

    //set the weapon sounds to default value
    psStats->iAudioFireID = NO_SOUND;
    psStats->iAudioImpactID = NO_SOUND;

    //save the stats
    statsSetWeapon(psStats, i);

    //set the max stat values for the design screen
    if (psStats->design)
    {
      setMaxWeaponRange(psStats->longRange);
      setMaxWeaponDamage(psStats->damage);
      setMaxComponentWeight(psStats->weight);
    }

    psStats = psStartStats;
    //increment the pointer to the start of the next record
    pWeaponData = strchr(pWeaponData, '\n') + 1;
  }
  return true;
}

/*Load the Body stats from the file exported from Access*/
bool loadBodyStats(const char* pBodyData, uint32_t bufferSize)
{
  BODY_STATS sStats;
  uint32_t designable;
  char BodyName[MAX_NAME_SIZE], size[MAX_NAME_SIZE], GfxFile[MAX_NAME_SIZE], techLevel[MAX_NAME_SIZE], flameIMD[MAX_NAME_SIZE];

  BODY_STATS* psStats = &sStats;

  //reserve the start of the data
  BODY_STATS* psStartStats = psStats;

  uint32_t NumBody = numCR((uint8_t*)pBodyData, bufferSize);

  if (!statsAllocBody(NumBody))
    return false;

  for (uint32_t i = 0; i < NumBody; i++)
  {
    memset(psStats, 0, sizeof(BODY_STATS));

    BodyName[0] = '\0';
    techLevel[0] = '\0';
    size[0] = '\0';
    GfxFile[0] = '\0';
    flameIMD[0] = '\0';
    //read the data into the storage - the data is delimeted using comma's
    sscanf(pBodyData, "%[^','],%[^','],%[^','],%d,%d,%d,%d,%[^','],\
			%d,%d,%d,%d,%d,%[^','],%d", (char*)&BodyName, (char*)&techLevel, (char*)&size, &psStats->buildPower, &psStats->buildPoints, &psStats->weight,
           &psStats->body, (char*)&GfxFile, &psStats->systemPoints, &psStats->weaponSlots, &psStats->powerOutput, &psStats->armourValue[WC_KINETIC],
           &psStats->armourValue[WC_HEAT], (char*)&flameIMD, &designable);//, &psStats->armourValue[WC_EXPLOSIVE], 
    //&psStats->armourValue[WC_MISC]);

#if (MAX_PLAYERS!=4 && MAX_PLAYERS!=8)
#error Invalid number of players
#endif

    //allocate storage for the name
    /*psStats->pName = (STRING *)malloc((strlen(BodyName))+1);
    if (psStats->pName == NULL)
    {
      DBERROR(("Body Stats Name - Out of memory"));
      return FALSE;
    }
    strcpy(psStats->pName,BodyName);*/
    if (!allocateStatName((BASE_STATS*)psStats, BodyName))
      return false;

    psStats->ref = REF_BODY_START + i;

    //determine the tech level
    if (!setTechLevel((BASE_STATS*)psStats, techLevel))
      return false;

    if (!getBodySize(size, &psStats->size))
    {
      Fatal("loadBodyStats: unknown body size for %s", getStatName(psStats));
      return false;
    }

    //set design flag
    if (designable)
      psStats->design = true;
    else
      psStats->design = false;

    //get the IMD for the component
    if (strcmp(GfxFile, "0"))
    {
      psStats->pIMD = static_cast<iIMDShape*>(resGetData("IMD", GfxFile));
      if (psStats->pIMD == nullptr)
      {
        Fatal("Cannot find the body PIE for record {}", getStatName(psStats));
        return false;
      }
    }
    else
      psStats->pIMD = nullptr;

    //get the flame graphic
    if (strcmp(flameIMD, "0"))
    {
      psStats->pFlameIMD = static_cast<iIMDShape*>(resGetData("IMD", flameIMD));
      if (psStats->pFlameIMD == nullptr)
      {
        Fatal("Cannot find the flame PIE for record {}", getStatName(psStats));
        return false;
      }
    }
    else
      psStats->pFlameIMD = nullptr;

    //save the stats
    statsSetBody(psStats, i);

    //set the max stat values for the design screen
    if (psStats->design)
    {
      setMaxBodyArmour(psStats->armourValue[WC_KINETIC]);
      setMaxBodyArmour(psStats->armourValue[WC_HEAT]);
      setMaxBodyPower(psStats->powerOutput);
      setMaxBodyPoints(psStats->body);
      setMaxComponentWeight(psStats->weight);
    }

    psStats = psStartStats;
    //increment the pointer to the start of the next record
    pBodyData = strchr(pBodyData, '\n') + 1;
  }
  //	free(pData);
  //	free(psStats);
  return true;
}

/*Load the Brain stats from the file exported from Access*/
bool loadBrainStats(const char* pBrainData, uint32_t bufferSize)
{
  //int8_t		*pData;
  BRAIN_STATS sStats;
  char BrainName[MAX_NAME_SIZE], techLevel[MAX_NAME_SIZE], weaponName[MAX_NAME_SIZE];

  //keep the start so we can release it at the end
  //pData = pBrainData;

  BRAIN_STATS* psStats = &sStats;
  /*	psStats = (BRAIN_STATS *)malloc(sizeof(BRAIN_STATS));
    if (psStats == NULL)
    {
      DBERROR(("Brain Stats - Out of memory"));
      return FALSE;
    }*/
  //reserve the start of the data
  BRAIN_STATS* psStartStats = psStats;

  uint32_t NumBrain = numCR((uint8_t*)pBrainData, bufferSize);

  if (!statsAllocBrain(NumBrain))
    return false;

  for (uint32_t i = 0; i < NumBrain; i++)
  {
    memset(psStats, 0, sizeof(BRAIN_STATS));

    BrainName[0] = '\0';
    techLevel[0] = '\0';
    weaponName[0] = '\0';
    //read the data into the storage - the data is delimeted using comma's
    sscanf(pBrainData, "%[^','],%[^','],%d,%d,%d,%d,%d,%[^','],%d", (char*)&BrainName, (char*)&techLevel, &psStats->buildPower, &psStats->buildPoints,
           &psStats->weight, &psStats->hitPoints, &psStats->systemPoints, (char*)&weaponName,
           &psStats->progCap); //, &psStats->AICap, &psStats->AISpeed);

    if (!allocateStatName((BASE_STATS*)psStats, BrainName))
      return false;

    psStats->ref = REF_BRAIN_START + i;

    //determine the tech level
    if (!setTechLevel((BASE_STATS*)psStats, techLevel))
      return false;

    //check weapon attached
    if (!strcmp(weaponName, "0"))
      psStats->psWeaponStat = nullptr;
    else
    {
      //get the weapon stat
      if (!getResourceName(weaponName))
        return false;
      uint32_t incW = getCompFromName(COMP_WEAPON, weaponName);
      //if weapon not found - error
      if (incW == -1)
      {
        Fatal("Unable to find Weapon {} for brain {}", weaponName, BrainName);
        return false;
      }
      //Weapon found, alloc this to the brain
      psStats->psWeaponStat = &asWeaponStats[incW];
    }

    // All brains except ZNULLBRAIN available in design screen
    if (strcmp(BrainName, "ZNULLBRAIN") == 0)
      psStats->design = false;
    else
      psStats->design = true;

    //save the stats
    statsSetBrain(psStats, i);

    psStats = psStartStats;
    //increment the pointer to the start of the next record
    pBrainData = strchr(pBrainData, '\n') + 1;
  }
  //	free(pData);
  //	free(psStats);
  return true;
}

/*returns the propulsion type based on the string name passed in */
uint8_t getPropulsionType(char* pType)
{
  if (!strcmp(pType, "Wheeled"))
    return WHEELED;
  if (!strcmp(pType, "Tracked"))
    return TRACKED;
  if (!strcmp(pType, "Legged"))
    return LEGGED;
  if (!strcmp(pType, "Hover"))
    return HOVER;
  if (!strcmp(pType, "Ski"))
    return SKI;
  if (!strcmp(pType, "Lift"))
    return LIFT;
  if (!strcmp(pType, "Propellor"))
    return PROPELLOR;
  if (!strcmp(pType, "Half-Tracked"))
    return HALF_TRACKED;
  if (!strcmp(pType, "Jump"))
    return JUMP;

  return INVALID_PROP_TYPE;
}

/*Load the Propulsion stats from the file exported from Access*/
bool loadPropulsionStats(const char* pPropulsionData, uint32_t bufferSize)
{
  //int8_t				*pData;
  PROPULSION_STATS sStats;
  uint32_t i, designable;
  char PropulsionName[MAX_NAME_SIZE], imdName[MAX_NAME_SIZE], techLevel[MAX_NAME_SIZE], type[MAX_NAME_SIZE];

  //keep the start so we release it at the end
  //pData = pPropulsionData;

  PROPULSION_STATS* psStats = &sStats;
  /*	psStats = (PROPULSION_STATS *)malloc(sizeof(PROPULSION_STATS));
    if (psStats == NULL)
    {
      DBERROR(("Propulsion Stats - Out of memory"));
      return FALSE;
    }*/
  //reserve the start of the data
  PROPULSION_STATS* psStartStats = psStats;

  uint32_t NumPropulsion = numCR((uint8_t*)pPropulsionData, bufferSize);
  if (!statsAllocPropulsion(NumPropulsion))
    return false;

  for (i = 0; i < NumPropulsion; i++)
  {
    memset(psStats, 0, sizeof(PROPULSION_STATS));

    PropulsionName[0] = '\0';
    techLevel[0] = '\0';
    imdName[0] = '\0';

    //read the data into the storage - the data is delimeted using comma's
    sscanf(pPropulsionData, "%[^','],%[^','],%d,%d,%d,%d,%d,%d,%[^','],\
			%[^','],%d,%d", (char*)&PropulsionName, (char*)&techLevel, &psStats->buildPower, &psStats->buildPoints, &psStats->weight, &psStats->hitPoints,
           &psStats->systemPoints, &psStats->body, (char*)&imdName, (char*)&type, &psStats->maxSpeed, &designable);

#if (MAX_PLAYERS!=4 && MAX_PLAYERS!=8)
#error Invalid number of players
#endif

    if (!allocateStatName((BASE_STATS*)psStats, PropulsionName))
      return false;

    psStats->ref = REF_PROPULSION_START + i;

    //determine the tech level
    if (!setTechLevel((BASE_STATS*)psStats, techLevel))
      return false;

    //set design flag
    if (designable)
      psStats->design = true;
    else
      psStats->design = false;

    //deal with imd - stored so that got something to see in Design Screen!
    if (strcmp(imdName, "0"))
    {
      psStats->pIMD = static_cast<iIMDShape*>(resGetData("IMD", imdName));
      if (psStats->pIMD == nullptr)
      {
        Fatal("Cannot find the propulsion PIE for record {}", getStatName(psStats));
        return false;
      }
    }
    else
      psStats->pIMD = nullptr;

    //set up the stats type
    psStats->propulsionType = getPropulsionType(type);
    if (psStats->propulsionType == INVALID_PROP_TYPE)
    {
      Fatal("loadPropulsionStats: Invalid Propulsion type for {}", getStatName(psStats));
      return false;
    }

    //save the stats
    statsSetPropulsion(psStats, i);

    //set the max stat values for the design screen
    if (psStats->design)
      setMaxPropulsionSpeed(psStats->maxSpeed);
    //setMaxComponentWeight(psStats->weight);

    psStats = psStartStats;
    //increment the pointer to the start of the next record
    pPropulsionData = strchr(pPropulsionData, '\n') + 1;
  }
  //	free(pData);
  //	free(psStats);

  /*since propulsion weight is a multiple of body weight we may need to
  adjust the max component weight value*/
  //check we've loaded them both in
  if (!asBodyStats.empty() && !asPropulsionStats.empty())
    //check against each body stat
    for (i = 0; i < numBodyStats; i++)
      //check stat is designable
      if (asBodyStats[i].design)
        //check against each propulsion stat
        for (NumPropulsion = 0; NumPropulsion < numPropulsionStats; NumPropulsion++)
          //check stat is designable
          if (asPropulsionStats[NumPropulsion].design)
            setMaxComponentWeight(asPropulsionStats[NumPropulsion].weight * asBodyStats[i].weight / 100);

  return true;
}

/*Load the Sensor stats from the file exported from Access*/
bool loadSensorStats(const char* pSensorData, uint32_t bufferSize)
{
  SENSOR_STATS sStats;
  uint32_t designable;
  char SensorName[MAX_NAME_SIZE], location[MAX_NAME_SIZE], GfxFile[MAX_NAME_SIZE], type[MAX_NAME_SIZE];
  char mountGfx[MAX_NAME_SIZE], techLevel[MAX_NAME_SIZE];

  //keep the start so we release it at the end
  //pData = pSensorData;

  SENSOR_STATS* psStats = &sStats;

  //reserve the start of the data
  SENSOR_STATS* psStartStats = psStats;

  uint32_t NumSensor = numCR((uint8_t*)pSensorData, bufferSize);
  if (!statsAllocSensor(NumSensor))
    return false;

  for (uint32_t i = 0; i < NumSensor; i++)
  {
    memset(psStats, 0, sizeof(SENSOR_STATS));

    SensorName[0] = '\0';
    techLevel[0] = '\0';
    GfxFile[0] = '\0';
    mountGfx[0] = '\0';
    location[0] = '\0';
    type[0] = '\0';
    //read the data into the storage - the data is delimeted using comma's
    sscanf(pSensorData, "%[^','],%[^','],%d,%d,%d,%d,%d,%d,%[^','],\
			%[^','],%d,%[^','],%[^','],%d,%d,%d", (char*)&SensorName, (char*)&techLevel, &psStats->buildPower, &psStats->buildPoints, &psStats->weight,
           &psStats->hitPoints, &psStats->systemPoints, &psStats->body, (char*)&GfxFile, (char*)&mountGfx, &psStats->range, (char*)&location,
           (char*)&type, &psStats->time, &psStats->power, &designable);

#if (MAX_PLAYERS!=4 && MAX_PLAYERS!=8)
#error Invalid number of players
#endif

    if (!allocateStatName((BASE_STATS*)psStats, SensorName))
      return false;

    psStats->ref = REF_SENSOR_START + i;

    //determine the tech level
    if (!setTechLevel((BASE_STATS*)psStats, techLevel))
      return false;

    if (!strcmp(location, "DEFAULT"))
      psStats->location = LOC_DEFAULT;
    else if (!strcmp(location, "TURRET"))
      psStats->location = LOC_TURRET;
    else
      Fatal("Invalid Sensor location");

    if (!strcmp(type, "STANDARD"))
      psStats->type = STANDARD_SENSOR;
    else if (!strcmp(type, "INDIRECT CB"))
      psStats->type = INDIRECT_CB_SENSOR;
    else if (!strcmp(type, "VTOL CB"))
      psStats->type = VTOL_CB_SENSOR;
    else if (!strcmp(type, "VTOL INTERCEPT"))
      psStats->type = VTOL_INTERCEPT_SENSOR;
    else if (!strcmp(type, "SUPER"))
      psStats->type = SUPER_SENSOR;
    else
      Fatal("Invalid Sensor type");

    //multiply time stats
    psStats->time *= WEAPON_TIME;

    //set design flag
    if (designable)
      psStats->design = true;
    else
      psStats->design = false;

    //get the IMD for the component
    if (strcmp(mountGfx, "0"))
    {
      psStats->pIMD = static_cast<iIMDShape*>(resGetData("IMD", GfxFile));
      if (psStats->pIMD == nullptr)
      {
        Fatal("Cannot find the sensor PIE for record {}", getStatName(psStats));
        return false;
      }
    }
    else
      psStats->pIMD = nullptr;

    if (strcmp(mountGfx, "0"))
    {
      psStats->pMountGraphic = static_cast<iIMDShape*>(resGetData("IMD", mountGfx));
      if (psStats->pMountGraphic == nullptr)
      {
        Fatal("Cannot find the mount PIE for record {}", getStatName(psStats));
        return false;
      }
    }
    else
      psStats->pMountGraphic = nullptr;

    //save the stats
    statsSetSensor(psStats, i);

    //set the max stat values for the design screen
    if (psStats->design)
    {
      setMaxSensorRange(psStats->range);
      setMaxSensorPower(psStats->power);
      setMaxComponentWeight(psStats->weight);
    }

    psStats = psStartStats;
    //increment the pointer to the start of the next record
    pSensorData = strchr(pSensorData, '\n') + 1;
  }
  //	free(pData);
  //	free(psStats);
  return true;
}

/*Load the ECM stats from the file exported from Access*/
bool loadECMStats(const char* pECMData, uint32_t bufferSize)
{
  //int8_t		*pData;
  ECM_STATS sStats;
  uint32_t designable;
  char ECMName[MAX_NAME_SIZE], location[MAX_NAME_SIZE], GfxFile[MAX_NAME_SIZE];
  char mountGfx[MAX_NAME_SIZE], techLevel[MAX_NAME_SIZE];

  //keep the start so we release it at the end
  //pData = pECMData;

  ECM_STATS* psStats = &sStats;
  /*	psStats = (ECM_STATS *)malloc(sizeof(ECM_STATS));
    if (psStats == NULL)
    {
      DBERROR(("ECM Stats - Out of memory"));
      return FALSE;
    }*/
  //reserve the start of the data
  ECM_STATS* psStartStats = psStats;

  uint32_t NumECM = numCR((uint8_t*)pECMData, bufferSize);

  if (!statsAllocECM(NumECM))
    return false;

  for (uint32_t i = 0; i < NumECM; i++)
  {
    memset(psStats, 0, sizeof(ECM_STATS));

    ECMName[0] = '\0';
    techLevel[0] = '\0';
    GfxFile[0] = '\0';
    mountGfx[0] = '\0';
    location[0] = '\0';
    //read the data into the storage - the data is delimeted using comma's
    sscanf(pECMData, "%[^','],%[^','],%d,%d,%d,%d,%d,%d,%[^','],%[^','],\
			%[^','],%d,%d", (char*)&ECMName, (char*)&techLevel, &psStats->buildPower, &psStats->buildPoints, &psStats->weight, &psStats->hitPoints,
           &psStats->systemPoints, &psStats->body, (char*)&GfxFile, (char*)&mountGfx, (char*)&location, &psStats->power, &designable);

    // set a default ECM range for now
    psStats->range = TILE_UNITS * 8;

#if (MAX_PLAYERS!=4 && MAX_PLAYERS!=8)
#error Invalid number of players
#endif

    if (!allocateStatName((BASE_STATS*)psStats, ECMName))
      return false;

    psStats->ref = REF_ECM_START + i;

    //determine the tech level
    if (!setTechLevel((BASE_STATS*)psStats, techLevel))
      return false;

    if (!strcmp(location, "DEFAULT"))
      psStats->location = LOC_DEFAULT;
    else if (!strcmp(location, "TURRET"))
      psStats->location = LOC_TURRET;
    else
      Fatal("Invalid ECM location");

    //set design flag
    if (designable)
      psStats->design = true;
    else
      psStats->design = false;

    //get the IMD for the component
    if (strcmp(GfxFile, "0"))
    {
      psStats->pIMD = static_cast<iIMDShape*>(resGetData("IMD", GfxFile));
      if (psStats->pIMD == nullptr)
      {
        Fatal("Cannot find the ECM PIE for record {}", getStatName(psStats));
        return false;
      }
    }
    else
      psStats->pIMD = nullptr;

    if (strcmp(mountGfx, "0"))
    {
      psStats->pMountGraphic = static_cast<iIMDShape*>(resGetData("IMD", mountGfx));
      if (psStats->pMountGraphic == nullptr)
      {
        Fatal("Cannot find the mount PIE for record {}", getStatName(psStats));
        return false;
      }
    }
    else
    //set to NULL
      psStats->pMountGraphic = nullptr;

    //save the stats
    statsSetECM(psStats, i);

    //set the max stat values for the design screen
    if (psStats->design)
    {
      setMaxECMPower(psStats->power);
      setMaxComponentWeight(psStats->weight);
    }

    psStats = psStartStats;
    //increment the pointer to the start of the next record
    pECMData = strchr(pECMData, '\n') + 1;
  }
  //	free(pData);
  //	free(psStats);
  return true;
}

/*Load the Repair stats from the file exported from Access*/
bool loadRepairStats(const char* pRepairData, uint32_t bufferSize)
{
  //int8_t			*pData;
  REPAIR_STATS sStats;
  uint32_t designable;
  char RepairName[MAX_NAME_SIZE], techLevel[MAX_NAME_SIZE], GfxFile[MAX_NAME_SIZE], mountGfx[MAX_NAME_SIZE], location[MAX_NAME_SIZE];

  REPAIR_STATS* psStats = &sStats;

  //reserve the start of the data
  REPAIR_STATS* psStartStats = psStats;

  uint32_t NumRepair = numCR((uint8_t*)pRepairData, bufferSize);

  if (!statsAllocRepair(NumRepair))
    return false;

  for (uint32_t i = 0; i < NumRepair; i++)
  {
    memset(psStats, 0, sizeof(REPAIR_STATS));

    RepairName[0] = '\0';
    techLevel[0] = '\0';
    GfxFile[0] = '\0';
    mountGfx[0] = '\0';
    location[0] = '\0';

    //read the data into the storage - the data is delimeted using comma's
    sscanf(pRepairData, "%[^','],%[^','],%d,%d,%d,%d,%d,%d,%[^','],\
			%[^','],%[^','],%d,%d,%d", (char*)&RepairName, (char*)&techLevel, &psStats->buildPower, &psStats->buildPoints, &psStats->weight,
           &psStats->hitPoints, &psStats->systemPoints, &psStats->repairArmour, (char*)&location, (char*)&GfxFile, (char*)&mountGfx,
           &psStats->repairPoints, &psStats->time, &designable);

    if (!allocateStatName((BASE_STATS*)psStats, RepairName))
      return false;

    psStats->ref = REF_REPAIR_START + i;

    //determine the tech level
    if (!setTechLevel((BASE_STATS*)psStats, techLevel))
      return false;

    if (!strcmp(location, "DEFAULT"))
      psStats->location = LOC_DEFAULT;
    else if (!strcmp(location, "TURRET"))
      psStats->location = LOC_TURRET;
    else
      Fatal("Invalid Repair location");

    //multiply time stats
    psStats->time *= WEAPON_TIME;

    //check its not 0 since we will be dividing by it at a later stage
    if (psStats->time == 0)
    {
      Fatal("loadRepairStats: the delay time cannot be zero for %s", psStats->pName);
      psStats->time = 1;
    }

    //set design flag
    if (designable)
      psStats->design = true;
    else
      psStats->design = false;

    //get the IMD for the component
    if (strcmp(GfxFile, "0"))
    {
      psStats->pIMD = static_cast<iIMDShape*>(resGetData("IMD", GfxFile));
      if (psStats->pIMD == nullptr)
      {
        Fatal("Cannot find the Repair PIE for record {}", getStatName(psStats));
        return false;
      }
    }
    else
      psStats->pIMD = nullptr;

    if (strcmp(mountGfx, "0"))
    {
      psStats->pMountGraphic = static_cast<iIMDShape*>(resGetData("IMD", mountGfx));
      if (psStats->pMountGraphic == nullptr)
      {
        Fatal("Cannot find the Repair mount PIE for record {}", getStatName(psStats));
        return false;
      }
    }
    else
    //set to NULL
      psStats->pMountGraphic = nullptr;

    //save the stats
    statsSetRepair(psStats, i);

    //set the max stat values for the design screen
    if (psStats->design)
    {
      setMaxRepairPoints(psStats->repairPoints);
      setMaxComponentWeight(psStats->weight);
    }

    psStats = psStartStats;
    //increment the pointer to the start of the next record
    pRepairData = strchr(pRepairData, '\n') + 1;
  }
  return true;
}

/*Load the Construct stats from the file exported from Access*/
bool loadConstructStats(const char* pConstructData, uint32_t bufferSize)
{
  CONSTRUCT_STATS sStats;
  uint32_t designable;
  char ConstructName[MAX_NAME_SIZE], GfxFile[MAX_NAME_SIZE];
  char mountGfx[MAX_NAME_SIZE], techLevel[MAX_NAME_SIZE];

  CONSTRUCT_STATS* psStats = &sStats;

  //reserve the start of the data
  CONSTRUCT_STATS* psStartStats = psStats;

  uint32_t NumConstruct = numCR((uint8_t*)pConstructData, bufferSize);
  if (!statsAllocConstruct(NumConstruct))
    return false;

  for (uint32_t i = 0; i < NumConstruct; i++)
  {
    memset(psStats, 0, sizeof(CONSTRUCT_STATS));

    ConstructName[0] = '\0';
    techLevel[0] = '\0';
    GfxFile[0] = '\0';
    mountGfx[0] = '\0';
    //read the data into the storage - the data is delimeted using comma's
    sscanf(pConstructData, "%[^','],%[^','],%d,%d,%d,%d,%d,%d,%[^','],\
			%[^','],%d,%d", (char*)&ConstructName, (char*)&techLevel, &psStats->buildPower, &psStats->buildPoints, &psStats->weight, &psStats->hitPoints,
           &psStats->systemPoints, &psStats->body, (char*)&GfxFile, (char*)&mountGfx, &psStats->constructPoints, &designable);

#if (MAX_PLAYERS!=4 && MAX_PLAYERS!=8)
#error Invalid number of players
#endif

    if (!allocateStatName((BASE_STATS*)psStats, ConstructName))
      return false;

    psStats->ref = REF_CONSTRUCT_START + i;

    //determine the tech level
    if (!setTechLevel((BASE_STATS*)psStats, techLevel))
      return false;

    //set design flag
    if (designable)
      psStats->design = true;
    else
      psStats->design = false;

    //get the IMD for the component
    if (strcmp(GfxFile, "0"))
    {
      psStats->pIMD = static_cast<iIMDShape*>(resGetData("IMD", GfxFile));
      if (psStats->pIMD == nullptr)
      {
        Fatal("Cannot find the constructor PIE for record {}", getStatName(psStats));
        return false;
      }
    }
    else
      psStats->pIMD = nullptr;

    if (strcmp(mountGfx, "0"))
    {
      psStats->pMountGraphic = static_cast<iIMDShape*>(resGetData("IMD", mountGfx));
      if (psStats->pMountGraphic == nullptr)
      {
        Fatal("Cannot find the mount PIE for record {}", getStatName(psStats));
        return false;
      }
    }
    else
    //set to NULL
      psStats->pMountGraphic = nullptr;

    //save the stats
    statsSetConstruct(psStats, i);

    //set the max stat values for the design screen
    if (psStats->design)
    {
      setMaxConstPoints(psStats->constructPoints);
      setMaxComponentWeight(psStats->weight);
    }

    psStats = psStartStats;
    //increment the pointer to the start of the next record
    pConstructData = strchr(pConstructData, '\n') + 1;
  }
  //	free(pData);
  //	free(psStats);
  return true;
}

/*Load the Propulsion Types from the file exported from Access*/
bool loadPropulsionTypes(const char* pPropTypeData, uint32_t bufferSize)
{
  //int8_t				*pData;
  uint32_t multiplier;
  char PropulsionName[MAX_NAME_SIZE], flightName[MAX_NAME_SIZE];

  UNUSEDPARAMETER(bufferSize);

  //keep the start so we can release it at the end
  //pData = pPropTypeData;

  //NumTypes = numCR((uint8_t *)pPropTypeData, bufferSize);
  uint32_t NumTypes = NUM_PROP_TYPES;

  //allocate storage for the stats
  asPropulsionTypes.assign(NumTypes, PROPULSION_TYPES{});

  //	numPropulsionTypes = NumTypes;

  for (uint32_t i = 0; i < NumTypes; i++)
  {
    //read the data into the storage - the data is delimeted using comma's
    sscanf(pPropTypeData, "%[^','],%[^','],%d", (char*)&PropulsionName, (char*)&flightName, &multiplier);

    //allocate storage for the name
    /*#ifdef HASH_NAMES
        asPropulsionTypes->NameHash=HashString(PropulsionName);
    #else
        asPropulsionTypes->pName = (STRING *)malloc((strlen(PropulsionName))+1);
        if (asPropulsionTypes->pName == NULL)
        {
          DBERROR(("Propulsion Type Name - Out of memory"));
          return FALSE;
        }
        strcpy(asPropulsionTypes->pName,PropulsionName);
    #endif
    */
    //set the pointer for this record based on the name
    uint32_t type = getPropulsionType(PropulsionName);
    if (type == INVALID_PROP_TYPE)
    {
      Fatal("loadPropulsionTypes: Invalid Propulsion type - {}", PropulsionName);
      return false;
    }

    PROPULSION_TYPES* pPropType = &asPropulsionTypes[type];

    if (!strcmp(flightName, "GROUND"))
      pPropType->travel = GROUND;
    else if (!strcmp(flightName, "AIR"))
      pPropType->travel = AIR;
    else
      Fatal("Invalid travel type for Propulsion");

    //don't care about this anymore! AB FRIDAY 13/11/98
    //want it back again! AB 27/11/98
    if (multiplier > UINT16_MAX)
    {
      Fatal("loadPropulsionTypes: power Ratio multiplier too high");
      //set to a default value since not life threatening!
      multiplier = 100;
    }
    pPropType->powerRatioMult = static_cast<uint16_t>(multiplier);

    //initialise all the sound variables
    pPropType->startID = NO_SOUND;
    pPropType->idleID = NO_SOUND;
    pPropType->moveOffID = NO_SOUND;
    pPropType->moveID = NO_SOUND;
    pPropType->hissID = NO_SOUND;
    pPropType->shutDownID = NO_SOUND;

    //increment the pointer to the start of the next record
    pPropTypeData = strchr(pPropTypeData, '\n') + 1;
  }
  //	free(pData);

  return true;
}

/*Load the Terrain Table from the file exported from Access*/
bool loadTerrainTable(const char* pTerrainTableData, uint32_t bufferSize)
{
  //int8_t			*pData;
  TERRAIN_TABLE* pTerrainTable;
  uint32_t i, j;
  uint32_t terrainType, propulsionType, speedFactor;

  //pData = pTerrainTableData;

  uint32_t NumEntries = numCR((uint8_t*)pTerrainTableData, bufferSize);

  //allocate storage for the stats
  asTerrainTable.assign(NUM_PROP_TYPES * TERRAIN_TYPES, TERRAIN_TABLE{});

  //initialise the storage to 100
  //memset(asTerrainTable, 0, (sizeof(TERRAIN_TABLE) * numPropulsionTypes 
  //* TERRAIN_TYPES));
  for (i = 0; i < TERRAIN_TYPES; i++)
    for (j = 0; j < NUM_PROP_TYPES; j++)
    {
      pTerrainTable = &asTerrainTable[i * NUM_PROP_TYPES + j];
      pTerrainTable->speedFactor = 100;
    }

  //copy the start location
  //pTerrainTable = asTerrainTable;

  for (i = 0; i < NumEntries; i++)
  {
    //read the data into the storage - the data is delimeted using comma's
    sscanf(pTerrainTableData, "%d,%d,%d", &terrainType, &propulsionType, &speedFactor);
    //store the speed factor at the correct location from the start	
    storeSpeedFactor(terrainType, propulsionType, speedFactor);
    //increment the pointer to the start of the next record
    pTerrainTableData = strchr(pTerrainTableData, '\n') + 1;
  }
  //	free(pData);

  //check that none of the entries are 0 otherwise this will stop a droid dead in its tracks
  //and it will not be able to move again!
  for (i = 0; i < TERRAIN_TYPES; i++)
    for (j = 0; j < NUM_PROP_TYPES; j++)
    {
      pTerrainTable = &asTerrainTable[i * NUM_PROP_TYPES + j];
      if (pTerrainTable->speedFactor == 0)
      {
        Fatal("loadTerrainTable: Invalid propulsion/terrain table entry");
        return false;
      }
    }

  return true;
}

/*Load the Special Ability stats from the file exported from Access*/
bool loadSpecialAbility(const char* pSAbilityData, uint32_t bufferSize)
{
  //int8_t			*pData;
  uint32_t accessID;
  char SAbilityName[MAX_NAME_SIZE];

  //keep the start so we can release it at the end
  //pData = pSAbilityData;

  uint32_t NumTypes = numCR((uint8_t*)pSAbilityData, bufferSize);

  //allocate storage for the stats
  asSpecialAbility.assign(NumTypes, SPECIAL_ABILITY{});

  numSpecialAbility = NumTypes;

  for (uint32_t i = 0; i < NumTypes; i++)
  {
    //read the data into the storage - the data is delimeted using comma's
    sscanf(pSAbilityData, "%[^','],%d", (char*)&SAbilityName, &accessID);
    //check that the data is ordered in the way it will be stored
    if (accessID != i)
    {
      Fatal("The Special Ability sequence is invalid");
      return false;
    }
    //allocate storage for the name
    asSpecialAbility[i].pName = new char[strlen(SAbilityName) + 1];
    strcpy(asSpecialAbility[i].pName, SAbilityName);

    //increment the pointer to the start of the next record
    pSAbilityData = strchr(pSAbilityData, '\n') + 1;
  }
  //	free(pData);

  return true;
}

/* load the IMDs to use for each body-propulsion combination */
bool loadBodyPropulsionIMDs(const char* pData, uint32_t bufferSize)
{
  //	int8_t				*pStartData;
  BODY_STATS* psBodyStat;
  PROPULSION_STATS* psPropulsionStat;
  uint32_t NumTypes = 0, numStats;
  char bodyName[MAX_NAME_SIZE], propulsionName[MAX_NAME_SIZE], leftIMD[MAX_NAME_SIZE], rightIMD[MAX_NAME_SIZE];
  iIMDShape** startIMDs;
  bool found;
  //check that the body and propulsion stats have already been read in

  ASSERT_TEXT(!asBodyStats.empty(), "Body Stats have not been set up");
  ASSERT_TEXT(!asPropulsionStats.empty(), "Propulsion Stats have not been set up");

  psBodyStat = asBodyStats.data();
  psPropulsionStat = asPropulsionStats.data();

  //allocate space 
  for (numStats = 0; numStats < numBodyStats; numStats++)
  {
    psBodyStat = &asBodyStats[numStats];
    psBodyStat->ppIMDList = new iIMDShape*[numPropulsionStats * NUM_PROP_SIDES]();
  }

  //keep the start so we can release it at the end
  //pStartData = pData;

  NumTypes = numCR((uint8_t*)pData, bufferSize);

  for (uint32_t i = 0; i < NumTypes; i++)
  {
    bodyName[0] = '\0';
    propulsionName[0] = '\0';
    leftIMD[0] = '\0';
    rightIMD[0] = '\0';

    /*read the data into the storage - the data is delimited using comma's
    not interested in the last number - needed for sscanf*/
    sscanf(pData, "%[^','],%[^','],%[^','],%[^','],%*d", (char*)&bodyName, (char*)&propulsionName, (char*)&leftIMD, (char*)&rightIMD);

    //get the body stats
    found = false;
    if (!getResourceName(bodyName))
      return false;

    for (numStats = 0; numStats < numBodyStats; numStats++)
    {
      psBodyStat = &asBodyStats[numStats];
      if (!strcmp(psBodyStat->pName, bodyName))
      {
        found = true;
        break;
      }
    }
    if (!found)
    {
      Fatal("loadBodyPropulsionPIEs: Invalid body name {}", bodyName);
      return false;
    }

    //get the propulsion stats
    found = false;
    if (!getResourceName(propulsionName))
      return false;


    for (numStats = 0; numStats < numPropulsionStats; numStats++)
    {
      psPropulsionStat = &asPropulsionStats[numStats];
      if (!strcmp(psPropulsionStat->pName, propulsionName))
      {
        found = true;
        break;
      }
    }
    if (!found)
    {
      Fatal("Invalid propulsion name {}", propulsionName);
      return false;
    }

    //allocate the left and right propulsion IMDs
    startIMDs = psBodyStat->ppIMDList;
    psBodyStat->ppIMDList += (numStats * NUM_PROP_SIDES);
    if (strcmp(leftIMD, "0"))
    {
      *psBodyStat->ppIMDList = static_cast<iIMDShape*>(resGetData("IMD", leftIMD));
      if (*psBodyStat->ppIMDList == nullptr)
      {
        Fatal("Cannot find the left propulsion PIE for body {}", bodyName);
        return false;
      }
    }
    else
      *psBodyStat->ppIMDList = nullptr;

    psBodyStat->ppIMDList++;
    //right IMD might not be there
    if (strcmp(rightIMD, "0"))
    {
      *psBodyStat->ppIMDList = static_cast<iIMDShape*>(resGetData("IMD", rightIMD));
      if (*psBodyStat->ppIMDList == nullptr)
      {
        Fatal("Cannot find the right propulsion PIE for body {}", bodyName);
        return false;
      }
    }
    else
      *psBodyStat->ppIMDList = nullptr;

    //reset the IMDList pointer
    psBodyStat->ppIMDList = startIMDs;

    //increment the pointer to the start of the next record
    pData = strchr(pData, '\n') + 1;
  }
  //	free(pStartData);
  return (true);
}

static bool statsGetAudioIDFromString(char* szStatName, char* szWavName, int32_t* piWavID)
{
  if (strcmp(szWavName, "-1") == 0)
    *piWavID = NO_SOUND;
  else
  {
    if (audioID_GetIDFromStr(szWavName, piWavID) == false)
    {
      Fatal("statsGetAudioIDFromString: couldn't get ID {} for sound {}", *piWavID, szWavName);
      return false;
    }
  }
  if (((*piWavID < 0) || (*piWavID >= ID_MAX_SOUND)) && (*piWavID != NO_SOUND))
  {
    Fatal("statsGetAudioIDFromString: Invalid ID - {} for sound {}", *piWavID, szStatName);
    return false;
  }

  return true;
}

/*Load the weapon sounds from the file exported from Access*/
bool loadWeaponSounds(const char* pSoundData, uint32_t bufferSize)
{
  int32_t NumRecords = 0, weaponSoundID, explosionSoundID, inc, iDum;
  char WeaponName[MAX_NAME_SIZE];
  char szWeaponWav[MAX_NAME_SIZE], szExplosionWav[MAX_NAME_SIZE];

  bool Ok = true;

  NumRecords = numCR((uint8_t*)pSoundData, bufferSize);

  ASSERT_TEXT(!asWeaponStats.empty(), "loadWeaponSounds: Weapon stats not loaded");

  for (int32_t i = 0; i < NumRecords; i++)
  {
    WeaponName[0] = '\0';
    szWeaponWav[0] = '\0';
    szExplosionWav[0] = '\0';
    //read the data into the storage - the data is delimeted using comma's
    sscanf(pSoundData, "%[^','],%[^','],%[^','],%d", &WeaponName, &szWeaponWav, &szExplosionWav, &iDum);

    if (statsGetAudioIDFromString(WeaponName, szWeaponWav, &weaponSoundID) == false)
      return false;

    if (statsGetAudioIDFromString(WeaponName, szExplosionWav, &explosionSoundID) == false)
      return false;
    //find the weapon stat
    if (!getResourceName(WeaponName))
      return false;


    for (inc = 0; inc < static_cast<int32_t>(numWeaponStats); inc++)
    {
      if (!strcmp(asWeaponStats[inc].pName, WeaponName))
      {
        asWeaponStats[inc].iAudioFireID = weaponSoundID;
        asWeaponStats[inc].iAudioImpactID = explosionSoundID;
        break;
      }
    }
    if (inc == static_cast<int32_t>(numWeaponStats))
    {
      Fatal("loadWeaponSounds: Weapon stat not found - {}", WeaponName);
      Ok = false;
      //			return FALSE;
    }
    //increment the pointer to the start of the next record
    pSoundData = strchr(pSoundData, '\n') + 1;
  }

  //	return Ok;
  return true;
  //#endif
}

/*Load the Weapon Effect Modifiers from the file exported from Access*/
bool loadWeaponModifiers(const char* pWeapModData, uint32_t bufferSize)
{
  uint32_t i, modifier;
  char weaponEffectName[MAX_NAME_SIZE], propulsionName[MAX_NAME_SIZE];

  //memset(asWeaponModifier, 0, (sizeof(WEAPON_MODIFIER)*WE_NUMEFFECTS*NUM_PROP_TYPES));
  //initialise to 100%
  for (i = 0; i < WE_NUMEFFECTS; i++)
    for (uint32_t j = 0; j < NUM_PROP_TYPES; j++)
      asWeaponModifier[i][j] = 100;

  uint32_t NumRecords = numCR((uint8_t*)pWeapModData, bufferSize);

  for (i = 0; i < NumRecords; i++)
  {
    //read the data into the storage - the data is delimeted using comma's
    sscanf(pWeapModData, "%[^','],%[^','],%d", (char*)&weaponEffectName, (char*)&propulsionName, &modifier);

    //get the weapon effect inc
    auto effectInc = static_cast<WEAPON_EFFECT>(getWeaponEffect(weaponEffectName));
    if (effectInc == INVALID_WEAPON_EFFECT)
    {
      Fatal("loadWeaponModifiers: Invalid Weapon Effect - {}", weaponEffectName);
      return false;
    }

    //get the propulsion inc
    auto propInc = static_cast<PROPULSION_TYPE>(getPropulsionType(propulsionName));
    if (propInc == INVALID_PROP_TYPE)
    {
      Fatal("loadWeaponModifiers: Invalid Propulsion type - {}", propulsionName);
      return false;
    }

    if (modifier > UINT16_MAX)
    {
      Fatal("loadWeaponModifiers: modifier for effect {} prop type {} is too large", weaponEffectName, propulsionName);
    }
    //store in the appropriate index
    asWeaponModifier[effectInc][propInc] = static_cast<uint16_t>(modifier);

    //increment the pointer to the start of the next record
    pWeapModData = strchr(pWeapModData, '\n') + 1;
  }

  return true;
}

/*Load the propulsion type sounds from the file exported from Access*/
bool loadPropulsionSounds(const char* pPropSoundData, uint32_t bufferSize)
{
  int32_t startID, idleID, moveOffID, moveID, hissID, shutDownID, iDum;
  char propulsionName[MAX_NAME_SIZE], szStart[MAX_NAME_SIZE], szIdle[MAX_NAME_SIZE], szMoveOff[MAX_NAME_SIZE], szMove[MAX_NAME_SIZE], szHiss[
           MAX_NAME_SIZE], szShutDown[MAX_NAME_SIZE];
  uint32_t type;
  PROPULSION_TYPES* pPropType;

  int32_t NumRecords = numCR((uint8_t*)pPropSoundData, bufferSize);

  ASSERT_TEXT(!asPropulsionTypes.empty(), "loadPropulsionSounds: Propulsion type stats not loaded");

  for (int32_t i = 0; i < NumRecords; i++)
  {
    propulsionName[0] = '\0';
    //read the data into the storage - the data is delimeted using comma's
    sscanf(pPropSoundData, "%[^','],%[^','],%[^','],%[^','],%[^','],%[^','],%[^','],%d", &propulsionName, &szStart, &szIdle, &szMoveOff, &szMove,
           &szHiss, &szShutDown, &iDum);

    if (statsGetAudioIDFromString(propulsionName, szStart, &startID) == false)
      return false;

    if (statsGetAudioIDFromString(propulsionName, szIdle, &idleID) == false)
      return false;

    if (statsGetAudioIDFromString(propulsionName, szMoveOff, &moveOffID) == false)
      return false;

    if (statsGetAudioIDFromString(propulsionName, szMove, &moveID) == false)
      return false;

    if (statsGetAudioIDFromString(propulsionName, szHiss, &hissID) == false)
      return false;

    if (statsGetAudioIDFromString(propulsionName, szShutDown, &shutDownID) == false)
      return false;
    type = getPropulsionType(propulsionName);
    if (type == INVALID_PROP_TYPE)
    {
      Fatal("loadPropulsionSounds: Invalid Propulsion type - {}", propulsionName);
      return false;
    }
    pPropType = &asPropulsionTypes[type];
    pPropType->startID = static_cast<int16_t>(startID);
    pPropType->idleID = static_cast<int16_t>(idleID);
    pPropType->moveOffID = static_cast<int16_t>(moveOffID);
    pPropType->moveID = static_cast<int16_t>(moveID);
    pPropType->hissID = static_cast<int16_t>(hissID);
    pPropType->shutDownID = static_cast<int16_t>(shutDownID);

    //increment the pointer to the start of the next record
    pPropSoundData = strchr(pPropSoundData, '\n') + 1;
  }

  return (true);
}

/*******************************************************************************
*		Set stats functions
*******************************************************************************/
/* Set the stats for a particular weapon type */
void statsSetWeapon(WEAPON_STATS* psStats, uint32_t index)
{
  SET_STATS(psStats, asWeaponStats, index, WEAPON_STATS, REF_WEAPON_START);
}

/* Set the stats for a particular body type */
void statsSetBody(BODY_STATS* psStats, uint32_t index)
{
  SET_STATS(psStats, asBodyStats, index, BODY_STATS, REF_BODY_START);
}

/* Set the stats for a particular brain type */
void statsSetBrain(BRAIN_STATS* psStats, uint32_t index)
{
  SET_STATS(psStats, asBrainStats, index, BRAIN_STATS, REF_BRAIN_START);
}

/* Set the stats for a particular power type */
/*void statsSetPower(POWER_STATS	*psStats, UDWORD index)
{
  SET_STATS(psStats, asPowerStats, index, POWER_STATS, REF_POWER_START);
}*/
/* Set the stats for a particular power type */
void statsSetPropulsion(PROPULSION_STATS* psStats, uint32_t index)
{
  SET_STATS(psStats, asPropulsionStats, index, PROPULSION_STATS, REF_PROPULSION_START);
}

/* Set the stats for a particular sensor type */
void statsSetSensor(SENSOR_STATS* psStats, uint32_t index)
{
  SET_STATS(psStats, asSensorStats, index, SENSOR_STATS, REF_SENSOR_START);
}

/* Set the stats for a particular ecm type */
void statsSetECM(ECM_STATS* psStats, uint32_t index)
{
  SET_STATS(psStats, asECMStats, index, ECM_STATS, REF_ECM_START);
}

/* Set the stats for a particular repair type */
void statsSetRepair(REPAIR_STATS* psStats, uint32_t index)
{
  SET_STATS(psStats, asRepairStats, index, REPAIR_STATS, REF_REPAIR_START);
}

/* Set the stats for a particular program type */
/*void statsSetProgram(PROGRAM_STATS	*psStats, UDWORD index)
{
  SET_STATS(psStats, asProgramStats, index, PROGRAM_STATS, REF_PROGRAM_START);
}*/
/* Set the stats for a particular construct type */
void statsSetConstruct(CONSTRUCT_STATS* psStats, uint32_t index)
{
  SET_STATS(psStats, asConstructStats, index, CONSTRUCT_STATS, REF_CONSTRUCT_START);
}

/*******************************************************************************
*		Get stats functions
*******************************************************************************/
WEAPON_STATS* statsGetWeapon(uint32_t ref)
{
  ASSERT_TEXT((ref >= REF_WEAPON_START) && (ref < REF_WEAPON_START + REF_RANGE), "statsGetWeapon: Invalid reference number: %x", ref);

  for (uint32_t index = 0; index < numWeaponStats; index++)
    if (asWeaponStats[index].ref == ref)
      return &asWeaponStats[index];
  Fatal("statsGetWeapon: Reference number not found in list: %x", ref);
  return nullptr;	// should never get here, but this stops the compiler complaining.
}

/*ARMOUR_STATS *statsGetArmour(UDWORD ref)
{
  UDWORD index;
  ASSERT_TEXT( (ref >= REF_ARMOUR_START) && (ref < REF_ARMOUR_START + REF_RANGE),
    "statsGetArmour: Invalid reference number: %x", ref));

  for (index = 0; index < numArmourStats; index++)
  {
    if (asArmourStats[index].ref == ref)
    {
      return &asArmourStats[index];
    }
  }
  ASSERT_TEXT( FALSE, "statsGetArmour: Reference number not found in list: %x", ref));
}*/

BODY_STATS* statsGetBody(uint32_t ref)
{
  ASSERT_TEXT((ref >= REF_BODY_START) && (ref < REF_BODY_START + REF_RANGE), "statsGetBody: Invalid reference number: %x", ref);

  for (uint32_t index = 0; index < numBodyStats; index++)
    if (asBodyStats[index].ref == ref)
      return &asBodyStats[index];
  Fatal("statsGetBody: Reference number not found in list: %x", ref);
  return nullptr;	// should never get here, but this stops the compiler complaining.
}

BRAIN_STATS* statsGetBrain(uint32_t ref)
{
  ASSERT_TEXT((ref >= REF_BRAIN_START) && (ref < REF_BRAIN_START + REF_RANGE), "statsGetBrain: Invalid reference number: %x", ref);

  for (uint32_t index = 0; index < numBrainStats; index++)
    if (asBrainStats[index].ref == ref)
      return &asBrainStats[index];
  Fatal("statsGetBrain: Reference number not found in list: %x", ref);
  return nullptr;	// should never get here, but this stops the compiler complaining.
}

/*POWER_STATS *statsGetPower(UDWORD ref)
{
  UDWORD index;
  ASSERT_TEXT( (ref >= REF_POWER_START) && (ref < REF_POWER_START + REF_RANGE),
    "statsGetPower: Invalid reference number: %x", ref));

  for (index = 0; index < numPowerStats; index++)
  {
    if (asPowerStats[index].ref == ref)
    {
      return &asPowerStats[index];
    }
  }
  ASSERT_TEXT( FALSE, "statsGetPower: Reference number not found in list: %x", ref));
}*/

PROPULSION_STATS* statsGetPropulsion(uint32_t ref)
{
  ASSERT_TEXT((ref >= REF_PROPULSION_START) && (ref < REF_PROPULSION_START + REF_RANGE), "statsGetPropulsion: Invalid reference number: %x", ref);

  for (uint32_t index = 0; index < numPropulsionStats; index++)
    if (asPropulsionStats[index].ref == ref)
      return &asPropulsionStats[index];
  Fatal("statsGetPropulsion: Reference number not found in list: %x", ref);
  return nullptr;	// should never get here, but this stops the compiler complaining.
}

SENSOR_STATS* statsGetSensor(uint32_t ref)
{
  ASSERT_TEXT((ref >= REF_SENSOR_START) && (ref < REF_SENSOR_START + REF_RANGE), "statsGetSensor: Invalid reference number: %x", ref);

  for (uint32_t index = 0; index < numSensorStats; index++)
    if (asSensorStats[index].ref == ref)
      return &asSensorStats[index];
  Fatal("statsGetSensor: Reference number not found in list: %x", ref);
  return nullptr;	// should never get here, but this stops the compiler complaining.
}

ECM_STATS* statsGetECM(uint32_t ref)
{
  ASSERT_TEXT((ref >= REF_ECM_START) && (ref < REF_ECM_START + REF_RANGE), "statsGetECM: Invalid reference number: %x", ref);

  for (uint32_t index = 0; index < numECMStats; index++)
    if (asECMStats[index].ref == ref)
      return &asECMStats[index];
  Fatal("statsGetECM: Reference number not found in list: %x", ref);
  return nullptr;	// should never get here, but this stops the compiler complaining.
}

REPAIR_STATS* statsGetRepair(uint32_t ref)
{
  ASSERT_TEXT((ref >= REF_REPAIR_START) && (ref < REF_REPAIR_START + REF_RANGE), "statsGetRepair: Invalid reference number: %x", ref);

  for (uint32_t index = 0; index < numRepairStats; index++)
    if (asRepairStats[index].ref == ref)
      return &asRepairStats[index];
  Fatal("statsGetRepair: Reference number not found in list: %x", ref);
  return nullptr;	// should never get here, but this stops the compiler complaining.
}

/*PROGRAM_STATS *statsGetProgram(UDWORD ref)
{
  UDWORD index;
  ASSERT_TEXT( (ref >= REF_PROGRAM_START) && (ref < REF_PROGRAM_START + REF_RANGE),
    "statsGetProgram: Invalid reference number: %x", ref));

  for (index = 0; index < numProgramStats; index++)
  {
    if (asProgramStats[index].ref == ref)
    {
      return &asProgramStats[index];
    }
  }
  ASSERT_TEXT( FALSE, "statsGetProgram: Reference number not found in list: %x", ref));
}*/

CONSTRUCT_STATS* statsGetConstruct(uint32_t ref)
{
  ASSERT_TEXT((ref >= REF_CONSTRUCT_START) && (ref < REF_CONSTRUCT_START + REF_RANGE), "statsGetConstruct: Invalid reference number: %x", ref);

  for (uint32_t index = 0; index < numConstructStats; index++)
    if (asConstructStats[index].ref == ref)
      return &asConstructStats[index];
  Fatal("statsGetConstruct: Reference number not found in list: %x", ref);
  return nullptr;	// should never get here, but this stops the compiler complaining.
}

/***********************************************************************************
*	Dealloc the extra storage tables
***********************************************************************************/
//Deallocate the storage assigned for the Propulsion Types table
void deallocPropulsionTypes(void)
{
  //uint8_t inc;
  //	PROPULSION_TYPES* pList = asPropulsionTypes;

  /*#ifndef HASH_NAMES
    for (inc=0; inc < numPropulsionTypes; inc++, pList++)
    {
      free(pList->pName);
    }
  #endif*/
  asPropulsionTypes.clear();
}

//dealloc the storage assigned for the terrain table
void deallocTerrainTable(void)
{
  asTerrainTable.clear();
}

//dealloc the storage assigned for the Special Ability stats
void deallocSpecialAbility(void)
{
  for (uint8_t inc = 0; inc < numSpecialAbility; inc++)
    delete[] asSpecialAbility[inc].pName;
  asSpecialAbility.clear();
  numSpecialAbility = 0;
}

//store the speed Factor in the terrain table
void storeSpeedFactor(uint32_t terrainType, uint32_t propulsionType, uint32_t speedFactor)
{
  ASSERT_TEXT(propulsionType < NUM_PROP_TYPES, "The propulsion type is too large");

  asTerrainTable[terrainType * NUM_PROP_TYPES + propulsionType].speedFactor = speedFactor;
}

//get the speed factor for a given terrain type and propulsion type
uint32_t getSpeedFactor(uint32_t type, uint32_t propulsionType)
{
  ASSERT_TEXT(propulsionType < NUM_PROP_TYPES, "The propulsion type is too large");

  return asTerrainTable[type * NUM_PROP_TYPES + propulsionType].speedFactor;
}

//return the type of stat this stat is!
uint32_t statType(uint32_t ref)
{
  if (ref >= REF_BODY_START && ref < REF_BODY_START + REF_RANGE)
    return COMP_BODY;
  if (ref >= REF_BRAIN_START && ref < REF_BRAIN_START + REF_RANGE)
    return COMP_BRAIN;
  /*if (ref >REF_POWER_START && ref < REF_POWER_START +
    REF_RANGE)
  {
    return COMP_POWERPLANT;
  }*/
  if (ref >= REF_PROPULSION_START && ref < REF_PROPULSION_START + REF_RANGE)
    return COMP_PROPULSION;
  if (ref >= REF_SENSOR_START && ref < REF_SENSOR_START + REF_RANGE)
    return COMP_SENSOR;
  if (ref >= REF_ECM_START && ref < REF_ECM_START + REF_RANGE)
    return COMP_ECM;
  /*if (ref >REF_ARMOUR_START && ref < REF_ARMOUR_START +
    REF_RANGE)
  {
    return COMP_ARMOUR;
  }*/
  if (ref >= REF_REPAIR_START && ref < REF_REPAIR_START + REF_RANGE)
    return COMP_REPAIRUNIT;
  /*if (ref >=REF_PROGRAM_START && ref < REF_PROGRAM_START +
    REF_RANGE)
  {
    return COMP_PROGRAM;
  }*/
  if (ref >= REF_WEAPON_START && ref < REF_WEAPON_START + REF_RANGE)
    return COMP_WEAPON;
  if (ref >= REF_CONSTRUCT_START && ref < REF_CONSTRUCT_START + REF_RANGE)
    return COMP_CONSTRUCT;
  //else
  Fatal("Invalid stat pointer - cannot determine Stat Type");
}

//return the REF_START value of this type of stat
uint32_t statRefStart(uint32_t stat)
{
  uint32_t start;

  switch (stat)
  {
    case COMP_BODY:
      {
        start = REF_BODY_START;
        break;
      }
    case COMP_BRAIN:
      {
        start = REF_BRAIN_START;
        break;
      }
    /*case COMP_POWERPLANT:
    {
      start = REF_POWER_START;
      break;
    }*/
    case COMP_PROPULSION:
      {
        start = REF_PROPULSION_START;
        break;
      }
    case COMP_SENSOR:
      {
        start = REF_SENSOR_START;
        break;
      }
    case COMP_ECM:
      {
        start = REF_ECM_START;
        break;
      }
    /*case COMP_ARMOUR:
    {
      start = REF_ARMOUR_START;
      break;
    }*/
    case COMP_REPAIRUNIT:
      {
        start = REF_REPAIR_START;
        break;
      }
    case COMP_WEAPON:
      {
        start = REF_WEAPON_START;
        break;
      }
    case COMP_CONSTRUCT:
      {
        start = REF_CONSTRUCT_START;
        break;
      }
    default:
      {
        Fatal("Invalid stat type");
      }
  }
  return start;
}

/*Returns the component type based on the string - used for reading in data */
uint32_t componentType(const char* pType)
{
  if (!strcmp(pType, "BODY"))
    return COMP_BODY;
  if (!strcmp(pType, "PROPULSION"))
    return COMP_PROPULSION;
  if (!strcmp(pType, "BRAIN"))
    return COMP_BRAIN;
  if (!strcmp(pType, "REPAIR"))
    return COMP_REPAIRUNIT;
  if (!strcmp(pType, "ECM"))
    return COMP_ECM;
  if (!strcmp(pType, "SENSOR"))
    return COMP_SENSOR;
  if (!strcmp(pType, "WEAPON"))
    return COMP_WEAPON;
  if (!strcmp(pType, "CONSTRUCT"))
    return COMP_CONSTRUCT;
  Fatal("Unknown Component Type");
}

//function to compare a value with yes/no - if neither warns player!
bool compareYes(const char* strToCompare, const char* strOwner)
{
  if (!strcmp(strToCompare, "YES"))
    return true;
  if (!strcmp(strToCompare, "NO"))
    return false;
  //set default to FALSE but continue
  //DBERROR(("Invalid yes/no for record %s", strOwner));
  Fatal("Invalid yes/no for record {}", getName(strOwner));
  return false;
}

//get the component Inc for a stat based on the Resource name and type
//returns -1 if record not found
//used in Scripts
int32_t getCompFromResName(uint32_t compType, char* pName)
{

  return getCompFromName(compType, pName);
}

void getStatsDetails(uint32_t compType, BASE_STATS** ppsStats, uint32_t* pnumStats, uint32_t* pstatSize)
{
  switch (compType)
  {
    case COMP_BODY:
      *ppsStats = (BASE_STATS*)asBodyStats.data();
      *pnumStats = numBodyStats;
      *pstatSize = sizeof(BODY_STATS);
      break;
    case COMP_BRAIN:
      *ppsStats = (BASE_STATS*)asBrainStats.data();
      *pnumStats = numBrainStats;
      *pstatSize = sizeof(BRAIN_STATS);
      break;
    case COMP_PROPULSION:
      *ppsStats = (BASE_STATS*)asPropulsionStats.data();
      *pnumStats = numPropulsionStats;
      *pstatSize = sizeof(PROPULSION_STATS);
      break;
    case COMP_REPAIRUNIT:
      *ppsStats = (BASE_STATS*)asRepairStats.data();
      *pnumStats = numRepairStats;
      *pstatSize = sizeof(REPAIR_STATS);
      break;
    case COMP_ECM:
      *ppsStats = (BASE_STATS*)asECMStats.data();
      *pnumStats = numECMStats;
      *pstatSize = sizeof(ECM_STATS);
      break;
    case COMP_SENSOR:
      *ppsStats = (BASE_STATS*)asSensorStats.data();
      *pnumStats = numSensorStats;
      *pstatSize = sizeof(SENSOR_STATS);
      break;
    case COMP_CONSTRUCT:
      *ppsStats = (BASE_STATS*)asConstructStats.data();
      *pnumStats = numConstructStats;
      *pstatSize = sizeof(CONSTRUCT_STATS);
      break;
  case COMP_WEAPON:
    *ppsStats = (BASE_STATS*)asWeaponStats.data();
    *pnumStats = numWeaponStats;
    *pstatSize = sizeof(WEAPON_STATS);
    break;
  default:
    //COMP_UNKNOWN should be an error
    Fatal("Invalid component type - game.c");
    }
    }


    //get the component Inc for a stat based on the name and type
    //returns -1 if record not found
    int32_t getCompFromName(uint32_t compType, const char* pName)
    {
      BASE_STATS* psStats = nullptr;
      uint32_t numStats = 0, statSize = 0;

      if (pName == nullptr)
        return -1;

      getStatsDetails(compType, &psStats, &numStats, &statSize);

      if (psStats == nullptr || statSize == 0 || numStats == 0)
        return -1;

      //find the stat with the same name

      for (uint32_t count = 0; count < numStats; count++)
      {
        if (!strcmp(pName, psStats->pName))
          return count;
        psStats = (BASE_STATS*)((uint8_t*)psStats + statSize);
      }
      //return -1 if record not found or an invalid component type is passed in
      return -1;
    }


    //converts the name read in from Access into the name which is used in the Stat lists
    bool getResourceName(const char* pName)
    {
      UNUSEDPARAMETER(pName);
      return true;
    }

    char* getNameFromStat(BASE_STATS* pStat)
    {
      return (getName(pStat->pName));
    }

    /*return the name to display for the interface - valid for OBJECTS and STATS*/
    char* getName(const char* pNameID)
    {
#ifdef STORE_RESOURCE_ID
      uint32_t id;
      static char Unknown[] = "Name Unknown";

      /*see if the name has a resource associated with it by trying to get
      the ID for the string*/
      if (!strresGetIDNum(psStringRes, pNameID, &id))
      {
        Fatal("Unable to find string resource for {}", pNameID);
        return Unknown;
      }
      //get the string from the id
      char* pName = strresGetString(psStringRes, id);
      if (pName)
        return pName;
      return Unknown;

#else
  return pNameID;
#endif
    }

    /*sets the tech level for the stat passed in - returns TRUE if set OK*/
    bool setTechLevel(BASE_STATS* psStats, char* pLevel)
    {
      TECH_LEVEL techLevel = MAX_TECH_LEVELS;

      if (!strcmp(pLevel, "Level One"))
        techLevel = TECH_LEVEL_ONE;
      else if (!strcmp(pLevel, "Level Two"))
        techLevel = TECH_LEVEL_TWO;
      else if (!strcmp(pLevel, "Level Three"))
        techLevel = TECH_LEVEL_THREE;
      else if (!strcmp(pLevel, "Level One-Two"))
        techLevel = TECH_LEVEL_ONE_TWO;
      else if (!strcmp(pLevel, "Level Two-Three"))
        techLevel = TECH_LEVEL_TWO_THREE;
      else if (!strcmp(pLevel, "Level All"))
        techLevel = TECH_LEVEL_ALL;
      else if (!strcmp(pLevel, "Don't Display"))
        techLevel = MAX_TECH_LEVELS;
      //invalid tech level passed in
      else
      {
        Fatal("Unknown Technology Level - %s", pLevel);
        return false;
      }

      //store tech level in the appropriate stat
      if ((psStats->ref >= REF_BODY_START && psStats->ref <= (REF_WEAPON_START + REF_RANGE)) ||(psStats->ref >= REF_CONSTRUCT_START && psStats->ref
        <= (REF_CONSTRUCT_START + REF_RANGE)))
        ((COMP_BASE_STATS*)psStats)->techLevel = techLevel;
      else if (psStats->ref >= REF_STRUCTURE_START && psStats->ref <= (REF_STRUCTURE_START + REF_RANGE))
        ((STRUCTURE_STATS*)psStats)->techLevel = techLevel;
      else if (psStats->ref >= REF_RESEARCH_START && psStats->ref <= (REF_RESEARCH_START + REF_RANGE))
        ((RESEARCH*)psStats)->techLevel = techLevel;
      else
      {
        Fatal("Invalid stat id for %s", psStats->pName);
      }
      return true;
    }

    /*sets the store to the body size based on the name passed in - returns FALSE
    if doesn't compare with any*/
    bool getBodySize(char* pSize, uint8_t* pStore)
    {
      if (!strcmp(pSize, "LIGHT"))
        *pStore = SIZE_LIGHT;
      else if (!strcmp(pSize, "MEDIUM"))
        *pStore = SIZE_MEDIUM;
      else if (!strcmp(pSize, "HEAVY"))
        *pStore = SIZE_HEAVY;
      else if (!strcmp(pSize, "SUPER HEAVY"))
        *pStore = SIZE_SUPER_HEAVY;
      else
        return false;
      return true;
    }

    /*returns the weapon sub class based on the string name passed in */
    int32_t getWeaponSubClass(char* pSubClass)
    {
      if (!strcmp(pSubClass, "CANNON"))
        return WSC_CANNON;
      if (!strcmp(pSubClass, "MORTARS"))
        return WSC_MORTARS;
      if (!strcmp(pSubClass, "MISSILE"))
        return WSC_MISSILE;
      if (!strcmp(pSubClass, "ROCKET"))
        return WSC_ROCKET;
      if (!strcmp(pSubClass, "ENERGY"))
        return WSC_ENERGY;
      if (!strcmp(pSubClass, "GAUSS"))
        return WSC_GAUSS;
      if (!strcmp(pSubClass, "FLAME"))
        return WSC_FLAME;
      if (!strcmp(pSubClass, "HOWITZERS"))
        return WSC_HOWITZERS;
      if (!strcmp(pSubClass, "MACHINE GUN"))
        return WSC_MGUN;
      if (!strcmp(pSubClass, "ELECTRONIC"))
        return WSC_ELECTRONIC;
      if (!strcmp(pSubClass, "A-A GUN"))
        return WSC_AAGUN;
      if (!strcmp(pSubClass, "SLOW MISSILE"))
        return WSC_SLOWMISSILE;
      if (!strcmp(pSubClass, "SLOW ROCKET"))
        return WSC_SLOWROCKET;
      if (!strcmp(pSubClass, "LAS_SAT"))
        return WSC_LAS_SAT;
      if (!strcmp(pSubClass, "BOMB"))
        return WSC_BOMB;
      if (!strcmp(pSubClass, "COMMAND"))
        return WSC_COMMAND;
      if (!strcmp(pSubClass, "EMP"))
        return WSC_EMP;

      //problem if we've got to here
      Fatal("Invalid weapon sub class - %s", pSubClass);
    }

    /*returns the movement model based on the string name passed in */
    int32_t getMovementModel(const char* pMovement)
    {
      if (!strcmp(pMovement, "DIRECT"))
        return MM_DIRECT;
      if (!strcmp(pMovement, "INDIRECT"))
        return MM_INDIRECT;
      if (!strcmp(pMovement, "HOMING-DIRECT"))
        return MM_HOMINGDIRECT;
      if (!strcmp(pMovement, "HOMING-INDIRECT"))
        return MM_HOMINGINDIRECT;
      if (!strcmp(pMovement, "ERRATIC-DIRECT"))
        return MM_ERRATICDIRECT;
      if (!strcmp(pMovement, "SWEEP"))
        return MM_SWEEP;
      //problem if we've got to here
      Fatal("Invalid movement model - ", pMovement);
    }

    /*returns the weapon effect based on the string name passed in */
    uint8_t getWeaponEffect(const char* pWeaponEffect)
    {
      if (!strcmp(pWeaponEffect, "ANTI PERSONNEL"))
        return WE_ANTI_PERSONNEL;
      if (!strcmp(pWeaponEffect, "ANTI TANK"))
        return WE_ANTI_TANK;
      if (!strcmp(pWeaponEffect, "BUNKER BUSTER"))
        return WE_BUNKER_BUSTER;
      if (!strcmp(pWeaponEffect, "ARTILLERY ROUND"))
        return WE_ARTILLERY_ROUND;
      if (!strcmp(pWeaponEffect, "FLAMER"))
        return WE_FLAMER;
      if (!strcmp(pWeaponEffect, "ANTI AIRCRAFT"))
        return WE_ANTI_AIRCRAFT;
      return INVALID_WEAPON_EFFECT;
    }

    /*
    looks up the name to get the resource associated with it - or allocates space
    and stores the name. Eventually ALL names will be 'resourced' for translation
    */
    bool allocateName(char** ppStore, char* pName)
    {
      //checks the name has been loaded as a resource and gets the storage pointer
      if (!strresGetIDString(psStringRes, pName, ppStore))
      {
        Fatal ("Unable to find string resource for {}", pName);
      }
      return true;
    }

    /*Access functions for the upgradeable stats of a weapon*/
    uint32_t weaponFirePause(const WEAPON_STATS* psStats, uint8_t player)
    {
      return (psStats->firePause - (psStats->firePause * asWeaponUpgrade[player][psStats->weaponSubClass].firePause) / 100);
    }

    uint32_t weaponShortHit(const WEAPON_STATS* psStats, uint8_t player)
    {
      return (psStats->shortHit + (psStats->shortHit * asWeaponUpgrade[player][psStats->weaponSubClass].shortHit) / 100);
    }

    uint32_t weaponLongHit(WEAPON_STATS* psStats, uint8_t player)
    {
      return (psStats->longHit + (psStats->longHit * asWeaponUpgrade[player][psStats->weaponSubClass].longHit) / 100);
    }

    uint32_t weaponDamage(WEAPON_STATS* psStats, uint8_t player)
    {
      return (psStats->damage + (psStats->damage * asWeaponUpgrade[player][psStats->weaponSubClass].damage) / 100);
    }

    uint32_t weaponRadDamage(WEAPON_STATS* psStats, uint8_t player)
    {
      return (psStats->radiusDamage + (psStats->radiusDamage * asWeaponUpgrade[player][psStats->weaponSubClass].radiusDamage) / 100);
    }

    uint32_t weaponIncenDamage(WEAPON_STATS* psStats, uint8_t player)
    {
      return (psStats->incenDamage + (psStats->incenDamage * asWeaponUpgrade[player][psStats->weaponSubClass].incenDamage) / 100);
    }

    uint32_t weaponRadiusHit(WEAPON_STATS* psStats, uint8_t player)
    {
      return (psStats->radiusHit + (psStats->radiusHit * asWeaponUpgrade[player][psStats->weaponSubClass].radiusHit) / 100);
    }

    /*Access functions for the upgradeable stats of a sensor*/
    uint32_t sensorPower(SENSOR_STATS* psStats, uint8_t player)
    {
      return static_cast<uint16_t>(psStats->power + (psStats->power * asSensorUpgrade[player].power) / 100);
    }

    uint32_t sensorRange(SENSOR_STATS* psStats, uint8_t player)
    {
      return static_cast<uint16_t>(psStats->range + (psStats->range * asSensorUpgrade[player].range) / 100);
    }

    /*Access functions for the upgradeable stats of a ECM*/
    uint32_t ecmPower(ECM_STATS* psStats, uint8_t player)
    {
      return static_cast<uint16_t>(psStats->power + (psStats->power * asECMUpgrade[player].power) / 100);
    }

    /*Access functions for the upgradeable stats of a repair*/
    uint32_t repairPoints(REPAIR_STATS* psStats, uint8_t player)
    {
      return (psStats->repairPoints + (psStats->repairPoints * asRepairUpgrade[player].repairPoints) / 100);
    }

    /*Access functions for the upgradeable stats of a constructor*/
    uint32_t constructorPoints(CONSTRUCT_STATS* psStats, uint8_t player)
    {
      return (psStats->constructPoints + (psStats->constructPoints * asConstUpgrade[player].constructPoints) / 100);
    }

    /*Access functions for the upgradeable stats of a body*/
    uint32_t bodyPower(BODY_STATS* psStats, uint8_t player, uint8_t bodyType)
    {
      return (psStats->powerOutput + (psStats->powerOutput * asBodyUpgrade[player][bodyType].powerOutput) / 100);
    }

    uint32_t bodyArmour(BODY_STATS* psStats, uint8_t player, uint8_t bodyType, WEAPON_CLASS weaponClass)
    {
      switch (weaponClass)
      {
        case WC_KINETIC:
          return (psStats->armourValue[WC_KINETIC] + (psStats->armourValue[WC_KINETIC] * asBodyUpgrade[player][bodyType].armourValue[WC_KINETIC]) /
            100);
        case WC_HEAT:
          return (psStats->armourValue[WC_HEAT] + (psStats->armourValue[WC_HEAT] * asBodyUpgrade[player][bodyType].armourValue[WC_HEAT]) / 100);
      }

      Fatal("bodyArmour() : Unknown weapon class");
    }

    //Access functions for the max values to be used in the Design Screen
    void setMaxComponentWeight(uint32_t weight)
    {
      maxComponentWeight = std::max(weight, maxComponentWeight);
    }

    uint32_t getMaxComponentWeight(void) { return maxComponentWeight; }

    void setMaxBodyArmour(uint32_t armour)
    {
      maxBodyArmour = std::max(armour, maxBodyArmour);
    }

    uint32_t getMaxBodyArmour(void) { return maxBodyArmour; }

    void setMaxBodyPower(uint32_t power)
    {
      maxBodyPower = std::max(power, maxBodyPower);
    }

    uint32_t getMaxBodyPower(void) { return maxBodyPower; }

    void setMaxBodyPoints(uint32_t points)
    {
      maxBodyPoints = std::max(points, maxBodyPoints);
    }

    uint32_t getMaxBodyPoints(void) { return maxBodyPoints; }

    void setMaxSensorRange(uint32_t range)
    {
      maxSensorRange = std::max(range, maxSensorRange);
    }

    uint32_t getMaxSensorRange(void) { return maxSensorRange; }

    void setMaxSensorPower(uint32_t power)
    {
      maxSensorPower = std::max(power, maxSensorPower);
    }

    uint32_t getMaxSensorPower(void) { return maxSensorPower; }

    void setMaxECMPower(uint32_t power)
    {
      maxECMPower = std::max(power, maxECMPower);
    }

    uint32_t getMaxECMPower(void) { return maxECMPower; }

    void setMaxConstPoints(uint32_t points)
    {
      maxConstPoints = std::max(points, maxConstPoints);
    }

    uint32_t getMaxConstPoints(void) { return maxConstPoints; }

    void setMaxRepairPoints(uint32_t repair)
    {
      maxRepairPoints = std::max(repair, maxRepairPoints);
    }

    uint32_t getMaxRepairPoints(void) { return maxRepairPoints; }

    void setMaxWeaponRange(uint32_t range)
    {
      maxWeaponRange = std::max(range, maxWeaponRange);
    }

    uint32_t getMaxWeaponRange(void) { return maxWeaponRange; }

    void setMaxWeaponDamage(uint32_t damage)
    {
      maxWeaponDamage = std::max(damage, maxWeaponDamage);
    }

    uint32_t getMaxWeaponDamage(void) { return maxWeaponDamage; }

    void setMaxPropulsionSpeed(uint32_t speed)
    {
      maxPropulsionSpeed = std::max(speed, maxPropulsionSpeed);
    }

    uint32_t getMaxPropulsionSpeed(void) { return maxPropulsionSpeed; }

    //determine the effect this upgrade would have on the max values
    void updateMaxWeaponStats(uint16_t maxValue)
    {
      uint32_t currentMaxValue = getMaxWeaponDamage();

      if (currentMaxValue < (currentMaxValue + maxValue / 100))
      {
        currentMaxValue += currentMaxValue * maxValue / 100;
        setMaxWeaponDamage(currentMaxValue);
      }

      //the fire pause is dealt with differently
    }

    void updateMaxSensorStats(uint16_t maxRange, uint16_t maxPower)
    {
      uint32_t currentMaxValue = getMaxSensorRange();

      if (currentMaxValue < (currentMaxValue + currentMaxValue * maxRange / 100))
      {
        currentMaxValue += currentMaxValue * maxRange / 100;
        setMaxSensorRange(currentMaxValue);
      }

      currentMaxValue = getMaxSensorPower();
      if (currentMaxValue < (currentMaxValue + currentMaxValue * maxPower / 100))
      {
        currentMaxValue += currentMaxValue * maxPower / 100;
        setMaxSensorPower(currentMaxValue);
      }
    }

    void updateMaxRepairStats(uint16_t maxValue)
    {
      uint32_t currentMaxValue = getMaxRepairPoints();

      if (currentMaxValue < (currentMaxValue + currentMaxValue * maxValue / 100))
      {
        currentMaxValue += currentMaxValue * maxValue / 100;
        setMaxRepairPoints(currentMaxValue);
      }
    }

    void updateMaxECMStats(uint16_t maxValue)
    {
      uint32_t currentMaxValue = getMaxECMPower();

      if (currentMaxValue < (currentMaxValue + currentMaxValue * maxValue / 100))
      {
        currentMaxValue += currentMaxValue * maxValue / 100;
        setMaxECMPower(currentMaxValue);
      }
    }

    void updateMaxBodyStats(uint16_t maxBody, uint16_t maxPower, uint16_t maxArmour)
    {
      uint32_t currentMaxValue = getMaxBodyPoints();

      if (currentMaxValue < (currentMaxValue + currentMaxValue * maxBody / 100))
      {
        currentMaxValue += currentMaxValue * maxBody / 100;
        setMaxBodyPoints(currentMaxValue);
      }

      currentMaxValue = getMaxBodyPower();
      if (currentMaxValue < (currentMaxValue + currentMaxValue * maxPower / 100))
      {
        currentMaxValue += currentMaxValue * maxPower / 100;
        setMaxBodyPower(currentMaxValue);
      }

      currentMaxValue = getMaxBodyArmour();
      if (currentMaxValue < (currentMaxValue + currentMaxValue * maxArmour / 100))
      {
        currentMaxValue += currentMaxValue * maxArmour / 100;
        setMaxBodyArmour(currentMaxValue);
      }
    }

    void updateMaxConstStats(uint16_t maxValue)
    {
      uint32_t currentMaxValue = getMaxConstPoints();

      if (currentMaxValue < (currentMaxValue + currentMaxValue * maxValue / 100))
      {
        currentMaxValue += currentMaxValue * maxValue / 100;
        setMaxConstPoints(currentMaxValue);
      }
    }

    //propulsion stats are not upgradeable

    void adjustMaxDesignStats(void)
    {
      uint16_t sensorRange, sensorPower, repairPoints, ecmPower, constPoints, bodyPoints, bodyPower, bodyArmour;

      //init all the values
      uint16_t weaponDamage = sensorRange = sensorPower = repairPoints = ecmPower = constPoints = bodyPoints = bodyPower = bodyArmour =
        static_cast<uint16_t>(0);

      //go thru' all the functions getting the max upgrade values for the stats
      for (uint16_t inc = 0; inc < numFunctions; inc++)
        switch (asFunctions[inc]->type)
        {
          case DROIDREPAIR_UPGRADE_TYPE:
            repairPoints = std::max(repairPoints, ((UPGRADE_FUNCTION*)asFunctions[inc])->upgradePoints);
            break;
          case DROIDECM_UPGRADE_TYPE:
            ecmPower = std::max(ecmPower, ((UPGRADE_FUNCTION*)asFunctions[inc])->upgradePoints);
            break;
          case DROIDBODY_UPGRADE_TYPE:
            bodyPoints = std::max(bodyPoints, ((DROIDBODY_UPGRADE_FUNCTION*)asFunctions[inc])->body);
            bodyPower = std::max(bodyPower, ((DROIDBODY_UPGRADE_FUNCTION*)asFunctions[inc])->upgradePoints);
            bodyArmour = std::max(bodyArmour, ((DROIDBODY_UPGRADE_FUNCTION*)asFunctions[inc])->armourValue[WC_KINETIC]);
            bodyArmour = std::max(bodyArmour, ((DROIDBODY_UPGRADE_FUNCTION*)asFunctions[inc])->armourValue[WC_HEAT]);
            break;
          case DROIDSENSOR_UPGRADE_TYPE:
            sensorRange = std::max(sensorRange, ((DROIDSENSOR_UPGRADE_FUNCTION*)asFunctions[inc])->range);
            sensorPower = std::max(sensorPower, ((DROIDSENSOR_UPGRADE_FUNCTION*)asFunctions[inc])->upgradePoints);
            break;
          case DROIDCONST_UPGRADE_TYPE:
            constPoints = std::max(constPoints, ((UPGRADE_FUNCTION*)asFunctions[inc])->upgradePoints);
            break;
          case WEAPON_UPGRADE_TYPE:
            weaponDamage = std::max(weaponDamage, ((WEAPON_UPGRADE_FUNCTION*)asFunctions[inc])->damage);
            break;
          default:
            //not interested in other function types
            break;
        }

      //determine the effect on the max values for the stats
      updateMaxWeaponStats(weaponDamage);
      updateMaxSensorStats(sensorRange, sensorPower);
      updateMaxRepairStats(repairPoints);
      updateMaxECMStats(ecmPower);
      updateMaxBodyStats(bodyPoints, bodyPower, bodyArmour);
      updateMaxConstStats(constPoints);
    }
