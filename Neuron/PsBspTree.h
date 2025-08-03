#pragma once

#include "Fractions.h"
#include "pieTypes.h"

#define	TREE_OK		(0)
#define	TREE_FAIL	(-1)
#define	LEFT		1
#define	RIGHT		0

#define BINTREE_STUFF(x)	struct x  *link[2]

typedef uint16 BSPPOLYID;			 

typedef struct BNODE
{
  BINTREE_STUFF(BNODE);
} BNODE, *PSBNODE;

#define TOLERANCE (10)

typedef struct PLANE
{
  // These 1st three entries can NOT NOW be cast into a iVectorf *   (iVectorf on PC are doubles)
  FRACT a;	// these values form the plane equation ax+by+cz=d
  FRACT b;
  FRACT c;
  FRACT d;
  iVector vP;	// a point on the plane - in normal non-fract format
} PLANE, *PSPLANE;

typedef struct BSPTREENODE
{
  BINTREE_STUFF(BSPTREENODE);

  PLANE Plane;
  // points to first polygon in the BSP tree entry ... BSP_NextPoly in the iIMDPoly structure will point to the next entry
  BSPPOLYID TriSameDir;	// id of the first polygon in the list ... or BSPPOLYID_TERMINATE for none
  BSPPOLYID TriOppoDir;	// id of the first polygon in the list ... or BSPPOLYID_TERMINATE for none
} BSPTREENODE, *PSBSPTREENODE;
