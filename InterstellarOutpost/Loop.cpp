#include "pch.h"
#include <vector>
#include "Loop.h"
#include "animobj.h"
#include "LegacyAudio.h"
#include "Cluster.h"
#include "cmdDroid.h"
#include "Console.h"
#include "Display.h"
#include "Display3d.h"
#include "drive.h"
#include "Edit3D.h"
#include "fpath.h"
#include "game.h"
#include "GTime.h"
#include "HCI.h"
#include "ingameop.h"
#include "IntImage.h"
#include "keyBind.h"
#include "Levels.h"
#include "Lighting.h"
#include "MapGrid.h"
#include "Message.h"
#include "Mission.h"
#include "multijoin.h"
#include "MultiPlay.h" //ajl
#include "NetSystem.h"
#include "Objects.h"
#include "pieState.h" //ivis render code
#include "Renderer.h"  // New unified rendering API
#include "Player.h"
#include "Power.h"
#include "PowerCrypt.h"
#include "projectile.h"
#include "Radar.h"
#include "Resource.h"
#include "Screen.h"
#include "Script.h"
#include "ScriptExtern.h"
#include "ScriptTabs.h"
#include "text.h"
#include "Visibility.h"
#include "WarCam.h"
#include "objMem.h"
#include "pieBlitFunc.h"

#define MISSION_COMPLETE_DELAY	4000

/*
 * Global variables
 */
int32_t loopPieCount;
int32_t loopTileCount;
int32_t loopPolyCount;
int32_t loopStateChanges;
/*
 * local variables
 */

static bool paused = false;
static int32_t clearCount = 0;

//holds which pause is valid at any one time
struct PAUSE_STATE
{
  unsigned gameUpdatePause : 1;
  unsigned audioPause : 1;
  unsigned scriptPause : 1;
  unsigned scrollPause : 1;
  unsigned consolePause : 1;
};

static PAUSE_STATE pauseState;
static uint32_t numDroids[MAX_PLAYERS];
static uint32_t numMissionDroids[MAX_PLAYERS];
static uint32_t numTransporterDroids[MAX_PLAYERS];
static uint32_t numCommandDroids[MAX_PLAYERS];
static uint32_t numConstructorDroids[MAX_PLAYERS];
// flag to signal a quick exit from the game
static bool fastExit;
static int32_t videoMode;

static int32_t g_iGlobalVol;

LOOP_MISSION_STATE loopMissionState = LMS_NORMAL;

// this is set by scrStartMission to say what type of new level is to be started
int32_t nextMissionType = LDS_NONE;//MISSION_NONE;

/* Force 3D display */
uint32_t mcTime;
bool display3D = true;
extern bool godMode;

bool gamePaused(void);
void setGamePauseStatus(bool val);
void setGameUpdatePause(bool state);
void setAudioPause(bool state);
void setScriptPause(bool state);
void setScrollPause(bool state);

// signal a fast exit from the game
void loopFastExit(void) { fastExit = true; }

/* The main game loop */
GAMECODE gameLoop(void)
{
  uint32_t i, widgval;
  bool quitting = false;
  INT_RETVAL intRetVal;
  ClearMode clearMode;

  //JPS 24 feb???
  if (fogStatus & FOG_BACKGROUND)
  {
    clearMode = ClearMode::Fog;//screen clear to fog colour D3D
    if (loopMissionState == LMS_SAVECONTINUE)
    {
      Renderer::SetFogEnabled(false);
      clearMode = ClearMode::Black;
    }
  }
  else
    clearMode = ClearMode::Black;//force to black 3DFX
  Renderer::Present(clearMode);//gameloopflip
  //JPS 24 feb???

  fastExit = false;

  Renderer::BeginFrame();

  HandleClosingWindows();	// Needs to be done outside the pause case.

  audio_Update();

  if (bMultiPlayer)
    NetSystem::Update();

  if (!paused)
  {
    if (!scriptPaused())
    {
#ifdef SCRIPTS
      /* Update the event system */
      if (!bInTutorial)
        eventProcessTriggers(gameTime / SCR_TICKRATE);
      else
        eventProcessTriggers(gameTime2 / SCR_TICKRATE);
#endif
    }

    /* Run the in game interface and see if it grabbed any mouse clicks */
    DBP1(("loop: Run Widgets Update\n"));
    if ((!rotActive) && getWidgetsStatus() && (dragBox3D.status != DRAG_DRAGGING) && (wallDrag.status != DRAG_DRAGGING))
      intRetVal = intRunWidgets();
    else
      intRetVal = INT_NONE;

    //don't process the object lists if paused or about to quit to the front end
    if (!(gameUpdatePaused() || intRetVal == INT_QUIT))
    {
      if ((dragBox3D.status != DRAG_DRAGGING) && (wallDrag.status != DRAG_DRAGGING))
        if ((intRetVal == INT_INTERCEPT) || (radarOnScreen && CoordInRadar(mouseX(), mouseY()) && getHQExists(selectedPlayer)))
        {
          Renderer::SetMouseCursor(IntImages, IMAGE_CURSOR_DEFAULT);
          frameSetCursorFromRes(IDC_DEFAULT);
          intRetVal = INT_INTERCEPT;
        }

#ifdef _DEBUG
      // check all flag positions for duplicate delivery points
      checkFactoryFlags();
#endif
      //handles callbacks for positioning of DP's - like PSX
      process3DBuilding();

      // Update the base movement stuff
      moveUpdateBaseSpeed();

      // Update the visibility change stuff
      visUpdateLevel();

      // do the grid garbage collection
      gridGarbageCollect();

      //update the findpath system
      fpathUpdate();

      // update the cluster system
      clusterUpdate();

      // update the command droids
      cmdDroidUpdate();

      DBP1(("loop: Object Update\n"));

      /* Update the AI for a player */
      for (i = 0; i < MAX_PLAYERS; i++)
        playerUpdate(i);

      if (getDrivingStatus())
        driveUpdate();

      //ajl. get the incoming netgame messages and process them.
      if (bMultiPlayer)
        multiPlayerLoop();

      for (i = 0; i < MAX_PLAYERS; i++)
      {
        //update the current power available for a player
        updatePlayerPower(i);

        //this is a check cos there is a problem with the power but not sure where!!
        powerCheck(true, static_cast<uint8_t>(i));

        //set the flag for each player
        //setPowerGenExists(FALSE, i);
        setHQExists(false, i);
        setSatUplinkExists(false, i);

        numCommandDroids[i] = 0;
        numConstructorDroids[i] = 0;
        numDroids[i] = 0;
        numTransporterDroids[i] = 0;

        std::vector<DROID*> droidSnapshot(apsDroidLists[i].begin(), apsDroidLists[i].end());
        for (DROID* psCurr : droidSnapshot)
        {
          droidUpdate(psCurr);

          // update the droid counts
          numDroids[i]++;
          switch (psCurr->droidType)
          {
            case DROID_COMMAND:
              numCommandDroids[i] += 1;
              break;
            case DROID_CONSTRUCT:
            case DROID_CYBORG_CONSTRUCT:
              numConstructorDroids[i] += 1;
              break;
            case DROID_TRANSPORTER:
              if ((psCurr->psGroup != nullptr))
                numTransporterDroids[i] += psCurr->psGroup->refCount - 1;
              break;
            default:
              break;
          }
        }

        numMissionDroids[i] = 0;
        std::vector<DROID*> missionDroidSnapshot(mission.apsDroidLists[i].begin(), mission.apsDroidLists[i].end());
        for (DROID* psCurr : missionDroidSnapshot)
        {
          missionDroidUpdate(psCurr);
          numMissionDroids[i]++;
          switch (psCurr->droidType)
          {
            case DROID_COMMAND:
              numCommandDroids[i] += 1;
              break;
            case DROID_CONSTRUCT:
            case DROID_CYBORG_CONSTRUCT:
              numConstructorDroids[i] += 1;
              break;
            case DROID_TRANSPORTER:
              if ((psCurr->psGroup != nullptr))
                numTransporterDroids[i] += psCurr->psGroup->refCount - 1;
              break;
            default:
              break;
          }
        }
        std::vector<DROID*> limboDroidSnapshot(apsLimboDroids[i].begin(), apsLimboDroids[i].end());
        for (DROID* psCurr : limboDroidSnapshot)
        {
          // count the type of units
          switch (psCurr->droidType)
          {
            case DROID_COMMAND:
              numCommandDroids[i] += 1;
              break;
            case DROID_CONSTRUCT:
            case DROID_CYBORG_CONSTRUCT:
              numConstructorDroids[i] += 1;
              break;
            default:
              break;
          }
        }

        /*set this up AFTER droidUpdate so that if trying to building a 
        new one, we know whether one exists already*/
        setLasSatExists(false, i);
        std::vector<STRUCTURE*> structSnapshot(apsStructLists[i].begin(), apsStructLists[i].end());
        for (STRUCTURE* psCBuilding : structSnapshot)
        {
          structureUpdate(psCBuilding);
          //set animation flag
          /*if (psCBuilding->pStructureType->type == REF_POWER_GEN &&
            psCBuilding->status == SS_BUILT)
          {
            setPowerGenExists(TRUE, i);
          }*/
          if (psCBuilding->pStructureType->type == REF_HQ && psCBuilding->status == SS_BUILT)
            setHQExists(true, i);
          if (psCBuilding->pStructureType->type == REF_SAT_UPLINK && psCBuilding->status == SS_BUILT)
            setSatUplinkExists(true, i);
          //don't wait for the Las Sat to be built - can't build another if one is partially built
          if (asWeaponStats[psCBuilding->asWeaps[0].nStat].weaponSubClass == WSC_LAS_SAT)
            setLasSatExists(true, i);
        }
        std::vector<STRUCTURE*> missionStructSnapshot(mission.apsStructLists[i].begin(), mission.apsStructLists[i].end());
        for (STRUCTURE* psCBuilding : missionStructSnapshot)
        {
          missionStructureUpdate(psCBuilding);
          if (psCBuilding->pStructureType->type == REF_HQ && psCBuilding->status == SS_BUILT)
            setHQExists(true, i);
          if (psCBuilding->pStructureType->type == REF_SAT_UPLINK && psCBuilding->status == SS_BUILT)
            setSatUplinkExists(true, i);
          //don't wait for the Las Sat to be built - can't build another if one is partially built
          if (asWeaponStats[psCBuilding->asWeaps[0].nStat].weaponSubClass == WSC_LAS_SAT)
            setLasSatExists(true, i);
        }
        //this is a check cos there is a problem with the power but not sure where!!
        powerCheck(false, static_cast<uint8_t>(i));
      }

      pwrcUpdate();

      missionTimerUpdate();

      proj_UpdateAll();

      std::vector<FEATURE*> featSnapshot(apsFeatureLists[0].begin(), apsFeatureLists[0].end());
      for (FEATURE* psCFeat : featSnapshot)
      {
        featureUpdate(psCFeat);
      }

      DBP1(("loop: Smoke/Explosion Update\n"));

      /* update animations */
      animObj_Update();

      DBP1(("loop: Objmem Update\n"));

      objmemUpdate();

      DBP1(("loop: audio Update\n"));
    }
    if (!consolePaused())
      /* Process all the console messages */
      updateConsoleMessages();
    if (!scrollPaused())
      if (!getWarCamStatus()) //this could set scrollPause?
        if (dragBox3D.status != DRAG_DRAGGING && intMode != INT_INGAMEOP)
          scroll();
  }
  else//paused
  {
    intRetVal = INT_NONE;
    if (dragBox3D.status != DRAG_DRAGGING)
      scroll();
    if (InGameOpUp)		// ingame options menu up, run it!
    {
      intRunInGameOptions();

      widgval = widgRunScreen(psWScreen);
      intProcessInGameOptions(widgval);
      if (widgval == INTINGAMEOP_QUIT_CONFIRM)
        intRetVal = INT_QUIT;
    }
  }

  /* Check for quit */
  if ((intRetVal == INT_QUIT) || fastExit)
  {
    //quitting from the game to the front end
    //so get a new backdrop
    quitting = true;
    Renderer::LoadBackdrop(SCREEN_RANDOMBDROP);
  }
    if (!quitting)
    {
      if (!gameUpdatePaused())
      {
        if (display3D)
        {
          if ( 
            (dragBox3D.status != DRAG_DRAGGING) && (wallDrag.status != DRAG_DRAGGING))
          {
            ProcessRadarInput();
          }
          processInput();

          //no key clicks or in Intelligence Screen
          //				if (intRetVal == INT_INTELPAUSE)
          if (intRetVal == INT_NONE && !InGameOpUp)// || intRetVal == INT_INTELPAUSE)
          {
            DBP1(("loop: 3D input\n"));
            //quitting = processInput();
            //don't want to handle the mouse input here when in intelligence screen
            //if (intRetVal != INT_INTELPAUSE)
            //{
            processMouseClickInput();
            //}
          }
          DBP1(("loop: display3D\n"));
          downloadAtStartOfFrame();
          displayWorld();
        }
        else
        {
          //no key clicks or in Intelligence Screen
          if (intRetVal == INT_NONE)// || intRetVal == INT_INTELPAUSE)
          {
            DBP1(("loop: 2D input\n"));
#ifdef DISP2D
						quitting = process2DInput();
#endif
          }
          DBP1(("loop: display2D\n"));
#ifdef DISP2D
					display2DWorld();
#endif
        }
      }
      /* Display the in game interface */
      //			if(widgetsOn || forceWidgetsOn)
      //			{
      Renderer::SetDepthMode(DepthMode::AlwaysWrite);
      Renderer::SetFogEnabled(false);

      if (bMultiPlayer)
        if (bDisplayMultiJoiningStatus)
        {
          intDisplayMultiJoiningStatus(bDisplayMultiJoiningStatus);
          setWidgetsStatus(false);
        }
      if (getWidgetsStatus())
        intDisplayWidgets();
      Renderer::SetDepthMode(DepthMode::TestAndWrite);
      Renderer::SetFogEnabled(true);
    }

  DBP1(("loop: key presses\n"));

  DBP1(("loop: flip\n"));

  pie_GetResetCounts(&loopPieCount, &loopTileCount, &loopPolyCount, &loopStateChanges);

  if (fogStatus & FOG_BACKGROUND)
  {
    Renderer::EndFrame();//screen clear to fog colour 3DFX
    clearMode = ClearMode::Fog;//screen clear to fog colour D3D
    if (loopMissionState == LMS_SAVECONTINUE)
    {
      Renderer::SetFogEnabled(false);
      clearMode = ClearMode::Black;
    }
  }
  else
  {
    Renderer::EndFrame();//force to black 3DFX
    clearMode = ClearMode::Black;//force to black 3DFX
  }

  // deal with the mission state
  switch (loopMissionState)
  {
    case LMS_CLEAROBJECTS:
      missionDestroyObjects();
      setScriptPause(true);
      loopMissionState = LMS_SETUPMISSION;
      break;

    case LMS_NORMAL:
      // default
      break;
    case LMS_SETUPMISSION:
      setScriptPause(false);
      if (!setUpMission(nextMissionType))
        return GAMECODE_QUITGAME;
      break;
    case LMS_SAVECONTINUE:
      // just wait for this to be changed when the new mission starts
      clearMode = ClearMode::Black;
      break;
    case LMS_NEWLEVEL:
      //nextMissionType = MISSION_NONE;
      nextMissionType = LDS_NONE;
      return GAMECODE_NEWLEVEL;
      break;
    case LMS_LOADGAME:
      return GAMECODE_LOADGAME;
      break;
    default: Fatal("unknown loopMissionState");
      break;
  }

  if (fastExit)
  {
    Renderer::SetFogEnabled(false);
    Renderer::Present(ClearMode::Black);//gameloopflip
    Renderer::Present(ClearMode::Black);//gameloopflip
    return GAMECODE_FASTEXIT;
  }
  if (quitting)
  {
    Renderer::SetFogEnabled(false);
    Renderer::Present(ClearMode::Black);//gameloopflip
    Renderer::Present(ClearMode::Black);//gameloopflip
    return GAMECODE_QUITGAME;
  }

  return GAMECODE_CONTINUE;
}

bool gamePaused(void) { return (paused); }

void setGamePauseStatus(bool val) { paused = val; }

bool gameUpdatePaused(void) { return pauseState.gameUpdatePause; }
bool audioPaused(void) { return pauseState.audioPause; }
bool scriptPaused(void) { return pauseState.scriptPause; }
bool scrollPaused(void) { return pauseState.scrollPause; }
bool consolePaused(void) { return pauseState.consolePause; }

void setGameUpdatePause(bool state)
{
  pauseState.gameUpdatePause = state;
  if (state)
    screen_RestartBackDrop();
  else
    screen_StopBackDrop();
}

void setAudioPause(bool state) { pauseState.audioPause = state; }
void setScriptPause(bool state) { pauseState.scriptPause = state; }
void setScrollPause(bool state) { pauseState.scrollPause = state; }
void setConsolePause(bool state) { pauseState.consolePause = state; }

//set all the pause states to the state value
void setAllPauseStates(bool state)
{
  setGameUpdatePause(state);
  setAudioPause(state);
  setScriptPause(state);
  setScrollPause(state);
  setConsolePause(state);
}

uint32_t getNumDroids(uint32_t player) { return (numDroids[player]); }

uint32_t getNumTransporterDroids(uint32_t player) { return (numTransporterDroids[player]); }

uint32_t getNumMissionDroids(uint32_t player) { return (numMissionDroids[player]); }

uint32_t getNumCommandDroids(uint32_t player) { return numCommandDroids[player]; }

uint32_t getNumConstructorDroids(uint32_t player) { return numConstructorDroids[player]; }

// increase the droid counts - used by update factory to keep the counts in sync
void incNumDroids(uint32_t player) { numDroids[player] += 1; }
void incNumCommandDroids(uint32_t player) { numCommandDroids[player] += 1; }
void incNumConstructorDroids(uint32_t player) { numConstructorDroids[player] += 1; }
