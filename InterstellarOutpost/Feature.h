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
extern UDWORD numFeatureStats;

//Value is stored for easy access to this feature in destroyDroid()/destroyStruct()
//extern UDWORD			droidFeature;
extern UDWORD structFeature;
extern UDWORD oilResFeature;

/* Load the feature stats */
BOOL loadFeatureStats(const char* pFeatureData, UDWORD bufferSize);

/* Release the feature stats memory */
void featureStatsShutDown(void);

// Set the tile no draw flags for a structure
void setFeatTileDraw(FEATURE* psFeat);

/* Create a feature on the map */
FEATURE* buildFeature(FEATURE_STATS* psStats, UDWORD x, UDWORD y, BOOL FromSave);

/* Release the resources associated with a feature */
void featureRelease(FEATURE* psFeature);

/* Update routine for features */
void featureUpdate(FEATURE* psFeat);

// free up a feature with no visual effects
void removeFeature(FEATURE* psDel);

/* Remove a Feature and free it's memory */
void destroyFeature(FEATURE* psDel);

/* get a feature stat id from its name */
SDWORD getFeatureStatFromName(const char* pName);

/*looks around the given droid to see if there is any building 
wreckage to clear*/
FEATURE* checkForWreckage(DROID* psDroid);

BOOL featureDamage(FEATURE* psFeature, UDWORD damage, UDWORD weaponClass, UDWORD weaponSubClass);

#endif
