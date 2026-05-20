#pragma once

#include "ivisdef.h"
#include "MathCommon.h"

using WORLDCOORD = uint32_t;
using ANGLE = int16_t;

struct OBJPOS
{
  WORLDCOORD x, y, z;
  ANGLE pitch, yaw, roll;
};

struct NODE
{
  NODE* pPrev;
  NODE* pNext;
  void* pData;
};

using PSNODE = NODE*;

typedef struct BSPPTRLIST
{
  int iNumNodes;

  PSNODE pHead;
  PSNODE pTail;
  PSNODE pCurPosition;
} BSPPTRLIST, *PSBSPPTRLIST;

#define	TREE_OK		(0)
#define	TREE_FAIL	(-1)
#define	LEFT		1
#define	RIGHT		0

#define BINTREE_STUFF(x)	struct x  *link[2]

typedef struct BNODE
{
  BINTREE_STUFF(BNODE);
} *PSBNODE;

#define TOLERANCE (10)

struct PLANE
{
  // These 1st three entries can NOT NOW be cast into a iVectorf *   (iVectorf on PC are doubles)
  FRACT a;	// these values form the plane equation ax+by+cz=d
  FRACT b;
  FRACT c;
  FRACT d;
  iVector vP;	// a point on the plane - in normal non-fract format
};
using PSPLANE = PLANE*;

struct BSPTREENODE
{
  BINTREE_STUFF(BSPTREENODE);

  PLANE Plane;
  // points to first polygon in the BSP tree entry ... BSP_NextPoly in the iIMDPoly structure will point to the next entry
  BSPPOLYID TriSameDir;	// id of the first polygon in the list ... or BSPPOLYID_TERMINATE for none
  BSPPOLYID TriOppoDir;	// id of the first polygon in the list ... or BSPPOLYID_TERMINATE for none
};
using PSBSPTREENODE = BSPTREENODE*;

#define		OPPOSITE_SIDE						0
#define		IN_PLANE							1
#define		SAME_SIDE							2
#define		SPLIT_BY_PLANE						3
#define		INTERSECTION_INSIDE_LINE_SEGMENT	4
#define		INTERSECTION_OUTSIDE_LINE_SEGMENT	5

#define SPLITTING_ERROR (-1)

void GetRealCameraPos(OBJPOS* Camera, int32_t Distance, iVector* CameraLoc);

PSBSPTREENODE InitNode(PSBSPTREENODE psBSPNode);

void GetPlane(iIMDShape* s, uint32_t PolygonID, PSPLANE psPlane);

