#pragma once

#include "ObjectDef.h"
#include "StructureDef.h"

// how long to wait between CALL_STRUCT_ATTACKED's - plus how long to flash on radar for
#define ATTACK_CB_PAUSE		5000

#define	STRUCTURE_DAMAGE_SCALING	400
// This should really be logarithmic
#define	CALC_STRUCTURE_SMOKE_INTERVAL(x) ((((100-x)+10)/10) * STRUCTURE_DAMAGE_SCALING)
#define	STRUCTURE_HEIGHT_SCATTER	(rand()%300)

/* explosion data for when a structure is blown up - used by features as well*/
#define	FLAME_MAX_ANIMS		4
#define FLAME_MAX_OFFSET	50
#define FLAME_MIN_DELAY		2000
#define FLAME_MAX_DELAY		8000
#define FLAME_CYCLES_MAX	10

#define NON_STOP_PRODUCTION	(STAT_SLDSTOPS + 1)
//production loop max
#define INFINITE_PRODUCTION	 9//10

/*This should correspond to the structLimits! */
#define	MAX_FACTORY			5
#define MAX_PROD_RUN	20


//used to flag when the Factory is ready to start building
#define ACTION_START_TIME	0

//distance that VTOLs can be away from the reArm pad
#define REARM_DIST			(TILE_UNITS*2)

extern iIMDShape* factoryModuleIMDs[NUM_FACTORY_MODULES][NUM_FACMOD_TYPES];
extern iIMDShape* researchModuleIMDs[NUM_RESEARCH_MODULES];
extern iIMDShape* powerModuleIMDs[NUM_POWER_MODULES];

extern PRODUCTION_RUN asProductionRun[NUM_FACTORY_TYPES][MAX_FACTORY][MAX_PROD_RUN];

//Value is stored for easy access to this structure stat
extern uint32_t factoryModuleStat;
extern uint32_t powerModuleStat;
extern uint32_t researchModuleStat;

// the structure that was last hit
extern STRUCTURE* psLastStructHit;

//stores which player the production list has been set up for
extern int8_t productionPlayer;

//holder for all StructureStats
extern STRUCTURE_STATS* asStructureStats;
extern uint32_t numStructureStats;
extern STRUCTURE_LIMITS* asStructLimits[MAX_PLAYERS];
//holds the upgrades attained through research for structure stats
extern STRUCTURE_UPGRADE asStructureUpgrade[MAX_PLAYERS];
extern WALLDEFENCE_UPGRADE asWallDefenceUpgrade[MAX_PLAYERS];
//holds the upgrades for the functionality of structures through research
extern RESEARCH_UPGRADE asResearchUpgrade[MAX_PLAYERS];
extern POWER_UPGRADE asPowerUpgrade[MAX_PLAYERS];
extern REPAIR_FACILITY_UPGRADE asRepairFacUpgrade[MAX_PLAYERS];
extern PRODUCTION_UPGRADE asProductionUpgrade[MAX_PLAYERS][NUM_FACTORY_TYPES];
extern REARM_UPGRADE asReArmUpgrade[MAX_PLAYERS];

//used to hold the modifiers cross refd by weapon effect and structureStrength
extern STRUCTSTRENGTH_MODIFIER asStructStrengthModifier[WE_NUMEFFECTS][NUM_STRUCT_STRENGTH];

bool IsPlayerDroidLimitReached(uint32_t PlayerNumber);
bool IsPlayerStructureLimitReached(uint32_t PlayerNumber);
bool CheckHaltOnMaxUnitsReached(STRUCTURE* psStructure);

bool loadStructureStats(const char* pStructData, uint32_t bufferSize);
bool loadStructureWeapons(const char* pWeaponData, uint32_t bufferSize);
bool loadStructureFunctions(const char* pFunctionData, uint32_t bufferSize);
/*Load the Structure Strength Modifiers from the file exported from Access*/
bool loadStructureStrengthModifiers(const char* pStrengthModData, uint32_t bufferSize);

bool structureStatsShutDown(void);

bool structureDamage(STRUCTURE* psStructure, uint32_t damage, uint32_t weaponClass, uint32_t weaponSubClass);

/* Set the type of droid for a factory to build */
bool structSetManufacture(STRUCTURE* psStruct, DROID_TEMPLATE* psTempl, uint8_t quantity);

//temp test function for creating structures at the start of the game
void createTestStructures(void);

// Set the tile no draw flags for a structure
void setStructTileDraw(STRUCTURE* psStruct);

//builds a specified structure at a given location
STRUCTURE* buildStructure(STRUCTURE_STATS* pStructureType, uint32_t x, uint32_t y, uint32_t player, bool FromSave);

/* The main update routine for all Structures */
void structureUpdate(STRUCTURE* psBuilding);

/* Release all resources associated with a structure */
void structureRelease(STRUCTURE* psBuilding);

/* Remove a structure and free it's memory */
bool destroyStruct(STRUCTURE* psDel);

// remove a structure from a game without any visible effects
// bDestroy = TRUE if the object is to be destroyed
// (for example used to change the type of wall at a location)
bool removeStruct(STRUCTURE* psDel, bool bDestroy);

//fills the list with Structures that can be built
uint32_t fillStructureList(STRUCTURE_STATS** ppList, uint32_t selectedPlayer, uint32_t limit);
/* checks that the location is a valid one to build on and sets the outline colour
x and y in tile-coords*/
bool validLocation(BASE_STATS* psStats, uint32_t x, uint32_t y, uint32_t player, bool bCheckBuildQueue);

/* for a new structure, find a location along an edge which the droid can get
to and return this as the destination for the droid */
//extern BOOL getDroidDestination(STRUCTURE_STATS *psPositionStats, UDWORD structX, 
//	UDWORD structY, UDWORD * pDroidX, UDWORD *pDroidY);
/*for a structure or feature, find a location along an edge which the droid can get
to and return this as the destination for the droid*/
bool getDroidDestination(BASE_STATS* psPositionStats, uint32_t structX, uint32_t structY, uint32_t* pDroidX, uint32_t* pDroidY);
/* check along the width of a structure for an empty space */
bool checkWidth(uint32_t maxRange, uint32_t x, uint32_t y, uint32_t* pDroidX, uint32_t* pDroidY);

/* check along the length of a structure for an empty space */
bool checkLength(uint32_t maxRange, uint32_t x, uint32_t y, uint32_t* pDroidX, uint32_t* pDroidY);

int16_t buildFoundation(STRUCTURE_STATS* psStructStats, uint32_t x, uint32_t y);

//initialise the structure limits structure
void initStructLimits(void);
/* set the current number of structures of each type built */
void setCurrentStructQuantity(bool displayError);
/* get a stat inc based on the name */
int32_t getStructStatFromName(const char* pName);
/*check to see if the structure is 'doing' anything  - return TRUE if idle*/
bool structureIdle(STRUCTURE* psBuilding);
/*checks to see if any structure exists of a specified type with a specified status */
bool checkStructureStatus(STRUCTURE_STATS* psStats, uint32_t player, uint32_t status);
/*sets the point new droids go to - x/y in world coords for a Factory*/
void setAssemblyPoint(FLAG_POSITION* psAssemblyPoint, uint32_t x, uint32_t y, uint32_t player, bool bCheck);
//extern void createAssemblyPoint(STRUCTURE* psStruct);

/* consider delivery points when selected by player*/
void processDeliveryPoint(uint32_t player, uint32_t x, uint32_t y);

/*called when a structure has been built - checks through the list of callbacks 
for the scripts*/
void structureCompletedCallback(STRUCTURE_STATS* psStructType);

/*initialises the flag before a new data set is loaded up*/
void initFactoryNumFlag(void);
//called at start of missions
void resetFactoryNumFlag(void);

/* get demolish stat */
STRUCTURE_STATS* structGetDemolishStat(void);

/*find a location near to the factory to start the droid of*/
bool placeDroid(const STRUCTURE* psStructure, uint32_t* droidX, uint32_t* droidY);

/*sets the flag to indicate a Power Generator Exists - so do Oil Derrick anim*/
//extern void setPowerGenExists(BOOL state, UDWORD player);
/*returns teh status of the flag*/
//extern BOOL getPowerGenExists(UDWORD player);

/*sets the flag to indicate a HQ Exists - so draw Radar*/
void setHQExists(bool state, uint32_t player);
/*returns the status of the flag*/
bool getHQExists(uint32_t player);
/*sets the flag to indicate a SatUplink Exists - so draw everything!*/
void setSatUplinkExists(bool state, uint32_t player);
/*returns the status of the flag*/
bool getSatUplinkExists(uint32_t player);
/*sets the flag to indicate a Las Sat Exists - ONLY EVER WANT ONE*/
void setLasSatExists(bool state, uint32_t player);
/*returns the status of the flag*/
bool getLasSatExists(uint32_t player);

bool calcStructureMuzzleLocation(STRUCTURE* psStructure, iVector* muzzle);

/*this is called whenever a structure has finished building*/
void buildingComplete(STRUCTURE* psBuilding);
// these functions are used in game.c inplace of  building complete
void checkForResExtractors(STRUCTURE* psPowerGen);
void checkForPowerGen(STRUCTURE* psPowerGen);

/*Looks through the players list of structures to see if a HQ exists - will look
through the list of structures at Home Base when on an offWorld mission map*/
bool radarCheckForHQ(uint32_t player);

// Set the command droid that factory production should go to
//struct COMMAND_DROID;
void assignFactoryCommandDroid(STRUCTURE* psStruct, DROID* psCommander);

// remove all factories from a command droid
void clearCommandDroidFactory(DROID* psDroid);

/*for a given structure, return a pointer to its module stat */
STRUCTURE_STATS* getModuleStat(STRUCTURE* psStruct);

/*called when a Res extractor is destroyed or runs out of power or is disconnected
adjusts the owning Power Gen so that it can link to a different Res Extractor if one
is available*/
void releaseResExtractor(STRUCTURE* psRelease);

/*called when a Power Gen is destroyed or is disconnected
adjusts the associated Res Extractors so that they can link to different Power 
Gens if any are available*/
void releasePowerGen(STRUCTURE* psRelease);

//print some info at the top of the screen dependant on the structure
void printStructureInfo(STRUCTURE* psStructure);

/*Checks the template type against the factory type - returns FALSE 
if not a good combination!*/
bool validTemplateForFactory(DROID_TEMPLATE* psTemplate, STRUCTURE* psFactory);

/*calculates the damage caused to the resistance levels of structures*/
//extern BOOL electronicDamage(STRUCTURE *psStructure, UDWORD damage, uint8_t attackPlayer);
//electronic damage can be targetted at droids as well as structures now - AB 5/11/98
bool electronicDamage(BASE_OBJECT* psTarget, uint32_t damage, uint8_t attackPlayer);

/* EW works differently in multiplayer mode compared with single player.*/
bool validStructResistance(STRUCTURE* psStruct);

/*checks to see if a specific structure type exists -as opposed to a structure 
stat type*/
bool checkSpecificStructExists(uint32_t structInc, uint32_t player);

/*Access functions for the upgradeable stats of a structure*/
uint32_t structureBody(STRUCTURE* psStruct);
uint32_t structureArmour(STRUCTURE_STATS* psStats, uint8_t player);
uint32_t structureResistance(STRUCTURE_STATS* psStats, uint8_t player);
/*this returns the Base Body points of a structure - regardless of upgrade*/
uint32_t structureBaseBody(STRUCTURE* psStructure);

void hqReward(uint8_t losingPlayer, uint8_t rewardPlayer);

// Is a structure a factory of somekind?
bool StructIsFactory(STRUCTURE* Struct);

// Is a flag a factory delivery point?
bool FlagIsFactory(FLAG_POSITION* psCurrFlag);

// Find a factories corresonding delivery point.
FLAG_POSITION* FindFactoryDelivery(STRUCTURE* Struct);

//Find the factory associated with the delivery point - returns NULL if none exist
STRUCTURE* findDeliveryFactory(FLAG_POSITION* psDelPoint);

/*this is called when a factory produces a droid. The Template returned is the next 
one to build - if any*/
DROID_TEMPLATE* factoryProdUpdate(STRUCTURE* psStructure, DROID_TEMPLATE* psTemplate);

//increment the production run for this type
void factoryProdAdjust(STRUCTURE* psStructure, DROID_TEMPLATE* psTemplate, bool add);

//returns the quantity of a specific template in the production list
uint32_t getProductionQuantity(STRUCTURE* psStructure, DROID_TEMPLATE* psTemplate);
/*returns the quantity of a specific template in the production list that 
have already been built*/
uint32_t getProductionBuilt(STRUCTURE* psStructure, DROID_TEMPLATE* psTemplate);

//looks through a players production list to see if a command droid is being built
uint8_t checkProductionForCommand(uint8_t player);

//check that delivery points haven't been put down in invalid location
void checkDeliveryPoints(uint32_t version);

//adjust the loop quantity for this factory
void factoryLoopAdjust(STRUCTURE* psStruct, bool add);

/*cancels the production run for the factory and returns any power that was 
accrued but not used*/
void cancelProduction(STRUCTURE* psBuilding);

/*set a factory's production run to hold*/
void holdProduction(STRUCTURE* psBuilding);

/*release a factory's production run from hold*/
void releaseProduction(STRUCTURE* psBuilding);

/*This function is called after a game is loaded so that any resource extractors 
that are active are initialised for when to start*/
void checkResExtractorsActive(void);

// Count number of factories assignable to a command droid.
uint16_t countAssignableFactories(uint8_t player, uint16_t FactoryType);

/*Used for determining how much of the structure to draw as being built or demolished*/
FRACT structHeightScale(STRUCTURE* psStruct);

/*compares the structure sensor type with the droid weapon type to see if the 
FIRE_SUPPORT order can be assigned*/
bool structSensorDroidWeapon(STRUCTURE* psStruct, DROID* psDroid);

/*checks if the structure has a Counter Battery sensor attached - returns 
TRUE if it has*/
bool structCBSensor(STRUCTURE* psStruct);
/*checks if the structure has a Standard Turret sensor attached - returns 
TRUE if it has*/
bool structStandardSensor(STRUCTURE* psStruct);

/*checks if the structure has a VTOL Intercept sensor attached - returns 
TRUE if it has*/
bool structVTOLSensor(STRUCTURE* psStruct);

/*checks if the structure has a VTOL Counter Battery sensor attached - returns 
TRUE if it has*/
bool structVTOLCBSensor(STRUCTURE* psStruct);

// return the nearest rearm pad
// if bClear is true it tries to find the nearest clear rearm pad in
// the same cluster as psTarget
// psTarget can be NULL
STRUCTURE* findNearestReArmPad(DROID* psDroid, STRUCTURE* psTarget, bool bClear);

// check whether a rearm pad is clear
bool clearRearmPad(STRUCTURE* psStruct);

// clear a rearm pad for a vtol to land on it
void ensureRearmPadClear(STRUCTURE* psStruct, DROID* psDroid);

// return whether a rearm pad has a vtol on it
bool vtolOnRearmPad(STRUCTURE* psStruct, DROID* psDroid);

/* Just returns true if the structure's present body points aren't as high as the original*/
bool structIsDamaged(STRUCTURE* psStruct);

// give a structure from one player to another - used in Electronic Warfare
STRUCTURE* giftSingleStructure(STRUCTURE* psStructure, uint8_t attackPlayer, bool bFromScript);

/*Initialize the production list and set up the production player*/
void changeProductionPlayer(uint8_t player);

// La!
bool IsStatExpansionModule(STRUCTURE_STATS* psStats);

/*checks that the structure stats have loaded up as expected - must be done after 
all StructureStats parts have been loaded*/
bool checkStructureStats(void);

/*returns the power cost to build this structure*/
uint32_t structPowerToBuild(STRUCTURE* psStruct);

uint32_t getMaxDroids(uint32_t PlayerNumber);

// check whether a factory of a certain number and type exists
bool checkFactoryExists(uint32_t player, uint32_t factoryType, uint32_t inc);

bool ptInStructure(STRUCTURE* psStruct, uint32_t x, uint32_t y);

/*checks the structure passed in is a Las Sat structure which is currently 
selected - returns TRUE if valid*/
bool lasSatStructSelected(STRUCTURE* psStruct);
