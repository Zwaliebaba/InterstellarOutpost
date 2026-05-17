/*
 * Display.h
 *
 * Definitions for the display system structures and routines.
 *
 */

#ifndef _display_h
#define _display_h

#include "base.h"
#include "Structure.h"

/* Initialize the display system */
bool dispInitialize(void);

void shakeStart(void);

/* Tidy up after a mode change */
bool dispModeChange();

/* Process the user input. This just processes the key input and jumping around the radar*/
//extern BOOL processInput(void);

void ProcessRadarInput(void);

void processInput(void);
/*don't want to do any of these whilst in the Intelligence Screen*/
void processMouseClickInput(void);

void scroll(void);

bool DrawnInLastFrame(int32_t Frame);

// Clear all selections.
void clearSel(void);
// Clear all selections and stop driver mode.
void clearSelection(void);
// deal with selecting a droid
void dealWithDroidSelect(DROID* psDroid, bool bDragBox);

bool buildingDamaged(STRUCTURE* psStructure);
void setInvertMouseStatus(bool val);
bool getInvertMouseStatus(void);

bool getRadarJumpStatus(void);

void setRadarJump(bool val);

uint32_t getTargetType(void);

/* Do the 3D display */
void displayWorld(void);

// Illumination value for standard light level "as the artist drew it" ... not darker, not lighter
#define ILLUMINATION_NONE (13)

//#define MAX_SCROLL_SPEED	1600
//#define SCROLL_SPEED_ACCEL	800

#define MAX_SCROLL_SPEED (800+scroll_speed_accel)	// make max speed dependant on accel chosen.

extern uint32_t scroll_speed_accel;			// now user modifyable.

#define DRAG_INACTIVE 0
#define DRAG_DRAGGING 1
#define DRAG_RELEASED 2
#define DRAG_PLACING  3

#define BOX_PULSE_SPEED	50

struct _dragBox
{
  uint32_t x1;
  uint32_t y1;
  uint32_t x2;
  uint32_t y2;
  uint32_t status;
  uint32_t lastTime;
  uint32_t boxColourIndex;
};

extern struct _dragBox dragBox3D, wallDrag;

using MOUSE_POINTER = enum _pointer
{
  MP_ATTACH = 99,
  MP_ATTACK,
  MP_BRIDGE,
  MP_BUILD,
  MP_EMBARK,
  MP_FIX,
  MP_GUARD,
  MP_JAM,
  MP_MOVE,
  MP_PICKUP,
  MP_REPAIR,
  MP_SELECT,
  MP_LOCKON,
  MP_MENSELECT,
  MP_BOMB
};

using SELECTION_TYPE = enum _selectionTypes
{
  SC_DROID_CONSTRUCT,
  SC_DROID_DIRECT,
  SC_DROID_INDIRECT,
  SC_DROID_CLOSE,
  SC_DROID_SENSOR,
  SC_DROID_ECM,
  SC_DROID_BRIDGE,
  SC_DROID_RECOVERY,
  SC_DROID_COMMAND,
  SC_DROID_BOMBER,
  SC_DROID_TRANSPORTER,
  SC_DROID_DEMOLISH,
  SC_DROID_REPAIR,
  SC_INVALID,
};

using MOUSE_TARGET = enum _targets
{
  MT_TERRAIN,
  MT_RESOURCE,
  MT_BLOCKING,
  MT_RIVER,
  MT_TRENCH,
  MT_OWNSTRDAM,
  MT_OWNSTROK,
  MT_OWNSTRINCOMP,
  MT_REPAIR,
  MT_REPAIRDAM,
  MT_ENEMYSTR,
  MT_TRANDROID,
  MT_OWNDROID,
  MT_OWNDROIDDAM,
  MT_ENEMYDROID,
  MT_COMMAND,
  MT_ARTIFACT,
  MT_DAMFEATURE,
  MT_SENSOR,
  MT_WRECKFEATURE,
  MT_CONSTRUCT,
  MT_SENSORSTRUCT,
  MT_SENSORSTRUCTDAM,

  MT_NOTARGET		//leave as last one
};

extern bool mouseAtEdge;
extern bool edgeOfMap;
extern bool gameStats;
extern bool bigBlueInWorld;
extern bool missionComplete;
extern bool godMode;
extern uint16_t RadarZoomLevel;

// reset the input state
void resetInput(void);

void ResetMouseBoundryConditions(void);
bool IsMouseAtBottom(void);
bool IsMouseAtTop(void);
bool IsMouseAtRight(void);
bool IsMouseAtLeft(void);
bool CheckObjInScrollLimits(uint16_t* xPos, uint16_t* zPos);
bool CheckInScrollLimits(int32_t* xPos, int32_t* zPos);
bool CheckScrollLimits(void);
//extern BOOL	widgetsOn;
extern bool rotActive;
extern float gamma;
//extern BOOL	forceWidgetsOn;

BASE_OBJECT* mouseTarget(void);

bool StartObjectOrbit(BASE_OBJECT* psObj);
void CancelObjectOrbit(void);

void FinishDeliveryPosition(uint32_t xPos, uint32_t yPos, void* UserData);
void CancelDeliveryRepos(void);
void StartDeliveryPosition(OBJECT_POSITION* psLocation, bool driveActive);
bool GetDeliveryRepos(uint32_t* xPos, uint32_t* yPos);
bool DeliveryReposValid(void);

void StartTacticalScroll(bool driveActive);
void StartTacticalScrollObj(bool driveActive, BASE_OBJECT* psObj);
void CancelTacticalScroll(void);
void MoveTacticalScroll(int32_t xVel, int32_t yVel);
bool getRotActive(void);
int32_t getDesiredPitch(void);
void setDesiredPitch(int32_t pitch);

#define MAX_PLAYER_X_ANGLE	(-14)
#define MIN_PLAYER_X_ANGLE	(-50)

#define	HIDDEN_FRONTEND_WIDTH	(640)
#define	HIDDEN_FRONTEND_HEIGHT	(480)

//access function for bSensorAssigned variable
void setSensorAssigned(void);
void setShakeStatus(bool val);
bool getShakeStatus(void);

void displayInitVars(void);

DROID* constructorDroidSelected(uint32_t player);

void BeepMessage(uint32_t StringID);
void AddDerrickBurningMessage(void);

// check whether the queue order keys are pressed
bool ctrlShiftDown(void);

#endif
