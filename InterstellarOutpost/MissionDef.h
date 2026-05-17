#pragma once

//mission types

//used to set the reinforcement time on hold whilst the Transporter is unable to land
//hopefully they'll never need to set it this high for other reasons!
#define SCR_LZ_COMPROMISED_TIME     999999
//this is used to compare the value passed in from the scripts with which is multiplied by 100
#define LZ_COMPROMISED_TIME         99999900
#include "power.h"
#include "FeatureDef.h"

struct LANDING_ZONE
{
  uint8_t x1;
  uint8_t y1;
  uint8_t x2;
  uint8_t y2;
};

//storage structure for values that need to be kept between missions
struct MISSION
{
  //MISSION_TYPE		type;							//defines which start and end functions to use
  uint32_t type;							//defines which start and end functions to use - see levels_type in levels.h
  MAPTILE* psMapTiles;					//the original mapTiles
  TILE_COORD* aMapLinePoints;				//the original mapLinePoints
  uint32_t mapWidth;						//the original mapWidth
  uint32_t mapHeight;						//the original mapHeight
  struct GATEWAY* psGateways;					//the gateway list
  uint8_t** apRLEZones;					//the RLE map zones
  int32_t gwNumZones;						//the number of map zones
  uint8_t* aNumEquiv;						//zone equivalence data
  uint8_t** apEquivZones;
  uint8_t* aZoneReachable;
  uint32_t scrollMinX;						//scroll coords for original map
  uint32_t scrollMinY;
  uint32_t scrollMaxX;
  uint32_t scrollMaxY;
  ObjectList<STRUCTURE> apsStructLists[MAX_PLAYERS];	//original object lists
  ObjectList<DROID> apsDroidLists[MAX_PLAYERS];
  ObjectList<FEATURE> apsFeatureLists[MAX_PLAYERS];
  //struct PROXIMITY_DISPLAY	*apsProxDisp[MAX_PLAYERS];
  FLAG_POSITION* apsFlagPosLists[MAX_PLAYERS];
  PLAYER_POWER asPower[MAX_PLAYERS];

  uint32_t startTime;			//time the mission started
  int32_t time;				//how long the mission can last
  // < 0 = no limit
  int32_t ETA;				//time taken for reinforcements to arrive
  // < 0 = none allowed
  uint32_t cheatTime;			//time the cheating started (mission time-wise!)

  //LANDING_ZONE		homeLZ;
  uint16_t homeLZ_X;           //selectedPlayer's LZ x and y
  uint16_t homeLZ_Y;
  int32_t playerX;			//original view position
  int32_t playerY;

  /* transporter entry/exit tiles */
  uint16_t iTranspEntryTileX[MAX_PLAYERS];
  uint16_t iTranspEntryTileY[MAX_PLAYERS];
  uint16_t iTranspExitTileX[MAX_PLAYERS];
  uint16_t iTranspExitTileY[MAX_PLAYERS];
};

