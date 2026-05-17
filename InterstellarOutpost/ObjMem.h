/*
 * ObjMem.h
 *
 * Routines for managing object's memory
 *
 */
#ifndef _objmem_h
#define _objmem_h

#include "ObjectDef.h"

//the died flag for a droid is set to this when it gets added to the non-current list
#define     NOT_CURRENT_LIST        1

/* The lists of objects allocated */
extern ObjectList<DROID> apsDroidLists[MAX_PLAYERS];
extern ObjectList<STRUCTURE> apsStructLists[MAX_PLAYERS];
extern ObjectList<FEATURE> apsFeatureLists[MAX_PLAYERS];
extern FLAG_POSITION* apsFlagPosLists[MAX_PLAYERS];

/* The list of destroyed objects (mixed droids / structures / features) */
extern ObjectList<BASE_OBJECT> psDestroyedObj;

/* Initialize the object heaps */
bool objmemInitialize(void);

/* Release the object heaps */
void objmemShutdown(void);

/* General housekeeping for the object system */
void objmemUpdate(void);

/* Create a new droid */
bool createDroid(uint32_t player, DROID** ppsNew);

/* add the droid to the Droid Lists */
void addDroid(DROID* psDroidToAdd, ObjectList<DROID> pList[MAX_PLAYERS]);

/*destroy a droid */
void killDroid(DROID* psDel);

/* Remove all droids */
void freeAllDroids(void);

/*Remove a single Droid from its list*/
void removeDroid(DROID* psDroidToRemove, ObjectList<DROID> pList[MAX_PLAYERS]);

/*Removes all droids that may be stored in the mission lists*/
void freeAllMissionDroids(void);

/*Removes all droids that may be stored in the limbo lists*/
void freeAllLimboDroids(void);

/* Create a new structure */
bool createStruct(uint32_t player, STRUCTURE** ppsNew);

/* add the structure to the Structure Lists */
void addStructure(STRUCTURE* psStructToAdd);

/* Destroy a structure */
void killStruct(STRUCTURE* psDel);

/* Remove all structures */
void freeAllStructs(void);

/*Remove a single Structure from a list*/
void removeStructureFromList(STRUCTURE* psStructToRemove, ObjectList<STRUCTURE> pList[MAX_PLAYERS]);

/* Create a new Feature */
bool createFeature(FEATURE** ppsNew);

/* add the feature to the Feature Lists */
void addFeature(FEATURE* psFeatureToAdd);

/* Destroy a feature */
void killFeature(FEATURE* psDel);

/* Remove all features */
void freeAllFeatures(void);

/* Create a new Flag Position */
bool createFlagPosition(FLAG_POSITION** ppsNew, uint32_t player);
/* add the Flag Position to the Flag Position Lists */
void addFlagPosition(FLAG_POSITION* psFlagPosToAdd);
/* Remove a Flag Position from the Lists */
void removeFlagPosition(FLAG_POSITION* psDel);
// free all flag positions
void freeAllFlagPositions(void);
void freeAllAssemblyPoints(void);

/* Create a new Structure Functionality*/
bool createStructFunc(FUNCTIONALITY** ppsNew);
/*remove a structure Functionality from the heap*/
void removeStructFunc(FUNCTIONALITY* psDel);

// Find a base object from it's id
BASE_OBJECT* getBaseObjFromId(uint32_t id);
bool checkValidId(uint32_t id);

uint32_t getRepairIdFromFlag(FLAG_POSITION* psFlag);

#ifdef _DEBUG
void checkFactoryFlags(void);
#endif
#endif
