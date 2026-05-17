/*
 * droid.h
 *
 * Definitions for the droid object.
 *
 */
#ifndef _droid_h
#define _droid_h

#include "ObjectDef.h"
#include "track.h"

#define OFF_SCREEN 9999		// world->screen check - alex

#define REPAIRLEV_LOW	50	// percentage of body points remaining at which to repair droid automatically.
#define REPAIRLEV_HIGH	75	// ditto, but this will repair much sooner..

#define	DROID_EXPLOSION_SPREAD_X	(TILE_UNITS/2 - (rand()%TILE_UNITS))
#define	DROID_EXPLOSION_SPREAD_Y	(rand()%TILE_UNITS)
#define	DROID_EXPLOSION_SPREAD_Z	(TILE_UNITS/2 - (rand()%TILE_UNITS))

/*defines the % to decrease the illumination of a tile when building - gets set 
back when building is destroyed*/
//#define FOUNDATION_ILLUMIN		50

#define DROID_RESISTANCE_FACTOR     30

#define MAX_RECYCLED_DROIDS		32

//storage
extern DROID_TEMPLATE* apsDroidTemplates[MAX_PLAYERS];

/* The range for neighbouring objects */
#define NAYBOR_RANGE		(TILE_UNITS*8)

//used to stop structures being built too near the edge and droids being placed down - pickATile
#define TOO_NEAR_EDGE	3

/* Info stored for each droid neighbour */
struct NAYBOR_INFO
{
  BASE_OBJECT* psObj;			// The neighbouring object
  UDWORD distSqr;		// The square of the distance to the object
  //UDWORD			dist;			// The distance to the object
};

using PICKTILE = enum
{
  NO_FREE_TILE,
  FREE_TILE,
  HALF_FREE_TILE
};

/* Store for the objects near the droid currently being updated */
#define MAX_NAYBORS		100
extern NAYBOR_INFO asDroidNaybors[MAX_NAYBORS];
extern UDWORD numNaybors;

// the structure that was last hit
extern DROID* psLastDroidHit;

extern UWORD aDroidExperience[MAX_PLAYERS][MAX_RECYCLED_DROIDS];

// initialise droid module
BOOL droidInit(void);

void removeDroidBase(DROID* psDel);

// refresh the naybor list
// this only does anything if the naybor list is out of date
void droidGetNaybors(DROID* psDroid);

BOOL loadDroidTemplates(const char* pDroidData, UDWORD bufferSize);
BOOL loadDroidWeapons(const char* pWeaponData, UDWORD bufferSize);
//extern BOOL loadDroidPrograms(int8_t *pProgramData, UDWORD bufferSize);

/*initialise the template build and power points */
void initTemplatePoints(void);

/*Builds an instance of a Structure - the x/y passed in are in world coords.*/
DROID* buildDroid(DROID_TEMPLATE* pTemplate, UDWORD x, UDWORD y, UDWORD player, BOOL onMission);

/* Set the asBits in a DROID structure given it's template. */
void droidSetBits(DROID_TEMPLATE* pTemplate, DROID* psDroid);

// calculate the experience level of a droid
SDWORD droidCalcExp(DROID* psDroid);

/* Calculate the weight of a droid from it's template */
UDWORD calcDroidWeight(DROID_TEMPLATE* psTemplate);

/* Calculate the power points required to build/maintain a droid */
UDWORD calcDroidPower(DROID* psDroid);

/* Calculate the body points of a droid from it's template */
UDWORD calcTemplateBody(DROID_TEMPLATE* psTemplate, uint8_t player);

/* Calculate the base body points of a droid without upgrades*/
UDWORD calcDroidBaseBody(DROID* psDroid);

/* Calculate the base speed of a droid from it's template */
UDWORD calcDroidBaseSpeed(DROID_TEMPLATE* psTemplate, UDWORD weight, uint8_t player);

/* Calculate the speed of a droid over a terrain */
UDWORD calcDroidSpeed(UDWORD baseSpeed, UDWORD terrainType, UDWORD propIndex);

/* Calculate the points required to build the template */
UDWORD calcTemplateBuild(DROID_TEMPLATE* psTemplate);

/* Calculate the points required to build the droid */
//UDWORD calcDroidBuild(DROID *psDroid);

/* Calculate the power points required to build/maintain the droid */
UDWORD calcTemplatePower(DROID_TEMPLATE* psTemplate);

// return whether a template is for an IDF droid
BOOL templateIsIDF(DROID_TEMPLATE* psTemplate);

// return whether a droid is IDF
BOOL idfDroid(DROID* psDroid);

/* Do damage to a droid */
BOOL droidDamage(DROID* psDroid, UDWORD damage, UDWORD weaponClass, UDWORD weaponSubClass);

/* The main update routine for all droids */
void droidUpdate(DROID* psDroid);

/* Set up a droid to build a structure - returns true if successful */
BOOL droidStartBuild(DROID* psDroid);

/* Set up a droid to build a foundation - returns true if successful */
BOOL droidStartFoundation(DROID* psDroid);

/* Sets a droid to start demolishing - returns true if successful */
BOOL droidStartDemolishing(DROID* psDroid);

/* Update a construction droid while it is demolishing 
   returns TRUE while demolishing */
BOOL droidUpdateDemolishing(DROID* psDroid);

/* Sets a droid to start repairing - returns true if successful */
BOOL droidStartRepair(DROID* psDroid);

/* Update a construction droid while it is repairing 
   returns TRUE while repairing */
BOOL droidUpdateRepair(DROID* psDroid);

/*Start a Repair Droid working on a damaged droid - returns TRUE if successful*/
BOOL droidStartDroidRepair(DROID* psDroid);

/*Updates a Repair Droid working on a damaged droid - returns TRUE whilst repairing*/
BOOL droidUpdateDroidRepair(DROID* psRepairDroid);

/*checks a droids current body points to see if need to self repair*/
void droidSelfRepair(DROID* psDroid);

/* Update a construction droid while it is building 
   returns TRUE while building continues */
BOOL droidUpdateBuild(DROID* psDroid);

/* Update a construction droid while it is building a
   foundation. Returns TRUE whilst foundation continues */
BOOL droidUpdateFoundation(DROID* psDroid);

/*Start a EW weapon droid working on a low resistance structure*/
BOOL droidStartRestore(DROID* psDroid);

/*continue restoring a structure*/
BOOL droidUpdateRestore(DROID* psDroid);

// recycle a droid (retain it's experience and some of it's cost)
void recycleDroid(DROID* psDel);

/* Release all resources associated with a droid */
void droidRelease(DROID* psDroid);

/* Remove a droid and free it's memory */
void destroyDroid(DROID* psDel);

/* Same as destroy droid except no graphical effects */
void vanishDroid(DROID* psDel);

/* Burn a barbarian then destroy it */
void droidBurn(DROID* psDroid);

/* Remove a droid from the apsDroidLists so doesn't update or get drawn etc*/
//returns TRUE if successfully removed from the list
BOOL droidRemove(DROID* psDroid, ObjectList<DROID> pList[MAX_PLAYERS]);

//free the storage for the droid templates
BOOL droidTemplateShutDown();

/* Return the type of a droid */
DROID_TYPE droidType(DROID* psDroid);

/* Return the type of a droid from it's template */
DROID_TYPE droidTemplateType(DROID_TEMPLATE* psTemplate);

//fills the list with Templates that can be manufactured in the Factory - based on size
UDWORD fillTemplateList(DROID_TEMPLATE** pList, STRUCTURE* psFactory, UDWORD limit);

// Get an IMD index from a droid template.
UDWORD GetIMDFromTemplate(DROID_TEMPLATE* Template, UDWORD Player);

void assignDroidsToGroup(UDWORD playerNumber, UDWORD groupNumber);

BOOL activateGroup(UDWORD playerNumber, UDWORD groupNumber);

UDWORD getNumDroidsForLevel(UDWORD level);

BOOL activateGroupAndMove(UDWORD playerNumber, UDWORD groupNumber);
/* calculate muzzle tip location in 3d world */
BOOL calcDroidMuzzleLocation(DROID* psDroid, iVector* muzzle);

/* gets a template from its name - relies on the name being unique */
DROID_TEMPLATE* getTemplateFromName(const char* pName);
/*getTemplateFromSinglePlayerID gets template for unique ID  searching one players list */
DROID_TEMPLATE* getTemplateFromSinglePlayerID(UDWORD multiPlayerID, UDWORD player);
/*getTemplateFromMultiPlayerID gets template for unique ID  searching all lists */
DROID_TEMPLATE* getTemplateFromMultiPlayerID(UDWORD multiPlayerID);

// finds a droid for the player and sets it to be the current selected droid
BOOL selectDroidByID(UDWORD id, UDWORD player);

/* Droid experience stuff */
UDWORD getDroidLevel(DROID* psDroid);
char* getDroidLevelName(DROID* psDroid);

// Get a droid's name.
char* droidGetName(DROID* psDroid);

// Set a droid's name.
void droidSetName(DROID* psDroid, const char* pName);

// Delete the name from a droid structure.
void droidDeleteName(DROID* psDroid);

// Set a templates name.
void templateSetName(DROID_TEMPLATE* psTemplate, char* pName);

// returns true when no droid on x,y square.
BOOL noDroid(UDWORD x, UDWORD y);				// true if no droid at x,y
// returns true if it's a sensible place to put that droid.
BOOL sensiblePlace(SDWORD x, SDWORD y);				// true if x,y is an ok place
// returns an x/y coord to place a droid
BOOL pickATile(UDWORD* x0, UDWORD* y0, uint8_t numIterations);
PICKTILE pickHalfATile(UDWORD* x, UDWORD* y, uint8_t numIterations);
BOOL pickATile2(UDWORD* x, UDWORD* y, UDWORD numIterations);
BOOL normalPAT(UDWORD x, UDWORD y);
BOOL zonedPAT(UDWORD x, UDWORD y);
BOOL pickATileGen(UDWORD* x, UDWORD* y, uint8_t numIterations, BOOL (*function)(UDWORD x, UDWORD y));

//initialises the droid movement model
void initDroidMovement(DROID* psDroid);

/* Looks through the players list of droids to see if any of them are 
building the specified structure - returns TRUE if finds one*/
BOOL checkDroidsBuilding(STRUCTURE* psStructure);

/* Looks through the players list of droids to see if any of them are 
demolishing the specified structure - returns TRUE if finds one*/
BOOL checkDroidsDemolishing(STRUCTURE* psStructure);

/* checks the structure for type and capacity and orders the droid to build
a module if it can - returns TRUE if order is set */
BOOL buildModule(DROID* psDroid, STRUCTURE* psStruct, BOOL bCheckPower);

/*Deals with building a module - checking if any droid is currently doing this
 - if so, helping to build the current one*/
void setUpBuildModule(DROID* psDroid);

/*return the name to display for the interface given a DROID structure*/
char* getDroidName(DROID* psDroid);

/*return the name to display for the interface - we don't know if this is 
a string ID or something the user types in*/
char* getTemplateName(DROID_TEMPLATE* psTemplate);

/* Just returns true if the droid's present body points aren't as high as the original*/
BOOL droidIsDamaged(DROID* psDroid);

/* Returns currently active (selected) group */
UDWORD getSelectedGroup(void);
void setSelectedGroup(UDWORD groupNumber);
UDWORD getSelectedCommander(void);
void setSelectedCommander(UDWORD commander);

BOOL getDroidResourceName(char* pName);

/*checks to see if an electronic warfare weapon is attached to the droid*/
BOOL electronicDroid(DROID* psDroid);

/*checks to see if the droid is currently being repaired by another*/
BOOL droidUnderRepair(DROID* psDroid);

//count how many Command Droids exist in the world at any one moment
uint8_t checkCommandExist(uint8_t player);

/* Set up a droid to clear a wrecked building feature - returns true if successful */
BOOL droidStartClearing(DROID* psDroid);
/* Update a construction droid while it is clearing 
   returns TRUE while continues */
BOOL droidUpdateClearing(DROID* psDroid);

/*For a given repair droid, check if there are any damaged droids within 
a defined range*/
BASE_OBJECT* checkForRepairRange(DROID* psDroid, DROID* psTarget);

//access function
BOOL vtolDroid(const DROID* psDroid);
/*returns TRUE if a VTOL Weapon Droid which has completed all runs*/
BOOL vtolEmpty(DROID* psDroid);
/*Checks a vtol for being fully armed and fully repaired to see if ready to 
leave reArm pad */
BOOL vtolHappy(DROID* psDroid);
/*this mends the VTOL when it has been returned to home base whilst on an
offworld mission*/
void mendVtol(DROID* psDroid);
/*checks if the droid is a VTOL droid and updates the attack runs as required*/
void updateVtolAttackRun(DROID* psDroid);
/*returns a count of the base number of attack runs for the weapon attached to the droid*/
UWORD getNumAttackRuns(DROID* psDroid);
//assign rearmPad to the VTOL
void assignVTOLPad(DROID* psNewDroid, STRUCTURE* psReArmPad);
//don't use this function any more - the droid checks each frame for this to have died
//look through all droids to see if any are associated with the ReArming Pad
//extern void releaseVTOLPad(STRUCTURE *psReArmPad);
// true if a vtol is waiting to be rearmed by a particular rearm pad
BOOL vtolReadyToRearm(DROID* psDroid, STRUCTURE* psStruct);
// true if a vtol droid currently returning to be rearmed
BOOL vtolRearming(DROID* psDroid);
// true if a droid is currently attacking
BOOL droidAttacking(DROID* psDroid);
// see if there are any other vtols attacking the same target
// but still rearming
BOOL allVtolsRearmed(DROID* psDroid);

/*compares the droid sensor type with the droid weapon type to see if the 
FIRE_SUPPORT order can be assigned*/
BOOL droidSensorDroidWeapon(BASE_OBJECT* psObj, DROID* psDroid);

// return whether a droid has a CB sensor on it
BOOL cbSensorDroid(DROID* psDroid);

// give a droid from one player to another - used in Electronic Warfare and multiplayer
DROID* giftSingleDroid(DROID* psD, UDWORD to);
/*calculates the electronic resistance of a droid based on its experience level*/
SWORD droidResistance(DROID* psDroid);

/*this is called to check the weapon is 'allowed'. Check if VTOL, the weapon is 
direct fire. Also check numVTOLattackRuns for the weapon is not zero - return 
TRUE if valid weapon*/
BOOL checkValidWeaponForProp(DROID_TEMPLATE* psTemplate);

char* getDroidNameForRank(UDWORD rank);

/*called when a Template is deleted in the Design screen*/
void deleteTemplateFromProduction(DROID_TEMPLATE* psTemplate, uint8_t player);

// Select a droid and do any necessary housekeeping.
void SelectDroid(DROID* psDroid);

// De-select a droid and do any necessary housekeeping.
void DeSelectDroid(DROID* psDroid);

/*calculate the power cost to repair a droid*/
UWORD powerReqForDroidRepair(DROID* psDroid);

/*power cost for One repair point*/
UWORD repairPowerPoint(DROID* psDroid);

/* audio finished callback */
BOOL droidAudioTrackStopped(AUDIO_SAMPLE* psSample);

/*returns TRUE if droid type is one of the Cyborg types*/
BOOL cyborgDroid(DROID* psDroid);

#endif
