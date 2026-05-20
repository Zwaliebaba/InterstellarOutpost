#include "pch.h"
#include "WarCAM.h"
#include "Console.h"
#include "Display.h"
#include "Display3d.h"
#include "drive.h"
#include "Transform.h"
#include "Geometry.h"
#include "GTime.h"
#include "HCI.h"
#include "Map.h"
#include "Objects.h"
#include "oprint.h"
#include "Order.h"
#include "piedef.h"
#include "RayCast.h"
#include "Selection.h"

#define MODFRACT(value,mod) \
	while((value) < 0)	{ (value) += (mod); } \
	while((value) > (mod)) { (value) -= (mod); }

#define MIN_TRACK_HEIGHT 16

extern bool bTrackingTransporter;

static uint32_t testAngle = 250;
/* Holds all the details of our camera */
static WARCAM trackingCamera;

/* Present rotation for the 3d camera logo */
static int32_t warCamLogoRotation;

/* The fake target that we track when jumping to a new location on the radar */
static BASE_OBJECT radarTarget;

/* Do we trun to face when doing a radar jump? */
static bool bRadarAllign;

/* How far we track relative to the droids location - direction matters */
int32_t camDroidXOffset;
int32_t camDroidYOffset;
int32_t presAvAngle = 0;;
/* Camera logo spins at 120 degrees a second */
#define	LOGO_ROT_SPEED DEG(120)

/*	These are the DEFAULT offsets that make us track _behind_ a droid and allow
	it to be pretty far _down_ the screen, so we can see more 
*/
#define	CAM_DEFAULT_X_OFFSET	-400
#define CAM_DEFAULT_Y_OFFSET	-400
#define	MINCAMROTX	-20

/* Function Prototypes... */
/* Firstly for tracking position */
void updateCameraAcceleration(uint8_t update);
void updateCameraVelocity(uint8_t update);
void updateCameraPosition(uint8_t update);

/* And now, rotation */
void updateCameraRotationAcceleration(uint8_t update);
void updateCameraRotationVelocity(uint8_t update);
void updateCameraRotationPosition(uint8_t update);

void initWarCam(void);
bool processWarCam(void);
void setWarCamActive(bool status);
BASE_OBJECT* camFindTarget(void);
void camAllignWithTarget(BASE_OBJECT* psTarget);
bool camTrackCamera(void);
void camSwitchOff(void);
bool getWarCamStatus(void);
void camToggleInfo(void);
void setUpRadarTarget(int32_t x, int32_t y);
void requestRadarTrack(int32_t x, int32_t y);
bool getRadarTrackingStatus(void);
uint32_t getPositionMagnitude(void);
uint32_t getRotationMagnitude(void);
void toggleRadarAllignment(void);
void camInformOfRotation(iVector* rotation);
void processLeaderSelection(void);
int32_t getAverageTrackAngle(bool bCheckOnScreen);
int32_t getGroupAverageTrackAngle(uint32_t groupNumber, bool bCheckOnScreen);
void getTrackingConcerns(int32_t* x, int32_t* y, int32_t* z);
void getGroupTrackingConcerns(int32_t* x, int32_t* y, int32_t* z, uint32_t groupNumber, bool bOnScreen);

uint32_t getNumDroidsSelected(void);

/*	These used to be #defines but they're variable now as it may be necessary
	to allow the player	to customise tracking speed? Jim? 
*/
FRACT accelConstant, velocityConstant, rotAccelConstant, rotVelocityConstant;

/* How much info do you want when tracking a droid - this toggles full stat info */
static bool bFullInfo = false;

/* Are we requesting a new track to start that is a radar (location) track? */
static bool bRadarTrackingRequested = false;

/* World coordinates for a radar track/jump */
	
static FRACT radarX, radarY;

/*	Where we were up to (pos and rot) last update - allows us to see whether
	we are sufficently near our target to disable further tracking */
static iVector oldPosition, oldRotation;

/* The fraction of a second that the last game frame took */
static FRACT fraction;

static bool OldViewValid;

//-----------------------------------------------------------------------------------
/* Sets the camera to inactive to begin with */
void initWarCam(void)
{
  /* We're not intitially following anything */
  trackingCamera.status = CAM_INACTIVE;

  /* Set up the default tracking variables */
  accelConstant = ACCEL_CONSTANT;
  velocityConstant = VELOCITY_CONSTANT;
  rotAccelConstant = ROT_ACCEL_CONSTANT;
  rotVelocityConstant = ROT_VELOCITY_CONSTANT;

  /* Logo setup */
  warCamLogoRotation = 0;

  /* Offset from droid's world coords */
  camDroidXOffset = CAM_DEFAULT_X_OFFSET;
  camDroidYOffset = CAM_DEFAULT_Y_OFFSET;
  OldViewValid = false;
}

// Just turn it off.
//
void CancelWarCam(void)
{
  if (trackingCamera.target->type == OBJ_DROID)
    if (bTrackingTransporter && ((DROID*)trackingCamera.target)->droidType == DROID_TRANSPORTER)
      return;

  trackingCamera.status = CAM_INACTIVE;
}

/* Updates the camera position/angle along with the object movement */
bool processWarCam(void)
{
  BASE_OBJECT* foundTarget;
  bool Status = true;

  /* Get out if the camera isn't active */
  if (trackingCamera.status == CAM_INACTIVE)
    return (true);

  /* Calculate fraction of a second for last game frame */
  fraction = (MAKEFRACT(frameTime2) / MAKEFRACT(GAME_TICKS_PER_SEC));

  /* Ensure that the camera only ever flips state within this routine! */
  switch (trackingCamera.status)
  {
    case CAM_REQUEST:

      /* See if we can find the target to follow */
      foundTarget = camFindTarget();

      if (foundTarget && !foundTarget->died)
      {
        /* We've got one, so store away info */
        camAllignWithTarget(foundTarget);
        /* We're now into tracking status */
        trackingCamera.status = CAM_TRACKING;
        /* Inform via console */
        if (foundTarget->type == OBJ_DROID)
        {
          if (!getWarCamStatus()) { CONPRINTF(ConsoleString, (ConsoleString,"WZ/CAM  - %s",droidGetName((DROID*)foundTarget))); }
        }
      }
      else
        trackingCamera.status = CAM_INACTIVE;
      break;

    case CAM_TRACKING:
      /* Track the droid unless routine comes back false */
      if (!camTrackCamera())
      {
        /*
          Camera track came back false, either because droid died or is
          no longer selected, so reset to old values 
        */
        foundTarget = camFindTarget();
        if (foundTarget && !foundTarget->died)
          trackingCamera.status = CAM_REQUEST;
        else
          trackingCamera.status = CAM_RESET;
      }
      processLeaderSelection();
      break;
    case CAM_RESET:
      /* Reset camera to pre-droid tracking status */
      if ((trackingCamera.target == nullptr) || (trackingCamera.target->type != OBJ_TARGET))
        camSwitchOff();
    /* Switch to inactive mode */
      trackingCamera.status = CAM_INACTIVE;
      Status = false;
      break;
    default: Fatal("Weirdy status for tracking Camera");
      break;
  }
  return Status;
}

//-----------------------------------------------------------------------------------

/* Flips states for camera active */
void setWarCamActive(bool status)
{
  DebugTrace("setWarCamActive({})\n", status);

  /* We're trying to switch it on */
  if (status == true)
  {
    /* If it's not inactive then it's already in use - so return */
    /* We're tracking a droid */
    if (trackingCamera.status != CAM_INACTIVE)
    {
      if (bRadarTrackingRequested)
        trackingCamera.status = CAM_REQUEST;
      else
        return;
    }
    else
    /* Otherwise request the camera to track */
      trackingCamera.status = CAM_REQUEST;
  }
  else
  /* We trying to switch off */
  {
    /* Is it already off? */
    if (trackingCamera.status == CAM_INACTIVE)
      return;
    /* Attempt to set to normal */
    trackingCamera.status = CAM_RESET;
  }
}

//-----------------------------------------------------------------------------------

BASE_OBJECT* camFindDroidTarget(void)
{
  for (DROID* psDroid : apsDroidLists[selectedPlayer])
  {
    if (psDroid->selected)
      return ((BASE_OBJECT*)psDroid);
  }

  /* We didn't find one */
  return (nullptr);
}

/* Attempts to find the target for the camera to track */
BASE_OBJECT* camFindTarget(void)
{
  /*	See if we can find a selected droid. If there's more than one
    droid selected for the present player, then we track the oldest
    one. */

  if (bRadarTrackingRequested)
  {
    setUpRadarTarget(radarX, radarY);
    bRadarTrackingRequested = false;
    return (&radarTarget);
  }

  return camFindDroidTarget();
}

/* Stores away old viewangle info and sets up new distance and angles */
void camAllignWithTarget(BASE_OBJECT* psTarget)
{
  /* Store away the target */
  trackingCamera.target = psTarget;

  /* Save away all the view angles */
  trackingCamera.oldView.r.x = trackingCamera.rotation.x = MAKEFRACT(g_player.r.x);
  trackingCamera.oldView.r.y = trackingCamera.rotation.y = MAKEFRACT(g_player.r.y);
  trackingCamera.oldView.r.z = trackingCamera.rotation.z = MAKEFRACT(g_player.r.z);

  /* Store away the old positions and set the start position too */
  trackingCamera.oldView.p.x = trackingCamera.position.x = MAKEFRACT(g_player.p.x);
  trackingCamera.oldView.p.y = trackingCamera.position.y = MAKEFRACT(g_player.p.y);
  trackingCamera.oldView.p.z = trackingCamera.position.z = MAKEFRACT(g_player.p.z);

  /* No initial velocity for moving */
  trackingCamera.velocity.x = trackingCamera.velocity.y = trackingCamera.velocity.z = MAKEFRACT(0);
  /* Nor for rotation */
  trackingCamera.rotVel.x = trackingCamera.rotVel.y = trackingCamera.rotVel.z = MAKEFRACT(0);
  /* No initial acceleration for moving */
  trackingCamera.acceleration.x = trackingCamera.acceleration.y = trackingCamera.acceleration.z = MAKEFRACT(0);
  /* Nor for rotation */
  trackingCamera.rotAccel.x = trackingCamera.rotAccel.y = trackingCamera.rotAccel.z = MAKEFRACT(0);

  /* Sote the old distance */
  trackingCamera.oldDistance = getViewDistance();	//distance;

  /* Store away when we started */
  trackingCamera.lastUpdate = gameTime2;
  OldViewValid = true;
}

//-----------------------------------------------------------------------------------
/*	N.B. the code from here on in is not very PSX friendly as there's lots of 
	unfriendly little floats - essentially the next 6 functions */

void updateCameraAcceleration(uint8_t update)
{
  FRACT separation;
  int32_t realPos;
  int32_t xConcern, yConcern, zConcern;
  int32_t xBehind, yBehind;
  uint32_t multiAngle;

  int32_t angle = fabs(((g_player.r.x / 182) % 90));
  angle = 90 - angle;

  bool bFlying = false;
  if (trackingCamera.target->type == OBJ_DROID)
  {
    DROID* psDroid = (DROID*)trackingCamera.target;
    PROPULSION_STATS* psPropStats = &asPropulsionStats[psDroid->asBits[COMP_PROPULSION].nStat];
    if (psPropStats->propulsionType == LIFT)
      bFlying = true;
  }
  /*	This is where we check what it is we're tracking. 
    Were we to track a building or location - this is
    where it'd be set up */

  /*	If we're tracking a droid, then we nned to track slightly in front
    of it in order that the droid appears down the screen a bit. This means
    that we need to find an offset point from it relative to it's present 
    direction 
  */
  if (trackingCamera.target->type == OBJ_DROID)
  {
    /* Present direction is important */
    if (getNumDroidsSelected() > 2)
    {
      if (trackingCamera.target->selected)
        multiAngle = getAverageTrackAngle(true);
      else
        multiAngle = getGroupAverageTrackAngle(trackingCamera.target->group,true);
      xBehind = static_cast<int>(camDroidYOffset * Math::SinDeg(multiAngle));
      yBehind = static_cast<int>(camDroidXOffset * Math::CosDeg(multiAngle));
    }
    else
    {
      xBehind = static_cast<int>(camDroidYOffset * Math::SinDeg(trackingCamera.target->direction));
      yBehind = static_cast<int>(camDroidXOffset * Math::CosDeg(trackingCamera.target->direction));
    }
  }
  else
  {
    /* Irrelevant for normal radar tracking */
    xBehind = 0;
    yBehind = 0;
  }

  /*	Get these new coordinates */
  if (getNumDroidsSelected() > 2 && trackingCamera.target->type == OBJ_DROID)
  {
    xConcern = trackingCamera.target->x;		  // nb - still NEED to be set
    yConcern = trackingCamera.target->z;
    zConcern = trackingCamera.target->y;
    if (trackingCamera.target->selected)
      getTrackingConcerns(&xConcern, &yConcern, &zConcern);
    else
      getGroupTrackingConcerns(&xConcern, &yConcern, &zConcern, trackingCamera.target->group,true);

    yConcern += angle * 5;
  }
  else
  {
    xConcern = trackingCamera.target->x;
    yConcern = trackingCamera.target->z;
    zConcern = trackingCamera.target->y;
  }

  if (trackingCamera.target->type == OBJ_DROID && getNumDroidsSelected() <= 2)
    yConcern += angle * 5;

  if (update & X_UPDATE)
  {
    /* Need to update acceleration along x axis */
    realPos = xConcern - (CAM_X_SHIFT) - xBehind;
    separation = realPos - trackingCamera.position.x;
    if (!bFlying)
      trackingCamera.acceleration.x = (accelConstant * separation - velocityConstant * trackingCamera.velocity.x);
    else
      trackingCamera.acceleration.x = ((accelConstant * separation * 4) - (velocityConstant * 2 * trackingCamera.velocity.x));
  }

  if (update & Y_UPDATE)
  {
    /* Need to update acceleration along y axis */
    realPos = (yConcern);
    separation = realPos - trackingCamera.position.y;
    if (bFlying)
      separation = separation / 2;

    if (!bFlying)
      trackingCamera.acceleration.y = ((accelConstant) * separation - (velocityConstant) * trackingCamera.velocity.y);
    else
      trackingCamera.acceleration.y = (((accelConstant) * separation * 4) - ((velocityConstant) * 2 * trackingCamera.velocity.y));
  }

  if (update & Z_UPDATE)
  {
    /* Need to update acceleration along z axis */
    realPos = zConcern - (CAM_Z_SHIFT) - yBehind;
    separation = realPos - trackingCamera.position.z;
    if (!bFlying)
      trackingCamera.acceleration.z = (accelConstant * separation - velocityConstant * trackingCamera.velocity.z);
    else
      trackingCamera.acceleration.z = ((accelConstant * separation * 4) - (velocityConstant * 2 * trackingCamera.velocity.z));
  }
}

//-----------------------------------------------------------------------------------

void updateCameraVelocity(uint8_t update)
{
  /*	Get the time fraction of a second - the next two lines are present in 4
    of the next six functions. All 4 of these functions are called every frame, so
    it may be an idea to calculate these higher up and store them in a static but 
    I've left them in for clarity for now */


  FRACT fraction = (MAKEFRACT(frameTime2) / static_cast<FRACT>(GAME_TICKS_PER_SEC));

  if (update & X_UPDATE)
    trackingCamera.velocity.x += (trackingCamera.acceleration.x * fraction);

  if (update & Y_UPDATE)
    trackingCamera.velocity.y += (trackingCamera.acceleration.y * fraction);

  if (update & Z_UPDATE)
    trackingCamera.velocity.z += (trackingCamera.acceleration.z * fraction);
}

//-----------------------------------------------------------------------------------

void updateCameraPosition(uint8_t update)
{
  bool bFlying = false;
  if (trackingCamera.target->type == OBJ_DROID)
  {
    DROID* psDroid = (DROID*)(trackingCamera.target);
    PROPULSION_STATS* psPropStats = &asPropulsionStats[psDroid->asBits[COMP_PROPULSION].nStat];
    if (psPropStats->propulsionType == LIFT)
      bFlying = true;
  }
  /* See above */

  FRACT fraction = (MAKEFRACT(frameTime2) / static_cast<FRACT>(GAME_TICKS_PER_SEC));

  if (update & X_UPDATE)
    /* Need to update position along x axis */
    trackingCamera.position.x += (trackingCamera.velocity.x * fraction);

  if (update & Y_UPDATE)
    trackingCamera.position.y += (trackingCamera.velocity.y * fraction);

  if (update & Z_UPDATE)
    /* Need to update position along z axis */
    trackingCamera.position.z += (trackingCamera.velocity.z * fraction);
}

//-----------------------------------------------------------------------------------
/* Calculate the acceleration that the camera spins around at */
void updateCameraRotationAcceleration(uint8_t update)
{
  int32_t worldAngle;
  FRACT separation;
  DROID* psDroid;
  int32_t pitch;
  bool bGotFlying = false;
  int32_t xPos, yPos, zPos;

  bool bTooLow = false;
  if (trackingCamera.target->type == OBJ_DROID)
  {
    psDroid = (DROID*)(trackingCamera.target);
    PROPULSION_STATS* psPropStats = &asPropulsionStats[psDroid->asBits[COMP_PROPULSION].nStat];
    if (psPropStats->propulsionType == LIFT)
    {
      bGotFlying = true;
      uint32_t droidHeight = psDroid->z;
      uint32_t mapHeight = map_Height(psDroid->x, psDroid->y);
      uint32_t difHeight = fabs(droidHeight - mapHeight);
      if (difHeight < MIN_TRACK_HEIGHT)
        bTooLow = true;
    }
  }

  if (update & Y_UPDATE)
  {
    int32_t yConcern;
    /* Presently only y rotation being calculated - but same idea for other axes */
    /* Check what we're tracking */
    if (getNumDroidsSelected() > 2 && trackingCamera.target->type == OBJ_DROID)
    {
      if (trackingCamera.target->selected)
        yConcern = DEG(getAverageTrackAngle(false));//DEG(trackingCamera.target->direction);	
      else
        yConcern = DEG(getGroupAverageTrackAngle(trackingCamera.target->group,false));//DEG(trackingCamera.target->direction);	
    }
    else
      yConcern = DEG(trackingCamera.target->direction);
    yConcern += DEG(180);

    while (trackingCamera.rotation.y < 0)
      trackingCamera.rotation.y += DEG(360);

    /* Which way are we facing? */
    worldAngle = trackingCamera.rotation.y;
    separation = static_cast<FRACT>((yConcern - worldAngle));
    if (separation < DEG(-180))
      separation += DEG(360);
    else if (separation > DEG(180))
      separation -= DEG(360);

    /* Make new acceleration */
    trackingCamera.rotAccel.y = (rotAccelConstant * separation - rotVelocityConstant * trackingCamera.rotVel.y);
  }

  if (update & X_UPDATE)
  {
    int32_t xConcern;
    if (trackingCamera.target->type == OBJ_DROID && !bGotFlying)
    {
      psDroid = (DROID*)(trackingCamera.target);
      getTrackingConcerns(&xPos, &yPos, &zPos);
      if (trackingCamera.target->selected)
        getBestPitchToEdgeOfGrid(xPos, zPos, 360 - ((getAverageTrackAngle(true) + 180) % 360), &pitch);
      else
        getBestPitchToEdgeOfGrid(xPos, zPos, 360 - ((getGroupAverageTrackAngle(trackingCamera.target->group,true) + 180) % 360), &pitch);
      if (pitch < 14)
        pitch = 14;
      xConcern = DEG(-pitch);
    }
    else
    {
      xConcern = DEG(trackingCamera.target->pitch);
      xConcern += DEG(-16);
    }

    while (trackingCamera.rotation.x < 0)
      trackingCamera.rotation.x += DEG(360);
    worldAngle = trackingCamera.rotation.x;
    separation = static_cast<FRACT>((xConcern - worldAngle));

    MODFRACT(separation, DEG(360));

    if (separation < DEG(-180))
      separation += DEG(360);
    else if (separation > DEG(180))
      separation -= DEG(360);

    /* Make new acceleration */
    trackingCamera.rotAccel.x =
        /* Make this really slow */
        ((rotAccelConstant) * separation - rotVelocityConstant * trackingCamera.rotVel.x);
  }

  /* This looks a bit arse - looks like a flight sim */
  if (update & Z_UPDATE)
  {
    int32_t zConcern;

    if (bTooLow)
      zConcern = 0;
    else
      zConcern = DEG(trackingCamera.target->roll);
    while (trackingCamera.rotation.z < 0)
      trackingCamera.rotation.z += DEG(360);
    worldAngle = trackingCamera.rotation.z;
    separation = static_cast<FRACT>((zConcern - worldAngle));
    if (separation < DEG(-180))
      separation += DEG(360);
    else if (separation > DEG(180))
      separation -= DEG(360);

    /* Make new acceleration */
    trackingCamera.rotAccel.z =
        ((rotAccelConstant / 1) * separation - rotVelocityConstant * trackingCamera.rotVel.z);
  }
}

//-----------------------------------------------------------------------------------
/*	Calculate the velocity that the camera spins around at - just add previously
	calculated acceleration */
void updateCameraRotationVelocity(uint8_t update)
{
  FRACT fraction = (MAKEFRACT(frameTime2) / static_cast<FRACT>(GAME_TICKS_PER_SEC));

  if (update & Y_UPDATE)
    trackingCamera.rotVel.y += (trackingCamera.rotAccel.y * fraction);
  if (update & X_UPDATE)
    trackingCamera.rotVel.x += (trackingCamera.rotAccel.x * fraction);
  if (update & Z_UPDATE)
    trackingCamera.rotVel.z += (trackingCamera.rotAccel.z * fraction);
}

//-----------------------------------------------------------------------------------
/* Move the camera around by adding the velocity */
void updateCameraRotationPosition(uint8_t update)
{



  FRACT fraction = (MAKEFRACT(frameTime2) / static_cast<FRACT>(GAME_TICKS_PER_SEC));

  if (update & Y_UPDATE)
    trackingCamera.rotation.y += (trackingCamera.rotVel.y * fraction);
  if (update & X_UPDATE)
    trackingCamera.rotation.x += (trackingCamera.rotVel.x * fraction);
  if (update & Z_UPDATE)
    trackingCamera.rotation.z += (trackingCamera.rotVel.z * fraction);
}

bool nearEnough(void)
{
  bool retVal = false;

  int32_t xPos = g_player.p.x + (VISIBLE_XTILES * TILE_UNITS) / 2;
  int32_t yPos = g_player.p.z + (VISIBLE_YTILES * TILE_UNITS) / 2;

  if ((fabs(xPos - trackingCamera.target->x) <= 256) && (fabs(yPos - trackingCamera.target->y) <= 256))
    retVal = true;
  return (retVal);
}

/* Updates the viewpoint according to the object being tracked */
bool camTrackCamera(void)
{
  bool bFlying = false;

  /* Update the acceleration,velocity and position of the camera for movement */
  updateCameraAcceleration(CAM_ALL);
  updateCameraVelocity(CAM_ALL);
  updateCameraPosition(CAM_ALL);

  /* Update the acceleration,velocity and rotation of the camera for rotation */
  /*	You can track roll as well (z axis) but it makes you ill and looks 
    like a flight sim, so for now just pitch and orientation */

  if (trackingCamera.target->type == OBJ_DROID)
  {
    DROID* psDroid = (DROID*)(trackingCamera.target);
    PROPULSION_STATS* psPropStats = &asPropulsionStats[psDroid->asBits[COMP_PROPULSION].nStat];
    if (psPropStats->propulsionType == LIFT)
      bFlying = true;
  }

  if (bRadarAllign || trackingCamera.target->type == OBJ_DROID)
  {
    if (bFlying)
      updateCameraRotationAcceleration(CAM_ALL);
    else
      updateCameraRotationAcceleration(CAM_X_AND_Y);
  }
  if (bFlying)
  {
    updateCameraRotationVelocity(CAM_ALL);
    updateCameraRotationPosition(CAM_ALL);
  }
  else
  {
    updateCameraRotationVelocity(CAM_X_AND_Y);
    updateCameraRotationPosition(CAM_X_AND_Y);
  }

  /* Record the old positions for comparison */
  oldPosition.x = g_player.p.x;
  oldPosition.y = g_player.p.y;
  oldPosition.z = g_player.p.z;

  /* Update the position that's now stored in trackingCamera.position (iVector) */
  g_player.p.x = trackingCamera.position.x;
  g_player.p.y = trackingCamera.position.y;
  g_player.p.z = trackingCamera.position.z;

  /* Record the old positions for comparison */
  oldRotation.x = g_player.r.x;
  oldRotation.y = g_player.r.y;
  oldRotation.z = g_player.r.z;

  /* Update the rotations that're now stored in trackingCamera.rotation (iVector) */
  g_player.r.x = trackingCamera.rotation.x;
  /*if(!bIsBuilding)*/
  g_player.r.y = trackingCamera.rotation.y;
  g_player.r.z = trackingCamera.rotation.z;

  /* There's a minimum for this - especially when John's VTOL code lets them land vertically on cliffs */
  if (g_player.r.x > DEG(360+MAX_PLAYER_X_ANGLE))
    g_player.r.x = DEG(360+MAX_PLAYER_X_ANGLE);

  /* Clip the position to the edge of the map */
  CheckScrollLimits();

  /* Store away our last update as acceleration and velocity are all fn()/dt */
  trackingCamera.lastUpdate = gameTime2;
  if (bFullInfo)
  {
    flushConsoleMessages();
    if (trackingCamera.target->type == OBJ_DROID)
      printDroidInfo((DROID*)(trackingCamera.target));
  }

  /* Switch off if we're jumping to a new location and we've got there */
  if (getRadarTrackingStatus())
    /*	This will ensure we come to a rest and terminate the tracking
			routine once we're close enough 
		*/
    if (getRotationMagnitude() < 10000)
      if (nearEnough() && getPositionMagnitude() < 60)
        camToggleStatus();
  return (true);
}

//-----------------------------------------------------------------------------------
#define	LEADER_LEFT			1
#define	LEADER_RIGHT		2
#define	LEADER_UP			3
#define	LEADER_DOWN			4
#define LEADER_STATIC		5

void processLeaderSelection(void)
{
  DROID* psNew = nullptr;
  uint32_t leaderClass;
  uint32_t dif;

  if (getWarCamStatus())
  {
    /* Only do if we're tracking a droid */
    if (trackingCamera.target->type != OBJ_DROID)
      return;
  }
  else
    return;

  /* Don't do if we're driving?! */
  if (getDrivingStatus())
    return;

  DROID* psPresent = (DROID*)(trackingCamera.target);

  if (keyPressed(KEY_LEFTARROW))
    leaderClass = LEADER_LEFT;

  else if (keyPressed(KEY_RIGHTARROW))
    leaderClass = LEADER_RIGHT;

  else if (keyPressed(KEY_UPARROW))
    leaderClass = LEADER_UP;

  else if (keyPressed(KEY_DOWNARROW))
    leaderClass = LEADER_DOWN;
  else
    leaderClass = LEADER_STATIC;

  bool bSuccess = false;
  uint32_t bestSoFar = UINT32_MAX;
  switch (leaderClass)
  {
    case LEADER_LEFT:
      for (DROID* psDroid : apsDroidLists[selectedPlayer])
        /* Is it even on the sscreen? */
        if (DrawnInLastFrame(psDroid->sDisplay.frameNumber) && psDroid->selected && psDroid != psPresent)
          if (psDroid->sDisplay.screenX < psPresent->sDisplay.screenX)
          {
            dif = psPresent->sDisplay.screenX - psDroid->sDisplay.screenX;
            if (dif < bestSoFar)
            {
              bestSoFar = dif;
              bSuccess = true;
              psNew = psDroid;
            }
          }
      break;
    case LEADER_RIGHT:
      for (DROID* psDroid : apsDroidLists[selectedPlayer])
        /* Is it even on the sscreen? */
        if (DrawnInLastFrame(psDroid->sDisplay.frameNumber) && psDroid->selected && psDroid != psPresent)
          if (psDroid->sDisplay.screenX > psPresent->sDisplay.screenX)
          {
            dif = psDroid->sDisplay.screenX - psPresent->sDisplay.screenX;
            if (dif < bestSoFar)
            {
              bestSoFar = dif;
              bSuccess = true;
              psNew = psDroid;
            }
          }
      break;
    case LEADER_UP:
      for (DROID* psDroid : apsDroidLists[selectedPlayer])
        /* Is it even on the sscreen? */
        if (DrawnInLastFrame(psDroid->sDisplay.frameNumber) && psDroid->selected && psDroid != psPresent)
          if (psDroid->sDisplay.screenY < psPresent->sDisplay.screenY)
          {
            dif = psPresent->sDisplay.screenY - psDroid->sDisplay.screenY;
            if (dif < bestSoFar)
            {
              bestSoFar = dif;
              bSuccess = true;
              psNew = psDroid;
            }
          }
      break;
    case LEADER_DOWN:
      for (DROID* psDroid : apsDroidLists[selectedPlayer])
        /* Is it even on the sscreen? */
        if (DrawnInLastFrame(psDroid->sDisplay.frameNumber) && psDroid->selected && psDroid != psPresent)
          if (psDroid->sDisplay.screenY > psPresent->sDisplay.screenY)
          {
            dif = psDroid->sDisplay.screenY - psPresent->sDisplay.screenY;
            if (dif < bestSoFar)
            {
              bestSoFar = dif;
              bSuccess = true;
              psNew = psDroid;
            }
          }
      break;
    case LEADER_STATIC:
      break;
  }
  if (bSuccess)
    camAllignWithTarget((BASE_OBJECT*)psNew);
}

//-----------------------------------------------------------------------------------
DROID* getTrackingDroid(void)
{
  if (!getWarCamStatus())
    return (nullptr);
  if (trackingCamera.status != CAM_TRACKING)
    return (nullptr);
  if (trackingCamera.target->type != OBJ_DROID)
    return (nullptr);
  return (DROID*)(trackingCamera.target);
}

//-----------------------------------------------------------------------------------
int32_t getGroupAverageTrackAngle(uint32_t groupNumber, bool bCheckOnScreen)
{
  FRACT yTotal;
  FRACT averageAngleFloat;
  int32_t retVal;

  /* Initialize all the stuff */
  int32_t droidCount = 0;
  int32_t averageAngle = 0;
  /* Set totals to zero */
  FRACT xTotal = yTotal = 0.0f;

  /* Got thru' all droids */
  for (DROID* psDroid : apsDroidLists[selectedPlayer])
    /* Is he worth considering? */
    if (psDroid->group == groupNumber)
      if (bCheckOnScreen ? droidOnScreen(psDroid, DISP_WIDTH() / 6) : true)
      {
        droidCount++;
        averageAngle += psDroid->direction;
        FRACT xShift = Math::SinDeg(psDroid->direction);
        FRACT yShift = Math::CosDeg(psDroid->direction);
        xTotal += xShift;
        yTotal += yShift;
      }

  if (droidCount)
  {
    retVal = (averageAngle / droidCount);
    averageAngleFloat = Math::RadToDeg(atan2(xTotal,yTotal));
  }
  else
    retVal = 0;
  presAvAngle = MAKEINT(averageAngleFloat);//retVal;
  return (presAvAngle);
}

//-----------------------------------------------------------------------------------
int32_t getAverageTrackAngle(bool bCheckOnScreen)
{
  FRACT yTotal;
  FRACT averageAngleFloat;

  /* Initialize all the stuff */
  int32_t droidCount = 0;
  int32_t averageAngle = 0;
  /* Set totals to zero */
  FRACT xTotal = yTotal = 0.0f;

  /* Got thru' all droids */
  for (DROID* psDroid : apsDroidLists[selectedPlayer])
    /* Is he worth selecting? */
    if (psDroid->selected)
      if (bCheckOnScreen ? droidOnScreen(psDroid, DISP_WIDTH() / 6) : true)
      {
        droidCount++;
        averageAngle += psDroid->direction;
        FRACT xShift = Math::SinDeg(psDroid->direction);
        FRACT yShift = Math::CosDeg(psDroid->direction);
        xTotal += xShift;
        yTotal += yShift;
      }
  if (droidCount)
  {
    averageAngleFloat = Math::RadToDeg(static_cast<float>(atan2(xTotal,yTotal)));
  }
  else
    averageAngleFloat = 0;
  presAvAngle = MAKEINT(averageAngleFloat);
  return (presAvAngle);
}

//-----------------------------------------------------------------------------------
int32_t getPresAngle(void) { return (presAvAngle); }
//-----------------------------------------------------------------------------------

//-----------------------------------------------------------------------------------
uint32_t getNumDroidsSelected(void)
{
  return (selNumSelected(selectedPlayer));
}

//-----------------------------------------------------------------------------------
void getTrackingConcerns(int32_t* x, int32_t* y, int32_t* z)
{
  int32_t yTotals, zTotals;
  uint32_t count;

  int32_t xTotals = yTotals = zTotals = 0;
  count = 0;
  for (DROID* psDroid : apsDroidLists[selectedPlayer])
    if (psDroid->selected)
      if (droidOnScreen(psDroid, DISP_WIDTH() / 4))
      {
        count++;
        xTotals += psDroid->x;
        yTotals += psDroid->z;	// note the flip
        zTotals += psDroid->y;
      }

  if (count)	// necessary!!!!!!!
  {
    *x = xTotals / count;
    *y = yTotals / count;
    *z = zTotals / count;
  }
}

//-----------------------------------------------------------------------------------
void getGroupTrackingConcerns(int32_t* x, int32_t* y, int32_t* z, uint32_t groupNumber, bool bOnScreen)
{
  int32_t yTotals, zTotals;
  uint32_t count;

  int32_t xTotals = yTotals = zTotals = 0;
  count = 0;
  for (DROID* psDroid : apsDroidLists[selectedPlayer])
    if (psDroid->group == groupNumber)
      if (bOnScreen ? droidOnScreen(psDroid, DISP_WIDTH() / 4) : true)
      {
        count++;
        xTotals += psDroid->x;
        yTotals += psDroid->z;	// note the flip
        zTotals += psDroid->y;
      }

  if (count)	// necessary!!!!!!!
  {
    *x = xTotals / count;
    *y = yTotals / count;
    *z = zTotals / count;
  }
}

/* Static function that switches off tracking - and might not be desirable? - Jim?*/
void camSwitchOff(void)
{
  /* Restore the angles */
  g_player.r.z = trackingCamera.oldView.r.z;

  /* Restore distance */
  setViewDistance(trackingCamera.oldDistance);
}

//-----------------------------------------------------------------------------------

/* Returns whether or not the tracking camera is active */
bool getWarCamStatus(void)
{
  /* Is it switched off? */
  if (trackingCamera.status == CAM_INACTIVE)
    return (false);
  /* Tracking is ON */
  return (true);
}

//-----------------------------------------------------------------------------------

/* Flips the status of tracking to the opposite of what it presently is */
void camToggleStatus(void)
{
  /* If it's off */
  if (trackingCamera.status == CAM_INACTIVE)
    /* Switch it on */
    setWarCamActive(true);
  else
    /* Otherwise, switch it off */
    setWarCamActive(false);
}

/*	Flips on/off whether we print out full info about the droid being tracked.
	If ON then this info is permanent on screen and realtime updating */
void camToggleInfo(void) { bFullInfo = !bFullInfo; }

/* Sets up the dummy target for the camera */
//void	setUpRadarTarget(SDWORD x, SDWORD y)
void setUpRadarTarget(int32_t x, int32_t y)
{
  radarTarget.x = x;
  radarTarget.y = y;
  if ((x < 0) || (y < 0) || (x > static_cast<int32_t>((mapWidth - 1) * TILE_UNITS)) || (y > static_cast<int32_t>((mapHeight - 1) * TILE_UNITS)))
    radarTarget.z = 128 * ELEVATION_SCALE;
  else
    radarTarget.z = map_Height(x, y);
  radarTarget.direction = static_cast<uint16_t>(calcDirection(g_player.p.x, g_player.p.z, x, y));
  radarTarget.pitch = 0;
  radarTarget.roll = 0;
  radarTarget.type = OBJ_TARGET;
  radarTarget.died = 0;
}

/* Informs the tracking camera that we want to start tracking to a new radar target */
void requestRadarTrack(int32_t x, int32_t y)
{
  radarX = static_cast<int16_t>(x);
  radarY = static_cast<int16_t>(y);
  bRadarTrackingRequested = true;
  trackingCamera.status = CAM_REQUEST;
  processWarCam();
}

/* Returns whether we're presently tracking to a new _location_ */
bool getRadarTrackingStatus(void)
{
  bool retVal;

  if (trackingCamera.status == CAM_INACTIVE)
    retVal = false;
  else
  {
    if (trackingCamera.target && trackingCamera.target->type == OBJ_TARGET)
      retVal = true;
    else
      retVal = false;
  }
  return (retVal);
}

void toggleRadarAllignment(void) { bRadarAllign = !bRadarAllign; }

/* Returns how far away we are from our goal in a radar track */
uint32_t getPositionMagnitude(void)
{
  iVector dif;

  dif.x = fabs(g_player.p.x - oldPosition.x);
  dif.y = fabs(g_player.p.y - oldPosition.y);
  dif.z = fabs(g_player.p.z - oldPosition.z);
  uint32_t val = (dif.x * dif.x) + (dif.y * dif.y) + (dif.z * dif.z);
  return (val);
}

/* Rteurns how far away we are from our goal in rotation */
uint32_t getRotationMagnitude(void)
{
  iVector dif;

  dif.x = fabs(g_player.r.x - oldRotation.x);
  dif.y = fabs(g_player.r.y - oldRotation.y);
  dif.z = fabs(g_player.r.z - oldRotation.z);
  uint32_t val = (dif.x * dif.x) + (dif.y * dif.y) + (dif.z * dif.z);
  return (val);
}

void camInformOfRotation(iVector* rotation)
{
  trackingCamera.rotation.x = rotation->x;
  trackingCamera.rotation.y = rotation->y;
  trackingCamera.rotation.z = rotation->z;
}
