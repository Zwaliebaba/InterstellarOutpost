#include "pch.h"
#include <vector>
#include "Cluster.h"
#include "Console.h"
#include "Gtime.h"
#include "HCI.h"
#include "Map.h"
#include "Objects.h"
#include "Script.h"
#include "ScriptCB.h"
#include "ScriptTabs.h"

// distance between units for them to be in the same cluster
#define CLUSTER_DIST	(TILE_UNITS*8)

// cluster information flags
#define CLUSTER_PLAYER_MASK		0x07
#define CLUSTER_DROID			0x08
#define CLUSTER_STRUCTURE		0x10

// Indirect the cluster ID to an actual cluster number
uint8_t aClusterMap[CLUSTER_MAX];

// flag to note when a cluster needs the cluster empty callback
uint8_t aClusterEmpty[CLUSTER_MAX];

// number of droids in a cluster
uint16_t aClusterUsage[CLUSTER_MAX];

// whether a cluster can be seen by a player
uint8_t aClusterVisibility[CLUSTER_MAX];

// when a cluster was last attacked
uint32_t aClusterAttacked[CLUSTER_MAX];

// information about the cluster
uint8_t aClusterInfo[CLUSTER_MAX];

// initialise the cluster system
void clustInitialize(void)
{
  int32_t player;

  ASSERT_TEXT(CLUSTER_MAX <= UINT8_MAX, "clustInitialse: invalid CLUSTER_MAX, this is a BUILD error");

  memset(aClusterMap, 0, sizeof(uint8_t) * CLUSTER_MAX);
  memset(aClusterEmpty, 0, sizeof(uint8_t) * CLUSTER_MAX);
  memset(aClusterUsage, 0, sizeof(uint16_t) * CLUSTER_MAX);
  memset(aClusterVisibility, 0, sizeof(uint8_t) * CLUSTER_MAX);
  memset(aClusterAttacked, 0, sizeof(uint32_t) * CLUSTER_MAX);
  memset(aClusterInfo, 0, sizeof(uint8_t) * CLUSTER_MAX);

  for (player = 0; player < MAX_PLAYERS; player++)
  {
    for (DROID* psDroid : apsDroidLists[player])
      psDroid->cluster = 0;

    for (STRUCTURE* psStruct : apsStructLists[player])
      psStruct->cluster = 0;

    for (STRUCTURE* psStruct : apsStructLists[player])
      if (psStruct->cluster == 0)
        clustUpdateObject((BASE_OBJECT*)psStruct);
  }
}

// check the cluster usage
void clustValidateUsage()
{
  int32_t cluster, player, droidUsage, structUsage;
  int32_t found;

  for (cluster = 1; cluster < CLUSTER_MAX; cluster++)
  {
    found = MAX_PLAYERS;
    for (player = 0; player < MAX_PLAYERS; player++)
    {
      droidUsage = 0;
      structUsage = 0;
      for (DROID* psDroid : apsDroidLists[player])
        if (psDroid->cluster == cluster)
        {
          ASSERT_TEXT( (found == MAX_PLAYERS) || (droidUsage != 0), "clustValidateUsage: cluster has mixed players");

          found = player;
          droidUsage += 1;
        }
      for (STRUCTURE* psStruct : apsStructLists[player])
        if (psStruct->cluster == cluster)
        {
          ASSERT_TEXT( (found == MAX_PLAYERS) || (structUsage != 0), "clustValidateUsage: cluster has mixed players");

          found = player;
          structUsage += 1;
        }

      if (found == player)
      {
        ASSERT_TEXT( (droidUsage == 0) || (structUsage == 0), "clustValidateUsage: cluster contains both droids and structs");

        ASSERT_TEXT( aClusterUsage[cluster] == droidUsage + structUsage, "clustValidateUsage: invalid cluster usage");
      }
    }
  }
}

// update routine for the cluster system
void clusterUpdate(void)
{
  int32_t i;

  for (i = 1; i < CLUSTER_MAX; i++)
    if (aClusterEmpty[i])
    {
      scrCBEmptyClusterID = i;
      eventFireCallbackTrigger(static_cast<TRIGGER_TYPE>(CALL_CLUSTER_EMPTY));
      aClusterEmpty[i] = false;
    }
}

// update all objects from a list belonging to a specific cluster
void clustUpdateCluster(ObjectList<STRUCTURE>& psList, int32_t cluster)
{
  if (cluster == 0)
    return;

  for (STRUCTURE* psCurr : psList)
    if (psCurr->cluster == cluster)
      clustUpdateObject((BASE_OBJECT*)psCurr);
}

// remove an object from the cluster system
void clustRemoveObject(BASE_OBJECT* psObj)
{
  int32_t i;

  ASSERT_TEXT(psObj->cluster < CLUSTER_MAX, "clustRemoveObject: invalid cluster number");

  // update the usage counter
  if (psObj->cluster != 0)
  {
    ASSERT_TEXT(aClusterUsage[psObj->cluster] > 0, "clustRemoveObject: usage array out of sync");
    aClusterUsage[psObj->cluster] -= 1;

    if (aClusterUsage[psObj->cluster] == 0)
    {
      // cluster is empty - make sure the cluster map gets emptied
      for (i = 0; i < CLUSTER_MAX; i++)
        if (aClusterMap[i] == psObj->cluster)
        {
          aClusterMap[i] = 0;
          if (i != 0)
          {
            DBP0(("Cluster %d empty: ", i));
            DBP0(("%s ", (psObj->type == OBJ_DROID) ? "Unit" : ((psObj->type == OBJ_STRUCTURE) ? "Struct" : "Feat") ));
            DBP0(("id %d player %d\n", psObj->id, psObj->player));
            aClusterEmpty[i] = true;
          }
        }

      // reset the cluster visibility and attacked
      aClusterVisibility[psObj->cluster] = 0;
      aClusterAttacked[psObj->cluster] = 0;
      aClusterInfo[psObj->cluster] = 0;
    }
  }

  psObj->cluster = 0;
}

// tell a droid to join a cluster
void _clustAddDroid(DROID* psDroid, int32_t cluster)
{
  DROID* psCurr;
  int32_t xdiff, ydiff;
  int32_t player;

  clustRemoveObject((BASE_OBJECT*)psDroid);

  aClusterUsage[cluster] += 1;
  psDroid->cluster = static_cast<uint8_t>(cluster);
  for (player = 0; player < MAX_PLAYERS; player++)
    if (psDroid->visible[player])
      aClusterVisibility[cluster] |= (1 << player);

  for (DROID* psCurr : apsDroidLists[psDroid->player])
  {
    if (psCurr->cluster == static_cast<uint8_t>(cluster))
      continue;

    xdiff = static_cast<int32_t>(psDroid->x) - static_cast<int32_t>(psCurr->x);
    ydiff = static_cast<int32_t>(psDroid->y) - static_cast<int32_t>(psCurr->y);
    if (xdiff * xdiff + ydiff * ydiff < CLUSTER_DIST * CLUSTER_DIST)
      _clustAddDroid(psCurr, cluster);
  }
}

void clustAddDroid(DROID* psDroid, int32_t cluster)
{
  _clustAddDroid(psDroid, cluster);
}

// tell the cluster system about a new droid
void clustNewDroid(DROID* psDroid)
{
  int32_t xdiff, ydiff;

  psDroid->cluster = 0;
  for (DROID* psCurr : apsDroidLists[psDroid->player])
    if (psCurr->cluster != 0)
    {
      xdiff = static_cast<int32_t>(psDroid->x) - static_cast<int32_t>(psCurr->x);
      ydiff = static_cast<int32_t>(psDroid->y) - static_cast<int32_t>(psCurr->y);
      if (xdiff * xdiff + ydiff * ydiff < CLUSTER_DIST * CLUSTER_DIST)
      {
        clustAddDroid(psDroid, psCurr->cluster);
        return;
      }
    }
}

// tell a structure to join a cluster
void _clustAddStruct(STRUCTURE* psStruct, int32_t cluster)
{
  int32_t xdiff, ydiff;
  int32_t player;

  clustRemoveObject((BASE_OBJECT*)psStruct);

  aClusterUsage[cluster] += 1;
  psStruct->cluster = static_cast<uint8_t>(cluster);
  for (player = 0; player < MAX_PLAYERS; player++)
    if (psStruct->visible[player])
      aClusterVisibility[cluster] |= (1 << player);

  for (STRUCTURE* psCurr : apsStructLists[psStruct->player])
  {
    if (psCurr->cluster == static_cast<uint8_t>(cluster))
      continue;

    xdiff = static_cast<int32_t>(psStruct->x) - static_cast<int32_t>(psCurr->x);
    ydiff = static_cast<int32_t>(psStruct->y) - static_cast<int32_t>(psCurr->y);
    if (xdiff * xdiff + ydiff * ydiff < CLUSTER_DIST * CLUSTER_DIST)
      _clustAddStruct(psCurr, cluster);
  }
}

void clustAddStruct(STRUCTURE* psStruct, int32_t cluster)
{
  _clustAddStruct(psStruct, cluster);
}

// tell the cluster system about a new structure
void clustNewStruct(STRUCTURE* psStruct)
{
  int32_t xdiff, ydiff;

  psStruct->cluster = 0;
  for (STRUCTURE* psCurr : apsStructLists[psStruct->player])
    if (psCurr->cluster != 0)
    {
      xdiff = static_cast<int32_t>(psStruct->x) - static_cast<int32_t>(psCurr->x);
      ydiff = static_cast<int32_t>(psStruct->y) - static_cast<int32_t>(psCurr->y);
      if (xdiff * xdiff + ydiff * ydiff < CLUSTER_DIST * CLUSTER_DIST)
      {
        psStruct->cluster = psCurr->cluster;
        aClusterUsage[psCurr->cluster] += 1;
        break;
      }
    }

  clustUpdateObject((BASE_OBJECT*)psStruct);
}

// find an unused cluster number for a droid
int32_t clustFindUnused(void)
{
  int32_t cluster;

  for (cluster = 1; cluster < CLUSTER_MAX; cluster ++)
    if (aClusterUsage[cluster] == 0)
      return cluster;

  // no unused cluster return the default
  return 0;
}

// display the current clusters
void clustDisplay(void)
{
  int32_t cluster, map, player;
  char aBuff[255];
  bool found;
  int32_t numUsed;

  numUsed = 0;
  for (map = 0; map < CLUSTER_MAX; map++)
    if (aClusterMap[map] != 0)
      numUsed += 1;

  CONPRINTF(ConsoleString, (ConsoleString, "Current clusters (%d):\n", numUsed));
  for (map = 0; map < CLUSTER_MAX; map++)
  {
    cluster = aClusterMap[map];
    if (cluster != 0)
    {
      found = false;
      for (player = 0; player < MAX_PLAYERS; player++)
      {
        //				if (player == (SDWORD)selectedPlayer)
        //				{
        //					continue;
        //				}

        for (DROID* psDroid : apsDroidLists[player])
          if ((psDroid->cluster == cluster) &&
            //						(psDroid->visible[selectedPlayer]))
            (psDroid->player == selectedPlayer))
          {
            if (!found)
            {
              // found a cluster print it out
              sprintf(aBuff, "Unit cluster %d (%d), ", map, cluster);
              sprintf(aBuff + strlen(aBuff), "player %d:", psDroid->player);
              found = true;
            }

            if (strlen(aBuff) < 250)
              sprintf(aBuff + strlen(aBuff), " %d", psDroid->id);
          }
        for (STRUCTURE* psStruct : apsStructLists[player])
          if ((psStruct->cluster == cluster) &&
            //						(psStruct->visible[selectedPlayer]))
            (psStruct->player == selectedPlayer))
          {
            if (!found)
            {
              // found a cluster print it out
              sprintf(aBuff, "struct cluster %d (%d), ", map, cluster);
              sprintf(aBuff + strlen(aBuff), "player %d:", psStruct->player);
              found = true;
            }

            if (strlen(aBuff) < 250)
              sprintf(aBuff + strlen(aBuff), " %d", psStruct->id);
          }
      }

      if (found) { CONPRINTF(ConsoleString, (ConsoleString, "%s", aBuff)); }
    }
  }
}

// update the cluster information for an object
void clustUpdateObject(BASE_OBJECT* psObj)
{
  int32_t newCluster, oldCluster, i;
  bool found;
  int32_t player;

  newCluster = clustFindUnused();
  oldCluster = psObj->cluster;

  // update the cluster map
  found = false;
  if (oldCluster != 0)
    for (i = 0; i < CLUSTER_MAX; i++)
    {
      ASSERT_TEXT( (aClusterMap[i] == 0) || (aClusterUsage[ aClusterMap[i] ] != 0), "clustUpdateObject: cluster map out of sync" );

      if (aClusterMap[i] == oldCluster)
      {
        // found the old cluster - change it to the new one
        aClusterMap[i] = static_cast<uint8_t>(newCluster);
        aClusterAttacked[newCluster] = aClusterAttacked[oldCluster];
        //				aClusterVisibility[newCluster] = aClusterVisibility[oldCluster];
        aClusterVisibility[newCluster] = 0;
        for (player = 0; player < MAX_PLAYERS; player++)
          if (psObj->visible[player])
            aClusterVisibility[newCluster] |= 1 << player;
        found = true;
        break;
      }
    }

  if (!found)
    // there is no current cluster map - create a new one
    for (i = 1; i < CLUSTER_MAX; i++)
      if (aClusterMap[i] == 0)
      {
        // found a free cluster
        aClusterMap[i] = static_cast<uint8_t>(newCluster);
        break;
      }

  // store the information about this cluster
  aClusterInfo[newCluster] = static_cast<uint8_t>(psObj->player & CLUSTER_PLAYER_MASK);
  switch (psObj->type)
  {
    case OBJ_DROID:
      aClusterInfo[newCluster] |= CLUSTER_DROID;
      break;
    case OBJ_STRUCTURE:
      aClusterInfo[newCluster] |= CLUSTER_STRUCTURE;
      break;
    default: ASSERT_TEXT(false,"clustUpdateObject: invalid object type");
      break;
  }

  switch (psObj->type)
  {
    case OBJ_DROID:
      clustAddDroid((DROID*)psObj, newCluster);
      break;
    case OBJ_STRUCTURE:
      clustAddStruct((STRUCTURE*)psObj, newCluster);
      break;
    default: Fatal("clustUpdateObject: invalid object type");
      break;
  }
}

// get the cluster ID for a droid
int32_t clustGetClusterID(BASE_OBJECT* psObj)
{
  int32_t cluster;

  if (psObj->cluster == 0)
    return 0;

  for (cluster = 0; cluster < CLUSTER_MAX; cluster ++)
    if (aClusterMap[cluster] == psObj->cluster)
      return cluster;

  return 0;
}

// get the actual cluster number from a cluster ID
int32_t clustGetClusterFromID(int32_t clusterID)
{
  ASSERT_TEXT((clusterID >= 0) && (clusterID < CLUSTER_MAX), "clustGetClusterFromID: invalid cluster ID");

  return aClusterMap[clusterID];
}

// variables for the cluster iteration
static int32_t iterateClusterID;
static std::vector<BASE_OBJECT*> psIterateList;
static size_t psIterateIndex;

// initialise iterating a cluster
void clustInitIterate(int32_t clusterID)
{
  int32_t player, cluster;

  iterateClusterID = clusterID;
  cluster = aClusterMap[clusterID];
  player = aClusterInfo[cluster] & CLUSTER_PLAYER_MASK;

  psIterateList.clear();
  if (aClusterInfo[cluster] & CLUSTER_DROID)
  {
    for (DROID* psObj : apsDroidLists[player])
      psIterateList.push_back((BASE_OBJECT*)psObj);
  }
  else // if (aClusterInfo[cluster] & CLUSTER_STRUCTURE)
  {
    for (STRUCTURE* psObj : apsStructLists[player])
      psIterateList.push_back((BASE_OBJECT*)psObj);
  }

  psIterateIndex = 0;
}

// iterate a cluster
BASE_OBJECT* clustIterate(void)
{
  int32_t cluster;

  cluster = aClusterMap[iterateClusterID];

  for (; psIterateIndex < psIterateList.size(); psIterateIndex++)
    if (psIterateList[psIterateIndex]->cluster == cluster)
      return psIterateList[psIterateIndex++];

  return nullptr;
}

// find the center of a cluster
void clustGetCenter(BASE_OBJECT* psObj, int32_t* px, int32_t* py)
{
  std::vector<BASE_OBJECT*> psList;
  int32_t averagex, averagey, num;

  switch (psObj->type)
  {
    case OBJ_DROID:
      for (DROID* psItem : apsDroidLists[psObj->player])
        psList.push_back((BASE_OBJECT*)psItem);
      break;
    case OBJ_STRUCTURE:
      for (STRUCTURE* psItem : apsStructLists[psObj->player])
        psList.push_back((BASE_OBJECT*)psItem);
      break;
    default: ASSERT_TEXT(false,"clustGetCenter: invalid object type");
      break;
  }

  averagex = 0;
  averagey = 0;
  num = 0;
  for (BASE_OBJECT* psCurr : psList)
    if (psCurr->cluster == psObj->cluster)
    {
      averagex += static_cast<int32_t>(psCurr->x);
      averagey += static_cast<int32_t>(psCurr->y);
      num += 1;
    }

  if (num > 0)
  {
    *px = averagex / num;
    *py = averagey / num;
  }
  else
  {
    *px = static_cast<int32_t>(psObj->x);
    *py = static_cast<int32_t>(psObj->y);
  }
}

// tell the cluster system that an objects visibility has changed
void clustObjectSeen(BASE_OBJECT* psObj, BASE_OBJECT* psViewer)
{
  int32_t player;

  for (player = 0; player < MAX_PLAYERS; player++)
    if ((player != static_cast<int32_t>(psObj->player)) && psObj->visible[player] && !(aClusterVisibility[psObj->cluster] & (1 << player)))
    {
      aClusterVisibility[psObj->cluster] |= 1 << player;

      psScrCBObjSeen = psObj;
      psScrCBObjViewer = psViewer;
      eventFireCallbackTrigger(static_cast<TRIGGER_TYPE>(CALL_OBJ_SEEN));

      switch (psObj->type)
      {
        case OBJ_DROID:
          eventFireCallbackTrigger(static_cast<TRIGGER_TYPE>(CALL_DROID_SEEN));
          break;
        case OBJ_STRUCTURE:
          eventFireCallbackTrigger(static_cast<TRIGGER_TYPE>(CALL_STRUCT_SEEN));
          break;
        case OBJ_FEATURE:
          eventFireCallbackTrigger(static_cast<TRIGGER_TYPE>(CALL_FEATURE_SEEN));
          break;
        default: Fatal("clustObjectSeen: invalid object type");
          break;
      }

      psScrCBObjSeen = nullptr;
      psScrCBObjViewer = nullptr;
    }
}

// tell the cluster system that an object has been attacked
void clustObjectAttacked(BASE_OBJECT* psObj)
{
  if ((aClusterAttacked[psObj->cluster] + ATTACK_CB_PAUSE) < gameTime)
  {
    psScrCBTarget = psObj;
    eventFireCallbackTrigger(static_cast<TRIGGER_TYPE>(CALL_ATTACKED));

    switch (psObj->type)
    {
      case OBJ_DROID:
        psLastDroidHit = (DROID*)psObj;
        eventFireCallbackTrigger(static_cast<TRIGGER_TYPE>(CALL_DROID_ATTACKED));
        psLastDroidHit = nullptr;
        break;
      case OBJ_STRUCTURE:
        psLastStructHit = (STRUCTURE*)psObj;
        eventFireCallbackTrigger(static_cast<TRIGGER_TYPE>(CALL_STRUCT_ATTACKED));
        psLastStructHit = nullptr;
        break;
      default: Fatal("clustObjectAttacked: invalid object type");
        break;
    }

    aClusterAttacked[psObj->cluster] = gameTime;
  }
}

// reset the visibility for all clusters for a particular player
void clustResetVisibility(int32_t player)
{
  int32_t i;

  for (i = 0; i < CLUSTER_MAX; i++)
    aClusterVisibility[i] &= ~(1 << player);
}
