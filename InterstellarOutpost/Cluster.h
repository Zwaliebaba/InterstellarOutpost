#pragma once

#include "DroidDef.h"
#include "StructureDef.h"

// maximum number of clusters in a game
#define CLUSTER_MAX		UINT8_MAX

// distance between units for them to be in the same cluster
//#define CLUSTER_DIST	(TILE_UNITS*4)

// cluster information flags
#define CLUSTER_PLAYER_MASK		0x07
#define CLUSTER_DROID			0x08
#define CLUSTER_STRUCTURE		0x10

// Indirect the cluster ID to an actual cluster number
extern uint8_t aClusterMap[CLUSTER_MAX];

// number of droids in a cluster
extern uint16_t aClusterUsage[CLUSTER_MAX];

// whether a cluster can be seen by a player
extern uint8_t aClusterVisibility[CLUSTER_MAX];

// when a cluster was last attacked
extern uint32_t aClusterAttacked[CLUSTER_MAX];

// information about the cluster
extern uint8_t aClusterInfo[CLUSTER_MAX];

// initialise the cluster system
void clustInitialize(void);

// update routine for the cluster system
void clusterUpdate(void);

// tell the cluster system about a new droid
void clustNewDroid(DROID* psDroid);

// tell the cluster system about a new structure
void clustNewStruct(STRUCTURE* psStruct);

// update the cluster information for an object
void clustUpdateObject(BASE_OBJECT* psObj);

// update all objects from a list belonging to a specific cluster
void clustUpdateCluster(ObjectList<STRUCTURE>& psList, int32_t cluster);

// remove an object from the cluster system
void clustRemoveObject(BASE_OBJECT* psObj);

// display the current clusters
void clustDisplay(void);

// tell the cluster system that an objects visibility has changed
void clustObjectSeen(BASE_OBJECT* psObj, BASE_OBJECT* psViewer);

// tell the cluster system that an object has been attacked
void clustObjectAttacked(BASE_OBJECT* psObj);

// get the cluster ID for an object
int32_t clustGetClusterID(BASE_OBJECT* psObj);

// get the actual cluster number from a cluster ID
int32_t clustGetClusterFromID(int32_t clusterID);

// find the center of a cluster
void clustGetCenter(BASE_OBJECT* psObj, int32_t* px, int32_t* py);

// initialise iterating a cluster
void clustInitIterate(int32_t clusterID);

// iterate a cluster
BASE_OBJECT* clustIterate(void);

// reset the visibility for all clusters for a particular player
void clustResetVisibility(int32_t player);
