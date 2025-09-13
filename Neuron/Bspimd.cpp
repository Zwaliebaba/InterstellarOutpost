#include "pch.h"
#include "imd.h" 
#include "ivisdef.h" 
#include "pieMatrix.h"
#include "pieTypes.h"
#include "bspimd.h"

#define BSP_BACKFACECULL	// if defined we perform the backface cull in the BSP (we get this for free (!))

static iVector* CurrentVertexList = nullptr;
static int CurrentVertexListCount = 0;

void DrawTriangleList(BSPPOLYID PolygonNumber);

// Local prototypes
_inline int IsPointOnPlane(PSPLANE psPlane, iVector* vP);

iIMDShape* BSPimd = nullptr;		// This is a global ... it is used in imddraw.c (for speed)

extern BOOL NoCullBSP;	// Oh yes... a global externaly referenced variable....


using PSTRIANGLE = iIMDPoly*;

PSBSPTREENODE InitNode(PSBSPTREENODE psBSPNode);

PSBSPTREENODE InitNode(PSBSPTREENODE psBSPNode)
{
  /* create node triangle lists */
  psBSPNode->TriSameDir = BSPPOLYID_TERMINATE;
  psBSPNode->TriOppoDir = BSPPOLYID_TERMINATE;

  PSBNODE psBNode = (PSBNODE)psBSPNode;

  psBNode->link[LEFT] = nullptr;
  psBNode->link[RIGHT] = nullptr;

  return psBSPNode;
}

// little routine for getting an imd vector structure in the IMD from the vertex ID
static _inline iVector* IMDvec(int Vertex)
{
  return (CurrentVertexList + Vertex);
}

static FRACT GetDist(PSTRIANGLE psTri, int pA, int pB)
{
  FRACT vx = MAKEFRACT(IMDvec(psTri->pindex[pA])->x - IMDvec(psTri->pindex[pB])->x);
  FRACT vy = MAKEFRACT(IMDvec(psTri->pindex[pA])->y - IMDvec(psTri->pindex[pB])->y);
  FRACT vz = MAKEFRACT(IMDvec(psTri->pindex[pA])->z - IMDvec(psTri->pindex[pB])->z);

  FRACT sum_square = (FRACTmul(vx, vx) + FRACTmul(vy, vy) + FRACTmul(vz, vz));
  FRACT dist = fSQRT(sum_square);
  return dist;
}

static iVectorf* iCrossProduct(iVectorf* psD, iVectorf* psA, iVectorf* psB)
{
  psD->x = FRACTmul(psA->y, psB->z) - FRACTmul(psA->z, psB->y);
  psD->y = FRACTmul(psA->z, psB->x) - FRACTmul(psA->x, psB->z);
  psD->z = FRACTmul(psA->x, psB->y) - FRACTmul(psA->y, psB->x);

  return psD;
}

static void GetTriangleNormal(PSTRIANGLE psTri, iVectorf* psN, int pA, int pB, int pC)
{
  iVectorf vecA, vecB;

  /* validate input */
  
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

static iVectorf* iNormalise(iVectorf* v)
{
  FRACT vx = static_cast<FRACT>(v->x);
  FRACT vy = static_cast<FRACT>(v->y);
  FRACT vz = static_cast<FRACT>(v->z);

  if ((vx == 0) && (vy == 0) && (vz == 0))
    return v;

  FRACT sum_square = (FRACTmul(vx, vx) + FRACTmul(vy, vy) + FRACTmul(vz, vz));
  FRACT mod = fSQRT(sum_square);

  v->x = FRACTdiv(vx, mod);
  v->y = FRACTdiv(vy, mod);
  v->z = FRACTdiv(vz, mod);

  return v;
}

// Calculate the real camera position based on the coordinates of the camera and the camera
// distance - the result is stores in CameraLoc ,,  up is +ve Y
void GetRealCameraPos(OBJPOS* Camera, SDWORD Distance, iVector* CameraLoc)
{
  //  as pitch is negative ... we need to subtract the value from y to go up the axis
  CameraLoc->y = Camera->y - ((SIN(Camera->pitch) * Distance) >> FP12_SHIFT);
  //	CameraLoc->y = Camera->y + 	((iV_SIN(Camera->pitch) * Distance)>>FP12_SHIFT);

  int Yinc = ((COS(Camera->pitch) * Distance) >> FP12_SHIFT);

  CameraLoc->x = Camera->x + ((SIN(-Camera->yaw) * (-Yinc)) >> FP12_SHIFT);
  CameraLoc->z = Camera->z + ((COS(-Camera->yaw) * (Yinc)) >> FP12_SHIFT);
}

iIMDPoly* BSPScrVertices = nullptr;

void GetPlane(iIMDShape* s, UDWORD PolygonID, PSPLANE psPlane)
{
  iVectorf Result;
  /* validate input */
  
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
  psPlane->a = static_cast<FRACT>(Result.x);
  psPlane->b = static_cast<FRACT>(Result.y);
  psPlane->c = static_cast<FRACT>(Result.z);
  /* since plane eqn is ax + by + cz + d = 0,
   * d = -(ax + by + cz).
   */
  // Because we are multiplying a FRACT by a const we can use normal '*'
  psPlane->d = - ((psPlane->a * IMDvec(psTri->pindex[0])->x) + (psPlane->b * IMDvec(psTri->pindex[0])->y) + (psPlane->c * IMDvec(psTri->pindex[0])->
    z));
  /* store first triangle vertex as point on plane for later point /
   * plane classification in IsPointOnPlane
   */
  memcpy(&psPlane->vP, IMDvec(psTri->pindex[0]), sizeof(iVector));
}