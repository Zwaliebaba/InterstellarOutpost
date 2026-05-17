#include "pch.h"
#include "FPath.h"
#include "Map.h"
#include "RayCast.h"
#include "AStar.h"
#include <new>
#include <vector>

// open list storage methods :
// binary tree - 0
// ordered list - 1
// unordered list - 2
#define OPEN_LIST		2

int32_t firstHit, secondHit;
int32_t astarInner, astarOuter, astarRemove;

// The structure to store a node of the route
struct FP_NODE
{
  int16_t x, y;		// map coords
  int16_t dist, est;	// distance so far and estimate to end
  int16_t type;		// open or closed node

#if OPEN_LIST == 0
	struct FP_NODE *psLeft, *psRight;	// Open list pointer
#else
  struct FP_NODE* psOpen;
#endif
  struct FP_NODE* psRoute;	// Previous point in the route

  struct FP_NODE* psNext;
};

// types of node
#define NT_OPEN		1
#define NT_CLOSED	2

// List of open nodes
FP_NODE* psOpen;

// Size of closed hash table
//#define FPATH_TABLESIZE		20671
#define FPATH_TABLESIZE		4091

#if OPEN_LIST == 2
// Hash table for closed nodes
FP_NODE** apsNodes = nullptr;
#else
// Hash table for closed nodes
FP_NODE		**apsClosed;
// Hash table for open nodes
FP_NODE		**apsOpen;
#endif

// list of every allocated node, so they can all be released on reset
static std::vector<FP_NODE*> g_fpNodes;

/*#define NUM_DIR		4
// Convert a direction into an offset
// dir 0 => x = 0, y = -1
static POINT aDirOffset[NUM_DIR] =
{
	 0, 1,
	-1, 0,
	 0,-1,
	 1, 0,
};*/

#define NUM_DIR		8
// Convert a direction into an offset
// dir 0 => x = 0, y = -1
static POINT aDirOffset[NUM_DIR] = {0, 1, -1, 1, -1, 0, -1, -1, 0, -1, 1, -1, 1, 0, 1, 1,};

// reset the astar counters
void astarResetCounters(void)
{
  astarInner = 0;
  astarOuter = 0;
  astarRemove = 0;
}

void ClearAstarNodes(void)
{
  ASSERT(apsNodes);
  memset(apsNodes, 0, sizeof(FP_NODE*) * FPATH_TABLESIZE);
}

uint32_t GetApsNodesSize(void) { return (sizeof(FP_NODE*) * FPATH_TABLESIZE); }

// Initialize the findpath routine
bool astarInitialize(void)
{
  apsNodes = static_cast<FP_NODE**>(malloc(sizeof(FP_NODE *) * FPATH_TABLESIZE));
  if (!apsNodes)
    return false;
  ClearAstarNodes();

  return true;
}

// Shutdown the findpath routine
void fpathShutDown(void)
{
  for (FP_NODE* psNode : g_fpNodes)
    delete psNode;
  g_fpNodes.clear();
  free(apsNodes);
}

// calculate a hash table index
#define RAND_MULTI	25173
#define RAND_INC	13849
#define RAND_MOD	0xffff

/* next four used in HashPJW */
#define	BITS_IN_int		32
#define	THREE_QUARTERS	((UINT) ((BITS_IN_int * 3) / 4))
#define	ONE_EIGHTH		((UINT) (BITS_IN_int / 8))
#define	HIGH_BITS		( ~((UINT)(~0) >> ONE_EIGHTH ))

/*
 * HashString
 *
 * Adaptation of Peter Weinberger's (PJW) generic hashing algorithm listed
 * in Binstock+Rex, "Practical Algorithms" p 69.
 *
 * Accepts string and returns hashed integer.
 *
 * Hack to use coordinates instead of a string by John.
 */

int32_t fpathHashFunc(int32_t x, int32_t y)
{
  UINT iHashValue, i;
  CHAR* c;
  CHAR aBuff[8];

  memcpy(&aBuff[0], &x, 4);
  memcpy(&aBuff[4], &y, 4);
  c = aBuff;

  for (iHashValue = 0; c < &aBuff[8]; ++c)
    if (*c != 0)
    {
      iHashValue = (iHashValue << ONE_EIGHTH) + *c;

      if ((i = iHashValue & HIGH_BITS) != 0)
        iHashValue = (iHashValue ^ (i >> THREE_QUARTERS)) & ~HIGH_BITS;
    }

  iHashValue %= FPATH_TABLESIZE;

  return iHashValue;
}

// Add a node to the hash table
void fpathHashAdd(FP_NODE* apsTable[], FP_NODE* psNode)
{
  int32_t index;

  index = fpathHashFunc(psNode->x, psNode->y);

  psNode->psNext = apsTable[index];
  apsTable[index] = psNode;
}

// See if a node is in the hash table
FP_NODE* fpathHashPresent(FP_NODE* apsTable[], int32_t x, int32_t y)
{
  int32_t index;
  FP_NODE* psFound;

  index = fpathHashFunc(x, y);
  psFound = apsTable[index];
  while (psFound && !(psFound->x == x && psFound->y == y))
    psFound = psFound->psNext;

  return psFound;
}

/*	FP_NODE		*psPrev, *psFound;

	index = fpathHashFunc(x,y);

	return psFound;
}*/

// Remove a node from the hash table
FP_NODE* fpathHashRemove(FP_NODE* apsTable[], int32_t x, int32_t y)
{
  int32_t index;
  FP_NODE* psPrev,* psFound;

  index = fpathHashFunc(x, y);
  if (apsTable[index] && apsTable[index]->x == x && apsTable[index]->y == y)
  {
    psFound = apsTable[index];
    apsTable[index] = apsTable[index]->psNext;
  }
  else
  {
    psPrev = nullptr;
    for (psFound = apsTable[index]; psFound; psFound = psFound->psNext)
    {
      if (psFound->x == x && psFound->y == y)
        break;
      psPrev = psFound;
    }
    if (psFound)
      psPrev->psNext = psFound->psNext;
  }

  return psFound;
}

// Remove a node from the hash table
FP_NODE* fpathHashCondRemove(FP_NODE* apsTable[], int32_t x, int32_t y, int32_t dist)
{
  int32_t index;
  FP_NODE* psPrev,* psFound;

  index = fpathHashFunc(x, y);
  if (apsTable[index] && apsTable[index]->x == x && apsTable[index]->y == y)
  {
    psFound = apsTable[index];
    if (psFound->dist > dist)
      apsTable[index] = apsTable[index]->psNext;
    firstHit ++;
  }
  else
  {
    psPrev = nullptr;
    for (psFound = apsTable[index]; psFound; psFound = psFound->psNext)
    {
      if (psFound->x == x && psFound->y == y)
        break;
      psPrev = psFound;
    }
    if (psFound && psFound->dist > dist)
      psPrev->psNext = psFound->psNext;
    secondHit ++;
  }

  return psFound;
}

// Reset the hash tables
void fpathHashReset(void)
{
  for (int32_t i = 0; i < FPATH_TABLESIZE; i++)
    apsNodes[i] = nullptr;

  for (FP_NODE* psNode : g_fpNodes)
    delete psNode;
  g_fpNodes.clear();
}

// Compare two nodes
__inline int32_t fpathCompare(FP_NODE* psFirst, FP_NODE* psSecond)
{
  int32_t first, second;

  first = psFirst->dist + psFirst->est;
  second = psSecond->dist + psSecond->est;
  if (first < second)
    return -1;
  if (first > second)
    return 1;

  // equal totals, give preference to node closer to target
  if (psFirst->est < psSecond->est)
    return -1;
  if (psFirst->est > psSecond->est)
    return 1;

  // exactly equal
  return 0;
}

// make a 50/50 random choice
static uint16_t seed = 1234;

bool fpathRandChoice(void)
{
  uint32_t val;

  val = (seed * RAND_MULTI + RAND_INC) & RAND_MOD;
  seed = static_cast<uint16_t>(val);

  return val & 1;
}

// Add a node to the open list
void fpathOpenAdd(FP_NODE* psNode)
{
  psNode->psOpen = psOpen;
  psOpen = psNode;
}

// Get the nearest entry in the open list
FP_NODE* fpathOpenGet(void)
{
  FP_NODE* psNode,* psCurr,* psPrev,* psParent = nullptr;
  int32_t comp;

  if (psOpen == nullptr)
    return nullptr;

  // find the node with the lowest distance
  psPrev = nullptr;
  psNode = psOpen;
  for (psCurr = psOpen; psCurr; psCurr = psCurr->psOpen)
  {
    comp = fpathCompare(psCurr, psNode);
    if (comp < 0 || (comp == 0 && fpathRandChoice()))
    {
      psParent = psPrev;
      psNode = psCurr;
    }
    psPrev = psCurr;
  }

  // remove the node from the list
  if (psNode == psOpen)
    // node is at head of list
    psOpen = psOpen->psOpen;
  else
    psParent->psOpen = psNode->psOpen;

  return psNode;
}

// Remove a node from the open list
void fpathOpenRemove(FP_NODE* psNode)
{
  FP_NODE* psCurr,* psPrev;

  if (psOpen == nullptr)
  {
    Fatal("fpathOpenRemove: NULL list");
    return;
  }
  if (psNode == psOpen)
  // Remove from start
    psOpen = psOpen->psOpen;
  else
  {
    // remove from the middle
    psPrev = nullptr;
    for (psCurr = psOpen; psCurr && psCurr != psNode; psCurr = psCurr->psOpen)
      psPrev = psCurr;
    if (psCurr)
      psPrev->psOpen = psCurr->psOpen;
    else { Fatal("fpathOpenRemove: failed to find node"); }
  }
}

// estimate the distance to the target point
int32_t fpathEstimate(int32_t x, int32_t y, int32_t fx, int32_t fy)
{
  int32_t xdiff, ydiff;

  xdiff = x > fx ? x - fx : fx - x;
  ydiff = y > fy ? y - fy : fy - y;

  xdiff = xdiff * 10;
  ydiff = ydiff * 10;

  return xdiff > ydiff ? xdiff + ydiff / 2 : xdiff / 2 + ydiff;
}

// Generate a new node
FP_NODE* fpathNewNode(int32_t x, int32_t y, int32_t dist, FP_NODE* psRoute)
{
  FP_NODE* psNode;

  psNode = new(std::nothrow) FP_NODE();
  if (!psNode)
    return nullptr;
  g_fpNodes.push_back(psNode);

  psNode->x = static_cast<int16_t>(x);
  psNode->y = static_cast<int16_t>(y);
  psNode->dist = static_cast<int16_t>(dist);
  psNode->psRoute = psRoute;
  psNode->type = NT_OPEN;

#ifdef TEST_BED
  //	mapTile(x,y)->tileInfoBits |= HUG;
#endif

  return psNode;
}

// Compare a location with those in the hash table and return a new one
// if necessary
/*FP_NODE *fpathHashCompare(SDWORD x, SDWORD y, SDWORD dist)
{
	FP_NODE	*psNew, *psPrev, *psFound;
	SDWORD	index;

	index = fpathHashFunc(x,y);
	if (apsClosed[index] &&
		apsClosed[index]->x == x && apsClosed[index]->y == y)
	{
		psFound = apsClosed[index];
		apsClosed[index] = apsClosed[index]->psNext;
	}
	else
	{
		psPrev = NULL;
		for(psFound = apsClosed[index]; psFound; psFound = psFound->psNext)
		{
			if (psFound->x == x && psFound->y == y)
			{
				break;
			}
			psPrev = psFound;
		}
		if (psFound)
		{
			psPrev->psNext = psFound->psNext;
		}
	}

	return psNew;
}*/

// Variables for the callback
static int32_t finalX, finalY, vectorX, vectorY;
static bool obstruction;

// The visibility ray callback
bool fpathVisCallback(int32_t x, int32_t y, int32_t dist)
{
  int32_t vx, vy;

  dist = dist;

  // See if this point is past the final point (dot product)
  vx = x - finalX;
  vy = y - finalY;
  if (vx * vectorX + vy * vectorY <= 0)
    return false;

  if (fpathBlockingTile(x >> TILE_SHIFT, y >> TILE_SHIFT))
  {
    // found an obstruction
    obstruction = true;
    return false;
  }

  return true;
}

// Check los between two tiles
bool fpathTileLOS(int32_t x1, int32_t y1, int32_t x2, int32_t y2)
{
  // convert to world coords
  x1 = (x1 << TILE_SHIFT) + TILE_UNITS / 2;
  y1 = (y1 << TILE_SHIFT) + TILE_UNITS / 2;
  x2 = (x2 << TILE_SHIFT) + TILE_UNITS / 2;
  y2 = (y2 << TILE_SHIFT) + TILE_UNITS / 2;

  // Initialize the callback variables
  finalX = x2;
  finalY = y2;
  vectorX = x1 - x2;
  vectorY = y1 - y2;
  obstruction = false;

  rayCast(x1, y1, rayPointsToAngle(x1, y1, x2, y2), RAY_MAXLEN, fpathVisCallback);

  return !obstruction;
}

// Optimise the route
void fpathOptimise(FP_NODE* psRoute)
{
  FP_NODE* psCurr,* psSearch,* psTest;
  bool los;

  ASSERT_TEXT(psRoute != NULL, "fpathOptimise: NULL route pointer");

  psCurr = psRoute;
  do
  {
    // work down the route looking for a failed LOS
    los = true;
    psSearch = psCurr->psRoute;
    while (psSearch)
    {
      psTest = psSearch->psRoute;
      if (psTest)
        los = fpathTileLOS(psCurr->x, psCurr->y, psTest->x, psTest->y);
      if (!los)
        break;
      psSearch = psTest;
    }

    // store the previous successful point
    psCurr->psRoute = psSearch;
    psCurr = psSearch;
  }
  while (psCurr);
}

// A* findpath
int32_t fpathAStarRoute(int32_t routeMode, ASTAR_ROUTE* psRoutePoints, int32_t sx, int32_t sy, int32_t fx, int32_t fy)
{
  FP_NODE* psFound,* psCurr,* psNew,* psParent,* psNext;
  static FP_NODE* psNearest,* psRoute;
  int32_t tileSX, tileSY, tileFX, tileFY;
  int32_t dir, x, y, currDist;
  int32_t index;
  int32_t retval;

#ifdef DEBUG_GROUP2
	int32_t		count, maxuse, hashUse, hashLists;
#endif

  tileSX = sx >> TILE_SHIFT;
  tileSY = sy >> TILE_SHIFT;
  tileFX = fx >> TILE_SHIFT;
  tileFY = fy >> TILE_SHIFT;

  if (routeMode == ASR_NEWROUTE)
  {
    fpathHashReset();

    // Add the start point to the open list
    psCurr = fpathNewNode(tileSX, tileSY, 0, nullptr);
    if (!psCurr)
      goto exit_error;
    psCurr->est = static_cast<int16_t>(fpathEstimate(psCurr->x, psCurr->y, tileFX, tileFY));
    psOpen = nullptr;
    fpathOpenAdd(psCurr);
    fpathHashAdd(apsNodes, psCurr);
    psRoute = nullptr;
    psNearest = nullptr;
  }

  // search for a route
  while (psOpen != nullptr)
  {
    if (astarInner > FPATH_LOOP_LIMIT)
      return ASR_PARTIAL;

    psCurr = fpathOpenGet();
    DBP0(("\nStart          : %3d,%3d (%d,%d) = %d\n", psCurr->x,psCurr->y, psCurr->dist, psCurr->est, psCurr->dist + psCurr->est));

    if (psCurr->x == tileFX && psCurr->y == tileFY)
    {
      // reached the target
      psRoute = psCurr;
      break;
    }

    // note the nearest node to the target so far
    if (psNearest == nullptr || psCurr->est < psNearest->est)
      psNearest = psCurr;

    astarOuter += 1;

    for (dir = 0; dir < NUM_DIR; dir += 1)
    {
      if (dir % 2 == 0)
        currDist = psCurr->dist + 10;
      else
        currDist = psCurr->dist + 14;

      // Try a new location
      x = psCurr->x + aDirOffset[dir].x;
      y = psCurr->y + aDirOffset[dir].y;

      // See if the node has already been visited
      psFound = fpathHashPresent(apsNodes, x, y);
      if (psFound && psFound->dist <= currDist)
      {
        // already visited node by a shorter route
        DBP0(("blocked (%d)     : %3d, %3d dist %d\n", psFound->type, x,y, currDist));
        continue;
      }

      // If the tile hasn't been visited see if it is a blocking tile
      if (!psFound && fpathBlockingTile(x, y))
      {
        // tile is blocked, skip it
        DBP0(("blocked          : %3d, %3d\n", x,y));
        continue;
      }

      astarInner += 1;

      // Now insert the point into the appropriate list
      if (!psFound)
      {
        // Not in open or closed lists - add to the open list
        psNew = fpathNewNode(x, y, currDist, psCurr);
        if (psNew)
        {
          psNew->est = static_cast<int16_t>(fpathEstimate(x, y, tileFX, tileFY));
          fpathOpenAdd(psNew);
          fpathHashAdd(apsNodes, psNew);
          DBP0(("new              : %3d, %3d (%d,%d) = %d\n", x,y, currDist, psNew->est, currDist + psNew->est));
        }
      }
      else if (psFound->type == NT_OPEN)
      {
        astarRemove += 1;

        // already in the open list but this is shorter
        psFound->dist = static_cast<int16_t>(currDist);
        psFound->psRoute = psCurr;
        DBP0(("replace open     : %3d, %3d dist %d\n", x,y, currDist, psFound->est, currDist + psFound->est));
      }
      else if (psFound->type == NT_CLOSED)
      {
        // already in the closed list but this is shorter
        psFound->type = NT_OPEN;
        psFound->dist = static_cast<int16_t>(currDist);
        psFound->psRoute = psCurr;
        fpathOpenAdd(psFound);
        DBP0(("replace closed   : %3d, %3d dist %d\n", x,y, currDist, psFound->est, currDist + psFound->est));
      }
      else
        ASSERT_TEXT(false,"fpathAStarRoute: the open and closed lists are f***ed");
    }

    psCurr->type = NT_CLOSED;
    DBP0(("HashAdd - closed : %3d,%3d (%d,%d) = %d\n", psCurr->x,psCurr->y, psCurr->dist, psCurr->est, psCurr->dist+psCurr->est));
  }

  retval = ASR_OK;

  // return the nearest route if no actual route was found
  if (!psRoute && psNearest)
  //		!((psNearest->x == tileSX) && (psNearest->y == tileSY)))
  {
    psRoute = psNearest;
    fx = (psNearest->x << TILE_SHIFT) + TILE_UNITS / 2;
    fy = (psNearest->y << TILE_SHIFT) + TILE_UNITS / 2;
    retval = ASR_NEAREST;
  }

  // optimise the route if one was found
  if (psRoute)
  {
    fpathOptimise(psRoute);

    // get the route in the correct order
    //	If as I suspect this is to reverse the list, then it's my suspicion that
    //	we could route from destination to source as opposed to source to
    //	destination. We could then save the reversal. to risky to try now...Alex M
    psParent = nullptr;
    for (psCurr = psRoute; psCurr; psCurr = psNext)
    {
      psNext = psCurr->psRoute;
      psCurr->psRoute = psParent;
      psParent = psCurr;
    }
    psRoute = psParent;

    psCurr = psRoute;
    index = psRoutePoints->numPoints;
    while (psCurr && (index < ASTAR_MAXROUTE))
    {
      psRoutePoints->asPos[index].x = psCurr->x;
      psRoutePoints->asPos[index].y = psCurr->y;
      index += 1;
      psCurr = psCurr->psRoute;
    }
    psRoutePoints->numPoints = index;
    psRoutePoints->finalX = psRoutePoints->asPos[index - 1].x;
    psRoutePoints->finalY = psRoutePoints->asPos[index - 1].y;
  }
  else
    retval = ASR_FAILED;

#ifdef DEBUG_GROUP2
	maxuse = 0;
	hashUse = 0;
	hashLists = 0;
	for(index=0; index<FPATH_TABLESIZE; index++)
	{
		count = 0;
		if (apsNodes[index])
		{
			hashLists += 1;
		}
		for(psCurr=apsNodes[index]; psCurr; psCurr=psCurr->psNext)
		{
			count += 1;
		}
		hashUse += count;
		if (count > maxuse)
		{
			maxuse = count;
		}
	}
	DBP2(("nodesMax: %d\nnodesUse: %d\nnodesLists %d\nheapMax: %d\n",
		maxuse, hashUse, hashLists, psFPNodeHeap->maxUsage));
#endif

  fpathHashReset();
  //	fpathOpenReset();

  return retval;

exit_error: fpathHashReset();
  //	fpathOpenReset();
  return ASR_FAILED;
}
