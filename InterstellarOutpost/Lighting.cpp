#include "pch.h"
#include "Lighting.h"
#include "Display3D.h"
#include "Environ.h"
#include "Transform.h"
#include "GTime.h"
#include "Map.h"
#include "pieFunc.h"
#include "pieState.h"

/*	The vector that holds the sun's lighting direction - planar */
iVector theSun;
uint32_t fogStatus = 0;
/*	Module function Prototypes */

uint32_t calcDistToTile(uint32_t tileX, uint32_t tileY, iVector* pos);
void colourTile(int32_t xIndex, int32_t yIndex, LIGHT_COLOUR colour, uint8_t percent);
//void	initLighting( void );
void normalsOnTile(uint32_t tileX, uint32_t tileY, uint32_t quadrant);
uint32_t numNormals;		// How many normals have we got?
iVector normals[8];		// Maximum 8 possible normals
extern void draw3dLine(iVector* src, iVector* dest, uint32_t col);

/*****************************************************************************/
/*
 * SOURCE
 */
/*****************************************************************************/

/*Rewrote the function so it takes parameters and also doesn't loop thru'
the map 4 times!*/
/*void initLighting( void )
{
UDWORD	i,j;
MAPTILE	*psTile;

	for(i=0; i<mapWidth; i++)
	{
		for(j=0; j<mapHeight; j++)
		{
			if (pie_Hardware())
			{
				mapTile(i,j)->illumination = 16;
			}
			else
			{
				mapTile(i,j)->illumination = 2;
			}
		}	
	}

	//for(i=2; i<mapHeight-2; i++)
	//{
	//	for(j=2; j<mapWidth-2; j++)
	//	{
	//		calcTileIllum(j,i);
	//	}
	//}

	for(i=1; i<mapHeight-1; i++)
	{
		for(j=1; j<mapWidth-1; j++)
		{
			calcTileIllum(j,i);
		}
	}

	for(i=0; i<mapWidth; i++)
	{
		for(j=0; j<mapHeight; j++)
		{
			if(i==0 || j==0 || i>=mapWidth-1 || j>=mapHeight-1)
			{
//				mapTile(i,j)->height = 0;
				psTile = mapTile(i,j);
				if(TERRAIN_TYPE(psTile) == TER_WATER)
				{
					psTile->texture = 0;
				}
			}
		}	
	}

	// Cheers to paul for this idea - works on PC too 
	//	Basically darkens down the tiles that are outside the scroll
	//	limits - thereby emphasising the cannot-go-there-ness of them 
	for(i=0; i<mapWidth; i++)
	{
		for(j=0; j<mapHeight; j++)
		{
			if(i<(scrollMinX+4) || i>(scrollMaxX-4) || j<(scrollMinY+4) || j>(scrollMaxY-4))
			{
				mapTile(i,j)->illumination/=3;
			}
		}
	}
}*/

//should do the same as above except cuts down on the loop count!
//By passing in params - it means that if the scroll limits are changed mid-mission
//we can re-do over the area that hasn't been seen
void initLighting(uint32_t x1, uint32_t y1, uint32_t x2, uint32_t y2)
{
  //quick check not trying to go off the map - don't need to check for < 0 since UWORD's!!
  if (x1 > mapWidth || x2 > mapWidth || y1 > mapHeight || y2 > mapHeight)
  {
    Fatal("initLighting: coords off edge of map");
    return;
  }

  for (uint32_t i = x1; i < x2; i++)
    for (uint32_t j = y1; j < y2; j++)
    {
      MAPTILE* psTile = mapTile(i, j);
      //always make the edge tiles dark
      if (i == 0 || j == 0 || i >= mapWidth - 1 || j >= mapHeight - 1)
      {
          psTile->illumination = 16;

        //give water tiles at edge of map a border
        if (TERRAIN_TYPE(psTile) == TER_WATER)
          psTile->texture = 0;
      }
      else
        calcTileIllum(i, j);
      // Cheers to paul for this idea - works on PC too 
      //	Basically darkens down the tiles that are outside the scroll
      //	limits - thereby emphasising the cannot-go-there-ness of them 
      if (static_cast<int32_t>(i) < (scrollMinX + 4) || static_cast<int32_t>(i) > (scrollMaxX - 4) || static_cast<int32_t>(j) < (scrollMinY + 4) ||
        static_cast<int32_t>(j) > (scrollMaxY - 4))
        psTile->illumination /= 3;
    }
}

void calcTileIllum(uint32_t tileX, uint32_t tileY)
{
  iVector finalVector;

  numNormals = 0;
  /* Quadrants look like:-
        
          *
          *
      0	  *    1
          *
          *
    **********V**********
          *
          *
      3	  *	   2
          *
          *
  */

  /* Do quadrant 0 - tile that's above and left*/
  normalsOnTile(tileX - 1, tileY - 1, 0);

  /* Do quadrant 1 - tile that's above and right*/
  normalsOnTile(tileX, tileY - 1, 1);

  /* Do quadrant 2 - tile that's down and right*/
  normalsOnTile(tileX, tileY, 2);

  /* Do quadrant 3 - tile that's down and left*/
  normalsOnTile(tileX - 1, tileY, 3);

  /* The number or normals that we got is in numNormals*/
  finalVector.x = finalVector.y = finalVector.z = 0;

  for (uint32_t i = 0; i < numNormals; i++)
  {
    finalVector.x += normals[i].x;
    finalVector.y += normals[i].y;
    finalVector.z += normals[i].z;
  }
  pie_VectorNormalise(&finalVector);
  pie_VectorNormalise(&theSun);

  // Dot product of normalized vectors (both scaled by 1000 from pie_VectorNormalise)
  // Result is in range [-1000000, 1000000], divide by 1000 to get [-1000, 1000]
  int32_t dotProduct = (finalVector.x * theSun.x + finalVector.y * theSun.y + finalVector.z * theSun.z) / 1000;

  // Convert to illumination value (0-255)
  // dotProduct is now in range [-1000, 1000], take absolute and scale
  uint32_t val = static_cast<uint32_t>(std::abs(dotProduct)) / 4;
  if (val == 0)
    val = 1;
  if (val > 254)
    val = 254;
  mapTile(tileX, tileY)->illumination = static_cast<uint8_t>(val);
}

void normalsOnTile(uint32_t tileX, uint32_t tileY, uint32_t quadrant)
{
  uint32_t normalsFound = 0;
  iVector corner1, corner2, corner3;
  MAPTILE* psTile,* tileRight,* tileDownRight,* tileDown;
  int32_t rMod, drMod, dMod, nMod;

  /* Get a pointer to our tile */
  psTile = mapTile(tileX, tileY);

  /* And to the ones to the east, south and southeast of it */
  tileRight = mapTile(tileX + 1, tileY);
  tileDownRight = mapTile(tileX + 1, tileY + 1);
  tileDown = mapTile(tileX, tileY + 1);

  if (TERRAIN_TYPE(psTile) == TER_WATER)
  {
    nMod = 100 + (2 * environGetData(tileX, tileY));
    rMod = 100 + (2 * environGetData(tileX + 1, tileY));
    drMod = 100 + (2 * environGetData(tileX + 1, tileY + 1));
    dMod = 100 + (2 * environGetData(tileX, tileY + 1));
  }
  else
    nMod = rMod = drMod = dMod = 0;

  switch (quadrant)
  {
    case 0:
    case 2:
      /* Is it flipped? In this case one triangle  */
      //		if(psTile->triangleFlip)
      if (TRI_FLIPPED(psTile))
      {
        if (quadrant == 0)
        {
          corner1.x = (tileX + 1) << TILE_SHIFT;
          corner1.y = tileY << TILE_SHIFT;
          corner1.z = tileRight->height - rMod;

          corner2.x = (tileX + 1) << TILE_SHIFT;
          corner2.y = (tileY + 1) << TILE_SHIFT;
          corner2.z = tileDownRight->height - drMod;

          corner3.x = tileX << TILE_SHIFT;
          corner3.y = (tileY + 1) << TILE_SHIFT;
          corner3.z = tileDown->height - dMod;
          pie_SurfaceNormal(&corner1, &corner2, &corner3, &normals[numNormals++]);
        }
        else
        {
          corner1.x = tileX << TILE_SHIFT;
          corner1.y = tileY << TILE_SHIFT;
          corner1.z = psTile->height - nMod;

          corner2.x = (tileX + 1) << TILE_SHIFT;
          corner2.y = tileY << TILE_SHIFT;
          corner2.z = tileRight->height - rMod;

          corner3.x = tileX << TILE_SHIFT;
          corner3.y = (tileY + 1) << TILE_SHIFT;
          corner3.z = tileDown->height - dMod;
          pie_SurfaceNormal(&corner1, &corner2, &corner3, &normals[numNormals++]);
        }
      }
      else
      {
        /* Otherwise, it's not flipped and so two triangles*/
        corner1.x = tileX << TILE_SHIFT;
        corner1.y = tileY << TILE_SHIFT;
        corner1.z = psTile->height - nMod;

        corner2.x = (tileX + 1) << TILE_SHIFT;
        corner2.y = tileY << TILE_SHIFT;
        corner2.z = tileRight->height - rMod;

        corner3.x = (tileX + 1) << TILE_SHIFT;
        corner3.y = (tileY + 1) << TILE_SHIFT;
        corner3.z = tileDownRight->height - drMod;
        pie_SurfaceNormal(&corner1, &corner2, &corner3, &normals[numNormals++]);

        corner1.x = tileX << TILE_SHIFT;
        corner1.y = tileY << TILE_SHIFT;
        corner1.z = psTile->height - nMod;

        corner2.x = (tileX + 1) << TILE_SHIFT;
        corner2.y = (tileY + 1) << TILE_SHIFT;
        corner2.z = tileDownRight->height - drMod;

        corner3.x = tileX << TILE_SHIFT;
        corner3.y = (tileY + 1) << TILE_SHIFT;
        corner3.z = tileDown->height - dMod;
        pie_SurfaceNormal(&corner1, &corner2, &corner3, &normals[numNormals++]);
      }
      break;
    case 1:
    case 3:
      /* Is it flipped? In this case two triangles  */
      //		if(psTile->triangleFlip)
      if (TRI_FLIPPED(psTile))
      {
        corner1.x = tileX << TILE_SHIFT;
        corner1.y = tileY << TILE_SHIFT;
        corner1.z = psTile->height - nMod;

        corner2.x = (tileX + 1) << TILE_SHIFT;
        corner2.y = tileY << TILE_SHIFT;
        corner2.z = tileRight->height - rMod;

        corner3.x = tileX << TILE_SHIFT;
        corner3.y = (tileY + 1) << TILE_SHIFT;
        corner3.z = tileDown->height - dMod;
        pie_SurfaceNormal(&corner1, &corner2, &corner3, &normals[numNormals++]);

        corner1.x = (tileX + 1) << TILE_SHIFT;
        corner1.y = tileY << TILE_SHIFT;
        corner1.z = tileRight->height - rMod;

        corner2.x = (tileX + 1) << TILE_SHIFT;
        corner2.y = (tileY + 1) << TILE_SHIFT;
        corner2.z = tileDownRight->height - drMod;

        corner3.x = tileX << TILE_SHIFT;
        corner3.y = (tileY + 1) << TILE_SHIFT;
        corner3.z = tileDown->height - dMod;
        pie_SurfaceNormal(&corner1, &corner2, &corner3, &normals[numNormals++]);
      }
      else
      {
        if (quadrant == 1)
        {
          corner1.x = tileX << TILE_SHIFT;
          corner1.y = tileY << TILE_SHIFT;
          corner1.z = psTile->height - nMod;

          corner2.x = (tileX + 1) << TILE_SHIFT;
          corner2.y = (tileY + 1) << TILE_SHIFT;
          corner2.z = tileDownRight->height - drMod;

          corner3.x = tileX << TILE_SHIFT;
          corner3.y = (tileY + 1) << TILE_SHIFT;
          corner3.z = tileDown->height - dMod;
          pie_SurfaceNormal(&corner1, &corner2, &corner3, &normals[numNormals++]);
        }
        else
        {
          corner1.x = tileX << TILE_SHIFT;
          corner1.y = tileY << TILE_SHIFT;
          corner1.z = psTile->height - nMod;

          corner2.x = (tileX + 1) << TILE_SHIFT;
          corner2.y = tileY << TILE_SHIFT;
          corner2.z = tileRight->height - rMod;

          corner3.x = (tileX + 1) << TILE_SHIFT;
          corner3.y = (tileY + 1) << TILE_SHIFT;
          corner3.z = tileDownRight->height - drMod;
          pie_SurfaceNormal(&corner1, &corner2, &corner3, &normals[numNormals++]);
        }
      }
      break;
    default: ASSERT_TEXT(false,"Invalid quadrant in lighting code");
  } // end switch
}

void processLight(LIGHT* psLight)
{
  /* Firstly - there's no point processing lights that are off the grid */
  if (clipXY(psLight->position.x, psLight->position.z) == false)
    return;

  int32_t tileX = psLight->position.x / TILE_UNITS;
  int32_t tileY = psLight->position.z / TILE_UNITS;

  int32_t rangeSkip = (psLight->range * psLight->range);
  rangeSkip *= 2;
  rangeSkip = static_cast<uint32_t>(sqrt(rangeSkip));
  rangeSkip /= TILE_UNITS;
  rangeSkip += 1;
  /* Rough guess? */
  int32_t startX = tileX - rangeSkip;
  int32_t endX = tileX + rangeSkip;
  int32_t startY = tileY - rangeSkip;
  int32_t endY = tileY + rangeSkip;

  /* Clip to grid limits */
  if (startX < 0)
    startX = 0;
  else if (startX > static_cast<int32_t>(mapWidth - 1))
    startX = mapWidth - 1;
  if (endX < 0)
    endX = 0;
  else if (endX > static_cast<int32_t>(mapWidth - 1))
    endX = mapWidth - 1;

  /* Clip to grid limits */
  if (startY < 0)
    startY = 0;
  else if (startY > static_cast<int32_t>(mapHeight - 1))
    startY = mapHeight - 1;
  if (endY < 0)
    endY = 0;
  else if (endY > static_cast<int32_t>(mapHeight - 1))
    endY = mapHeight - 1;

  for (int32_t i = startX; i <= endX; i++)
    for (int32_t j = startY; j <= endY; j++)
    {
      int32_t distToCorner = calcDistToTile(i, j, &psLight->position);
      /* If we're inside the range of the light */
      if (distToCorner < static_cast<int32_t>(psLight->range))
      {
        /* Find how close we are to it */
        uint32_t percent = 100 - PERCENT(distToCorner, psLight->range);
        int32_t xIndex = i - playerXTile;
        int32_t yIndex = j - playerZTile;
        // Might go off the grid for light ranges > one tile
        //					if(i<visibleXTiles && j<visibleYTiles && i>=0 && j>=0)
        if (xIndex >= 0 && yIndex >= 0 && xIndex < static_cast<int32_t>(visibleXTiles) && yIndex < static_cast<int32_t>(visibleYTiles))
          colourTile(xIndex, yIndex, static_cast<LIGHT_COLOUR>(psLight->colour), static_cast<uint8_t>(2 * percent));
      }
    }
}

uint32_t calcDistToTile(uint32_t tileX, uint32_t tileY, iVector* pos)
{
  /* The coordinates of the tile corner */
  uint32_t x1 = tileX * TILE_UNITS;
  uint32_t y1 = map_TileHeight(tileX, tileY);
  uint32_t z1 = tileY * TILE_UNITS;

  /* The coordinates of the position */
  uint32_t x2 = pos->x;
  uint32_t y2 = pos->y;
  uint32_t z2 = pos->z;

  uint32_t xDif = fabs(x1 - x2);
  uint32_t yDif = fabs(y1 - y2);
  uint32_t zDif = fabs(z1 - z2);

  uint32_t total = (xDif * xDif) + (yDif * yDif) + (zDif * zDif);
  return static_cast<uint32_t>(sqrt(total));
}

void colourTile(int32_t xIndex, int32_t yIndex, LIGHT_COLOUR colour, uint8_t percent)
{
  ASSERT_TEXT(xIndex<LAND_XGRD,"X Colour Value out of range (above) for lighting");
  ASSERT_TEXT(yIndex<LAND_YGRD,"Y Colour Value out of range (above)for lighting");
  ASSERT_TEXT(xIndex>=0,"X Colour Value out of range (below) for lighting");
  ASSERT_TEXT(yIndex>=0,"Y Colour Value out of range (below )for lighting");

  switch (colour)
  {
    case LIGHT_RED:
      /* And add that to the lighting value */
      if (tileScreenInfo[yIndex][xIndex].light.byte.r + percent <= 255)
        tileScreenInfo[yIndex][xIndex].light.byte.r += percent;
      else
        tileScreenInfo[yIndex][xIndex].light.byte.r = 255;
      break;
    case LIGHT_GREEN:
      /* And add that to the lighting value */
      if (tileScreenInfo[yIndex][xIndex].light.byte.g + percent <= 255)
        tileScreenInfo[yIndex][xIndex].light.byte.g += percent;
      else
        tileScreenInfo[yIndex][xIndex].light.byte.g = 255;
      break;
    case LIGHT_BLUE:
      /* And add that to the lighting value */
      if (tileScreenInfo[yIndex][xIndex].light.byte.b + percent <= 255)
        tileScreenInfo[yIndex][xIndex].light.byte.b += percent;
      else
        tileScreenInfo[yIndex][xIndex].light.byte.b = 255;
      break;
    case LIGHT_YELLOW:
      /* And add that to the lighting value */
      if (tileScreenInfo[yIndex][xIndex].light.byte.r + percent <= 255)
      {
        tileScreenInfo[yIndex][xIndex].light.byte.r += percent;
        tileScreenInfo[yIndex][xIndex].light.byte.g += percent;
      }
      else
      {
        tileScreenInfo[yIndex][xIndex].light.byte.r = 255;
        tileScreenInfo[yIndex][xIndex].light.byte.g = 255;
      }
      break;
    case LIGHT_WHITE:
      /* And add that to the lighting value */
      if (tileScreenInfo[yIndex][xIndex].light.byte.r + percent <= 255)
      {
        tileScreenInfo[yIndex][xIndex].light.byte.r += percent;
        tileScreenInfo[yIndex][xIndex].light.byte.g += percent;
        tileScreenInfo[yIndex][xIndex].light.byte.b += percent;
      }
      else
      {
        tileScreenInfo[yIndex][xIndex].light.byte.r = 255;
        tileScreenInfo[yIndex][xIndex].light.byte.g = 255;
        tileScreenInfo[yIndex][xIndex].light.byte.b = 255;
      }
      break;
    default: ASSERT_TEXT(false,"Weirdy colour of light attempted");
      break;
  }
}

//three fog modes, background fog, distance fog, ground mist 



#define UMBRA_RADIUS 384
#define FOG_RADIUS 384   //256 too abrupt at edges 
#define FOG_START 3000   // Increased from 1500 - fog starts much further away
#define FOG_RATE 40      // Increased from 20 - fog fades much more gradually

#define MIN_DROID_LIGHT_LEVEL	96
#define	DROID_SEEK_LIGHT_SPEED	2

void calcDroidIllumination(DROID* psDroid)
{
  uint32_t lightVal;	// sum of light vals

  /* Establish how long the last game frame took */
  float fraction = MAKEFRACT(frameTime) / GAME_TICKS_PER_SEC;

  /* See if the droid's at the edge of the map */
  uint32_t tileX = psDroid->x / TILE_UNITS;
  uint32_t tileY = psDroid->y / TILE_UNITS;
  /* Are we at the edge */
  if (tileX <= 1 || tileX >= mapWidth - 2 || tileY <= 1 || tileY >= mapHeight - 2)
  {
    lightVal = mapTile(tileX, tileY)->illumination;
    lightVal += MIN_DROID_LIGHT_LEVEL;
  }
  else
  {
    lightVal = mapTile(tileX, tileY)->illumination +		 //	
        mapTile(tileX - 1, tileY)->illumination +	 //		 *
        mapTile(tileX, tileY - 1)->illumination +	 //		***		pattern
        mapTile(tileX + 1, tileY)->illumination +	 //		 *
        mapTile(tileX + 1, tileY + 1)->illumination;	 //
    lightVal /= 5;
    lightVal += MIN_DROID_LIGHT_LEVEL;
  }

  /* Saturation */
  if (lightVal > 255)
    lightVal = 255;
  uint32_t presVal = psDroid->illumination;
  float adjust = MAKEFRACT(lightVal) - MAKEFRACT(presVal);
  adjust *= (fraction * DROID_SEEK_LIGHT_SPEED);
  uint32_t retVal = presVal + MAKEINT(adjust);
  if (retVal > 255)
    retVal = 255;
  psDroid->illumination = static_cast<uint8_t>(retVal);
}

//#define EDGE_FOG

uint32_t lightDoFogAndIllumination(uint8_t brightness, int32_t dx, int32_t dz, uint32_t* pSpecular)
{
  int32_t umbra;
  PIELIGHT lighting, specular;
  int32_t depth = 0;
  int32_t fog = 0;

  int32_t distance = static_cast<int32_t>(sqrt(dx * dx + dz * dz));

  int32_t penumbraRadius = (visibleXTiles / 2) << TILE_SHIFT;

  int32_t umbraRadius = penumbraRadius - UMBRA_RADIUS;

  if (distance < umbraRadius)
    umbra = 255;
  else if (distance > penumbraRadius)
    umbra = 0;
  else
    umbra = 255 - (((distance - umbraRadius) * 255) / (UMBRA_RADIUS));

  if ((distance) < 32)
    depth = 1;

  if ((fogStatus & FOG_DISTANCE) || (fogStatus & FOG_BACKGROUND))
    //add fog
    if (pie_GetFogEnabled())
    {
      float cosA = COS(g_player.r.y);
      float sinA = SIN(g_player.r.y);
      depth = static_cast<int32_t>(sinA * dx + cosA * dz);
      depth += FOG_START;
      depth /= FOG_RATE;
    }

  if (fogStatus & FOG_DISTANCE)
    //add fog
    if (pie_GetFogEnabled())
    {
      if (!(fogStatus & FOG_BACKGROUND))//black penumbra so fade fog effect
        fog = depth - (255 - umbra);
      else
        fog = depth;
      if (fog < 0)
        fog = 0;
      else if (fog > 255)
        fog = 255;
    }

  if ((fogStatus & FOG_BACKGROUND) && (pie_GetFogEnabled()))
  {
    //fog the umbra but only for distant points
    if (depth > static_cast<float>(-0.1))
    {
      fog = fog + (255 - umbra);
      if (fog > 255)
        fog = 255;
      if (fog < 0)
        fog = 0;
    }
  }
  else
    brightness = pie_ByteScale(brightness, static_cast<uint8_t>(umbra));

  // D3D9 hardware fog with FOGTABLEMODE=NONE on pre-transformed vertices reads
  // the fog factor from per-vertex specular alpha, where alpha=255 means the
  // vertex is fully visible (no fog) and alpha=0 means full fog colour. The
  // depth-based `fog` value computed above is the opposite convention (0=near,
  // 255=far), so invert it on the way out.
  if (fog == 0)
  {
    specular.byte.a = 0xFF;
    specular.byte.r = 0;
    specular.byte.g = 0;
    specular.byte.b = 0;
    *pSpecular = specular.argb;
  }
  else
  {
    specular.byte.a = static_cast<uint8_t>(255 - fog);
    specular.byte.r = 0;
    specular.byte.g = 0;
    specular.byte.b = 0;
    *pSpecular = specular.argb;
  }
  lighting.byte.a = UINT8_MAX;
  lighting.byte.r = brightness;
  lighting.byte.g = brightness;
  lighting.byte.b = brightness;
  return lighting.argb;
}
