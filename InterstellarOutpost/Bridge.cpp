#include "pch.h"
#include "Bridge.h"
#include "Display3D.h"
#include "Effects.h"
#include "Transform.h"
#include "HCI.h"
#include "ivisdef.h"
#include "Map.h"
#include "MapDisplay.h"
#include "piedef.h"

/* 
Bridge.c
Alex McLean, Pumpkin Studios EIDOS Interactive, 1998.
Handles rendering and placement of bridging sections for
traversing water and ravines?! My guess is this won't make it into
the final game, but we'll see...
*/

/* 
Returns TRUE or FALSE as to whether a bridge is valid.
For it to be TRUE - all intervening points must be lower than the start
and end points. We can also check other stuff here like what it's going
over. Also, it has to be between a minimum and maximum length and 
one of the axes must share the same values.
*/
bool bridgeValid(uint32_t startX, uint32_t startY, uint32_t endX, uint32_t endY)
{
  /* Establish axes allignment */
  bool xBridge = ((startX == endX) ? true : false);
  bool yBridge = ((startY == endY) ? true : false);

  /* At least one axis must be constant */
  if (!xBridge && !yBridge)
    /*	Bridge isn't straight - this shouldn't have been passed
			in, but better safe than sorry! */
    return (false);

  /* Get the bridge length */
  uint32_t bridgeLength = (xBridge ? fabs(startY - endY) : fabs(startX - endX));

  /* check it's not too long or short */
  if (bridgeLength < MINIMUM_BRIDGE_SPAN || bridgeLength > MAXIMUM_BRIDGE_SPAN)
    /* Cry out */
    return (false);

  /*	Check intervening tiles to see if they're lower 
	so first get the start and end heights */
  uint32_t startHeight = mapTile(startX, startY)->height;
  uint32_t endHeight = mapTile(endX, endY)->height;

  /*	
    Don't whinge about this piece of code please! It's nice and short
    and is called very infrequently. Could be made slightly faster. 
  */
  for (uint32_t i = (xBridge ? (std::min(startY, endY)) : (std::min(startX, endX))); i < (xBridge ? (std::max(startY, endY)) : (std::max(startX, endX))); i++)
  {
    /* Get the height of a bridge section */
    uint32_t sectionHeight = mapTile((xBridge ? startX : startY), i)->height;
    /* Is it higher than BOTH end points? */
    if (sectionHeight > std::max(startHeight, endHeight))
      /* Cry out */
      return (false);
  }
  /* Everything's just fine */
  return (true);
}

/*	
	This function will actually draw a wall section 
	Slightly different from yer basic structure draw in that
	it's not alligned to the terrain as bridge sections sit
	at a height stored in their structure - as they're above the ground
	and wouldn't be much use if they weren't, bridge wise.
*/
bool renderBridgeSection(const STRUCTURE* _psStructure)
{
  //iIMDShape		*imd;
  iVector dv;

  /* Bomb out if it's not visible and there's no active god mode */
  if (!_psStructure->visible[selectedPlayer] && !godMode)
    return (false);

  /* Get it's x and y coordinates so we don't have to deref. struct later */
  int32_t structX = _psStructure->x;
  int32_t structY = _psStructure->y;
  int32_t structZ = _psStructure->z;

  /* Establish where it is in the world */
  dv.x = (structX - g_player.p.x) - terrainMidX * TILE_UNITS;
  dv.z = terrainMidY * TILE_UNITS - (structY - g_player.p.z);
  dv.y = structZ;

  SetBSPObjectPos(structX, dv.y, structY);	// world x,y,z coord of structure ... this is needed for the BSP code

  /* Push the indentity matrix */
  Transform::Push();

  /* Translate */
  Transform::Translate(dv.x, dv.y, dv.z);

  /* Get the x,z translation components */
  int32_t rx = g_player.p.x & (TILE_UNITS - 1);
  int32_t rz = g_player.p.z & (TILE_UNITS - 1);

  /* Translate */
  Transform::Translate(rx, 0, -rz);

  pie_Draw3DShape(_psStructure->sDisplay.imd, 0, 0, pie_DROID_BRIGHT_LEVEL, 0, 0, 0);

  Transform::Pop();
  return (true);
}

/*
	This will work out all the info you need about the bridge including
	length - height to set sections at in order to allign to terrain and
	what you need to alter start and end terrain heights by to establish to
	connection.
*/
void getBridgeInfo(uint32_t startX, uint32_t startY, uint32_t endX, uint32_t endY, BRIDGE_INFO* info)
{
  /* Copy over the location coordinates */
  info->startX = startX;
  info->startY = startY;
  info->endX = endX;
  info->endY = endY;

  /* Get the heights of the start and end positions */
  uint32_t startHeight = map_TileHeight(startX, startY);
  uint32_t endHeight = map_TileHeight(endX, endY);

  /* Find out which is higher */
  bool startHigher = (startHeight >= endHeight ? true : false);

  /* If the start position is higher */
  if (startHigher)
  {
    /* Inform structure */
    info->startHighest = true;

    /* And the end position needs raising */
    info->heightChange = startHeight - endHeight;
  }
  /* Otherwise, the end position is lower */
  else
  {
    /* Inform structure */
    info->startHighest = false;
    /* So we need to raise the start position */
    info->heightChange = endHeight - startHeight;
  }

  /* Establish axes allignment */
  /* Only one of these can occur otherwise
  bridge is one square big */
  bool xBridge = ((startX == endX) ? true : false);
  bool yBridge = ((startY == endY) ? true : false);

  /* 
    Set the bridge's height.
    Note that when the bridge is built BOTH tile heights need
    to be set to the agreed value on their bridge trailing edge 
    (x,y) and (x,y+1) is constant X and (x,y) and (x+1,y) if constant
    Y
  */
  if (startHigher)
    info->bridgeHeight = map_TileHeight(startX, startY);
  else
    info->bridgeHeight = map_TileHeight(endX, endY);

  /* We've got a bridge of constant X */
  if (xBridge)
  {
    info->bConstantX = true;
    info->bridgeLength = fabs(startY - endY);
  }
  /* We've got a bridge of constant Y */
  else if (yBridge)
  {
    info->bConstantX = false;
    info->bridgeLength = fabs(startX - endX);
  }
  else
    Fatal("Weirdy Bridge requested - no axes allignment");
}

void testBuildBridge(uint32_t startX, uint32_t startY, uint32_t endX, uint32_t endY)
{
  BRIDGE_INFO bridge;
  uint32_t i;
  iVector dv;

  if (bridgeValid(startX, startY, endX, endY))
  {
    getBridgeInfo(startX, startY, endX, endY, &bridge);
    if (bridge.bConstantX)
      for (i = std::min(bridge.startY, bridge.endY); i < (std::max(bridge.startY, bridge.endY) + 1); i++)
      {
        dv.x = ((bridge.startX * 128) + 64);
        dv.z = ((i * 128) + 64);
        dv.y = bridge.bridgeHeight;
        addEffect(&dv, EFFECT_SMOKE, SMOKE_TYPE_DRIFTING,false, nullptr, 0);
        //				addExplosion(&dv,TYPE_EXPLOSION_SMOKE_CLOUD,NULL);
      }
    else
      for (i = std::min(bridge.startX, bridge.endX); i < (std::max(bridge.startX, bridge.endX) + 1); i++)
      {
        dv.x = ((i * 128) + 64);
        dv.z = ((bridge.startY * 128) + 64);
        dv.y = bridge.bridgeHeight;
        addEffect(&dv, EFFECT_SMOKE, SMOKE_TYPE_DRIFTING,false, nullptr, 0);
        //				addExplosion(&dv,TYPE_EXPLOSION_SMOKE_CLOUD,NULL);
      }
    /* Flatten the start tile */
    setTileHeight(bridge.startX, bridge.startY, bridge.bridgeHeight);
    setTileHeight(bridge.startX, bridge.startY + 1, bridge.bridgeHeight);
    setTileHeight(bridge.startX + 1, bridge.startY, bridge.bridgeHeight);
    setTileHeight(bridge.startX + 1, bridge.startY + 1, bridge.bridgeHeight);

    /* Flatten the end tile */
    setTileHeight(bridge.endX, bridge.endY, bridge.bridgeHeight);
    setTileHeight(bridge.endX, bridge.endY + 1, bridge.bridgeHeight);
    setTileHeight(bridge.endX + 1, bridge.endY, bridge.bridgeHeight);
    setTileHeight(bridge.endX + 1, bridge.endY + 1, bridge.bridgeHeight);
  }
  else
  {
    getBridgeInfo(startX, startY, endX, endY, &bridge);
    if (bridge.bConstantX)
      for (i = std::min(bridge.startY, bridge.endY); i < (std::max(bridge.startY, bridge.endY) + 1); i++)
      {
        dv.x = ((bridge.startX * 128) + 64);
        dv.z = ((i * 128) + 64);
        dv.y = bridge.bridgeHeight;
        addEffect(&dv, EFFECT_EXPLOSION, EXPLOSION_TYPE_SMALL,false, nullptr, 0);
        //				addExplosion(&dv,TYPE_EXPLOSION_MED,NULL);
      }
    else
      for (i = std::min(bridge.startX, bridge.endX); i < (std::max(bridge.startX, bridge.endX) + 1); i++)
      {
        dv.x = ((i * 128) + 64);
        dv.z = ((bridge.startY * 128) + 64);
        dv.y = bridge.bridgeHeight;
        addEffect(&dv, EFFECT_EXPLOSION, EXPLOSION_TYPE_SMALL,false, nullptr, 0);
        //				addExplosion(&dv,TYPE_EXPLOSION_MED,NULL);
      }
  }
}
