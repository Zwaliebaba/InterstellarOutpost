#include "pch.h"

/*

	BSP Draw routines for iVis02

	- 5 Sept 1997  - Tim Cannell - Pumpkin Studios - Eidos 



	- Main routines were written by Gareth Jones .... so if you find any bugs I think you better speak to him ...

*/

#include "frame.h"	// just for the typedef's
#include "imd.h"// this has the #define for BSPPOLYID_TERMINATE
#include "ivisdef.h"// this can have the #define for BSPIMD in it
#include "pieMatrix.h"
#include "pieTypes.h"

#ifdef BSPIMD		// covers the whole file

#define BSP_BACKFACECULL	// if defined we perform the backface cull in the BSP (we get this for free (!))

//#define BSP_MAXDEBUG		// define this if you want max debug options (runs very slow)

#include "bspimd.h"

#ifdef PSX
#include "drawimd_psx.h"	// for the scrvertex structure
#include "dcache.h"
#endif

#include "bspfunc.h"

#include <assert.h>
#include <stdio.h>

// from imddraw.c
void DrawTriangleList(BSPPOLYID PolygonNumber);

// Local prototypes
_inline int IsPointOnPlane(PSPLANE psPlane, const iVector* vP);
static iVector* IMDvec(int Vertex);
static void TraverseTreeAndRender(PSBSPTREENODE psNode);

iIMDShape* BSPimd = NULL;		// This is a global ... it is used in imddraw.c (for speed)

// Local static variables
static iVector* BSPScrPos = NULL;

static iVector* CurrentVertexList = NULL;
static int CurrentVertexListCount = 0;

extern BOOL NoCullBSP;	// Oh yes... a global externaly referenced variable....

// General routines that work on both PC & PSX

/*
 * Calculates whether point is on same side, opposite side or in plane;
 *
 * returns OPPOSITE_SIDE if opposite,
 *         IN_PLANE if contained in plane,
 *         SAME_SIDE if same side
 *       Also returns pvDot - the dot product 
 * - inputs vP vector to the point
 * - psPlane structure containing the plane equation
 */

_inline int IsPointOnPlane(PSPLANE psPlane, const iVector* vP)
{
  iVectorf vecP;
  FRACT Dot;

  /* validate input */
#ifdef BSP_MAXDEBUG
	ASSERT( (PTRVALID(psPlane,sizeof(PLANE)),
			"IsPointOnPlane: invalid plane\n") );
#endif

  /* subtract point on plane from input point to get position vector */
  vecP.x = MAKEFRACT(vP->x - psPlane->vP.x);
  vecP.y = MAKEFRACT(vP->y - psPlane->vP.y);
  vecP.z = MAKEFRACT(vP->z - psPlane->vP.z);

  /* get dot product of result with plane normal (a,b,c of plane) */
  Dot = (FRACT)(FRACTmul(vecP.x, psPlane->a) + FRACTmul(vecP.y, psPlane->b) + FRACTmul(vecP.z, psPlane->c));

  /* if result is -ve, return -1 */
  if ((abs((int)Dot)) < FRACTCONST(1, 100))
    return IN_PLANE;
  if (Dot < 0)
    return OPPOSITE_SIDE;
  return SAME_SIDE;
}

/*
	This is the main BSP Traversal routine. It Zaps through the tree (recursively) - and draws all the polygons
	for the IMD in the correct order ... pretty clever eh ..
*/
#ifdef _WIN32
static void TraverseTreeAndRender(PSBSPTREENODE psNode)
{
  /* is viewer on same side? */
  // On the playstation we need the list in reverse order (front most polygon first)
  // so we just do the list the opposite way around - this affects the BACKFACE culling as well 
  if (IsPointOnPlane(&psNode->Plane, BSPScrPos) == SAME_SIDE)
  {
    /* recurse on opposite side, render this node on same side, 
     * recurse on same side.
     */

    if (psNode->link[LEFT] != NULL)
      TraverseTreeAndRender(psNode->link[LEFT]);
    if (psNode->TriSameDir != BSPPOLYID_TERMINATE)
      DrawTriangleList(psNode->TriSameDir);
#ifndef BSP_BACKFACECULL
		if (psNode->TriOppoDir!=BSPPOLYID_TERMINATE) DrawTriangleList(psNode->TriOppoDir);
#warning	LETS_FORCE_AN_ERROR_TO_MAKE_SURE_THAT_THIS_CODE_ISNT_COMPILED
#endif
    if (psNode->link[RIGHT] != NULL)
      TraverseTreeAndRender(psNode->link[RIGHT]);
  }
  else
  /* viewer in plane or on opposite side */
  {
    /* recurse on same side, render this node on opposite side
     * recurse on opposite side.
     */
    if (psNode->link[RIGHT] != NULL)
      TraverseTreeAndRender(psNode->link[RIGHT]);
    if (psNode->TriOppoDir != BSPPOLYID_TERMINATE)
      DrawTriangleList(psNode->TriOppoDir);

#ifndef BSP_BACKFACECULL
		if (psNode->TriSameDir!=BSPPOLYID_TERMINATE) DrawTriangleList(psNode->TriSameDir);
#endif
    if (psNode->link[LEFT] != NULL)
      TraverseTreeAndRender(psNode->link[LEFT]);
  }
}

#else // psx
static void TraverseTreeAndRender( PSBSPTREENODE psNode)
{
	/* is viewer on same side? */
// On the playstation we need the list in reverse order (front most polygon first)
// so we just do the list the opposite way around - this affects the BACKFACE culling as well 
	if ( IsPointOnPlane( &psNode->Plane, BSPScrPos ) == OPPOSITE_SIDE )
	{
		/* recurse on opposite side, render this node on same side, 
		 * recurse on same side.
		 */

		if (psNode->link[LEFT]!=NULL) TraverseTreeAndRender( psNode->link[LEFT]);				 

		if(NoCullBSP) {
//#ifndef BSP_BACKFACECULL
			if (psNode->TriSameDir!=BSPPOLYID_TERMINATE) DrawTriangleList(psNode->TriSameDir);
		}
//#endif
		if (psNode->TriOppoDir!=BSPPOLYID_TERMINATE) DrawTriangleList(psNode->TriOppoDir);
		if (psNode->link[RIGHT]!=NULL) TraverseTreeAndRender( psNode->link[RIGHT]);
	}
	else
	/* viewer in plane or on opposite side */
	{
		/* recurse on same side, render this node on opposite side
		 * recurse on opposite side.
		 */
		if (psNode->link[RIGHT]!=NULL) TraverseTreeAndRender( psNode->link[RIGHT]);
//#ifndef BSP_BACKFACECULL
		if(NoCullBSP) {
			if (psNode->TriOppoDir!=BSPPOLYID_TERMINATE) DrawTriangleList(psNode->TriOppoDir);
		}
//#endif
		if (psNode->TriSameDir!=BSPPOLYID_TERMINATE) DrawTriangleList(psNode->TriSameDir);
		if (psNode->link[LEFT]!=NULL) 	TraverseTreeAndRender( psNode->link[LEFT]);
	}
}
#endif

/*
	These routines are used by the IMD Load_BSP routine 
*/
typedef iIMDPoly* PSTRIANGLE;

static iVectorf* iNormalise(iVectorf* v);
static iVectorf* iCrossProduct(iVectorf* psD, iVectorf* psA, iVectorf* psB);
static void GetTriangleNormal(PSTRIANGLE psTri, iVectorf* psN, int pA, int pB, int pC);
PSBSPTREENODE InitNode(PSBSPTREENODE psBSPNode);

static FRACT GetDist(PSTRIANGLE psTri, int pA, int pB);

// little routine for getting an imd vector structure in the IMD from the vertex ID
static _inline iVector* IMDvec(int Vertex)
{
#ifdef BSP_MAXDEBUG
	assert((Vertex>=0)&&(Vertex<CurrentVertexListCount));
#endif
  return (CurrentVertexList + Vertex);
}

/*
 Its easy enough to calculate the plane equation if there is only 3 points
 ... but if there is four things get a little tricky ...

In theory you should be able the pick any 3 of the points to calculate the equation, however
in practise mathematically inacurraceys mean that  you need the three points that are the furthest apart

*/
void GetPlane(iIMDShape* s, UDWORD PolygonID, PSPLANE psPlane)
{
  iVectorf Result;
  /* validate input */
  ASSERT_TEXT(PTRVALID(psPlane,sizeof(PLANE)), "GetPlane: invalid plane\n");

  iIMDPoly* psTri = &(s->polys[PolygonID]);
  CurrentVertexList = s->points;
#ifdef BSP_MAXDEBUG
	CurrentVertexListCount=s->npoints;	// for error detection
#endif

  if (psTri->npnts == 4)
  {
    FRACT ShortDist = MAKEFRACT(999);
    int pA = 0;
    int pB = 1;
    int pC = 2;

    FRACT Dist = GetDist(psTri, 0, 1);		// Distance between two points in the quad
    if (Dist < ShortDist)
    {
      ShortDist = Dist;
      pA = 0;
      pB = 2;
      pC = 3;
    }

    Dist = GetDist(psTri, 0, 2);
    if (Dist < ShortDist)
    {
      ShortDist = Dist;
      pA = 0;
      pB = 1;
      pC = 3;
    }

    Dist = GetDist(psTri, 0, 3);
    if (Dist < ShortDist)
    {
      ShortDist = Dist;
      pA = 0;
      pB = 1;
      pC = 2;
    }

    Dist = GetDist(psTri, 1, 2);
    if (Dist < ShortDist)
    {
      ShortDist = Dist;
      pA = 0;
      pB = 1;
      pC = 3;
    }

    Dist = GetDist(psTri, 1, 3);
    if (Dist < ShortDist)
    {
      ShortDist = Dist;
      pA = 0;
      pB = 1;
      pC = 2;
    }

    Dist = GetDist(psTri, 2, 3);
    if (Dist < ShortDist)
    {
      ShortDist = Dist;
      pA = 0;
      pB = 1;
      pC = 2;
    }

    GetTriangleNormal(psTri, &Result, pA, pB, pC);
  }
  else
    GetTriangleNormal(psTri, &Result, 0, 1, 2);		// for a triangle there is no choice ...

  /* normalise normal */
  iNormalise(&Result);

  // This result MUST be cast to a fract and not called using MAKEFRACT
  //
  //  This is because on a playstation we are casting from FRACT->FRACT (so no conversion is needed)
  //    ... and on a PC we are converting from DOUBLE->FLOAT  (so a cast is needed)
  psPlane->a = (FRACT)(Result.x);
  psPlane->b = (FRACT)(Result.y);
  psPlane->c = (FRACT)(Result.z);
  /* since plane eqn is ax + by + cz + d = 0,
   * d = -(ax + by + cz).
   */
  // Because we are multiplying a FRACT by a const we can use normal '*'
  psPlane->d = -((psPlane->a * IMDvec(psTri->pindex[0])->x) + (psPlane->b * IMDvec(psTri->pindex[0])->y) + (psPlane->c *
    IMDvec(psTri->pindex[0])->z));
  /* store first triangle vertex as point on plane for later point /
   * plane classification in IsPointOnPlane
   */
  memcpy(&psPlane->vP, IMDvec(psTri->pindex[0]), sizeof(iVector));
}

/*
 * iCrossProduct
 *
 * Calculates cross product of a and b.
 */

static iVectorf* iCrossProduct(iVectorf* psD, iVectorf* psA, iVectorf* psB)
{
  psD->x = FRACTmul(psA->y, psB->z) - FRACTmul(psA->z, psB->y);
  psD->y = FRACTmul(psA->z, psB->x) - FRACTmul(psA->x, psB->z);
  psD->z = FRACTmul(psA->x, psB->y) - FRACTmul(psA->y, psB->x);

  return psD;
}

static FRACT GetDist(const PSTRIANGLE psTri, const int pA, const int pB)
{
  FRACT sum_square, dist;

  FRACT vx = MAKEFRACT(IMDvec(psTri->pindex[pA])->x - IMDvec(psTri->pindex[pB])->x);
  FRACT vy = MAKEFRACT(IMDvec(psTri->pindex[pA])->y - IMDvec(psTri->pindex[pB])->y);
  FRACT vz = MAKEFRACT(IMDvec(psTri->pindex[pA])->z - IMDvec(psTri->pindex[pB])->z);

#ifdef PSX
	#define MAXFRACTSQUARE (MAKEFRACT(723))
	// check that the value will not overflow
	if (abs(vx) > MAXFRACTSQUARE || abs(vy) > MAXFRACTSQUARE || abs(vz) > MAXFRACTSQUARE )
	{
		vx /= 256; 
		vy /= 256;
		vz /= 256;
	}
#endif

  sum_square = (FRACTmul(vx, vx) + FRACTmul(vy, vy) + FRACTmul(vz, vz));
  dist = fSQRT(sum_square);
  return dist;
}

static void GetTriangleNormal(PSTRIANGLE psTri, iVectorf* psN, int pA, int pB, int pC)
{
  iVectorf vecA, vecB;

  /* validate input */
  ASSERT_TEXT(PTRVALID(psTri,sizeof(iIMDPoly)), "GetTriangleNormal: invalid triangle\n");

  /* get triangle edge vectors */
  vecA.x = MAKEFRACT(IMDvec(psTri->pindex[pA])->x - IMDvec(psTri->pindex[pB])->x);
  vecA.y = MAKEFRACT(IMDvec(psTri->pindex[pA])->y - IMDvec(psTri->pindex[pB])->y);
  vecA.z = MAKEFRACT(IMDvec(psTri->pindex[pA])->z - IMDvec(psTri->pindex[pB])->z);

  vecB.x = MAKEFRACT(IMDvec(psTri->pindex[pA])->x - IMDvec(psTri->pindex[pC])->x);
  vecB.y = MAKEFRACT(IMDvec(psTri->pindex[pA])->y - IMDvec(psTri->pindex[pC])->y);
  vecB.z = MAKEFRACT(IMDvec(psTri->pindex[pA])->z - IMDvec(psTri->pindex[pC])->z);

  /* normal is cross product */
  iCrossProduct(psN, &vecA, &vecB);
}

/*
 * Normalises the vector v
 */

static iVectorf* iNormalise(iVectorf* v)
{
  FRACT mod, sum_square;

  FRACT vx = (FRACT)v->x;
  FRACT vy = (FRACT)v->y;
  FRACT vz = (FRACT)v->z;

  if ((vx == 0) && (vy == 0) && (vz == 0))
    return v;

#ifdef PSX
#define MAXFRACTSQUARE (MAKEFRACT(723))
	// check that the value will not overflow
	if (abs(vx) > MAXFRACTSQUARE || abs(vy) > MAXFRACTSQUARE || abs(vz) > MAXFRACTSQUARE )
	{
		vx /= 256; 
		vy /= 256;
		vz /= 256;
	}
#endif
  sum_square = (FRACTmul(vx, vx) + FRACTmul(vy, vy) + FRACTmul(vz, vz));
  mod = fSQRT(sum_square);

  v->x = FRACTdiv(vx, mod);
  v->y = FRACTdiv(vy, mod);
  v->z = FRACTdiv(vz, mod);

  return v;
}

PSBSPTREENODE InitNode(const PSBSPTREENODE psBSPNode)
{
  /* create node triangle lists */
  psBSPNode->TriSameDir = BSPPOLYID_TERMINATE;
  psBSPNode->TriOppoDir = BSPPOLYID_TERMINATE;

  PSBNODE psBNode = (PSBNODE)psBSPNode;

  psBNode->link[LEFT] = NULL;
  psBNode->link[RIGHT] = NULL;

  return psBSPNode;
}

#ifdef PSX		// Playstation specific routines ... let get them in their own file
/*
	This routine set the Screen Vertices for the BSP routines & the camera pos... This saves having to pass it around all the recursive routines
*/
SCRVERTEX *BSPScrVertices=NULL;


//#warning *** LOADS OF MEMORY USED BY BSP STACK ***
//#define BSPSTACKSIZE 1024
//UDWORD BSPStack[BSPSTACKSIZE];

void DrawBSPIMD(iIMDShape *IMDdef, iVector * pPos,SCRVERTEX *ScrVertices)
{
	BSPScrVertices=ScrVertices;	
	BSPScrPos=pPos;
	BSPimd=IMDdef;

	// If TraverseTreeAndRender() could be made non-recursive then we could leave the stack in
	// the dcache and get rid of the BSPStack array.
	if(SpInDCache()) {
		SetSpAlt();
//		static UDWORD OldSP;
//		OldSP = SetSp((BSPStack+BSPSTACKSIZE-1));
		TraverseTreeAndRender(BSPimd->BSPNode);
//		SetSp(OldSP);
		SetSpAltNormal();
	} else {
		TraverseTreeAndRender(IMDdef->BSPNode);
	}
}


#define IMD_POLYGON(poly) (	&BSPimd->polys[(poly)])

static void DrawTriangleList(BSPPOLYID PolygonNumber)
{
	iIMDPoly *Triangle;
	UDWORD RenderingMode;

	RenderingMode=GetIMDRenderingMode();

	while(PolygonNumber!=BSPPOLYID_TERMINATE)
	{
		Triangle= IMD_POLYGON(PolygonNumber);	

// BSP's should always used FIXED Z  .. we don't want any Z calculations
		DrawSingleTri(Triangle,BSPScrVertices,USE_FIXEDZ);		// false indicates no need for backface culling

//		DrawSingleTri(Triangle,BSPScrVertices,RenderingMode);		// false indicates no need for backface culling


		PolygonNumber=Triangle->BSP_NextPoly;
	}
}

#else

// PC Specific drawing routines

// Calculate the real camera position based on the coordinates of the camera and the camera
// distance - the result is stores in CameraLoc ,,  up is +ve Y
void GetRealCameraPos(const OBJPOS* Camera, const SDWORD Distance, iVector* CameraLoc)
{
  //  as pitch is negative ... we need to subtract the value from y to go up the axis
  CameraLoc->y = Camera->y - ((SIN(Camera->pitch) * Distance) >> FP12_SHIFT);
  //	CameraLoc->y = Camera->y + 	((iV_SIN(Camera->pitch) * Distance)>>FP12_SHIFT);

  int Yinc = ((COS(Camera->pitch) * Distance) >> FP12_SHIFT);

  //	DebugTrace("camera x=%d y=%d z=%d\n",Camera->x,Camera->y,Camera->z));
  //	DebugTrace("pitch=%ld yaw=%ld Yinc=%ld Dist=%ld\n",Camera->pitch,Camera->yaw,Yinc,Distance));

  CameraLoc->x = Camera->x + ((SIN(-Camera->yaw) * (-Yinc)) >> FP12_SHIFT);
  CameraLoc->z = Camera->z + ((COS(-Camera->yaw) * (Yinc)) >> FP12_SHIFT);

  //	DebugTrace("out) camera x=%d y=%d z=%d\n",CameraLoc->x,CameraLoc->y,CameraLoc->z));
  //	DebugTrace("t=%d t1=%d t2=%d t3=%d z=%d\n",t,t1,t2,t3,CameraLoc->z));
}

iIMDPoly* BSPScrVertices = NULL;

void DrawBSPIMD(iIMDShape* IMDdef, iVector* pPos, iIMDPoly* ScrVertices)
{
  BSPScrVertices = ScrVertices;	  // this is wrong ... use vrt entry in IMDdef
  BSPScrPos = pPos;
  BSPimd = IMDdef;

  TraverseTreeAndRender(IMDdef->BSPNode);
}
#endif

#endif			// #ifdef BSPIMD
