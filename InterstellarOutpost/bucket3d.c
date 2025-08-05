#include "pch.h"
#include "geo.h"//matrix code
#include "pieState.h"
#include "piedef.h"
#include "rendmode.h"
/* Includes from PUMPKIN stuff */
#include "Component.h"
#include "Display3D.h"
#include "Effects.h"

#include "MiscImd.h"
#include "ObjectDef.h"
#include "Stats.h"
#include "bucket3D.h"
#include "fractions.h"
#include "ivispatch.h"
#include "map.h"
#include "message.h"
#include "pieBlitFunc.h"
#ifdef _WIN32
#include "Atmos.h"
#endif

#define NUM_BUCKETS		8000
#define NUM_OBJECTS		4000
#define BUCKET_OFFSET	0
#define BUCKET_RANGE	32000

#define BUCKET_CLIP
#define CLIP_LEFT	(0)
#define CLIP_RIGHT	((SDWORD)DISP_WIDTH)
#define CLIP_TOP	(0)
#define CLIP_BOTTOM ((SDWORD)DISP_HEIGHT)
//scale depth = 1<<FP12_SHIFT>>STRETCHED_Z_SHIFT<<xpshift
#define SCALE_DEPTH (FP12_MULTIPLIER)

typedef struct _bucket_tag
{
  struct _bucket_tag* psNextTag;
  RENDER_TYPE objectType; //type of object held
  void* pObject; //pointer to the object
  SDWORD actualZ;
} BUCKET_TAG;

BUCKET_TAG tagResource[NUM_OBJECTS];
BUCKET_TAG* bucketArray[NUM_BUCKETS];
UDWORD resourceCounter;
SDWORD zMax;
SDWORD zMin;
SDWORD worldMax, worldMin;
#ifdef _DEBUG
UDWORD rejected;
#endif

/* function prototypes */
SDWORD bucketCalculateZ(RENDER_TYPE objectType, void* pObject);
SDWORD bucketCalculateState(RENDER_TYPE objectType, void* pObject);
void testRender(void);

/* code */
#ifdef _DEBUG
UDWORD getBucketRejected(void) { return (rejected); }
#endif
/* reset object list */
BOOL bucketSetupList(void)
{
  zMax = SDWORD_MIN;
  zMin = SDWORD_MAX;
  worldMax = SDWORD_MIN;
  worldMin = SDWORD_MAX;
  //reset resource
  resourceCounter = 0;
  //reset buckets
  for (UDWORD i = 0; i < NUM_BUCKETS; i++)
    bucketArray[i] = NULL;
#ifdef _DEBUG
  rejected = 0;
#endif
  return TRUE;
}

/* add an object to the current render list */
extern BOOL bucketAddTypeToList(const RENDER_TYPE objectType, void* pObject)
{
  SDWORD z;

  /*	switch (objectType)
    {
    case RENDER_STRUCTURE:
    case RENDER_DROID:
      return TRUE;
      break;
    case RENDER_EFFECT:
    case RENDER_EXPLOSION:
    case RENDER_GRAVITON:
    case RENDER_SMOKE:
    case RENDER_PROJECTILE:
    case RENDER_PROJECTILE_TRANSPARENT:
    case RENDER_PARTICLE:
    case RENDER_FEATURE:
    case RENDER_PROXMSG:
    case RENDER_SHADOW:
    case RENDER_ANIMATION:
    case RENDER_WATERTILE:
    case RENDER_MIST:
    case RENDER_DELIVPOINT:
    case RENDER_TILE:
      break;
    }*/

  //get next Tag
  BUCKET_TAG* newTag = &tagResource[resourceCounter];
  if (resourceCounter >= NUM_OBJECTS)
  {
    //		DebugTrace("bucket sort too many objects");
    /* Just get out if there's too much to render already...! */
    return (TRUE);
  }
  resourceCounter++;
  ASSERT_TEXT(resourceCounter <= NUM_OBJECTS, "bucketAddTypeToList: too many objects");

  //put the object data into the tag
  newTag->objectType = objectType;
  newTag->pObject = pObject;
  if (pie_Hardware())
  {
    if ((objectType == RENDER_EFFECT) && ((((EFFECT*)pObject)->group == EFFECT_EXPLOSION) || (((EFFECT*)pObject)->group ==
      EFFECT_CONSTRUCTION) || (((EFFECT*)pObject)->group == EFFECT_SMOKE) || (((EFFECT*)pObject)->group == EFFECT_FIREWORK)))
      z = bucketCalculateZ(objectType, pObject);
    else if (objectType == RENDER_SHADOW)
      z = bucketCalculateZ(objectType, pObject);
    else if (objectType == RENDER_PROJECTILE_TRANSPARENT)
      z = bucketCalculateZ(objectType, pObject);
    else if (objectType == RENDER_PROXMSG)
      z = bucketCalculateZ(objectType, pObject);

#ifdef _WIN32
      //		else if(objectType == RENDER_PARTICLE)
      //		{
      //			z = bucketCalculateZ(objectType, pObject);
      //		}
#endif
    else if (objectType == RENDER_WATERTILE)
      z = bucketCalculateZ(objectType, pObject);
      /*		else if(objectType == RENDER_PROJECTILE)//rendered solid so sort by state
      {
        z = bucketCalculateZ(objectType, pObject);
      }
  */ else
      z = bucketCalculateState(objectType, pObject);
  }
  else
    z = bucketCalculateZ(objectType, pObject);

  if (z < 0)
  {
    /* Object will not be render - has been clipped! */
    if (objectType == RENDER_DROID)
    {
      /* Won't draw selection boxes */
      DROID* psDroid = pObject;
      psDroid->sDisplay.frameNumber = 0;
    }
    else if (objectType == RENDER_STRUCTURE)
    {
      /* Won't draw selection boxes */
      STRUCTURE* psStructure = pObject;
      psStructure->sDisplay.frameNumber = 0;
    }

#ifdef _DEBUG
    rejected++;
#endif
    return TRUE;
  }

  /* Maintain biggest*/
  if (z > worldMax)
    worldMax = z;
  else if (z < worldMin)
    worldMin = z;

  /* get min and max */
  if (z > zMax)
    zMax = z;
  else if (z < zMin)
    zMin = z;

  z = (z * NUM_BUCKETS) / BUCKET_RANGE;

  if (z >= NUM_BUCKETS)
    z = NUM_BUCKETS - 1;

  //add tag to bucketArray
  newTag->psNextTag = bucketArray[z];
  newTag->actualZ = z;
  bucketArray[z] = newTag;
  return TRUE;
}

/* render Objects in list */
extern BOOL bucketRenderCurrentList(void)
{
  for (SDWORD z = NUM_BUCKETS - 1; z >= 0; z--) // render from back to front
  {
    BUCKET_TAG* thisTag = bucketArray[z];
    while (thisTag != NULL)
    {
      switch (thisTag->objectType)
      {
#ifdef _WIN32
        case RENDER_PARTICLE:
          renderParticle(thisTag->pObject);
          break;
#endif
        case RENDER_EFFECT:
          renderEffect(thisTag->pObject);
          break;
        case RENDER_DROID:
          renderDroid(thisTag->pObject);
          break;
        case RENDER_SHADOW:
          renderShadow(thisTag->pObject, getImdFromIndex(MI_SHADOW));
          break;
        case RENDER_STRUCTURE:
          renderStructure(thisTag->pObject);
          break;
        case RENDER_FEATURE:
          renderFeature(thisTag->pObject);
          break;
        case RENDER_PROXMSG:
          renderProximityMsg(thisTag->pObject);
          break;
        case RENDER_MIST:
#ifdef MIST
					drawTerrainMist(((TILE_BUCKET*)thisTag->pObject)->i,((TILE_BUCKET*)thisTag->pObject)->j);
#endif
          break;
        case RENDER_TILE:
#ifdef _WIN32
          if (pie_Hardware())
            drawTerrainTile(((TILE_BUCKET*)thisTag->pObject)->i, ((TILE_BUCKET*)thisTag->pObject)->j);
          else
#endif
            drawTexturedTile(((TILE_BUCKET*)thisTag->pObject)->i, ((TILE_BUCKET*)thisTag->pObject)->j);
          break;

        case RENDER_WATERTILE:
          if (pie_Hardware())
            drawTerrainWaterTile(((TILE_BUCKET*)thisTag->pObject)->i, ((TILE_BUCKET*)thisTag->pObject)->j);
          break;

        case RENDER_PROJECTILE:
        case RENDER_PROJECTILE_TRANSPARENT:
          renderProjectile(thisTag->pObject);
          break;
        case RENDER_ANIMATION:
          renderAnimComponent(thisTag->pObject);
          break;
        //				case RENDER_GRAVITON:
        //					renderGraviton((GRAVITON*)thisTag->pObject);
        //				break;
        //				case RENDER_SMOKE:
        //					renderSmoke((PARTICLE*)thisTag->pObject);
        //				break;
        case RENDER_DELIVPOINT:
          renderDeliveryPoint(thisTag->pObject);
          break;
        default:
          break;
      }
      thisTag = thisTag->psNextTag;
    }
    //reset the bucket array as we go
    bucketArray[z] = NULL;
  }

  //	testRender();

  //reset the tag array
  resourceCounter = 0;
  //	iV_NumberOut(worldMax,100,100,255);
  //	iV_NumberOut(worldMin,100,200,255);
  zMax = SDWORD_MIN;
  zMin = SDWORD_MAX;
  worldMax = SDWORD_MIN;
  worldMin = SDWORD_MAX;
  return TRUE;
}

SDWORD bucketCalculateZ(RENDER_TYPE objectType, void* pObject)
{
  SDWORD z = 0, radius;
  SDWORD px, pz;
  iPoint pixel;
  iVector position;
  UDWORD droidSize;
  DROID* psDroid;
  BODY_STATS* psBStats;
  SIMPLE_OBJECT* psSimpObj;
  COMPONENT_OBJECT* psCompObj;
  iIMDShape* pImd;

  iV_MatrixBegin();

  switch (objectType)
  {
#ifdef _WIN32
    case RENDER_PARTICLE:
      px = g_player.p.x & (TILE_UNITS - 1);
      pz = g_player.p.z & (TILE_UNITS - 1);

      /* Translate */
      iV_TRANSLATE(px, 0, -pz);

      position.x = (UDWORD)MAKEINT(((ATPART*)pObject)->position.x);
      position.y = (UDWORD)MAKEINT(((ATPART*)pObject)->position.y);
      position.z = (UDWORD)MAKEINT(((ATPART*)pObject)->position.z);

      position.x = position.x - g_player.p.x - terrainMidX * TILE_UNITS;
      position.z = (SDWORD)(terrainMidY * TILE_UNITS - (position.z - g_player.p.z));
      position.y = position.y;

      /* 16 below is HACK!!! */
      z = pie_RotProj(&position, &pixel) - 16;
#ifdef BUCKET_CLIP
      if (z > 0)
      {
        //particle use the image radius
        radius = ((ATPART*)pObject)->imd->radius;
        radius *= SCALE_DEPTH;
        radius /= z;
        if ((pixel.x + radius < CLIP_LEFT) || (pixel.x - radius > CLIP_RIGHT) || (pixel.y + radius < CLIP_TOP) || (pixel.y - radius
          > CLIP_BOTTOM))
          z = -1;
      }
#endif
      break;
#endif
    case RENDER_PROJECTILE://not depth sorted 
    case RENDER_PROJECTILE_TRANSPARENT:
      ((PROJ_OBJECT*)pObject)->psWStats;
      /* these guys should never be added to the list anyway */
      if (((PROJ_OBJECT*)pObject)->psWStats->weaponSubClass == WSC_FLAME OR ((PROJ_OBJECT*)pObject)->psWStats->weaponSubClass ==
        WSC_COMMAND OR ((PROJ_OBJECT*)pObject)->psWStats->weaponSubClass == WSC_EMP)
      {
        /* We don't do projectiles from these guys, cos there's an effect instead */
        z = -1;
      }
      else
      {
        //the weapon stats holds the reference to which graphic to use
        pImd = ((PROJ_OBJECT*)pObject)->psWStats->pInFlightGraphic;

        px = g_player.p.x & (TILE_UNITS - 1);
        pz = g_player.p.z & (TILE_UNITS - 1);

        /* Translate */
        iV_TRANSLATE(px, 0, -pz);

        psSimpObj = (SIMPLE_OBJECT*)pObject;
        position.x = (psSimpObj->x - g_player.p.x) - terrainMidX * TILE_UNITS;
        position.z = terrainMidY * TILE_UNITS - (psSimpObj->y - g_player.p.z);

        position.y = psSimpObj->z;

        z = pie_RotProj(&position, &pixel);
#ifdef BUCKET_CLIP
        if (z > 0)
        {
          //particle use the image radius
          radius = pImd->radius;
          radius *= SCALE_DEPTH;
          radius /= z;
          if ((pixel.x + radius < CLIP_LEFT) || (pixel.x - radius > CLIP_RIGHT) || (pixel.y + radius < CLIP_TOP) || (pixel.y -
            radius > CLIP_BOTTOM))
            z = -1;
        }
#endif
      }
      break;
    case RENDER_STRUCTURE://not depth sorted
      px = g_player.p.x & (TILE_UNITS - 1);
      pz = g_player.p.z & (TILE_UNITS - 1);

      /* Translate */
      iV_TRANSLATE(px, 0, -pz);

      psSimpObj = (SIMPLE_OBJECT*)pObject;
      position.x = (psSimpObj->x - g_player.p.x) - terrainMidX * TILE_UNITS;
      position.z = terrainMidY * TILE_UNITS - (psSimpObj->y - g_player.p.z);

      //if((objectType == RENDER_STRUCTURE) AND (((STRUCTURE*)pObject)->
      //	pStructureType->type >= REF_DEFENSE) AND
      //	(((STRUCTURE*)pObject)->pStructureType->type<=REF_TOWER4))
      if ((objectType == RENDER_STRUCTURE) AND ((((STRUCTURE*)pObject)->pStructureType->type == REF_DEFENSE) OR (((STRUCTURE*)
        pObject)->pStructureType->type == REF_WALL) OR (((STRUCTURE*)pObject)->pStructureType->type == REF_WALLCORNER)))
      {
        position.y = psSimpObj->z + 64;
#ifdef BUCKET_CLIP
        radius = ((STRUCTURE*)pObject)->sDisplay.imd->radius;//walls guntowers and tank traps clip tightly
#endif
      }
      else
      {
        position.y = psSimpObj->z;
#ifdef BUCKET_CLIP
        radius = (((STRUCTURE*)pObject)->sDisplay.imd->radius) * 2;//other building clipping not so close
#endif
      }

      z = pie_RotProj(&position, &pixel);
#ifdef BUCKET_CLIP
      if (z > 0)
      {
        //particle use the image radius
        radius *= SCALE_DEPTH;
        radius /= z;
        if ((pixel.x + radius < CLIP_LEFT) || (pixel.x - radius > CLIP_RIGHT) || (pixel.y + radius < CLIP_TOP) || (pixel.y - radius
          > CLIP_BOTTOM))
          z = -1;
      }
#endif
      break;
    case RENDER_FEATURE://not depth sorted
      px = g_player.p.x & (TILE_UNITS - 1);
      pz = g_player.p.z & (TILE_UNITS - 1);

      /* Translate */
      iV_TRANSLATE(px, 0, -pz);

      psSimpObj = (SIMPLE_OBJECT*)pObject;
      position.x = (psSimpObj->x - g_player.p.x) - terrainMidX * TILE_UNITS;
      position.z = terrainMidY * TILE_UNITS - (psSimpObj->y - g_player.p.z);

      position.y = psSimpObj->z + 2;

      z = pie_RotProj(&position, &pixel);
#ifdef BUCKET_CLIP
      if (z > 0)
      {
        //particle use the image radius
        radius = ((FEATURE*)pObject)->sDisplay.imd->radius;
        radius *= SCALE_DEPTH;
        radius /= z;
        if ((pixel.x + radius < CLIP_LEFT) || (pixel.x - radius > CLIP_RIGHT) || (pixel.y + radius < CLIP_TOP) || (pixel.y - radius
          > CLIP_BOTTOM))
          z = -1;
      }
#endif
      break;
    case RENDER_ANIMATION://not depth sorted
      px = g_player.p.x & (TILE_UNITS - 1);
      pz = g_player.p.z & (TILE_UNITS - 1);

      /* Translate */
      iV_TRANSLATE(px, 0, -pz);

      psCompObj = (COMPONENT_OBJECT*)pObject;
      psSimpObj = (SIMPLE_OBJECT*)psCompObj->psParent;
      position.x = (psSimpObj->x - g_player.p.x) - terrainMidX * TILE_UNITS;
      position.z = terrainMidY * TILE_UNITS - (psSimpObj->y - g_player.p.z);
      position.y = psSimpObj->z;

      /* object offset translation */
      position.x += psCompObj->psShape->ocen.x;
      position.y += psCompObj->psShape->ocen.z;
      position.z -= psCompObj->psShape->ocen.y;

      /* object (animation) translations - ivis z and y flipped */
      iV_TRANSLATE(psCompObj->position.x, psCompObj->position.z, psCompObj->position.y);

      /* object (animation) rotations */
      iV_MatrixRotateY(-psCompObj->orientation.z);
      iV_MatrixRotateZ(-psCompObj->orientation.y);
      iV_MatrixRotateX(-psCompObj->orientation.x);

      z = pie_RotProj(&position, &pixel);
#ifdef BUCKET_CLIP
      /*	Don't do this for animations
      if (z > 0)
      {
        //particle use the image radius
        radius = psCompObj->psShape->radius;
        radius *= SCALE_DEPTH;
        radius /= z;
        if ((pixel.x + radius < CLIP_LEFT) || (pixel.x - radius > CLIP_RIGHT)
          || (pixel.y + radius < CLIP_TOP) || (pixel.y - radius > CLIP_BOTTOM))
        {
          z = -1;
        }
      }
      */
#endif
      break;
    case RENDER_DROID:
    case RENDER_SHADOW:
      psDroid = (DROID*)pObject;
      px = g_player.p.x & (TILE_UNITS - 1);
      pz = g_player.p.z & (TILE_UNITS - 1);

      /* Translate */
      iV_TRANSLATE(px, 0, -pz);

      psSimpObj = (SIMPLE_OBJECT*)pObject;
      position.x = (psSimpObj->x - g_player.p.x) - terrainMidX * TILE_UNITS;
      position.z = terrainMidY * TILE_UNITS - (psSimpObj->y - g_player.p.z);
      position.y = psSimpObj->z;
      if (objectType == RENDER_SHADOW)
        position.y += 4;

      psBStats = asBodyStats + psDroid->asBits[COMP_BODY].nStat;
      droidSize = psBStats->pIMD->radius;
      z = pie_RotProj(&position, &pixel) - (droidSize * 2);
#ifdef BUCKET_CLIP
      if (z > 0)
      {
        //particle use the image radius
        radius = droidSize;
        radius *= SCALE_DEPTH;
        radius /= z;
        if ((pixel.x + radius < CLIP_LEFT) || (pixel.x - radius > CLIP_RIGHT) || (pixel.y + radius < CLIP_TOP) || (pixel.y - radius
          > CLIP_BOTTOM))
          z = -1;
      }
#endif
      break;
    case RENDER_PROXMSG:
      px = g_player.p.x & (TILE_UNITS - 1);
      pz = g_player.p.z & (TILE_UNITS - 1);

      /* Translate */
      iV_TRANSLATE(px, 0, -pz);
      if (((PROXIMITY_DISPLAY*)pObject)->type == POS_PROXDATA)
      {
        position.x = (((VIEW_PROXIMITY*)((VIEWDATA*)((PROXIMITY_DISPLAY*)pObject)->psMessage->pViewData)->pData)->x - g_player.p.x) -
          terrainMidX * TILE_UNITS;
        position.z = terrainMidY * TILE_UNITS - (((VIEW_PROXIMITY*)((VIEWDATA*)((PROXIMITY_DISPLAY*)pObject)->psMessage->pViewData)
          ->pData)->y - g_player.p.z);
        position.y = ((VIEW_PROXIMITY*)((VIEWDATA*)((PROXIMITY_DISPLAY*)pObject)->psMessage->pViewData)->pData)->z;
      }
      else if (((PROXIMITY_DISPLAY*)pObject)->type == POS_PROXOBJ)
      {
        position.x = (((BASE_OBJECT*)((PROXIMITY_DISPLAY*)pObject)->psMessage->pViewData)->x - g_player.p.x) - terrainMidX *
          TILE_UNITS;
        position.z = terrainMidY * TILE_UNITS - (((BASE_OBJECT*)((PROXIMITY_DISPLAY*)pObject)->psMessage->pViewData)->y - g_player.p.
          z);
        position.y = ((BASE_OBJECT*)((PROXIMITY_DISPLAY*)pObject)->psMessage->pViewData)->z;
      }
      z = pie_RotProj(&position, &pixel);
#ifdef BUCKET_CLIP
      if (z > 0)
      {
        //particle use the image radius
        pImd = getImdFromIndex(MI_BLIP_ENEMY);//use MI_BLIP_ENEMY as all are same radius
        radius = pImd->radius;
        radius *= SCALE_DEPTH;
        radius /= z;
        if ((pixel.x + radius < CLIP_LEFT) || (pixel.x - radius > CLIP_RIGHT) || (pixel.y + radius < CLIP_TOP) || (pixel.y - radius
          > CLIP_BOTTOM))
          z = -1;
      }
#endif
      break;
    case RENDER_TILE:
      z = ((TILE_BUCKET*)pObject)->depth;
      break;

    case RENDER_WATERTILE:
      z = ((TILE_BUCKET*)pObject)->depth;
      break;

    case RENDER_EFFECT:
      px = g_player.p.x & (TILE_UNITS - 1);
      pz = g_player.p.z & (TILE_UNITS - 1);

      /* Translate */
      iV_TRANSLATE(px, 0, -pz);

      position.x = (SDWORD)(((EFFECT*)pObject)->position.x - g_player.p.x) - terrainMidX * TILE_UNITS;
      position.z = (SDWORD)(terrainMidY * TILE_UNITS - (((EFFECT*)pObject)->position.z - g_player.p.z));
      position.y = (SDWORD)((EFFECT*)pObject)->position.y;

      /* 16 below is HACK!!! */
      z = pie_RotProj(&position, &pixel) - 16;
#ifdef BUCKET_CLIP
      if (z > 0)
      {
        //particle use the image radius
        pImd = ((EFFECT*)pObject)->imd;
        if (pImd != NULL)
        {
          radius = pImd->radius;
          radius *= SCALE_DEPTH;
          radius /= z;
          if ((pixel.x + radius < CLIP_LEFT) || (pixel.x - radius > CLIP_RIGHT) || (pixel.y + radius < CLIP_TOP) || (pixel.y -
            radius > CLIP_BOTTOM))
            z = -1;
        }
      }
#endif
      break;

    case RENDER_DELIVPOINT:
      px = g_player.p.x & (TILE_UNITS - 1);
      pz = g_player.p.z & (TILE_UNITS - 1);

      /* Translate */
      iV_TRANSLATE(px, 0, -pz);
      position.x = (((FLAG_POSITION*)pObject)->coords.x - g_player.p.x) - terrainMidX * TILE_UNITS;
      position.z = terrainMidY * TILE_UNITS - (((FLAG_POSITION*)pObject)->coords.y - g_player.p.z);
      position.y = ((FLAG_POSITION*)pObject)->coords.z;

      z = pie_RotProj(&position, &pixel);
#ifdef BUCKET_CLIP
      if (z > 0)
      {
        //particle use the image radius
        radius = pAssemblyPointIMDs[((FLAG_POSITION*)pObject)->factoryType][((FLAG_POSITION*)pObject)->factoryInc]->radius;
        radius *= SCALE_DEPTH;
        radius /= z;
        if ((pixel.x + radius < CLIP_LEFT) || (pixel.x - radius > CLIP_RIGHT) || (pixel.y + radius < CLIP_TOP) || (pixel.y - radius
          > CLIP_BOTTOM))
          z = -1;
      }
#endif
      break;

    default:
      break;
  }

  pie_MatEnd();

  return z;
}

SDWORD bucketCalculateState(const RENDER_TYPE objectType, void* pObject)
{
  SDWORD z = 0;
  iIMDShape* pie;

#ifdef BUCKET_CLIP
  if (bucketCalculateZ(objectType, pObject) < 0)
    return -1;
#endif

  switch (objectType)
  {
    case RENDER_EFFECT:
      switch (((EFFECT*)pObject)->group)
      {
        case EFFECT_WAYPOINT:
        case EFFECT_EXPLOSION:
        case EFFECT_CONSTRUCTION:
          pie = ((EFFECT*)pObject)->imd;
          z = NUM_BUCKETS - pie->texpage;
          break;

        case EFFECT_SMOKE:
        //				renderSmokeEffect(psEffect);
        case EFFECT_GRAVITON:
        //				renderGravitonEffect(psEffect);
        case EFFECT_BLOOD:
        //				renderBloodEffect(psEffect);
        case EFFECT_STRUCTURE:
        case EFFECT_DESTRUCTION: default:
          z = NUM_BUCKETS - 42;
          break;
      }
      break;
    case RENDER_DROID:
      pie = BODY_IMD(((DROID*)pObject), 0);
      z = NUM_BUCKETS - pie->texpage;
      break;
    case RENDER_STRUCTURE:
      pie = ((STRUCTURE*)pObject)->sDisplay.imd;
      z = NUM_BUCKETS - pie->texpage;
      break;
    case RENDER_FEATURE:
      pie = ((FEATURE*)pObject)->sDisplay.imd;
      z = NUM_BUCKETS - pie->texpage;
      break;
    case RENDER_PROXMSG:
      z = NUM_BUCKETS - 40;
      break;
    case RENDER_TILE:
      z = NUM_BUCKETS - 1;
      break;

    case RENDER_WATERTILE:
      z = NUM_BUCKETS - 1;
      break;

    case RENDER_PROJECTILE:
      pie = ((PROJ_OBJECT*)pObject)->psWStats->pInFlightGraphic;
      z = NUM_BUCKETS - pie->texpage;
      break;
    case RENDER_ANIMATION:
      pie = ((COMPONENT_OBJECT*)pObject)->psShape;
      z = NUM_BUCKETS - pie->texpage;
      break;
    case RENDER_DELIVPOINT:
      pie = pAssemblyPointIMDs[((FLAG_POSITION*)pObject)->factoryType][((FLAG_POSITION*)pObject)->factoryInc];
      z = NUM_BUCKETS - pie->texpage;
      break;
    default:
      break;
  }

  z *= (BUCKET_RANGE / NUM_BUCKETS);//stretch the dummy depth so its right when its compressed into the bucket array
  return z;
}

void testRender(void)
{
  pie_SetDepthBufferStatus(DEPTH_CMP_ALWAYS_WRT_OFF);
  //render test line
  pie_Line(CLIP_LEFT, CLIP_TOP, CLIP_RIGHT, CLIP_TOP, 2);
  pie_Line(CLIP_RIGHT, CLIP_TOP, CLIP_RIGHT, CLIP_BOTTOM, 2);
  pie_Line(CLIP_RIGHT, CLIP_BOTTOM, CLIP_LEFT, CLIP_BOTTOM, 2);
  pie_Line(CLIP_LEFT, CLIP_BOTTOM, CLIP_LEFT, CLIP_TOP, 2);

  pie_SetDepthBufferStatus(DEPTH_CMP_LEQ_WRT_ON);
}
