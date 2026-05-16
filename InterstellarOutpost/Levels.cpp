#include "pch.h"
#include "Levels.h"
#include "Data.h"
#include "HCI.h"
#include "Init.h"
#include "Json.h"
#include "Script.h"
#include "ScriptTabs.h"
#include "game.h"
#include "ivi.h"
#include "mission.h"

// minimum type number for a type instruction
#define MULTI_TYPE_START	10

// block ID number start for the current level data (as opposed to a dataset)
#define CURRENT_DATAID		LEVEL_MAXFILES

static char currentLevelName[32];

// the current level descriptions
LEVEL_DATASET* psLevels;

// the currently loaded data set
LEVEL_DATASET* psBaseData;
LEVEL_DATASET* psCurrLevel;

// dummy level data for single WRF loads
LEVEL_DATASET sSingleWRF;

SDWORD levelLoadType;

// initialise the level system
BOOL levInitialize(void)
{
  psLevels = nullptr;
  psBaseData = nullptr;
  psCurrLevel = nullptr;

  return TRUE;
}

SDWORD getLevelLoadType(void) { return levelLoadType; }

// shutdown the level system
void levShutDown(void)
{
  while (psLevels)
  {
    FREE(psLevels->pName);
    for (SDWORD i = 0; i < LEVEL_MAXFILES; i++)
      if (psLevels->apDataFiles[i] != nullptr)
        FREE(psLevels->apDataFiles[i]);
    LEVEL_DATASET* psNext = psLevels->psNext;
    FREE(psLevels);
    psLevels = psNext;
  }
}

// find the level dataset
BOOL levFindDataSet(const char* pName, LEVEL_DATASET** ppsDataSet)
{
  for (LEVEL_DATASET* psNewLevel = psLevels; psNewLevel; psNewLevel = psNewLevel->psNext)
    if (psNewLevel->pName != nullptr)
      if (strcmp(psNewLevel->pName, pName) == 0)
      {
        *ppsDataSet = psNewLevel;
        return TRUE;
      }

  return FALSE;
}

// map a JSON "kind" string to a level dataset type; returns false if unknown
static bool levSetKind(LEVEL_DATASET* psDataSet, const std::string& kind)
{
  if (kind == "level") { psDataSet->type = LDS_COMPLETE; return true; }
  if (kind == "campaign") { psDataSet->type = LDS_CAMPAIGN; return true; }
  if (kind == "camstart") { psDataSet->type = LDS_CAMSTART; return true; }
  if (kind == "between") { psDataSet->type = LDS_BETWEEN; return true; }
  if (kind == "miss_keep") { psDataSet->type = LDS_MKEEP; return true; }
#ifndef COVERMOUNT
  if (kind == "camchange") { psDataSet->type = LDS_CAMCHANGE; return true; }
  if (kind == "expand") { psDataSet->type = LDS_EXPAND; return true; }
  if (kind == "miss_clear") { psDataSet->type = LDS_MCLEAR; return true; }
  if (kind == "expand_limbo") { psDataSet->type = LDS_EXPAND_LIMBO; return true; }
  if (kind == "miss_keep_limbo") { psDataSet->type = LDS_MKEEP_LIMBO; return true; }
#endif
  return false;
}

// true if a level of this type must reference a base dataset
static bool levNeedsDataset(SWORD type)
{
  return type == LDS_CAMSTART || type == LDS_MKEEP
#ifndef COVERMOUNT
    || type == LDS_CAMCHANGE || type == LDS_EXPAND || type == LDS_MCLEAR || type == LDS_EXPAND_LIMBO || type == LDS_MKEEP_LIMBO
#endif
    ;
}

// parse a level description data file (JSON)
BOOL levParse(const std::wstring& levelData)
{
  JsonValue root;
  std::wstring error;
  if (!jsonParse(levelData.data(), levelData.size(), root, error))
    Fatal("Level file parse error: {}", jsonNarrow(error));

  const JsonValue& levels = root[L"levels"];
  if (!levels.IsArray())
    Fatal("Level file parse error: missing \"levels\" array");

  for (size_t i = 0; i < levels.Size(); i++)
  {
    const JsonValue& level = levels[i];

    // start a new level data set
    LEVEL_DATASET* psDataSet = static_cast<LEVEL_DATASET*>(MALLOC(sizeof(LEVEL_DATASET)));
    if (!psDataSet)
      Fatal("levParse: Out of memory");
    memset(psDataSet, 0, sizeof(LEVEL_DATASET));
    psDataSet->players = 1;
    psDataSet->game = -1;
    LIST_ADDEND(psLevels, psDataSet, LEVEL_DATASET);

    std::string name = jsonNarrow(level[L"name"].AsString());
    if (name.empty())
      Fatal("levParse: level entry has no name");

    // set the dataset type from the kind
    std::string kind = jsonNarrow(level[L"kind"].AsString());
    if (!levSetKind(psDataSet, kind))
      Fatal("levParse: unknown level kind '{}' for {}", kind, name);

#ifndef COVERMOUNT
    // a camchange points an existing camstart of the same name at this set
    if (psDataSet->type == LDS_CAMCHANGE)
    {
      LEVEL_DATASET* psFoundData;
      if (!levFindDataSet(name.c_str(), &psFoundData))
        Fatal("levParse: cannot find full data set for camchange {}", name);
      if (psFoundData->type != LDS_CAMSTART)
        Fatal("levParse: invalid data set name for camchange {}", name);
      psFoundData->psChange = psDataSet;
    }
#endif

    // store the level name
    psDataSet->pName = static_cast<char*>(MALLOC(name.size() + 1));
    if (!psDataSet->pName)
      Fatal("levParse: Out of memory");
    strcpy(psDataSet->pName, name.c_str());

    // a multiplayer type number overrides the dataset type
    if (level.Has(L"type"))
    {
      int multiType = level[L"type"].AsInt();
      if (multiType < MULTI_TYPE_START)
        Fatal("levParse: invalid type number {} for {}", multiType, name);
      psDataSet->type = static_cast<SWORD>(multiType);
    }

    if (level.Has(L"players"))
      psDataSet->players = static_cast<SWORD>(level[L"players"].AsInt());

    // the base dataset that must be loaded for this level
    if (level.Has(L"dataset"))
    {
      std::string dataset = jsonNarrow(level[L"dataset"].AsString());
      if (!levFindDataSet(dataset.c_str(), &psDataSet->psBaseData))
        Fatal("levParse: unknown dataset {} for {}", dataset, name);
    }
    else if (levNeedsDataset(psDataSet->type))
    {
      Fatal("levParse: missing dataset for {}", name);
    }

    // the WRF/WDG data files in load order
    const JsonValue& files = level[L"files"];
    SDWORD currData = 0;
    for (size_t f = 0; f < files.Size(); f++)
    {
      const JsonValue& entry = files[f];

      if (currData >= LEVEL_MAXFILES)
        Fatal("levParse: too many data files for {}", name);

      const bool isGame = entry.Has(L"game");
      std::string fileName = jsonNarrow(isGame ? entry[L"game"].AsString() : entry[L"data"].AsString());
      if (fileName.empty())
        Fatal("levParse: empty data file entry for {}", name);

      // note the game index if necessary
      if (isGame)
      {
        if (psDataSet->type == LDS_CAMPAIGN)
          Fatal("levParse: campaign {} cannot have a game file", name);
        if (psDataSet->game != -1)
          Fatal("levParse: more than one game file for {}", name);
        psDataSet->game = static_cast<SWORD>(currData);
      }

      // store the data file name
      psDataSet->apDataFiles[currData] = static_cast<char*>(MALLOC(fileName.size() + 1));
      if (!psDataSet->apDataFiles[currData])
        Fatal("levParse: Out of memory");
      strcpy(psDataSet->apDataFiles[currData], fileName.c_str());
      resToLower(psDataSet->apDataFiles[currData]);

      currData += 1;
    }

    if (currData == 0)
      Fatal("levParse: no data files for {}", name);
  }

  return TRUE;
}

// free the data for the current mission
BOOL levReleaseMissionData(void)
{
  // release old data if any was loaded
  if (psCurrLevel != nullptr)
  {
    if (!stageThreeShutDown())
      return FALSE;

    if ((psCurrLevel->type == LDS_COMPLETE || psCurrLevel->type >= MULTI_TYPE_START) && psCurrLevel->game == -1) { BLOCK_RESET(psMissionHeap); }

    // free up the old data
    for (SDWORD i = LEVEL_MAXFILES - 1; i >= 0; i--)
      if (i == psCurrLevel->game)
      {
        BLOCK_RESET(psMissionHeap);
        if (psCurrLevel->psBaseData == nullptr)
          if (!stageTwoShutDown())
            return FALSE;
      }
      else// if (psCurrLevel->apDataFiles[i])
        resReleaseBlockData(i + CURRENT_DATAID);
    //#ifndef COVERMOUNT
    if (psCurrLevel->type == LDS_BETWEEN) { BLOCK_RESET(psMissionHeap); }
    //#endif
  }

  return TRUE;
}

// free the currently loaded dataset
BOOL levReleaseAll(void)
{
  // release old data if any was loaded
  if (psCurrLevel != nullptr)
  {
    if (!levReleaseMissionData())
      return FALSE;

    // release the game data
    if (psCurrLevel->psBaseData != nullptr)
      if (!stageTwoShutDown())
        return FALSE;

    if (psCurrLevel->psBaseData)
      for (SDWORD i = LEVEL_MAXFILES - 1; i >= 0; i--)
        if (psCurrLevel->psBaseData->apDataFiles[i])
          resReleaseBlockData(i);

    if (!stageOneShutDown())
      return FALSE;

    BLOCK_RESET(psGameHeap);
  }

  psCurrLevel = nullptr;

  return TRUE;
}

// load up a single wrf file
BOOL levLoadSingleWRF(const char* pName)
{
  // free the old data
  levReleaseAll();

  // create the dummy level data
  memset(&sSingleWRF, 0, sizeof(LEVEL_DATASET));
  sSingleWRF.pName = (char*)pName;

  // load up the WRF
  if (!stageOneInitialize())
    return FALSE;
  BLOCK_RESET(psGameHeap);
  memSetBlockHeap(psGameHeap);
  // load the data
  DebugTrace("Loading {} ...\n", pName);
  if (!resLoad(pName, 0, DisplayBuffer, displayBufferSize))
    return FALSE;

  BLOCK_RESET(psMissionHeap);
  memSetBlockHeap(psMissionHeap);

  if (!stageThreeInitialize())
    return FALSE;

  psCurrLevel = &sSingleWRF;

  return TRUE;
}

// load up the base data set for a level (used by savegames)
BOOL levLoadBaseData(const char* pName)
{
  LEVEL_DATASET* psNewLevel;

  DebugTrace("Loading base data for level {}\n", pName);

  // find the level dataset
  if (!levFindDataSet(pName, &psNewLevel))
  {
    Fatal("levLoadBaseData: couldn't find level data");
    return FALSE;
  }

  if (psNewLevel->type != LDS_CAMSTART && psNewLevel->type != LDS_MKEEP
#ifndef COVERMOUNT
    && psNewLevel->type != LDS_EXPAND && psNewLevel->type != LDS_MCLEAR && psNewLevel->type != LDS_EXPAND_LIMBO && psNewLevel->type != LDS_MKEEP_LIMBO
#endif
  )
  {
    Fatal("levLoadBaseData: incorect level type");
    return FALSE;
  }

  // clear all the old data
  levReleaseAll();

  // basic game data is loaded in the game heap
  memSetBlockHeap(psGameHeap);

  // initialise
  BLOCK_RESET(psGameHeap);
  if (!stageOneInitialize())
    return FALSE;

  // load up the base dataset
  LEVEL_DATASET* psBaseData = psNewLevel->psBaseData;
  for (SDWORD i = 0; i < LEVEL_MAXFILES; i++)
    if (psBaseData->apDataFiles[i])
    {
      // load the data
      DebugTrace("Loading {} ...\n", psBaseData->apDataFiles[i]);
      if (!resLoad(psBaseData->apDataFiles[i], i, DisplayBuffer, displayBufferSize))
        return FALSE;
    }

  psCurrLevel = psNewLevel;

  return TRUE;
}

const char* getLevelName(void) { return currentLevelName; }

// load up the data for a level
BOOL levLoadData(const char* pName, char* pSaveName, SDWORD saveType)
{
  LEVEL_DATASET* psNewLevel,* psBaseData;
  SDWORD i;

  DebugTrace ("Loading level {}\n", pName);

  levelLoadType = saveType;

  // find the level dataset
  if (!levFindDataSet(pName, &psNewLevel))
  {
    DebugTrace ("levLoadData: dataset {} not found - trying to load as WRF", pName);
    return levLoadSingleWRF(pName);
  }

  /* Keep a copy of the present level name */
  strcpy(currentLevelName, pName);

  BOOL bCamChangeSaveGame = FALSE;
  if (pSaveName && saveType == GTYPE_SAVE_START)
    if (psNewLevel->psChange != nullptr)
      bCamChangeSaveGame = TRUE;

  // select the change dataset if there is one
  LEVEL_DATASET* psChangeLevel = nullptr;
  if ((psNewLevel->psChange != nullptr && psCurrLevel != nullptr) || bCamChangeSaveGame)
  {
    //store the level name
    DBP0("levLoadData: Found CAMCHANGE dataset\n");
    psChangeLevel = psNewLevel;
    psNewLevel = psNewLevel->psChange;
  }

  // ensure the correct dataset is loaded
  if (psNewLevel->type == LDS_CAMPAIGN)
  {
    Fatal("levLoadData: Cannot load a campaign dataset ({})", psNewLevel->pName);
  }
  if (psCurrLevel != nullptr)
    if (psCurrLevel->psBaseData != psNewLevel->psBaseData || (psCurrLevel->type < LDS_NONE && psNewLevel->type >= LDS_NONE) || (psCurrLevel->type >=
      LDS_NONE && psNewLevel->type < LDS_NONE))
    {
      // there is a dataset loaded but it isn't the correct one
      DBP0("levLoadData: Incorrect base dataset loaded - levReleaseAll()\n");
      levReleaseAll();	// this sets psCurrLevel to NULL
    }

  // setup the correct dataset to load if necessary
  if (psCurrLevel == nullptr)
  {
#ifdef DEBUG_GROUP0
			if (psNewLevel->psBaseData != NULL)
			{
				DBP0(("levLoadData: Setting base dataset to load: %s\n", psNewLevel->psBaseData->pName));
			}
#endif
    psBaseData = psNewLevel->psBaseData;
  }
  else
  {
    DBP0("levLoadData: No base dataset to load\n");
    psBaseData = nullptr;
  }

  // reset the old mission data if necessary
  if (psCurrLevel != nullptr)
  {
    DBP0("levLoadData: reseting old mission data\n");
    if (!gameReset())
      return FALSE;
    if (!levReleaseMissionData())
      return FALSE;
  }

  // need to free the current map and droids etc for a save game
  if (psBaseData == nullptr && pSaveName != nullptr)
    if (!saveGameReset())
      return FALSE;

  // basic game data is loaded in the game heap
  DBP0("levLoadData: Setting game heap\n");
  memSetBlockHeap(psGameHeap);

  // initialise if necessary
  if (psNewLevel->type == LDS_COMPLETE || //psNewLevel->type >= MULTI_TYPE_START ||
    psBaseData != nullptr)
  {
    DBP0("levLoadData: reset game heap\n");
    BLOCK_RESET(psGameHeap);
    if (!stageOneInitialize())
      return FALSE;
  }

  // load up a base dataset if necessary
  if (psBaseData != nullptr)
  {
    DBP0(("levLoadData: loading base dataset {}\n", psBaseData->pName));
    for (i = 0; i < LEVEL_MAXFILES; i++)
      if (psBaseData->apDataFiles[i])
      {
        // load the data
        DebugTrace("Loading {} ...\n", psBaseData->apDataFiles[i]);
        if (!resLoad(psBaseData->apDataFiles[i], i, DisplayBuffer, displayBufferSize))
          return FALSE;
      }
  }
#ifndef COVERMOUNT
  if (psNewLevel->type == LDS_CAMCHANGE)
    if (!campaignReset())
      return FALSE;
#endif
  if (psNewLevel->game == -1)  //no .gam file to load - BETWEEN missions (for Editor games only)
  {
    //#ifndef COVERMOUNT

    ASSERT_TEXT(psNewLevel->type == LDS_BETWEEN, "levLoadData: only BETWEEN missions do not need a .gam file");
    //#endif
    DBP0("levLoadData: no .gam file for level: BETWEEN mission\n");
    if (pSaveName != nullptr)
    {
      if (psBaseData != nullptr)
        if (!stageTwoInitialize())
          return FALSE;

      DBP0("levLoadData: setting map heap\n");
      BLOCK_RESET(psMapHeap);
      memSetBlockHeap(psMapHeap);

      //set the mission type before the saveGame data is loaded
      if (saveType == GTYPE_SAVE_MIDMISSION)
      {
        DBP0("levLoadData: init mission stuff\n");
        if (!startMissionSave(psNewLevel->type))
          return FALSE;

        DBP0("levLoadData: dataSetSaveFlag\n");
        dataSetSaveFlag();
      }

      DBP0(("levLoadData: loading savegame: %s\n", pSaveName));
      if (!loadGame(pSaveName, FALSE, TRUE,TRUE))
        return FALSE;

      if (!newMapInitialize())
        return FALSE;
    }

    if (pSaveName == nullptr || saveType == GTYPE_SAVE_START)
    {
      DBP0("levLoadData: start mission - no .gam\n");
      if (!startMission(psNewLevel->type, nullptr))
        return FALSE;
    }

    DBP0("levLoadData: setting mission heap\n");
    BLOCK_RESET(psMissionHeap);
    memSetBlockHeap(psMissionHeap);
  }

  //we need to load up the save game data here for a camchange
  if (bCamChangeSaveGame)
  {
    DBP0("levLoadData: no .gam file for level: BETWEEN mission\n");
    if (pSaveName != nullptr)
    {
      if (psBaseData != nullptr)
        if (!stageTwoInitialize())
          return FALSE;

      DBP0("levLoadData: setting map heap\n");
      BLOCK_RESET(psMapHeap);
      memSetBlockHeap(psMapHeap);

      DBP0(("levLoadData: loading savegame: %s\n", pSaveName));
      if (!loadGame(pSaveName, FALSE, TRUE,TRUE))
        return FALSE;

      if (!campaignReset())
        return FALSE;
    }
  }

  // load the new data
  DBP0(("levLoadData: loading mission dataset: %s\n", psNewLevel->pName));
  for (i = 0; i < LEVEL_MAXFILES; i++)
    if (psNewLevel->game == i)
    {
      // do some more initialising if necessary
      if (psNewLevel->type == LDS_COMPLETE || psNewLevel->type >= MULTI_TYPE_START || (psBaseData != nullptr && !bCamChangeSaveGame))
      {
        iV_Reset(); 
        if (!stageTwoInitialize())
          return FALSE;

        DBP0("levLoadData: setting map heap\n");
        BLOCK_RESET(psMapHeap);
        memSetBlockHeap(psMapHeap);
      }

      // missions with a seperate map have to use the mission heap now
      if ((psNewLevel->type == LDS_MKEEP
#ifndef COVERMOUNT
        || psNewLevel->type == LDS_MCLEAR || psNewLevel->type == LDS_MKEEP_LIMBO
#endif
      ) && pSaveName == nullptr)
      {
        DBP0("levLoadData: setting mission heap\n");
        BLOCK_RESET(psMissionHeap);
        memSetBlockHeap(psMissionHeap);
      }

      // load a savegame if there is one - but not if already done so
      if (pSaveName != nullptr && !bCamChangeSaveGame)
      {
        // make sure the map gets loaded into the right heap
        DBP0("levLoadData: setting map heap\n");
        BLOCK_RESET(psMapHeap);
        memSetBlockHeap(psMapHeap);

        //set the mission type before the saveGame data is loaded
        if (saveType == GTYPE_SAVE_MIDMISSION)
        {
          DBP0("levLoadData: init mission stuff\n");
          if (!startMissionSave(psNewLevel->type))
            return FALSE;

          DBP0("levLoadData: dataSetSaveFlag\n");
          dataSetSaveFlag();
        }

        DBP0(("levLoadData: loading save game %s\n", pSaveName));
        if (!loadGame(pSaveName, FALSE, TRUE,TRUE))
          return FALSE;
      }

      if (pSaveName == nullptr || saveType == GTYPE_SAVE_START)
      {
        // load the game
        DebugTrace("Loading scenario file {} ...", psNewLevel->apDataFiles[i]);
        switch (psNewLevel->type)
        {
          case LDS_COMPLETE:
          case LDS_CAMSTART: DebugTrace("COMPLETE / CAMSTART\n");
            if (!startMission(LDS_CAMSTART, psNewLevel->apDataFiles[i]))
              return FALSE;
            break;
          case LDS_BETWEEN: DebugTrace("BETWEEN\n");
            if (!startMission(LDS_BETWEEN, psNewLevel->apDataFiles[i]))
              return FALSE;
            break;

          case LDS_MKEEP: DebugTrace("MKEEP\n");
            if (!startMission(LDS_MKEEP, psNewLevel->apDataFiles[i]))
              return FALSE;
            break;
#ifndef COVERMOUNT
          case LDS_CAMCHANGE: DebugTrace("CAMCHANGE\n");
            if (!startMission(LDS_CAMCHANGE, psNewLevel->apDataFiles[i]))
              return FALSE;
            break;

          case LDS_EXPAND: DebugTrace("EXPAND\n");
            if (!startMission(LDS_EXPAND, psNewLevel->apDataFiles[i]))
              return FALSE;
            break;
          case LDS_EXPAND_LIMBO: DebugTrace("EXPAND_LIMBO\n");
            if (!startMission(LDS_EXPAND_LIMBO, psNewLevel->apDataFiles[i]))
              return FALSE;
            break;

          case LDS_MCLEAR: DebugTrace("MCLEAR\n");
            if (!startMission(LDS_MCLEAR, psNewLevel->apDataFiles[i]))
              return FALSE;
            break;
          case LDS_MKEEP_LIMBO: DebugTrace("MKEEP_LIMBO\n");
            if (!startMission(LDS_MKEEP_LIMBO, psNewLevel->apDataFiles[i]))
              return FALSE;
            break;
#endif
          default: ASSERT_TEXT(psNewLevel->type >= MULTI_TYPE_START, "levLoadData: Unexpected mission type");
            DebugTrace("MULTIPLAYER\n");
            if (!startMission(LDS_CAMSTART, psNewLevel->apDataFiles[i]))
              return FALSE;
            break;
        }
      }

      // set the view position if necessary
      if (pSaveName != nullptr || psNewLevel->type != LDS_BETWEEN
#ifndef COVERMOUNT
        && psNewLevel->type != LDS_EXPAND && psNewLevel->type != LDS_EXPAND_LIMBO
#endif
      )
        if (!newMapInitialize())
          return FALSE;

      // set the mission heap now if it isn't already being used
      if (memGetBlockHeap() != psMissionHeap)
      {
        DBP0("levLoadData: setting mission heap\n");
        BLOCK_RESET(psMissionHeap);
        memSetBlockHeap(psMissionHeap);
      }
    }
    else if (psNewLevel->apDataFiles[i])
    {
      // load the data
      DebugTrace("Loading {} ...\n", psNewLevel->apDataFiles[i]);
      if (!resLoad(psNewLevel->apDataFiles[i], i + CURRENT_DATAID, DisplayBuffer, displayBufferSize))
        return FALSE;
    }

  dataClearSaveFlag();

  // set the mission heap now if it isn't already being used
  if (memGetBlockHeap() != psMissionHeap)
  {
    DBP0("levLoadData: setting mission heap\n");
    BLOCK_RESET(psMissionHeap);
    memSetBlockHeap(psMissionHeap);
  }

  //if (pSaveName != NULL && saveType == GTYPE_SAVE_MIDMISSION)
  if (pSaveName != nullptr)
    //load MidMission Extras
    if (!loadMissionExtras(pSaveName, psNewLevel->type))
      return FALSE;

  if (pSaveName != nullptr && saveType == GTYPE_SAVE_MIDMISSION)
  {
    //load script stuff
    // load the event system state here for a save game
    DBP0("levLoadData: loading script system state\n");
    if (!loadScriptState(pSaveName))
      return FALSE;
  }

  if (!stageThreeInitialize())
    return FALSE;

  //want to test with release build too
  //#ifdef _DEBUG
  //this enables us to to start cam2/cam3 without going via a save game and get the extra droids
  //in from the script-controlled Transporters
  if (!pSaveName && psNewLevel->type == LDS_CAMSTART)
    eventFireCallbackTrigger(static_cast<TRIGGER_TYPE>(CALL_NO_REINFORCEMENTS_LEFT));
  //#endif

  //restore the level name for comparisons on next mission load up
  if (psChangeLevel == nullptr)
    psCurrLevel = psNewLevel;
  else
    psCurrLevel = psChangeLevel;

  return TRUE;
}
