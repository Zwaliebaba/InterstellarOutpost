#include "pch.h"
#include "action.h"
#include "display.h"
#include "display3d.h"
#include "drive.h"
#include "FindPath.h"
#include "group.h"
#include "GTime.h"
#include "hci.h"
#include "intdisplay.h"
#include "Map.h"
#include "Move.h"
#include "MultiPlay.h"
#include "Objects.h"
#include "order.h"
#include "radar.h"
#include "target.h"
#include "vid.h"
#include "warcam.h"

#define DEBUG_DRIVE_SPEED

#define DRIVEFIXED
#define DRIVENOISE		// Enable driving noises.
#define ENGINEVOL (0xfff)
#define MINPITCH (768)
#define PITCHCHANGE (512)

static int16_t DrivingAudioTrack = -1;		// Which hardware channel are we using for the car driving noise

// Driving characteristics.
#define DRIVE_TURNSPEED	(4)
#define DRIVE_ACCELERATE (16)
#define DRIVE_BRAKE (32)
#define DRIVE_DECELERATE (16)

#define	FOLLOW_STOP_RANGE (256)		// How close followers need to get to the driver before they can stop.

#define DRIVE_TURNDAMP	(32)	// Damping value for analogue turning.

#define MAX_IDLE	(GAME_TICKS_PER_SEC*60)	// Start to orbit if idle for 60 seconds.

DROID* psDrivenDroid = nullptr;		// The droid that's being driven.
static bool bDriveMode = false;
static int32_t driveDir;					// Driven droid's direction.
static int32_t driveSpeed;				// Driven droid's speed.
static int driveBumpTime;				// Time that followers get a kick up the ass.
static bool DoFollowRangeCheck = true;
static bool AllInRange = true;
static bool ClearFollowRangeCheck = false;
static bool DriveControlEnabled = false;
static bool DriveInterfaceEnabled = false;
static uint32_t IdleTime;
static bool TacticalActive = false;
static bool WasDriving = false;

enum
{
  CONTROLMODE_POINTNCLICK,
  CONTROLMODE_DRIVE,
};

uint16_t ControlMode = CONTROLMODE_DRIVE;
bool TargetFeatures = false;

// Intialise drive statics, call with TRUE if coming from frontend, FALSE if
// coming from a mission.
//
void driveInitVars(bool Restart)
{
  if (WasDriving && !Restart)
  {
    DebugTrace("driveInitVars: WasDriving\n");
    DrivingAudioTrack = -1;
    psDrivenDroid = nullptr;
    DoFollowRangeCheck = true;
    ClearFollowRangeCheck = false;
    bDriveMode = false;
    DriveControlEnabled = true;	//FALSE;
    DriveInterfaceEnabled = false;	//TRUE;
    TacticalActive = false;
    ControlMode = CONTROLMODE_DRIVE;
    TargetFeatures = false;
  }
  else
  {
    DebugTrace("driveInitVars: Driving\n");
    DrivingAudioTrack = -1;
    psDrivenDroid = nullptr;
    DoFollowRangeCheck = true;
    ClearFollowRangeCheck = false;
    bDriveMode = false;
    DriveControlEnabled = true;	//FALSE;
    DriveInterfaceEnabled = false;
    TacticalActive = false;
    ControlMode = CONTROLMODE_DRIVE;
    TargetFeatures = false;
    WasDriving = false;
  }
}

void setDrivingStatus(bool val) { bDriveMode = val; }

bool getDrivingStatus(void) { return (bDriveMode); }

// Start droid driving mode.
//
bool StartDriverMode(DROID* psOldDroid)
{
  DROID* psLastDriven;

  //	DBPRINTF(("StartDriveMode\n"));

  IdleTime = gameTime;

  psLastDriven = psDrivenDroid;
  psDrivenDroid = nullptr;

  // Find a selected droid and make that the driven one.
  for (DROID* psDroid : apsDroidLists[selectedPlayer])
    if (psDroid->selected)
    {
      if ((psDrivenDroid == nullptr) && (psDroid != psOldDroid))
      {
        // The first droid found becomes the driven droid.
        if (!(DroidIsBuilding(psDroid) || DroidGoingToBuild(psDroid)))
        {
          //					psDroid->sMove.Status = MOVEDRIVE;
        }
        psDrivenDroid = psDroid;
        DebugTrace("New driven droid\n");
      }
      else if (psDroid != psDrivenDroid)
      {
        // All the others become followers of the driven droid.
        //				psDroid->sMove.Status = MOVEDRIVEFOLLOW;
      }
    }

  // If that failed then find any droid and make it the driven one.
  if (psDrivenDroid == nullptr)
  {
    psLastDriven = nullptr;
    psDrivenDroid = intGotoNextDroidType(nullptr, DROID_ANY,true);

    // If it's the same droid then try again
    if (psDrivenDroid == psOldDroid)
      psDrivenDroid = intGotoNextDroidType(nullptr, DROID_ANY,true);

    if (psDrivenDroid == psOldDroid)
      psDrivenDroid = nullptr;

    // If it failed then try for a transporter.
    if (psDrivenDroid == nullptr)
      psDrivenDroid = intGotoNextDroidType(nullptr, DROID_TRANSPORTER,true);

    //		DBPRINTF(("Selected a new driven droid : %p\n",psDrivenDroid));
  }

  if (psDrivenDroid)
  {
    driveDir = psDrivenDroid->direction % 360;
    driveSpeed = 0;
    driveBumpTime = gameTime;
    setDrivingStatus(true);

    if (DriveInterfaceEnabled)
    {
      DebugTrace("Interface enabled1 ! Disabling drive control\n");
      DriveControlEnabled = false;
    }
    else
      DriveControlEnabled = true;

    if (psLastDriven != psDrivenDroid)
    {
      DebugTrace("camAllignWithTarget\n");
      camAllignWithTarget((BASE_OBJECT*)psDrivenDroid);
    }

    return true;
  }

  return false;
}

void StopEngineNoise(void)
{
  DrivingAudioTrack = -1;
}

void ChangeDriver(void)
{
  if (psDrivenDroid != nullptr)
  {
    DebugTrace("Driver Changed\n");

    for (DROID* psDroid : apsDroidLists[selectedPlayer])
      if ((psDroid->sMove.Status == MOVEDRIVE))
      {
        ASSERT_TEXT((psDroid->droidType != DROID_TRANSPORTER),"Tried to control a transporter");
        secondarySetState(psDroid, DSO_HALTTYPE, DSS_HALT_GUARD);
        psDroid->sMove.Status = MOVEINACTIVE;
      }
  }
}

// Stop droid driving mode.
//
void StopDriverMode(void)
{
  if (psDrivenDroid != nullptr)
  {
    DebugTrace("Drive mode canceled\n");

    psDrivenDroid = nullptr;

    for (DROID* psDroid : apsDroidLists[selectedPlayer])
      if ((psDroid->sMove.Status == MOVEDRIVE))
      {
        ASSERT_TEXT((psDroid->droidType != DROID_TRANSPORTER),"Tried to control a transporter");
        secondarySetState(psDroid, DSO_HALTTYPE, DSS_HALT_GUARD);
        psDroid->sMove.Status = MOVEINACTIVE;
      }
  }

  setDrivingStatus(false);
  DriveControlEnabled = false;
}

// Call this whenever a droid gets killed or removed.
// returns TRUE if ok, returns FALSE if resulted in driving mode being stopped, ie could'nt find
// a selected droid to drive.
//
bool driveDroidKilled(DROID* psDroid)
{
  //	DROID *NewDroid;

  if (driveModeActive())
    if (psDroid == psDrivenDroid)
    {
      ChangeDriver();
      //		StopDriverMode();

      psDrivenDroid = nullptr;

      //			psDroid->selected = FALSE;
      DeSelectDroid(psDroid);

      if (!StartDriverMode(psDroid))
        return false;
    }

  return true;
}

bool driveDroidIsBusy(DROID* psDroid)
{
  if (DroidIsBuilding(psDroid) || DroidGoingToBuild(psDroid) || DroidIsDemolishing(psDroid))
    return true;

  return false;
}

// Call whenever the selections change to re initialise drive mode.
//
void driveSelectionChanged(void)
{
  if (driveModeActive())
  {
    if (psDrivenDroid)
    {
      //		StopDriverMode();
      ChangeDriver();
      StartDriverMode(nullptr);
      driveTacticalSelectionChanged();
    }
  }
}

// Cycle to next droid in group and make it the driver.
//
void driveNextDriver(void)
{
  // Start from the current driven droid.
  bool bReachedDriven = false;
  for (DROID* psDroid : apsDroidLists[selectedPlayer])
  {
    if (psDroid == psDrivenDroid)
      bReachedDriven = true;
    if (!bReachedDriven)
      continue;
    if ((psDroid->selected) && (psDroid != psDrivenDroid))
    {
      // Found one so make it the driven droid.
      //			psDrivenDroid->sMove.Status = MOVEINACTIVE;
      //			psDroid->sMove.Status = MOVEDRIVE;
      psDrivenDroid = psDroid;
      camAllignWithTarget((BASE_OBJECT*)psDroid);
      driveTacticalSelectionChanged();
      return;
    }
  }

  //	if(!Found) {
  // Not found so start at the begining.
  for (DROID* psDroid : apsDroidLists[selectedPlayer])
  {
    if (psDroid == psDrivenDroid)
      break;
    if (psDroid->selected)
    {
      // Found one so make it the driven droid.
      //				psDrivenDroid->sMove.Status = MOVEINACTIVE;
      //				psDroid->sMove.Status = MOVEDRIVE;
      psDrivenDroid = psDroid;
      camAllignWithTarget((BASE_OBJECT*)psDroid);
      driveTacticalSelectionChanged();
      return;
    }
  }
  //	}
  // No other selected droids found. Oh well...
}

static bool driveControl(DROID* psDroid)
{
  bool Input = false;
  int32_t MaxSpeed = moveCalcDroidSpeed(psDroid);

  if (!DriveControlEnabled)
    return false;

  if (keyPressed(KEY_N))
    driveNextDriver();

  if (keyDown(KEY_LEFTARROW))
  {
    driveDir += DRIVE_TURNSPEED;
    Input = true;
  }
  else if (keyDown(KEY_RIGHTARROW))
  {
    driveDir -= DRIVE_TURNSPEED;
    if (driveDir < 0)
      driveDir += 360;
    Input = true;
  }

  driveDir = driveDir % 360;

  if (keyDown(KEY_UPARROW))
  {
    if (driveSpeed >= 0)
    {
      driveSpeed += DRIVE_ACCELERATE;
      if (driveSpeed > MaxSpeed)
        driveSpeed = MaxSpeed;
    }
    else
    {
      driveSpeed += DRIVE_BRAKE;
      if (driveSpeed > 0)
        driveSpeed = 0;
    }
    Input = true;
  }
  else if (keyDown(KEY_DOWNARROW))
  {
    if (driveSpeed <= 0)
    {
      driveSpeed -= DRIVE_ACCELERATE;
      if (driveSpeed < -MaxSpeed)
        driveSpeed = -MaxSpeed;
    }
    else
    {
      driveSpeed -= DRIVE_BRAKE;
      if (driveSpeed < 0)
        driveSpeed = 0;
    }
    Input = true;
  }
  else
  {
    if (driveSpeed > 0)
    {
      driveSpeed -= DRIVE_DECELERATE;
      if (driveSpeed < 0)
        driveSpeed = 0;
    }
    else
    {
      driveSpeed += DRIVE_DECELERATE;
      if (driveSpeed > 0)
        driveSpeed = 0;
    }
  }

  return Input;
}

static bool driveInDriverRange(DROID* psDroid)
{
  if ((fabs(psDroid->x - psDrivenDroid->x) < FOLLOW_STOP_RANGE) && (fabs(psDroid->y - psDrivenDroid->y) < FOLLOW_STOP_RANGE))
    return true;

  return false;
}

static void driveMoveFollower(DROID* psDroid)
{
  if (driveBumpTime < gameTime)
    // Update the driven droid's followers.
    if (!driveInDriverRange(psDroid))
    {
      //psDroid->secondaryOrder&=~DSS_MOVEHOLD_SET;		// Remove secondary order ... this stops the droid from jumping back to GUARD mode ... see order.c #111 - tjc
      secondarySetState(psDroid, DSO_HALTTYPE, DSS_HALT_GUARD);
      // if the droid is currently guarding we need to change the order to a move
      if (psDroid->order == DORDER_GUARD)
        orderDroidLoc(psDroid, DORDER_MOVE, psDrivenDroid->x, psDrivenDroid->y);
      else
        // otherwise we just adjust its move-to location
        moveDroidTo(psDroid, psDrivenDroid->x, psDrivenDroid->y);
    }

  // Stop it when it gets within range of the driver.
  if (DoFollowRangeCheck)
  {
    if (driveInDriverRange(psDroid))
      psDroid->sMove.Status = MOVEINACTIVE;
    else
      AllInRange = false;
  }
}

static void driveMoveCommandFollowers(DROID* psDroid)
{
  DROID* psCurr;
  DROID_GROUP* psGroup = psDroid->psGroup;

  for (psCurr = psGroup->psList; psCurr != nullptr; psCurr = psCurr->psGrpNext)
    driveMoveFollower(psCurr);
}

// Call once per frame.
//
void driveUpdate(void)
{
  PROPULSION_STATS* psPropStats;

  AllInRange = true;

  if (DirectControl)
  {
    if (psDrivenDroid != nullptr)
    {
      if (bMultiPlayer && (driveBumpTime < gameTime))	// send latest info about driven droid.
        SendDroidInfo(psDrivenDroid, DORDER_MOVE, psDrivenDroid->x, psDrivenDroid->y, nullptr);

      //TO BE DONE:
      //clear the order on taking over the droid, to stop attacks..
      //send some sort of message when droids stopo and get inrange.

      // Check the driven droid is still selected
      if (psDrivenDroid->selected == false)
      {
        // if it's not then reset the driving system.
        driveSelectionChanged();
        return;
      }

      // Update the driven droid.
      if (driveControl(psDrivenDroid))
      {
        // If control did something then force the droid's move status.
        if (psDrivenDroid->sMove.Status != MOVEDRIVE)
        {
          psDrivenDroid->sMove.Status = MOVEDRIVE;
          ASSERT_TEXT((psDrivenDroid->droidType != DROID_TRANSPORTER),"Tried to control a transporter");
          driveDir = psDrivenDroid->direction % 360;
        }

        DoFollowRangeCheck = true;
      }

      // Is the driven droid under user control?
      if (psDrivenDroid->sMove.Status == MOVEDRIVE)
      {
        // Is it a command droid
        if ((psDrivenDroid->droidType == DROID_COMMAND) && (psDrivenDroid->psGroup != nullptr))
          driveMoveCommandFollowers(psDrivenDroid);

        for (DROID* psDroid : apsDroidLists[selectedPlayer])
        {
          psPropStats = &asPropulsionStats[psDroid->asBits[COMP_PROPULSION].nStat];

          if ((psDroid->selected) && (psDroid != psDrivenDroid) && (psDroid->droidType != DROID_TRANSPORTER) &&
            //((psPropStats->propulsionType != LIFT) || (psDroid->droidType == DROID_CYBORG)) ) {
            ((psPropStats->propulsionType != LIFT) || cyborgDroid(psDroid)))
            // Send new orders to it's followers.
            driveMoveFollower(psDroid);
        }
      }

      if (AllInRange)
        DoFollowRangeCheck = false;

      if (driveBumpTime < gameTime)
        // Send next order in 1 second.
        driveBumpTime = gameTime + GAME_TICKS_PER_SEC;
    }
    else
    {
#ifdef DRIVEFIXED
      // Start driving
      //DBPRINTF(("StartDriveMode\n");
      if (StartDriverMode(nullptr) == false)
      {
        //DBPRINTF(("StartObjectOrbit\n");
        //				// No droids to drive so start orbiting a structure.
        //				if(!OrbitIsValid()) {
        //					if(StartObjectOrbit((BASE_OBJECT*)intFindAStructure())) {
        //						MouseMovement(FALSE);
        //						setDrivingStatus(TRUE);
        //						DriveControlEnabled = TRUE;
        //					} else {
        //	DBPRINTF(("** Failed to start drive mode **\n");
        //					}
        //				}
      }
#endif
    }
  }
}

int32_t driveGetMoveSpeed(void) { return driveSpeed; }

int32_t driveGetMoveDir(void) { return driveDir; }

void driveSetDroidMove(DROID* psDroid)
{
  //	psDroid->sMove.speed = MAKEFRACT(driveSpeed);
  //	psDroid->sMove.dir = driveDir;
  psDroid->direction = static_cast<uint16_t>(driveDir);
}

// Dissable user control of droid, ie when interface is up.

void driveDisableControl(void) { DriveControlEnabled = false; }

// Enable user control of droid, ie when interface is down.
//
void driveEnableControl(void) { DriveControlEnabled = true; }

// Return TRUE if drive control is enabled.
//
bool driveControlEnabled(void) { return DriveControlEnabled; }

// Bring up the reticule.
//
void driveEnableInterface(bool AddReticule)
{
  if (AddReticule)
    intAddReticule();
  DriveInterfaceEnabled = true;
}

// Get rid of the reticule.
//
void driveDisableInterface(void)
{
  intResetScreen(false);
  intRemoveReticule();
  DriveInterfaceEnabled = false;
}

// Get rid of the reticule.
//
void driveDisableInterface2(void)
{
  DriveInterfaceEnabled = false;
}

// Return TRUE if the reticule is up.
//
bool driveInterfaceEnabled(void) { return DriveInterfaceEnabled; }

// Check for and process a user request for a new target.
//
void driveProcessAquireButton(void)
{
  if (mouseReleased(MOUSE_RMB) || keyPressed(KEY_S))
  {
    BASE_OBJECT* psObj;
    psObj = targetAquireNearestObjView((BASE_OBJECT*)psDrivenDroid,TARGET_TYPE_ANY);
  }
}

// Start structure placement for drive mode.
//
void driveStartBuild(void)
{
  intRemoveReticule();
  DriveInterfaceEnabled = false;
  driveEnableControl();
}

void driveStartDemolish(void)
{
  intRemoveReticule();
  DriveInterfaceEnabled = false;
  driveEnableControl();
}

// Stop structure placement for drive mode.
//
void driveStopBuild(void) {}

// Return TRUE if all the conditions for allowing user control of the droid are met.
//
bool driveAllowControl(void)
{
  if (TacticalActive || DriveInterfaceEnabled || (!DriveControlEnabled))
  {
    return false;
  }

  return true;
}

// Enable Tactical order mode.
//
void driveEnableTactical(void)
{
  StartTacticalScroll(true);
  TacticalActive = true;
  DebugTrace("Tactical Mode Activated\n");
}

// Disable Tactical order mode.
//
void driveDisableTactical(void)
{
  if (driveModeActive() && TacticalActive)
  {
    CancelTacticalScroll();
    //	MouseMovement(FALSE);
    //	SetMouseRange(0,16,16,639-16,479-16);
    //	SetMousePos(0,320,160);
    TacticalActive = false;
    DebugTrace("Tactical Mode Canceled\n");
  }
}

// Return TRUE if Tactical order mode is active.
//
bool driveTacticalActive(void) { return TacticalActive; }

void driveTacticalSelectionChanged(void)
{
  if (TacticalActive && psDrivenDroid)
  {
    StartTacticalScrollObj(true, (BASE_OBJECT*)psDrivenDroid);
    DebugTrace("driveTacticalSelectionChanged\n");
  }
}

// Player clicked in the radar window.
//
void driveProcessRadarInput(int x, int y)
{
  int32_t PosX, PosY;

  // when drive mode is active, clicking on the radar orders all selected droids
  // to move to this position.
  CalcRadarPosition(x, y, (uint32_t*)&PosX, (uint32_t*)&PosY);
  orderSelectedLoc(selectedPlayer, PosX * TILE_UNITS, PosY * TILE_UNITS);
}
