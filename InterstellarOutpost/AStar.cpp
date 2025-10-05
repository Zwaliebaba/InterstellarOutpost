#include "pch.h"
#include "FPath.h"
#include "Map.h"
#include "RayCast.h"
#include "AStar.h"

// open list storage methods :
// binary tree - 0
// ordered list - 1
// unordered list - 2
#define OPEN_LIST		2

SDWORD firstHit, secondHit;
SDWORD astarInner, astarOuter, astarRemove;

// The structure to store a node of the route
using FP_NODE = struct _fp_node
{
  SWORD x, y;		// map coords
  SWORD dist, est;	// distance so far and estimate to end
  SWORD type;		// open or closed node

#if OPEN_LIST == 0
	struct _fp_node *psLeft, *psRight;	// Open list pointer
#else
  struct _fp_node* psOpen;
#endif
  struct _fp_node* psRoute;	// Previous point in the route

  struct _fp_node* psNext;
};

// types of node
#define NT_OPEN		1
#define NT_CLOSED	2

// List of open nodes
FP_NODE* psOpen;

// Size of closed hash table
#ifdef _WIN32
//#define FPATH_TABLESIZE		20671
#define FPATH_TABLESIZE		4091
#else
#define FPATH_TABLESIZE		4091
#endif

#if OPEN_LIST == 2
// Hash table for closed nodes
FP_NODE** apsNodes = nullptr;
#else
// Hash table for closed nodes
FP_NODE		**apsClosed;
// Hash table for open nodes
FP_NODE		**apsOpen;
#endif

// object heap to store nodes
OBJ_HEAP* psFPNodeHeap;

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

UDWORD GetApsNodesSize(void) { return (sizeof(FP_NODE*) * FPATH_TABLESIZE); }

// Initialize the findpath routine
BOOL astarInitialize(void)
{
  // Create the node heap
  if (!HEAP_CREATE(&psFPNodeHeap, sizeof(FP_NODE), FPATH_NODEINIT, FPATH_NODEEXT))
    return FALSE;

  apsNodes = static_cast<FP_NODE**>(MALLOC(sizeof(FP_NODE *) * FPATH_TABLESIZE));
  if (!apsNodes)
    return FALSE;
  ClearAstarNodes();

  return TRUE;
}

// Shutdown the findpath routine
void fpathShutDown(void)
{
  HEAP_DESTROY(psFPNodeHeap);
  FREE(apsNodes);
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

SDWORD fpathHashFunc(SDWORD x, SDWORD y)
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
  SDWORD index;

  index = fpathHashFunc(psNode->x, psNode->y);

  psNode->psNext = apsTable[index];
  apsTable[index] = psNode;
}

// See if a node is in the hash table
FP_NODE* fpathHashPresent(FP_NODE* apsTable[], SDWORD x, SDWORD y)
{
  SDWORD index;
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
FP_NODE* fpathHashRemove(FP_NODE* apsTable[], SDWORD x, SDWORD y)
{
  SDWORD index;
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
FP_NODE* fpathHashCondRemove(FP_NODE* apsTable[], SDWORD x, SDWORD y, SDWORD dist)
{
  SDWORD index;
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
  SDWORD i;
  FP_NODE* psNext;

  for (i = 0; i < FPATH_TABLESIZE; i++)
  {
    while (apsNodes[i])
    {
      psNext = apsNodes[i]->psNext;
      HEAP_FREE(psFPNodeHeap, apsNodes[i]);
      apsNodes[i] = psNext;
    }
  }

  HEAP_RESET(psFPNodeHeap);
}

// Compare two nodes
__inline SDWORD fpathCompare(FP_NODE* psFirst, FP_NODE* psSecond)
{
  SDWORD first, second;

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
static UWORD seed = 1234;

BOOL fpathRandChoice(void)
{
  UDWORD val;

  val = (seed * RAND_MULTI + RAND_INC) & RAND_MOD;
  seed = static_cast<UWORD>(val);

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
  SDWORD comp;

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
SDWORD fpathEstimate(SDWORD x, SDWORD y, SDWORD fx, SDWORD fy)
{
  SDWORD xdiff, ydiff;

  xdiff = x > fx ? x - fx : fx - x;
  ydiff = y > fy ? y - fy : fy - y;

  xdiff = xdiff * 10;
  ydiff = ydiff * 10;

  return xdiff > ydiff ? xdiff + ydiff / 2 : xdiff / 2 + ydiff;
}

// Generate a new node
FP_NODE* fpathNewNode(SDWORD x, SDWORD y, SDWORD dist, FP_NODE* psRoute)
{
  FP_NODE* psNode;

  if (!HEAP_ALLOC(psFPNodeHeap, &psNode))
    return nullptr;

  psNode->x = static_cast<SWORD>(x);
  psNode->y = static_cast<SWORD>(y);
  psNode->dist = static_cast<SWORD>(dist);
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
static SDWORD finalX, finalY, vectorX, vectorY;
static BOOL obstruction;

// The visibility ray callback
BOOL fpathVisCallback(SDWORD x, SDWORD y, SDWORD dist)
{
  SDWORD vx, vy;

  dist = dist;

  // See if this point is past the final point (dot product)
  vx = x - finalX;
  vy = y - finalY;
  if (vx * vectorX + vy * vectorY <= 0)
    return FALSE;

  if (fpathBlockingTile(x >> TILE_SHIFT, y >> TILE_SHIFT))
  {
    // found an obstruction
    obstruction = TRUE;
    return FALSE;
  }

  return TRUE;
}

// Check los between two tiles
BOOL fpathTileLOS(SDWORD x1, SDWORD y1, SDWORD x2, SDWORD y2)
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
  obstruction = FALSE;

  rayCast(x1, y1, rayPointsToAngle(x1, y1, x2, y2), RAY_MAXLEN, fpathVisCallback);

  return !obstruction;
}

// Optimise the route
void fpathOptimise(FP_NODE* psRoute)
{
  FP_NODE* psCurr,* psSearch,* psTest;
  BOOL los;

  ASSERT_TEXT(psRoute != NULL, "fpathOptimise: NULL route pointer");

  psCurr = psRoute;
  do
  {
    // work down the route looking for a failed LOS
    los = TRUE;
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
SDWORD fpathAStarRoute(SDWORD routeMode, ASTAR_ROUTE* psRoutePoints, SDWORD sx, SDWORD sy, SDWORD fx, SDWORD fy)
{
  FP_NODE* psFound,* psCurr,* psNew,* psParent,* psNext;
  static FP_NODE* psNearest,* psRoute;
  SDWORD tileSX, tileSY, tileFX, tileFY;
  SDWORD dir, x, y, currDist;
  SDWORD index;
  SDWORD retval;

#ifdef DEBUG_GROUP2
	SDWORD		count, maxuse, hashUse, hashLists;
#endif

  /*	firstHit=0;
    secondHit=0;
    astarInner=0;
    astarOuter=0;
    astarRemove=0;*/

  //	DBPRINTF(("Astar start\n");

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
    psCurr->est = static_cast<SWORD>(fpathEstimate(psCurr->x, psCurr->y, tileFX, tileFY));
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
          psNew->est = static_cast<SWORD>(fpathEstimate(x, y, tileFX, tileFY));
          fpathOpenAdd(psNew);
          fpathHashAdd(apsNodes, psNew);
          DBP0(("new              : %3d, %3d (%d,%d) = %d\n", x,y, currDist, psNew->est, currDist + psNew->est));
        }
      }
      else if (psFound->type == NT_OPEN)
      {
        astarRemove += 1;

        // already in the open list but this is shorter
        psFound->dist = static_cast<SWORD>(currDist);
        psFound->psRoute = psCurr;
        DBP0(("replace open     : %3d, %3d dist %d\n", x,y, currDist, psFound->est, currDist + psFound->est));
      }
      else if (psFound->type == NT_CLOSED)
      {
        // already in the closed list but this is shorter
        psFound->type = NT_OPEN;
        psFound->dist = static_cast<SWORD>(currDist);
        psFound->psRoute = psCurr;
        fpathOpenAdd(psFound);
        DBP0(("replace closed   : %3d, %3d dist %d\n", x,y, currDist, psFound->est, currDist + psFound->est));
      }
      else
        ASSERT_TEXT(FALSE,"fpathAStarRoute: the open and closed lists are f***ed");
    }

    //		ASSERT_TEXT(fpathValidateTree(psOpen),
    //			"fpathAStarRoute: Invalid open tree"));

    // add the current point to the closed nodes
    //		fpathHashRemove(apsOpen, psCurr->x, psCurr->y);
    //		fpathHashAdd(apsClosed, psCurr);
    psCurr->type = NT_CLOSED;
    DBP0(("HashAdd - closed : %3d,%3d (%d,%d) = %d\n", psCurr->x,psCurr->y, psCurr->dist, psCurr->est, psCurr->dist+psCurr->est));
  }

  //	DBPRINTF(("Astar fin astarOuter=%d astarInner=%d\n",astarOuter,astarInner);

#ifdef TEST_BED
	for(psCurr=psRoute; psCurr; psCurr = psCurr->psRoute)
	{
//		mapTile(psCurr->x, psCurr->y)->tileInfoBits |= ROUTE;
	}
#endif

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
