/*
 * Levels.h
 *
 * Control the data loading for game levels
 *
 */
#ifndef _levels_h
#define _levels_h

// maximum number of WRF/WDG files
#define LEVEL_MAXFILES	9

// types of level datasets

enum _level_type
{
  LDS_COMPLETE,		// all data required for a stand alone level
  LDS_CAMPAIGN,		// the data set for a campaign (no map data)
  LDS_CAMSTART,		// mapdata for the start of a campaign
#ifndef COVERMOUNT
  LDS_CAMCHANGE,		// data for changing between levels
  LDS_EXPAND,			// extra data for expanding a campaign map
#endif

  LDS_BETWEEN,		// pause between missions
  LDS_MKEEP,			// off map mission (extra map data)

#ifndef COVERMOUNT
  LDS_MCLEAR,			// off map mission (extra map data)
  LDS_EXPAND_LIMBO,   // expand campaign map using droids held in apsLimboDroids
  LDS_MKEEP_LIMBO,    // off map saving any droids (selectedPlayer) at end into apsLimboDroids
#endif
  LDS_NONE,			//flags when not got a mission to go back to or when 
  //already on one - ****LEAVE AS LAST ONE****
};

using LEVEL_TYPE = uint32_t;

// the WRF/WDG files needed for a particular level
// the WRF/WDG files needed for a particular level

struct LEVEL_DATASET
{
  int16_t type;							// type of map
  int16_t players;						// number of players for the map
  int16_t game;							// index of WRF/WDG that loads the scenario file
  char* pName;							// title for the level
  char* apDataFiles[LEVEL_MAXFILES];	// the WRF/WDG files for the level
  // in load order
  struct LEVEL_DATASET* psBaseData;		// LEVEL_DATASET that must be loaded for this level to load
  struct LEVEL_DATASET* psChange;		// LEVEL_DATASET used when changing to this level from another

  struct LEVEL_DATASET* psNext;
};


// the current level descriptions
extern LEVEL_DATASET* psLevels;

// parse a level description data file
bool levParse(const std::wstring& levelData);

bool levInitialize(void);

// shutdown the level system
void levShutDown(void);

// load up the base data set for a level (used by savegames)
bool levLoadBaseData(const char* pName);

// load up the data for a level
bool levLoadData(const char* pName, char* pSaveName, int32_t saveType);

// find the level dataset
bool levFindDataSet(const char* pName, LEVEL_DATASET** ppsDataSet);

// free the currently loaded dataset
bool levReleaseAll(void);

// free the data for the current mission
bool levReleaseMissionData(void);

//get the type of level currently being loaded of GTYPE type
int32_t getLevelLoadType(void);

const char* getLevelName(void);

#endif
