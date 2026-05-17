#pragma once

#include <vector>

#include "Deliverance.h"
#include "StatsDef.h"

/* The stores for the different stats */
extern std::vector<BODY_STATS> asBodyStats;
extern std::vector<BRAIN_STATS> asBrainStats;
//extern POWER_STATS			*asPowerStats;
extern std::vector<PROPULSION_STATS> asPropulsionStats;
extern std::vector<SENSOR_STATS> asSensorStats;
extern std::vector<ECM_STATS> asECMStats;
//extern ARMOUR_STATS			*asArmourStats;
extern std::vector<REPAIR_STATS> asRepairStats;
//extern PROGRAM_STATS		*asProgramStats;
extern std::vector<WEAPON_STATS> asWeaponStats;
extern std::vector<CONSTRUCT_STATS> asConstructStats;

extern std::vector<PROPULSION_TYPES> asPropulsionTypes;
extern std::vector<TERRAIN_TABLE> asTerrainTable;
extern std::vector<SPECIAL_ABILITY> asSpecialAbility;

//used to hold the modifiers cross refd by weapon effect and propulsion type
extern WEAPON_MODIFIER asWeaponModifier[WE_NUMEFFECTS][NUM_PROP_TYPES];

//used to hold the current upgrade level per player per weapon subclass
extern WEAPON_UPGRADE asWeaponUpgrade[MAX_PLAYERS][NUM_WEAPON_SUBCLASS];
extern SENSOR_UPGRADE asSensorUpgrade[MAX_PLAYERS];
extern ECM_UPGRADE asECMUpgrade[MAX_PLAYERS];
extern REPAIR_UPGRADE asRepairUpgrade[MAX_PLAYERS];
extern CONSTRUCTOR_UPGRADE asConstUpgrade[MAX_PLAYERS];
//body upgrades are possible for droids and/or cyborgs
#define		DROID_BODY_UPGRADE	0
#define		CYBORG_BODY_UPGRADE	1
#define		BODY_TYPE		2
extern BODY_UPGRADE asBodyUpgrade[MAX_PLAYERS][BODY_TYPE];

/* The number of different stats stored */
extern uint32_t numBodyStats;
extern uint32_t numBrainStats;
//extern UDWORD		numPowerStats;
extern uint32_t numPropulsionStats;
extern uint32_t numSensorStats;
extern uint32_t numECMStats;
//extern UDWORD		numArmourStats;
extern uint32_t numRepairStats;
extern uint32_t numProgramStats;
extern uint32_t numWeaponStats;
extern uint32_t numConstructStats;

//extern UDWORD		numPropulsionTypes;
extern uint32_t numTerrainTypes;
extern uint32_t numSpecialAbility;

/* What number the ref numbers start at for each type of stat */
#define REF_BODY_START			0x010000
#define REF_BRAIN_START			0x020000
//#define REF_POWER_START			0x030000
#define REF_PROPULSION_START	0x040000
#define REF_SENSOR_START		0x050000
#define REF_ECM_START			0x060000
//#define REF_ARMOUR_START		0x070000
#define REF_REPAIR_START		0x080000
//#define REF_PROGRAM_START		0x090000
#define REF_WEAPON_START		0x0a0000
#define REF_RESEARCH_START		0x0b0000
#define REF_TEMPLATE_START		0x0c0000
#define REF_STRUCTURE_START		0x0d0000
#define REF_FUNCTION_START		0x0e0000
#define REF_CONSTRUCT_START		0x0f0000
#define REF_FEATURE_START		0x100000

/* The maximum number of refs for a type of stat */
#define REF_RANGE				0x010000

//stores for each players component states - see below
extern uint8_t* apCompLists[MAX_PLAYERS][COMP_NUMCOMPONENTS];

//store for each players Structure states
extern uint8_t* apStructTypeLists[MAX_PLAYERS];

//flags to fill apCompLists and apStructTypeLists
#define AVAILABLE				0x01		//this item can be used to design droids
#define UNAVAILABLE				0x02		//the player does not know about this item
#define FOUND					0x04		//this item has been found, but is unresearched

/*******************************************************************************
*		Allocate stats functions
*******************************************************************************/
/* Allocate Weapon stats */
bool statsAllocWeapons(uint32_t numEntries);

/*Allocate Armour stats*/
//extern BOOL statsAllocArmour(UDWORD numEntries);

/*Allocate Body stats*/
bool statsAllocBody(uint32_t numEntries);

/*Allocate Brain stats*/
bool statsAllocBrain(uint32_t numEntries);

/*Allocate Power stats*/
//extern BOOL statsAllocPower(UDWORD numEntries);

/*Allocate Propulsion stats*/
bool statsAllocPropulsion(uint32_t numEntries);

/*Allocate Sensor stats*/
bool statsAllocSensor(uint32_t numEntries);

/*Allocate Ecm Stats*/
bool statsAllocECM(uint32_t numEntries);

/*Allocate Repair Stats*/
bool statsAllocRepair(uint32_t numEntries);

/*Allocate Program Stats*/
bool statsAllocProgram(uint32_t numEntries);

/*Allocate Construct Stats*/
bool statsAllocConstruct(uint32_t numEntries);

/*******************************************************************************
*		Load stats functions
*******************************************************************************/
/* Return the number of newlines in a file buffer */
uint32_t numCR(const uint8_t* pFileBuffer, uint32_t fileSize);

/*Load the weapon stats from the file exported from Access*/
bool loadWeaponStats(const char* pWeaponData, uint32_t bufferSize);

/*Load the armour stats from the file exported from Access*/
//extern BOOL loadArmourStats(void);

/*Load the body stats from the file exported from Access*/
bool loadBodyStats(const char* pBodyData, uint32_t bufferSize);

/*Load the brain stats from the file exported from Access*/
bool loadBrainStats(const char* pBrainData, uint32_t bufferSize);

/*Load the propulsion stats from the file exported from Access*/
bool loadPropulsionStats(const char* pPropulsionData, uint32_t bufferSize);

/*Load the sensor stats from the file exported from Access*/
bool loadSensorStats(const char* pSensorData, uint32_t bufferSize);

/*Load the ecm stats from the file exported from Access*/
bool loadECMStats(const char* pECMData, uint32_t bufferSize);

/*Load the repair stats from the file exported from Access*/
bool loadRepairStats(const char* pRepairData, uint32_t bufferSize);

/*Load the program stats from the file exported from Access*/
bool loadProgramStats(const char* pProgramData, uint32_t bufferSize);

/*Load the construct stats from the file exported from Access*/
bool loadConstructStats(const char* pConstructData, uint32_t bufferSize);

/*Load the Propulsion Types from the file exported from Access*/
bool loadPropulsionTypes(const char* pPropTypeData, uint32_t bufferSize);

/*Load the propulsion sounds from the file exported from Access*/
bool loadPropulsionSounds(const char* pSoundData, uint32_t bufferSize);

/*Load the Terrain Table from the file exported from Access*/
bool loadTerrainTable(const char* pTerrainTableData, uint32_t bufferSize);

/*Load the Special Ability stats from the file exported from Access*/
bool loadSpecialAbility(const char* pSAbilityData, uint32_t bufferSize);

/* load the IMDs to use for each body-propulsion combination */
bool loadBodyPropulsionIMDs(const char* pData, uint32_t bufferSize);

/*Load the weapon sounds from the file exported from Access*/
bool loadWeaponSounds(const char* pSoundData, uint32_t bufferSize);

/*Load the Weapon Effect Modifiers from the file exported from Access*/
bool loadWeaponModifiers(const char* pWeapModData, uint32_t bufferSize);
/*******************************************************************************
*		Set stats functions
*******************************************************************************/
/* Set the stats for a particular weapon type
 * The function uses the ref number in the stats structure to
 * index the correct array entry
 */
void statsSetWeapon(WEAPON_STATS* psStats, uint32_t index);

/*Set the stats for a particular armour type*/
//extern void statsSetArmour(ARMOUR_STATS	*psStats, UDWORD index);

/*Set the stats for a particular body type*/
void statsSetBody(BODY_STATS* psStats, uint32_t index);

/*Set the stats for a particular brain type*/
void statsSetBrain(BRAIN_STATS* psStats, uint32_t index);

/*Set the stats for a particular power type*/
//extern void statsSetPower(POWER_STATS	*psStats, UDWORD index);

/*Set the stats for a particular propulsion type*/
void statsSetPropulsion(PROPULSION_STATS* psStats, uint32_t index);

/*Set the stats for a particular sensor type*/
void statsSetSensor(SENSOR_STATS* psStats, uint32_t index);

/*Set the stats for a particular ecm type*/
void statsSetECM(ECM_STATS* psStats, uint32_t index);

/*Set the stats for a particular repair type*/
void statsSetRepair(REPAIR_STATS* psStats, uint32_t index);

/*Set the stats for a particular program type*/
//extern void statsSetProgram(PROGRAM_STATS	*psStats, UDWORD index);

/*Set the stats for a particular construct type*/
void statsSetConstruct(CONSTRUCT_STATS* psStats, uint32_t index);

/*******************************************************************************
*		Get stats functions
*******************************************************************************/
WEAPON_STATS* statsGetWeapon(uint32_t ref);
//extern ARMOUR_STATS *statsGetArmour(UDWORD ref);
BODY_STATS* statsGetBody(uint32_t ref);
BRAIN_STATS* statsGetBrain(uint32_t ref);
//extern POWER_STATS *statsGetPower(UDWORD ref);
PROPULSION_STATS* statsGetPropulsion(uint32_t ref);
SENSOR_STATS* statsGetSensor(uint32_t ref);
ECM_STATS* statsGetECM(uint32_t ref);
REPAIR_STATS* statsGetRepair(uint32_t ref);
//extern PROGRAM_STATS *statsGetProgram(UDWORD ref);
CONSTRUCT_STATS* statsGetConstruct(uint32_t ref);

/*******************************************************************************
*		Generic stats functions
*******************************************************************************/
/*Load the stats from the Access database*/
//extern BOOL loadStats(void);

/*empties each set of stats*/
bool statsShutDown(void);

void deallocPropulsionTypes(void);
void deallocTerrainTypes(void);
void deallocTerrainTable(void);
void deallocSpecialAbility(void);

void storeSpeedFactor(uint32_t terrainType, uint32_t propulsionType, uint32_t speedFactor);
uint32_t getSpeedFactor(uint32_t terrainType, uint32_t propulsionType);
//return the type of stat this ref refers to!
uint32_t statType(uint32_t ref);
//return the REF_START value of this type of stat
uint32_t statRefStart(uint32_t stat);
/*Returns the component type based on the string - used for reading in data */
uint32_t componentType(const char* pType);
//get the component Inc for a stat based on the name
int32_t getCompFromName(uint32_t compType, const char* pName);
//get the component Inc for a stat based on the Resource name held in Names.txt
int32_t getCompFromResName(uint32_t compType, char* pName);
/*sets the tech level for the stat passed in */
bool setTechLevel(BASE_STATS* psStats, char* pLevel);
/*returns the weapon sub class based on the string name passed in */
int32_t getWeaponSubClass(char* pSubClass);
/*either gets the name associated with the resource (if one) or allocates space and copies pName*/
bool allocateName(char** ppStore, char* pName);
//converts the name read in from Access into the name which is used in the Stat lists (or ignores it)
bool getResourceName(const char* pName);
/*return the name to display for the interface - valid for OBJECTS and STATS*/
char* getName(const char* pNameID);
/*sets the store to the body size based on the name passed in - returns FALSE 
if doesn't compare with any*/
bool getBodySize(char* pSize, uint8_t* pStore);

// Pass in a stat and get its name
char* getStatName(void* pStat);

/*returns the propulsion type based on the string name passed in */
uint8_t getPropulsionType(const char* pType);
/*returns the weapon effect based on the string name passed in */
uint8_t getWeaponEffect(const char* pWeaponEffect);

/*Access functions for the upgradeable stats of a weapon*/
uint32_t weaponFirePause(const WEAPON_STATS* psStats, uint8_t player);
uint32_t weaponShortHit(const WEAPON_STATS* psStats, uint8_t player);
uint32_t weaponLongHit(WEAPON_STATS* psStats, uint8_t player);
uint32_t weaponDamage(WEAPON_STATS* psStats, uint8_t player);
uint32_t weaponRadDamage(WEAPON_STATS* psStats, uint8_t player);
uint32_t weaponIncenDamage(WEAPON_STATS* psStats, uint8_t player);
uint32_t weaponRadiusHit(WEAPON_STATS* psStats, uint8_t player);
/*Access functions for the upgradeable stats of a sensor*/
uint32_t sensorPower(SENSOR_STATS* psStats, uint8_t player);
uint32_t sensorRange(SENSOR_STATS* psStats, uint8_t player);
/*Access functions for the upgradeable stats of a ECM*/
uint32_t ecmPower(ECM_STATS* psStats, uint8_t player);
/*Access functions for the upgradeable stats of a repair*/
uint32_t repairPoints(REPAIR_STATS* psStats, uint8_t player);
/*Access functions for the upgradeable stats of a constructor*/
uint32_t constructorPoints(CONSTRUCT_STATS* psStats, uint8_t player);
/*Access functions for the upgradeable stats of a body*/
uint32_t bodyPower(BODY_STATS* psStats, uint8_t player, uint8_t bodyType);
uint32_t bodyArmour(BODY_STATS* psStats, uint8_t player, uint8_t bodyType, WEAPON_CLASS weaponClass);
/*dummy function for John*/
void brainAvailable(BRAIN_STATS* psStat);

//Access functions for the max values to be used in the Design Screen
uint32_t getMaxComponentWeight(void);
uint32_t getMaxBodyArmour(void);
uint32_t getMaxBodyPower(void);
uint32_t getMaxBodyPoints(void);
uint32_t getMaxSensorRange(void);
uint32_t getMaxSensorPower(void);
uint32_t getMaxECMPower(void);
uint32_t getMaxConstPoints(void);
uint32_t getMaxRepairPoints(void);
uint32_t getMaxWeaponRange(void);
uint32_t getMaxWeaponDamage(void);
uint32_t getMaxPropulsionSpeed(void);

void adjustMaxDesignStats(void);
