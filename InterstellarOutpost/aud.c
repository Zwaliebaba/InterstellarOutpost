#include "pch.h"
#include "BaseObj.h"
#include "disp2d.h"
#include "display3d.h"
#include "frame.h"
#include "gtime.h"
#include "map.h"
#include "piedef.h"
#include "aud.h"
#include "FindPath.h"
#include "audio_id.h"
#include "cluster.h"

extern BOOL display3D;
extern UDWORD mapX;
extern UDWORD mapY;
extern iView g_player;
extern UDWORD distance;

/* Map Position of top right hand corner of the screen */
extern UDWORD viewX;
extern UDWORD viewY;

BOOL audio_ObjectDead(void* psObj)
{
  SIMPLE_OBJECT* psSimpleObj = psObj;

  /* check is valid simple object pointer */
  if (!PTRVALID(psSimpleObj, sizeof(SIMPLE_OBJECT)))
  {
    DebugTrace(("audio_ObjectDead: simple object pointer invalid\n"));
    return TRUE;
  }

  /* check projectiles */
  if (psSimpleObj->type == OBJ_BULLET)
  {
    PROJ_OBJECT* psProj = (PROJ_OBJECT*)psSimpleObj;
    if (!PTRVALID(psProj, sizeof(PROJ_OBJECT)))
    {
      DebugTrace(("audio_ObjectDead: projectile object pointer invalid\n"));
      return TRUE;
    }
    if (psProj->state == PROJ_POSTIMPACT)
      return TRUE;
    return FALSE;
  }
  /* check base object */
  BASE_OBJECT* psBaseObj = psObj;

  /* check is valid pointer */
  if (!PTRVALID(psBaseObj, sizeof(BASE_OBJECT)))
  {
    DebugTrace(("audio_ObjectDead: base object pointer invalid\n"));
    return TRUE;
  }
  return psBaseObj->died;
}

void audio_Get2DPlayerPos(SDWORD* piX, SDWORD* piY, SDWORD* piZ)
{
  *piX = mapX << TILE_SHIFT;
  *piY = mapY << TILE_SHIFT;
  *piZ = 0;
}

void audio_Get3DPlayerPos(SDWORD* piX, SDWORD* piY, SDWORD* piZ)
{
  /* player's y and z interchanged */
  *piX = g_player.p.x + ((visibleXTiles / 2) << TILE_SHIFT);
  *piY = g_player.p.z + ((visibleYTiles / 2) << TILE_SHIFT);
  *piZ = g_player.p.y;

#ifdef _WIN32		// What a drag !
  /* invert y to match QSOUND axes */
  *piY = (GetHeightOfMap() << TILE_SHIFT) - *piY;
#endif
}

/*
 * get player direction vector - always 0 in 2D
 */

void audio_Get2DPlayerRotAboutVerticalAxis(SDWORD* piA) { *piA = (SWORD)0; }

/*
 * get player direction vector - angle about vertical (y) ivis axis
 */

void audio_Get3DPlayerRotAboutVerticalAxis(SDWORD* piA) { *piA = g_player.r.y / DEG_1; }

BOOL audio_Display3D(void) { return display3D; }

/*
 * audio_GetStaticPos
 *
 * Get QSound axial position from world (x,y)
 */

void audio_GetStaticPos(const SDWORD iWorldX, const SDWORD iWorldY, SDWORD* piX, SDWORD* piY, SDWORD* piZ)
{
  *piX = iWorldX;
  *piZ = map_TileHeight(iWorldX >> TILE_SHIFT, iWorldY >> TILE_SHIFT);
  /* invert y to match QSOUND axes */
  *piY = (GetHeightOfMap() << TILE_SHIFT) - iWorldY;
}

void audio_GetObjectPos(void* psObj, SDWORD* piX, SDWORD* piY, SDWORD* piZ)
{
  BASE_OBJECT* psBaseObj = psObj;

  /* check is valid pointer */
  ASSERT_TEXT(PTRVALID(psBaseObj, sizeof(BASE_OBJECT)), "audio_GetObjectPos: game object pointer invalid\n");

  *piX = psBaseObj->x;
  *piZ = map_TileHeight(psBaseObj->x >> TILE_SHIFT, psBaseObj->y >> TILE_SHIFT);

  /* invert y to match QSOUND axes */
  *piY = (GetHeightOfMap() << TILE_SHIFT) - psBaseObj->y;
}

UWORD audio_GetScreenWidth(void) { return (UWORD)DISP_WIDTH; }

/*
 * audio_GetClusterCentre
 *
 * returns FALSE if no droids moving
 */

BOOL audio_GetClusterCentre(void* psClusterObj, SDWORD* piX, SDWORD* piY, SDWORD* piZ)
{
  SDWORD iClusterID, iNumObj;
  DROID* psDroid = psClusterObj;
  BOOL bDroidInClusterMoving = FALSE;

  /* check valid pointer */
  ASSERT_TEXT(PTRVALID(psDroid, sizeof(DROID)), "audio_GetClusterCentre: game object pointer invalid\n");

  iNumObj = *piX = *piY = *piZ = 0;

  /* clustGetClusterID returns 0 if cluster is empty or no droids moving */
  iClusterID = clustGetClusterID(psClusterObj);
  if (iClusterID == 0)
  {
    DebugTrace(("audio_GetClusterCentre: empty cluster!\n"));
    return FALSE;
  }
  else
  {
    clustInitIterate(iClusterID);
    do
    {
      psDroid = (DROID*)clustIterate();
      if (psDroid != NULL && psDroid->sMove.Status != MOVEINACTIVE)
      {
        iNumObj++;
        *piX += psDroid->x;
        *piY += psDroid->y;
        *piZ += psDroid->z;
        bDroidInClusterMoving = TRUE;
      }
    }
    while (psDroid != NULL);

    /* get average */
    if (bDroidInClusterMoving == TRUE)
    {
      *piX /= iNumObj;
      *piY /= iNumObj;
      *piZ /= iNumObj;

      /* invert y to match QSOUND axes */
      *piY = (GetHeightOfMap() << TILE_SHIFT) - *piY;
    }
  }

  return bDroidInClusterMoving;
}

/*
 * audio_GetNewClusterObject
 *
 * get next droid in cluster if current object dead
 */

BOOL audio_GetNewClusterObject(void** psClusterObj, SDWORD iClusterID)
{
  DROID* psDroid = *psClusterObj;

  /* check valid pointer */
  ASSERT_TEXT(PTRVALID(psDroid, sizeof(DROID)), "audio_GetNewClusterObject: game object pointer invalid\n");

  /* return if droid not dead */
  if (!psDroid->died)
    return FALSE;

  if (iClusterID == 0)
  {
    DebugTrace(("audio_GetNewClusterObject: empty cluster!\n"));
    return FALSE;
  }
  else
  {
    /* find next undying droid in cluster */
    clustInitIterate(iClusterID);
    do
    {
      psDroid = (DROID*)clustIterate();
      if (psDroid != NULL && !psDroid->died)
      {
        *psClusterObj = psDroid;
        return TRUE;
      }
    }
    while (psDroid != NULL);
  }

  return FALSE;
}

BOOL audio_ClusterEmpty(void* psClusterObj)
{
  /* clustGetClusterID returns 0 if cluster is empty */
  if (clustGetClusterID(psClusterObj) == 0)
    return TRUE;
  return FALSE;
}

SDWORD audio_GetClusterIDFromObj(void* psClusterObj) { return clustGetClusterID(psClusterObj); }

#ifdef _WIN32
BOOL audio_GetIDFromStr(STRING* pWavStr, SDWORD* piID) { return audioID_GetIDFromStr(pWavStr, piID); }
#else
#warning "audio_GetIDFromStr : NOT IMPLEMENTED ON PSX"
#endif

#ifdef _WIN32
UDWORD sound_GetGameTime(void) { return gameTime; }
#endif
