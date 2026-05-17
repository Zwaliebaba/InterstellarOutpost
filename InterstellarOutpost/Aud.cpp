#include "pch.h"
#include "aud.h"
#include "audio_id.h"
#include "Base.h"
#include "cluster.h"
#include "Display3D.h"
#include "FindPath.h"
#include "GTime.h"
#include "Map.h"
#include "piedef.h"

extern bool display3D;

/* Map Position of top right hand corner of the screen */
extern uint32_t viewX;
extern uint32_t viewY;

bool audio_ObjectDead(void* psObj)
{
  auto psSimpleObj = static_cast<SIMPLE_OBJECT*>(psObj);

  /* check projectiles */
  if (psSimpleObj->type == OBJ_BULLET)
  {
    PROJ_OBJECT* psProj = (PROJ_OBJECT*)psSimpleObj;

    if (psProj->state == PROJ_POSTIMPACT)
      return true;
    return false;
  }
  /* check base object */
  BASE_OBJECT* psBaseObj = static_cast<BASE_OBJECT*>(psObj);

  return psBaseObj->died;
}

void audio_Get2DPlayerPos(int32_t* piX, int32_t* piY, int32_t* piZ)
{
  *piX = mapX << TILE_SHIFT;
  *piY = mapY << TILE_SHIFT;
  *piZ = 0;
}

void audio_Get3DPlayerPos(int32_t* piX, int32_t* piY, int32_t* piZ)
{
  /* player's y and z interchanged */
  *piX = g_player.p.x + ((visibleXTiles / 2) << TILE_SHIFT);
  *piY = g_player.p.z + ((visibleYTiles / 2) << TILE_SHIFT);
  *piZ = g_player.p.y;

  /* invert y to match QSOUND axes */
  *piY = (GetHeightOfMap() << TILE_SHIFT) - *piY;
}

/*
 * get player direction vector - always 0 in 2D
 */

void audio_Get2DPlayerRotAboutVerticalAxis(int32_t* piA) { *piA = static_cast<int16_t>(0); }

/*
 * get player direction vector - angle about vertical (y) ivis axis
 */

void audio_Get3DPlayerRotAboutVerticalAxis(int32_t* piA) { *piA = g_player.r.y / DEG_1; }

bool audio_Display3D(void) { return display3D; }

/*
 * audio_GetStaticPos
 *
 * Get QSound axial position from world (x,y)
 */

void audio_GetStaticPos(int32_t iWorldX, int32_t iWorldY, int32_t* piX, int32_t* piY, int32_t* piZ)
{
  *piX = iWorldX;
  *piZ = map_TileHeight(iWorldX >> TILE_SHIFT, iWorldY >> TILE_SHIFT);
  /* invert y to match QSOUND axes */
  *piY = (GetHeightOfMap() << TILE_SHIFT) - iWorldY;
}

void audio_GetObjectPos(void* psObj, int32_t* piX, int32_t* piY, int32_t* piZ)
{
  auto psBaseObj = static_cast<BASE_OBJECT*>(psObj);

  /* check is valid pointer */
  
  *piX = psBaseObj->x;
  *piZ = map_TileHeight(psBaseObj->x >> TILE_SHIFT, psBaseObj->y >> TILE_SHIFT);

  /* invert y to match QSOUND axes */
  *piY = (GetHeightOfMap() << TILE_SHIFT) - psBaseObj->y;
}

uint16_t audio_GetScreenWidth(void) { return DISP_WIDTH(); }

/*
 * audio_GetNewClusterObject
 *
 * get next droid in cluster if current object dead
 */

bool audio_GetNewClusterObject(void** psClusterObj, int32_t iClusterID)
{
  auto psDroid = static_cast<DROID*>(*psClusterObj);

  /* check valid pointer */
  
  /* return if droid not dead */
  if (!psDroid->died)
    return false;

  if (iClusterID == 0)
  {
    DebugTrace("audio_GetNewClusterObject: empty cluster!\n");
    return false;
  }
  /* find next undying droid in cluster */
  clustInitIterate(iClusterID);
  do
  {
    psDroid = (DROID*)clustIterate();
    if (psDroid != nullptr && !psDroid->died)
    {
      *psClusterObj = psDroid;
      return true;
    }
  }
  while (psDroid != nullptr);

  return false;
}

bool audio_ClusterEmpty(void* psClusterObj)
{
  /* clustGetClusterID returns 0 if cluster is empty */
  if (clustGetClusterID(static_cast<BASE_OBJECT*>(psClusterObj)) == 0)
    return true;
  return false;
}

int32_t audio_GetClusterIDFromObj(void* psClusterObj) { return clustGetClusterID(static_cast<BASE_OBJECT*>(psClusterObj)); }

bool audio_GetIDFromStr(char* pWavStr, int32_t* piID) { return audioID_GetIDFromStr(pWavStr, piID); }

uint32_t sound_GetGameTime(void) { return gameTime; }
