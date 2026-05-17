/*
 * Feature.h
 *
 * Definitions for the feature structures.
 *
 */
#ifndef _feature_h
#define _feature_h

#include "ObjectDef.h"
#define ONEMIN			(1000 * 60)
#define WRECK_LIFETIME	(0)	//they're just not there anymore!!!!! Ye ha!

/* The statistics for the features */
extern FEATURE_STATS* asFeatureStats;
extern uint32_t numFeatureStats;

//Value is stored for easy access to this feature in destroyDroid()/destroyStruct()
//extern UDWORD			droidFeature;
extern uint32_t structFeature;
extern uint32_t oilResFeature;

/* Load the feature stats */
bool loadFeatureStats(const char* pFeatureData, uint32_t bufferSize);

/* Release the feature stats memory */
void featureStatsShutDown(void);

// Set the tile no draw flags for a structure
void setFeatTileDraw(FEATURE* psFeat);

/* Create a feature on the map */
FEATURE* buildFeature(FEATURE_STATS* psStats, uint32_t x, uint32_t y, bool FromSave);

/* Release the resources associated with a feature */
void featureRelease(FEATURE* psFeature);

/* Update routine for features */
void featureUpdate(FEATURE* psFeat);

// free up a feature with no visual effects
void removeFeature(FEATURE* psDel);

/* Remove a Feature and free it's memory */
void destroyFeature(FEATURE* psDel);

/* get a feature stat id from its name */
int32_t getFeatureStatFromName(const char* pName);

/*looks around the given droid to see if there is any building 
wreckage to clear*/
FEATURE* checkForWreckage(DROID* psDroid);

bool featureDamage(FEATURE* psFeature, uint32_t damage, uint32_t weaponClass, uint32_t weaponSubClass);

#endif
