#include "pch.h"
#include "Display.h"
#include "Component.h"
#include "Console.h"
#include "Display3D.h"
#include "Edit3D.h"
#include "Effects.h"
#include "GTime.h"
#include "Gateway.h"
#include "Geometry.h"
#include "HCI.h"
#include "IntImage.h"
#include "IntOrder.h"
#include "KeyBind.h"
#include "KeyMap.h"
#include "Loop.h"
#include "Map.h"
#include "Mechanics.h"
#include "Order.h"
#include "Radar.h"
#include "Script.h"
#include "ScriptCB.h"
#include "ScriptExtern.h"
#include "ScriptTabs.h"
#include "Selection.h"
#include "Text.h"
#include "Transporter.h"
#include "WarCAM.h"
#include "LegacyAudio.h"
#include "audio_id.h"
#include "drive.h"
#include "fractions.h"
#include "inGameOp.h"
#include "multiplay.h"
#include "pieState.h"
#include "Renderer.h"
#include "pieclip.h"		// ffs am
#include "piedef.h"
#include "projectile.h"
#include "resource.h"
#include "target.h"

#define	SHAKE_TIME	(1500)

#define TD_SCROLL_DIV 2

#define pi 3.141592657
struct _dragBox dragBox3D, wallDrag;

#define POSSIBLE_SELECTIONS		13
#define POSSIBLE_TARGETS		23

uint32_t arnMPointers[POSSIBLE_TARGETS][POSSIBLE_SELECTIONS] = {
  // empty terrain tile
  {IDC_MOVE,IDC_MOVE,IDC_MOVE,IDC_MOVE,IDC_MOVE,IDC_MOVE,IDC_MOVE,IDC_MOVE,IDC_MOVE, IDC_BOMB,IDC_NOTPOSSIBLE,IDC_MOVE,IDC_MOVE},
  // resource tile
  {
    IDC_BUILD,IDC_MOVE,IDC_MOVE,IDC_MOVE,IDC_MOVE,IDC_MOVE,IDC_MOVE,IDC_MOVE,IDC_MOVE, IDC_NOTPOSSIBLE,IDC_NOTPOSSIBLE,IDC_NOTPOSSIBLE,IDC_NOTPOSSIBLE
  },
  // impassible tile
  {
    IDC_NOTPOSSIBLE,IDC_NOTPOSSIBLE,IDC_NOTPOSSIBLE,IDC_NOTPOSSIBLE,IDC_NOTPOSSIBLE, IDC_NOTPOSSIBLE,IDC_NOTPOSSIBLE,IDC_NOTPOSSIBLE,IDC_NOTPOSSIBLE,
    IDC_NOTPOSSIBLE, IDC_NOTPOSSIBLE,IDC_NOTPOSSIBLE,IDC_NOTPOSSIBLE
  },
  // river tile
  {
    IDC_NOTPOSSIBLE,IDC_NOTPOSSIBLE,IDC_NOTPOSSIBLE,IDC_NOTPOSSIBLE,IDC_NOTPOSSIBLE, IDC_BRIDGE,IDC_NOTPOSSIBLE,IDC_NOTPOSSIBLE,IDC_NOTPOSSIBLE,
    IDC_NOTPOSSIBLE, IDC_NOTPOSSIBLE,IDC_NOTPOSSIBLE,IDC_NOTPOSSIBLE
  },
  // trench tile
  {
    IDC_NOTPOSSIBLE,IDC_NOTPOSSIBLE,IDC_NOTPOSSIBLE,IDC_NOTPOSSIBLE,IDC_NOTPOSSIBLE, IDC_BRIDGE,IDC_NOTPOSSIBLE,IDC_NOTPOSSIBLE,IDC_NOTPOSSIBLE,
    IDC_NOTPOSSIBLE, IDC_NOTPOSSIBLE,IDC_NOTPOSSIBLE,IDC_NOTPOSSIBLE
  },
  // damaged friendly structure
  {IDC_FIX,IDC_GUARD,IDC_GUARD,IDC_GUARD,IDC_GUARD,IDC_GUARD,IDC_MOVE,IDC_MOVE, IDC_GUARD,IDC_NOTPOSSIBLE,IDC_NOTPOSSIBLE,IDC_DEST,IDC_MOVE},
  // undamaged friendly structure
  {IDC_NOTPOSSIBLE,IDC_GUARD,IDC_GUARD,IDC_GUARD,IDC_GUARD,IDC_GUARD,IDC_MOVE,IDC_MOVE, IDC_GUARD,IDC_NOTPOSSIBLE,IDC_NOTPOSSIBLE,IDC_DEST,IDC_MOVE},
  // partially built friendly structure
  {IDC_BUILD,IDC_GUARD,IDC_GUARD,IDC_GUARD,IDC_GUARD,IDC_GUARD,IDC_MOVE,IDC_MOVE, IDC_GUARD,IDC_NOTPOSSIBLE,IDC_NOTPOSSIBLE,IDC_DEST,IDC_MOVE},
  // friendly repair facility
  {
    IDC_SEEKREPAIR,IDC_SEEKREPAIR,IDC_SEEKREPAIR,IDC_SEEKREPAIR,IDC_SEEKREPAIR, IDC_SEEKREPAIR,IDC_SEEKREPAIR,IDC_SEEKREPAIR,IDC_SEEKREPAIR,
    IDC_SEEKREPAIR, IDC_NOTPOSSIBLE,IDC_DEST,IDC_SEEKREPAIR
  },
  // friendly damagedrepair facility
  {
    IDC_FIX,IDC_SEEKREPAIR,IDC_SEEKREPAIR,IDC_SEEKREPAIR,IDC_SEEKREPAIR, IDC_SEEKREPAIR,IDC_SEEKREPAIR,IDC_SEEKREPAIR,IDC_SEEKREPAIR,IDC_SEEKREPAIR,
    IDC_NOTPOSSIBLE,IDC_DEST,IDC_SEEKREPAIR
  },
  // enemy structure
  {IDC_MOVE,IDC_ATTACK,IDC_ATTACK,IDC_ATTACK,IDC_LOCKON,IDC_JAM,IDC_ATTACK, IDC_ATTACK,IDC_ATTACK,IDC_BOMB,IDC_NOTPOSSIBLE,IDC_NOTPOSSIBLE,IDC_MOVE},
  // transport
  {
    IDC_EMBARK,IDC_EMBARK,IDC_EMBARK,IDC_EMBARK,IDC_EMBARK,IDC_EMBARK,IDC_EMBARK, IDC_EMBARK,IDC_EMBARK,IDC_NOTPOSSIBLE,IDC_NOTPOSSIBLE,
    IDC_NOTPOSSIBLE,IDC_EMBARK
  },
  // friendly droid
  {
    IDC_SELECT,IDC_SELECT,IDC_SELECT,IDC_SELECT,IDC_SELECT,IDC_SELECT,IDC_SELECT, IDC_SELECT,IDC_SELECT,IDC_NOTPOSSIBLE,IDC_NOTPOSSIBLE,
    IDC_NOTPOSSIBLE,IDC_SELECT
  },
  // damaged friendly droid
  {
    IDC_SELECT,IDC_SELECT,IDC_SELECT,IDC_SELECT,IDC_SELECT,IDC_SELECT,IDC_SELECT, IDC_PICKUP,IDC_SELECT,IDC_NOTPOSSIBLE,IDC_NOTPOSSIBLE,
    IDC_NOTPOSSIBLE,IDC_FIX
  },
  // enemy droid
  {
    IDC_MOVE,IDC_ATTACK,IDC_ATTACK,IDC_ATTACK,IDC_LOCKON,IDC_JAM,IDC_MOVE, IDC_MOVE,IDC_ATTACK,IDC_NOTPOSSIBLE,IDC_NOTPOSSIBLE,IDC_NOTPOSSIBLE,
    IDC_MOVE
  },
  // command droid
  {
    IDC_SELECT,IDC_ATTACH,IDC_ATTACH,IDC_ATTACH,IDC_ATTACH,IDC_ATTACH,IDC_ATTACH, IDC_ATTACH,IDC_SELECT,IDC_NOTPOSSIBLE,IDC_NOTPOSSIBLE,
    IDC_NOTPOSSIBLE,IDC_ATTACH
  },
  // artefact
  {
    IDC_PICKUP,IDC_PICKUP,IDC_PICKUP,IDC_PICKUP,IDC_PICKUP,IDC_PICKUP,IDC_PICKUP, IDC_PICKUP,IDC_PICKUP,IDC_NOTPOSSIBLE,IDC_NOTPOSSIBLE,IDC_PICKUP,
    IDC_PICKUP
  },
  // feature that can be damaged ie attacked
  {
    IDC_NOTPOSSIBLE,IDC_ATTACK,IDC_ATTACK,IDC_ATTACK,IDC_LOCKON,IDC_NOTPOSSIBLE, IDC_NOTPOSSIBLE,IDC_ATTACK,IDC_ATTACK,IDC_NOTPOSSIBLE,
    IDC_NOTPOSSIBLE, IDC_NOTPOSSIBLE,IDC_NOTPOSSIBLE
  },
  // sensor droid
  {
    IDC_SELECT,IDC_GUARD,IDC_LOCKON,IDC_SELECT,IDC_SELECT,IDC_SELECT,IDC_SELECT, IDC_SELECT,IDC_SELECT,IDC_NOTPOSSIBLE,IDC_NOTPOSSIBLE,
    IDC_NOTPOSSIBLE,IDC_FIX
  },
  // wrecked building feature
  {
    IDC_DEST,IDC_NOTPOSSIBLE,IDC_NOTPOSSIBLE,IDC_NOTPOSSIBLE,IDC_NOTPOSSIBLE,IDC_NOTPOSSIBLE, IDC_NOTPOSSIBLE,IDC_NOTPOSSIBLE,IDC_NOTPOSSIBLE,
    IDC_NOTPOSSIBLE,IDC_NOTPOSSIBLE, IDC_NOTPOSSIBLE,IDC_NOTPOSSIBLE
  },
  // construction droid
  {
    IDC_SELECT,IDC_GUARD,IDC_SELECT,IDC_SELECT,IDC_SELECT,IDC_SELECT,IDC_SELECT, IDC_SELECT,IDC_SELECT,IDC_NOTPOSSIBLE,IDC_NOTPOSSIBLE,
    IDC_NOTPOSSIBLE,IDC_FIX
  },

  // sensor structure
  {IDC_BUILD,IDC_GUARD,IDC_LOCKON,IDC_GUARD,IDC_GUARD,IDC_GUARD,IDC_MOVE,IDC_MOVE, IDC_GUARD,IDC_NOTPOSSIBLE,IDC_NOTPOSSIBLE,IDC_DEST,IDC_MOVE},

  // damaged sensor structure.
  {IDC_FIX,IDC_GUARD,IDC_LOCKON,IDC_GUARD,IDC_GUARD,IDC_GUARD,IDC_MOVE,IDC_MOVE, IDC_GUARD,IDC_NOTPOSSIBLE,IDC_NOTPOSSIBLE,IDC_DEST,IDC_MOVE},
};

uint16_t MPointerImageIDs[] = {
  IMAGE_CURSOR_DEST,		// IDC_DEST
  IMAGE_CURSOR_DEFAULT,	// IDC_SIGHT
  IMAGE_CURSOR_DEFAULT,	// IDC_TARGET
  IMAGE_CURSOR_DEFAULT,	// IDC_LARROW      
  IMAGE_CURSOR_DEFAULT,	// IDC_RARROW      
  IMAGE_CURSOR_DEFAULT,	// IDC_DARROW      
  IMAGE_CURSOR_DEFAULT,	// IDC_UARROW      
  IMAGE_CURSOR_DEFAULT,	// IDC_DEFAULT     
  IMAGE_CURSOR_DEFAULT,	// IDC_EDGEOFMAP   
  IMAGE_CURSOR_ATTACH,	// IDC_ATTACH      
  IMAGE_CURSOR_ATTACK,	// IDC_ATTACK      
  IMAGE_CURSOR_DEFAULT,	// IDC_BOMB        
  IMAGE_CURSOR_BRIDGE,	// IDC_BRIDGE      
  IMAGE_CURSOR_BUILD,		// IDC_BUILD       
  IMAGE_CURSOR_EMBARK,	// IDC_EMBARK      
  IMAGE_CURSOR_FIX,		// IDC_FIX         
  IMAGE_CURSOR_GUARD,		// IDC_GUARD       
  IMAGE_CURSOR_ECM,		// IDC_JAM         
  IMAGE_CURSOR_LOCKON,	// IDC_LOCKON      
  IMAGE_CURSOR_DEFAULT,	// IDC_MENU        
  IMAGE_CURSOR_MOVE,		// IDC_MOVE        
  IMAGE_CURSOR_NOTPOS,	// IDC_NOTPOSSIBLE 
  IMAGE_CURSOR_PICKUP,	// IDC_PICKUP      
  IMAGE_CURSOR_REPAIR,	// IDC_SEEKREPAIR  
  IMAGE_CURSOR_SELECT,	// IDC_SELECT      
};

uint32_t scroll_speed_accel = 800;		// acceleration on scrolling. Game Option.

bool buildingDamaged(STRUCTURE* psStructure);
static bool repairDroidSelected(uint32_t player);
//static DROID *constructorDroidSelected(UDWORD player);
static bool vtolDroidSelected(uint32_t player);
static bool anyDroidSelected(uint32_t player);
static bool cyborgDroidSelected(uint32_t player);
//static BOOL ctrlShiftDown(void);
static bool bInvertMouse = true;
//BOOL	widgetsOn=TRUE;	//FALSE;
//BOOL	forceWidgetsOn = FALSE;
SELECTION_TYPE establishSelection(uint32_t selectedPlayer);
void dealWithLMB(void);
void dealWithLMBDClick(void);
void dealWithRMB(void);
bool mouseInBox(int32_t x0, int32_t y0, int32_t x1, int32_t y1);
BASE_OBJECT* mouseTarget(void);
OBJECT_POSITION* checkMouseLoc(void);

/* Mouse x and y - no point checking them more than once per frame */
int32_t mX = OFF_SCREEN, mY = OFF_SCREEN;

bool bInstantRadarJump = false;

bool rotActive = false;
int32_t desiredPitch = 340;
uint32_t currentFrame;
static uint32_t StartOfLastFrame;
int32_t rotX;
int32_t rotY;
uint32_t worldAngle;
uint32_t rotInitial;
uint32_t rotInitialUp;
uint32_t xMoved, yMoved;
//DROID	*psSelected3D = NULL;
bool gameStats = false;
STRUCTURE* psBuilding;
bool mouseAtEdge = false;
/* Will be used to do diagonal scroll */
bool mouseAtBottom, mouseAtTop, mouseAtRight, mouseAtLeft;
int32_t direction = 0;
bool edgeOfMap = false;
uint32_t scrollRefTime;
float scrollAccel;
float scrollSpeedLeftRight; //use two directions and add them because its simple
float scrollStepLeftRight;
float scrollSpeedUpDown;
float scrollStepUpDown;
bool noDrag3D;
bool mouseOverRadar = false;
bool mouseOverConsole = false;
bool ignoreOrder = false;
bool ignoreRMBC = true;
/* Hackety hack hack hack */
/* Has the big blue droid been added to the world? */
bool bigBlueInWorld = false;
bool missionComplete = false;
uint16_t RadarZoomLevel = 0;
float gamma = static_cast<float>(1.0);
DROID* psSelectedVtol;
DROID* psDominantSelected;

bool CheckScrollLimits(void);

/* Hackety hack hack hack */

int32_t screenShakeTable[100] = {
  -2, -2, -3, -4, -3, -3, -5, -4, -4, -4, -4, -5, -5, -5, -5, -7, -5, -6, -8, -6, -7, -8, -6, -4, -8, -7, -7, -7, -6, -5, -6, -5, -2, -5, -6, -3, -5,
  -3, -2, -4, -5, -3, -2, -0, 1, 2, 2, 1, 0, 0, 0, 1, 1, 3, 2, 1, 0, 2, 3, 4, 4, 2, 6, 4, 5, 3, 7, 7, 3, 6, 4, 7, 9, 10, 9, 8, 6, 4, 7, 5, 5, 4, 6, 2,
  4, 5, 3, 3, 2, 1, 1, 0, -1, -1, -2, -1, 1, 0, 1, 0
};

#define TESTLEVEL_ID (0)

#define	METAKEY_DOWN	(keyDown(KEY_LALT) || keyDown(KEY_RALT) || keyDown(KEY_LSHIFT) || keyDown(KEY_RSHIFT) )

static bool bScreenShakeActive = false;
static uint32_t screenShakeStarted;
static uint32_t screenShakeLength;
//used to determine is a weapon droid is assigned to a sensor tower or sensor droid
static int bSensorAssigned;
//used to determine if the player has selected a Las Sat structure
static int bLasSatStruct;

// Local prototypes
static MOUSE_TARGET itemUnderMouse(BASE_OBJECT** ppObjUnderCursor);
bool bShakingPermitted = true;

void setRadarJump(bool val) { bInstantRadarJump = val; }

bool getRadarJumpStatus(void) { return (bInstantRadarJump); }

bool getShakeStatus(void) { return (bShakingPermitted); }

bool getInvertMouseStatus(void) { return (bInvertMouse); }

void setInvertMouseStatus(bool val) { bInvertMouse = val; }

void setShakeStatus(bool val) { bShakingPermitted = val; }

void shakeStart(void)
{
  if (bShakingPermitted)
    if (!bScreenShakeActive)
    {
      bScreenShakeActive = true;
      screenShakeStarted = gameTime;
      screenShakeLength = SHAKE_TIME;//1500;
    }
}

void shakeStop(void)
{
  bScreenShakeActive = false;
  g_player.r.z = 0;
}

void shakeUpdate(void)
{
  uint32_t screenShakePercentage;

  /* Check if we're shaking the screen or not */
  if (bScreenShakeActive)
  {
    //		screenShakePercentage = (((gameTime-screenShakeStarted)<<8) / screenShakeLength) * 100;
    screenShakePercentage = PERCENT(gameTime2-screenShakeStarted, screenShakeLength);
    //		screenShakePercentage = screenShakePercentage >> 8;

    if (screenShakePercentage < 100)
      g_player.r.z = 0 + DEG(screenShakeTable[screenShakePercentage]);
    if (gameTime > (screenShakeStarted + screenShakeLength))
    {
      bScreenShakeActive = false;
      g_player.r.z = 0;
    }
  }
  else
  {
    if (!getWarCamStatus())
      g_player.r.z = 0;
  }
}

/* Initialize the display system */
bool dispInitialize(void)
{
  noDrag3D = false;
  RadarZoomLevel = 0;

  return true;
}

/* Tidy up after a mode change */
bool dispModeChange() { return true; }

bool GetMouseOverRadar(void) { return mouseOverRadar; }

void ClearMouseOverRadar(void) { mouseOverRadar = false; }

void SetMouseOverRadar(void) { mouseOverRadar = true; }

bool bRadarDragging = false;

void ProcessRadarInput(void)
{
  int32_t PosX, PosY;
  int x = mouseX();
  int y = mouseY();
  uint32_t temp1, temp2;

  /* Only allow jump-to-area-of-map if radar is on-screen */
  mouseOverRadar = false;
  if (radarOnScreen && getHQExists(selectedPlayer))
    if (CoordInRadar(x, y))
    {
      mouseOverRadar = true;

      if (mousePressed(MOUSE_LMB))
      {
        if (driveModeActive())
          driveProcessRadarInput(x, y);
        else
        {
          /* If we're tracking a droid, then cancel that */
          CalcRadarPosition(x, y, (uint32_t*)&PosX, (uint32_t*)&PosY);
          if (mouseOverRadar)
          {
            // Send all droids to that location
            orderSelectedLoc(selectedPlayer, (PosX * TILE_UNITS) + TILE_UNITS / 2, (PosY * TILE_UNITS) + TILE_UNITS / 2);

          }
          CheckScrollLimits();
          audio_PlayTrack(ID_SOUND_MESSAGEEND);
        }
      }

      if (mouseDrag(MOUSE_RMB, &temp1, &temp2) && !rotActive)
      {
        CalcRadarPosition(x, y, (uint32_t*)&PosX, (uint32_t*)&PosY);
        setViewPos(PosX, PosY,true);
        bRadarDragging = true;
        if (keyDown(KEY_LCTRL) || keyDown(KEY_RCTRL))
          g_player.r.y = 0;
      }
      else if (mousePressed(MOUSE_RMB))
      {
        CalcRadarPosition(x, y, (uint32_t*)&PosX, (uint32_t*)&PosY);

        if (bInstantRadarJump)
          /* Go instantly */
          setViewPos(PosX, PosY,true);
        else
          /* Pan to it */
          requestRadarTrack(PosX * TILE_UNITS, PosY * TILE_UNITS);
      }
    }
}

// reset the input state
void resetInput(void)
{
  rotActive = false;
  dragBox3D.status = DRAG_INACTIVE;
  wallDrag.status = DRAG_INACTIVE;
}

/* Process the user input. This just processes the key input and jumping around the radar*/
//BOOL processInput(void)
void processInput(void)
{
  uint32_t x, y;
  bool mOverR = false;

  x = mouseX();
  y = mouseY();
  if (radarOnScreen && getHQExists(selectedPlayer))
    if (CoordInRadar(x, y))
      mOverR = true;

  StartOfLastFrame = currentFrame;
  currentFrame = frameGetFrameNumber();

  psBuilding = nullptr;

  mouseAtEdge = false;
  ResetMouseBoundryConditions();
  edgeOfMap = false;

  ignoreRMBC = false;

  mX = mouseX();
  mY = mouseY();

  /* Process all of our key mappings */
  //	keyProcessMappings();	// done later - see below.

  //	if(mousePressed(MOUSE_LMB) && getRadarTrackingStatus() && !mOverR)
  if (mousePressed(MOUSE_LMB) && !mOverR && getRadarTrackingStatus())
    camToggleStatus();

  //	if(mousePressed(MOUSE_RMB) && getRadarTrackingStatus() && !mOverR)
  if (mousePressed(MOUSE_LMB) && !mOverR && getRadarTrackingStatus())
    camToggleStatus();

  if (intMode != INT_DESIGN)
  {
    if (bAllowOtherKeyPresses)
      /* Run all standard mappings */
      keyProcessMappings(false);
    else
      kf_SendTextMessage();		// process multiplayer chat message.
  }
  else
  /* Only process the function keys */
    keyProcessMappings(true);

  /* Allow the user to clear the console if need be */
  mouseOverConsole = mouseOverConsoleBox();
  if (mouseOverConsole && mousePressed(MOUSE_LMB))
    setConsolePermanence(false,true);
}

bool OverRadarAndNotDragging(void)
{
  bool OverRadar = mouseOverRadar;

  if (getHQExists(selectedPlayer) == false)
    return (false);

  if ((dragBox3D.status == DRAG_DRAGGING) || (wallDrag.status == DRAG_DRAGGING))
    OverRadar = false;

  return OverRadar;
}

void CheckFinishedDrag(void)
{
  if (driveModeActive())
  {
    return;
  }

  if (mouseReleased(MOUSE_LMB))
  {
    selectAttempt = false;
    if (dragBox3D.status == DRAG_DRAGGING)
    {
      if (wallDrag.status == DRAG_DRAGGING)
        //if invalid location keep looking for a valid one
        if (buildState == BUILD3D_VALID || buildState == BUILD3D_FINISHED)
        {
          if (((STRUCTURE_STATS*)sBuildDetails.psStats)->type == REF_WALL || (((STRUCTURE_STATS*)sBuildDetails.psStats)->type == REF_DEFENSE))
          {
            wallDrag.x2 = mouseTileX;
            wallDrag.y2 = mouseTileY;
            wallDrag.status = DRAG_RELEASED;
          }
        }

      /* Only clear if shift isn't down - this is for the drag selection box for units*/
      if (!keyDown(KEY_LCTRL) && !keyDown(KEY_RCTRL) && !keyDown(KEY_LSHIFT) && !keyDown(KEY_RSHIFT) && wallDrag.status == DRAG_INACTIVE)
        clearSelection();
      dragBox3D.status = DRAG_RELEASED;
      dragBox3D.x2 = mX;
      dragBox3D.y2 = mY;
    }
    else
    {
      dragBox3D.status = DRAG_INACTIVE;
      wallDrag.status = DRAG_INACTIVE;
    }
  }
}

void CheckStartWallDrag(void)
{
  if (driveModeActive())
  {
    return;
  }

  if (mousePressed(MOUSE_LMB))
  {
    /* Store away the details if we're building */
    // You can start dragging walls from invalid locations so check for
    // BUILD3D_POS or BUILD3D_VALID, used tojust check for BUILD3D_VALID.
    if ((buildState == BUILD3D_POS) || (buildState == BUILD3D_VALID))
    {
      if ((((STRUCTURE_STATS*)sBuildDetails.psStats)->type == REF_WALL) || (((STRUCTURE_STATS*)sBuildDetails.psStats)->type == REF_DEFENSE))
      {
        wallDrag.x1 = wallDrag.x2 = mouseTileX;
        wallDrag.y1 = wallDrag.y2 = mouseTileY;
        wallDrag.status = DRAG_PLACING;
        DebugTrace("Start Wall Drag\n");
      }
    }
    else if (intBuildSelectMode())//if we were in build select mode
      //uhoh no place to build here
      audio_PlayTrack(ID_SOUND_BUILD_FAIL);
  }
}

//BOOL CheckFinishedWallDrag(void) - misleading name - sorry Paul!
//this function is called when a location has been chosen to place a structure or a DP
bool CheckFinishedFindPosition(void)
{
  bool OverRadar = OverRadarAndNotDragging();

  /* Do not let the player position buildings 'under' the radar */
  if (mouseReleased(MOUSE_LMB) && !OverRadar)
    if (buildState == BUILD3D_VALID)
    {
      if (((STRUCTURE_STATS*)sBuildDetails.psStats)->type == REF_WALL || (((STRUCTURE_STATS*)sBuildDetails.psStats)->type == REF_DEFENSE))
      {
        int dx, dy;

        wallDrag.x2 = mouseTileX;
        wallDrag.y2 = mouseTileY;

        dx = fabs(mouseTileX - wallDrag.x1);
        dy = fabs(mouseTileY - wallDrag.y1);

        if (dx >= dy)
          wallDrag.y2 = wallDrag.y1;
        else if (dx < dy)
          wallDrag.x2 = wallDrag.x1;

        wallDrag.status = DRAG_RELEASED;
      }
      DebugTrace("BUILD3D_FINISHED\n");
      buildState = BUILD3D_FINISHED;
      return true;
    }
  //uhoh no place to build here
  //				audio_PlayTrack(ID_SOUND_BUILD_FAIL);
  //	}

  return false;
}

void HandleDrag(void)
{
  bool OverRadar = mouseOverRadar;
  uint32_t dragX, dragY;

  if (driveModeActive())
  {
    if (mouseDown(MOUSE_LMB))
      if (buildState == BUILD3D_VALID)
      {
        if (((STRUCTURE_STATS*)sBuildDetails.psStats)->type == REF_WALL || (((STRUCTURE_STATS*)sBuildDetails.psStats)->type == REF_DEFENSE))
        {
          int dx, dy;

          wallDrag.x2 = mouseTileX;
          wallDrag.y2 = mouseTileY;

          dx = fabs(mouseTileX - wallDrag.x1);
          dy = fabs(mouseTileY - wallDrag.y1);

          if (dx >= dy)
            wallDrag.y2 = wallDrag.y1;
          else if (dx < dy)
            wallDrag.x2 = wallDrag.x1;

          wallDrag.status = DRAG_DRAGGING;
        }
      }

    return;
  }

  if (mouseDrag(MOUSE_LMB, &dragX, &dragY) && !OverRadar && !mouseDown(MOUSE_RMB))
  {
    dragBox3D.x1 = dragX;
    dragBox3D.x2 = mX;
    dragBox3D.y1 = dragY;
    dragBox3D.y2 = mY;

    if (buildState == BUILD3D_VALID)
    {
      if (((STRUCTURE_STATS*)sBuildDetails.psStats)->type == REF_WALL || (((STRUCTURE_STATS*)sBuildDetails.psStats)->type == REF_DEFENSE))
      {
        int dx, dy;

        wallDrag.x2 = mouseTileX;
        wallDrag.y2 = mouseTileY;

        dx = fabs(mouseTileX - wallDrag.x1);
        dy = fabs(mouseTileY - wallDrag.y1);

        if (dx >= dy)
          wallDrag.y2 = wallDrag.y1;
        else if (dx < dy)
          wallDrag.x2 = wallDrag.x1;

        wallDrag.status = DRAG_DRAGGING;
      }
    }
    dragBox3D.status = DRAG_DRAGGING;
  }
}

static uint32_t CurrentItemUnderMouse;

uint32_t getTargetType(void) { return CurrentItemUnderMouse; }

//don't want to do any of these whilst in the Intelligence Screen
void processMouseClickInput(void)
{
  uint32_t i;
  SELECTION_TYPE selection;
  MOUSE_TARGET item = MT_NOTARGET;
  bool OverRadar = OverRadarAndNotDragging();

  // These four functions were embedded in this function but I moved them out for readability. In the
  // absense of any comments I had a guess as to there use and named them accordingly PD 28/05/98.
  //ignoreOrder = CheckFinishedWallDrag(); - this name is misleading since called for all Structures AB
  ignoreOrder = CheckFinishedFindPosition();

  CheckStartWallDrag();

  HandleDrag();

  CheckFinishedDrag();
  //
  if ((mouseReleased(MOUSE_LMB) /*|| keyPressed(KEY_RCTRL)*/) && !OverRadar && dragBox3D.status != DRAG_RELEASED && !ignoreOrder && !
    mouseOverConsole && !bDisplayMultiJoiningStatus)
    dealWithLMB();

  if (mouseDClicked(MOUSE_LMB))
    dealWithLMBDClick();

  if (driveModeActive() && !driveTacticalActive())
    driveProcessAquireButton();
  else
  {
    if (!driveModeActive())
    {
      if (mouseReleased(MOUSE_RMB) && !rotActive && !ignoreRMBC)
      {
        //		clearSelection();
        //		psSelected3D = NULL;
        dragBox3D.status = DRAG_INACTIVE;
        // Pretty sure we wan't set walldrag status here aswell.
        wallDrag.status = DRAG_INACTIVE;
        //			printf("Cancel Wall Drag\n");
        bRadarDragging = false;
        dealWithRMB();
        // Why?
        if (getWarCamStatus())
          camToggleStatus();
      }

      if (!mouseDrag(MOUSE_RMB, (uint32_t*)&rotX, (uint32_t*)&rotY) && bRadarDragging)
        bRadarDragging = false;

      /* Right mouse click kills a building placement */
      if (mouseReleased(MOUSE_RMB) && (buildState == BUILD3D_POS || buildState == BUILD3D_VALID))
      {
        /* Stop the placement */
        kill3DBuilding();
        bRadarDragging = false;
      }
      if (mouseDrag(MOUSE_RMB, (uint32_t*)&rotX, (uint32_t*)&rotY) && !rotActive && !bRadarDragging)
      {
        rotInitial = g_player.r.y;
        rotInitialUp = g_player.r.x;
        xMoved = 0;
        yMoved = 0;
        rotActive = true;
      }
    }
  }

  selection = establishSelection(selectedPlayer);
  ASSERT_TEXT(selection<=POSSIBLE_SELECTIONS,"Weirdy selection!");

  if ((selection != SC_INVALID) && !gamePaused())
  {
    BASE_OBJECT* ObjUnderMouse;

    item = itemUnderMouse(&ObjUnderMouse);
    ASSERT_TEXT(item<POSSIBLE_TARGETS,"Weirdy target!");

    // alliance override. If in alli then just use the move icon. - but not if its the same player
    //in single player, the genexp script defaults to setting an alliance between player 0 and selectedPlayer
    if (ObjUnderMouse && (selectedPlayer != ObjUnderMouse->player) && aiCheckAlliances(selectedPlayer, ObjUnderMouse->player))
      item = MT_NOTARGET;

    if (item != MT_NOTARGET)
    {
      // exceptions to the lookup table.	
      if (ctrlShiftDown() && (ObjUnderMouse != nullptr) && (ObjUnderMouse->player == selectedPlayer) && (ObjUnderMouse->type == OBJ_DROID))
        item = MT_OWNDROID;
      else if ((keyDown(KEY_LALT) || keyDown(KEY_RALT)) && (ObjUnderMouse != nullptr) && (ObjUnderMouse->player == selectedPlayer))
      {
        if (selection == SC_DROID_REPAIR)
          item = MT_OWNDROIDDAM;
        else
          // attacking own unit
          item = MT_ENEMYDROID;
      }
      //in multiPlayer can only put cyborgs onto a Transporter
      else if (bMultiPlayer && item == MT_TRANDROID)
      {
        if (!cyborgDroidSelected(selectedPlayer))
          item = MT_BLOCKING;
      }
      else if (selection == SC_DROID_CONSTRUCT)
      {
        // We don't allow the build cursor under certain circumstances ....
        // can't build if res extractors arent available.
        if (item == MT_RESOURCE)
        {
          for (i = 0; (i < numStructureStats) && (asStructureStats[i].type != REF_RESOURCE_EXTRACTOR); i++);	// find resource stat
          if ((i < numStructureStats) && (apStructTypeLists[selectedPlayer][i] == UNAVAILABLE))		// check if you can build it!
            item = MT_BLOCKING;				// don't allow build pointer.
        }

        // repair instead of sensor/guard with cons. droids.
        else if (item == MT_SENSOR)
          if (ObjUnderMouse							// something valid
            && (ObjUnderMouse->type == OBJ_STRUCTURE))// check if struct
          {
            if (buildingDamaged((STRUCTURE*)ObjUnderMouse))
              item = MT_OWNSTRDAM;				// replace guard/sense with usual icons.
            else
              item = MT_OWNSTROK;
          }
      }
      else if (item == MT_SENSOR && selection == SC_DROID_INDIRECT && (keyDown(KEY_LSHIFT) || keyDown(KEY_RSHIFT)))
        selection = SC_DROID_SENSOR;

        // check the type of sensor for indirect weapons
      else if ((item == MT_SENSOR || item == MT_SENSORSTRUCT || item == MT_SENSORSTRUCTDAM) && selection == SC_DROID_INDIRECT)
      {
        if (!droidSensorDroidWeapon(ObjUnderMouse, psDominantSelected))
          item = MT_BLOCKING;
      }

      //check for VTOL droids being assigned to a sensor droid/structure
      else if ((item == MT_SENSOR || item == MT_SENSORSTRUCT || item == MT_SENSORSTRUCTDAM) && selection == SC_DROID_DIRECT &&
        vtolDroidSelected(static_cast<uint8_t>(selectedPlayer)))
      {
        // NB. psSelectedVtol was set by vtolDroidSelected - yes I know its horrible, but it
        // only smells as much as the rest of display.c so I don't feel so bad
        if (droidSensorDroidWeapon(ObjUnderMouse, psSelectedVtol))
          selection = SC_DROID_INDIRECT;
        else
          item = MT_BLOCKING;
      }

      //vtols cannot pick up artifacts
      else if (item == MT_ARTIFACT && selection == SC_DROID_DIRECT && vtolDroidSelected(static_cast<uint8_t>(selectedPlayer)))
        item = MT_BLOCKING;

      //in multiPlayer Transporters can be moved around the terrain - and repaired
      if (bMultiPlayer && selection == SC_DROID_TRANSPORTER && (item == MT_TERRAIN || item == MT_REPAIR))
        //change to standard droid selection
        selection = SC_DROID_INDIRECT;
      else if (item == MT_TERRAIN && TERRAIN_TYPE(mapTile(mouseTileX,mouseTileY)) == TER_CLIFFFACE)
        item = MT_BLOCKING;

      Renderer::SetMouseCursor(IntImages, MPointerImageIDs[arnMPointers[item][selection] - IDC_DEST]);
      frameSetCursorFromRes(static_cast<WORD>(arnMPointers[item][selection]));
    }
  }
  else
  {
    //exceptions, exceptions...AB 10/06/99
    if (bMultiPlayer && bLasSatStruct)
    {
      BASE_OBJECT* ObjUnderMouse;

      item = itemUnderMouse(&ObjUnderMouse);
      ASSERT_TEXT(item<POSSIBLE_TARGETS,"Weirdy target!");
      if (item == MT_ENEMYDROID || item == MT_ENEMYSTR || item == MT_DAMFEATURE)
      {
        //display attack cursor
        Renderer::SetMouseCursor(IntImages, IMAGE_CURSOR_ATTACK);
        frameSetCursorFromRes(IDC_ATTACK);
      }
      else
      {
        //display block cursor
        Renderer::SetMouseCursor(IntImages, IMAGE_CURSOR_NOTPOS);
        frameSetCursorFromRes(IDC_NOTPOSSIBLE);
      }
    }
    else
    {
      Renderer::SetMouseCursor(IntImages, IMAGE_CURSOR_DEFAULT);
      frameSetCursorFromRes(IDC_DEFAULT);
    }
  }

  CurrentItemUnderMouse = item;
}

void scroll(void)
{
  float radians;
  float cosine, sine;
  int32_t xDif, yDif;
#ifdef VISIBLE_SCROLL
	int32_t	newx,newy;
#endif
  uint32_t timeDiff;
  bool bRetardScroll = false;

  if (InGameOpUp || bDisplayMultiJoiningStatus)		// cant scroll when menu up. or when over radar
    return;

  if (!keyDown(KEY_LCTRL) && !keyDown(KEY_RCTRL))
  {
    /* Scroll left */
    if (keyDown(KEY_LEFTARROW) || (mX < BOUNDARY_X))
    {
      mouseAtLeft = true;
      mouseAtEdge = true;
      if (!keyDown(KEY_LEFTARROW) && mX > BOUNDARY_X / 2)
        bRetardScroll = true;
    }

    /* Scroll right */
    if (keyDown(KEY_RIGHTARROW) || (mX > static_cast<int32_t>(DISP_WIDTH() - BOUNDARY_X)))
    {
      mouseAtRight = true;
      mouseAtEdge = true;
      if (!keyDown(KEY_RIGHTARROW) && mX < static_cast<int32_t>(DISP_WIDTH() - (BOUNDARY_X / 2)))
        bRetardScroll = true;
    }

    /* Scroll up */
    if (keyDown(KEY_UPARROW) || (mY < BOUNDARY_Y))
    {
      mouseAtBottom = true;
      mouseAtEdge = true;
      if (!keyDown(KEY_UPARROW) && mY > BOUNDARY_Y / 2)
        bRetardScroll = true;
    }

    /* Scroll down */
    if (keyDown(KEY_DOWNARROW) || (mY > static_cast<int32_t>((DISP_HEIGHT - BOUNDARY_Y))))
    {
      mouseAtTop = true;
      mouseAtEdge = true;
      if (!keyDown(KEY_DOWNARROW) && mY < static_cast<int32_t>((DISP_HEIGHT - (BOUNDARY_Y / 2))))
        bRetardScroll = true;
    }
  }
  else
  {
    /* Scroll left */
    if ((mX < BOUNDARY_X))
    {
      mouseAtLeft = true;
      mouseAtEdge = true;
      if (!keyDown(KEY_LEFTARROW) && mX > BOUNDARY_X / 2)
        bRetardScroll = true;
    }

    /* Scroll right */
    if ((mX > static_cast<int32_t>(DISP_WIDTH() - BOUNDARY_X)))
    {
      mouseAtRight = true;
      mouseAtEdge = true;
      if (!keyDown(KEY_RIGHTARROW) && mX < static_cast<int32_t>(DISP_WIDTH() - (BOUNDARY_X / 2)))
        bRetardScroll = true;
    }

    /* Scroll up */
    if ((mY < BOUNDARY_Y))
    {
      mouseAtBottom = true;
      mouseAtEdge = true;
      if (!keyDown(KEY_UPARROW) && mY > BOUNDARY_Y / 2)
        bRetardScroll = true;
    }

    /* Scroll down */
    if ((mY > static_cast<int32_t>((DISP_HEIGHT - BOUNDARY_Y))))
    {
      mouseAtTop = true;
      mouseAtEdge = true;
      if (!keyDown(KEY_DOWNARROW) && mY < static_cast<int32_t>((DISP_HEIGHT - (BOUNDARY_Y / 2))))
        bRetardScroll = true;
    }
  }
  /* Time to update scroll - change to should be time */
  //scrollAccel = (float)SCROLL_SPEED_ACCEL * (float)(gameTime - scrollRefTime)/(float)GAME_TICKS_PER_SEC;
  timeDiff = GetTickCount() - scrollRefTime;
  //WHEN its fixed - you can uncomment it!
  //if(bRetardScroll && FALSE)	//temp until fixed
  //{
  //	timeDiff/=2;
  //}
  /* Store reference time */
  scrollRefTime = GetTickCount();

  if (timeDiff > GTIME_MAXFRAME)
    timeDiff = GTIME_MAXFRAME;
  scrollAccel = static_cast<float>(scroll_speed_accel) * static_cast<float>(timeDiff) / static_cast<float>(GAME_TICKS_PER_SEC);
  if (mouseAtLeft)
  {
    if (scrollSpeedLeftRight > 0)
      scrollSpeedLeftRight = static_cast<float>(0.0);
    scrollSpeedLeftRight -= scrollAccel;
    if (scrollSpeedLeftRight < -static_cast<float>(MAX_SCROLL_SPEED))
      scrollSpeedLeftRight = -static_cast<float>(MAX_SCROLL_SPEED);
  }
  else if (mouseAtRight)
  {
    if (scrollSpeedLeftRight < 0)
      scrollSpeedLeftRight = static_cast<float>(0.0);
    scrollSpeedLeftRight += scrollAccel;
    if (scrollSpeedLeftRight > static_cast<float>(MAX_SCROLL_SPEED))
      scrollSpeedLeftRight = static_cast<float>(MAX_SCROLL_SPEED);
  }
  else // not at left or right so retard the scroll
  {
    if (scrollSpeedLeftRight > 2 * scrollAccel)
      scrollSpeedLeftRight -= 2 * scrollAccel;
    else if (scrollSpeedLeftRight < -2 * scrollAccel)
      scrollSpeedLeftRight += 2 * scrollAccel;
    else
      scrollSpeedLeftRight = static_cast<float>(0.0);
  }
  if (mouseAtBottom)//its at the top??
  {
    if (scrollSpeedUpDown < 0)
      scrollSpeedUpDown = static_cast<float>(0.0);
    scrollSpeedUpDown += scrollAccel;
    if (scrollSpeedUpDown > static_cast<float>(MAX_SCROLL_SPEED))
      scrollSpeedUpDown = static_cast<float>(MAX_SCROLL_SPEED);
  }
  else if (mouseAtTop)//its at the bottom??
  {
    if (scrollSpeedUpDown > 0)
      scrollSpeedUpDown = static_cast<float>(0.0);
    scrollSpeedUpDown -= scrollAccel;
    if (scrollSpeedUpDown < -static_cast<float>(MAX_SCROLL_SPEED))
      scrollSpeedUpDown = -static_cast<float>(MAX_SCROLL_SPEED);
  }
  else // not at top or bottom so retard the scroll
  {
    if (scrollSpeedUpDown > scrollAccel)
      scrollSpeedUpDown -= 2 * scrollAccel;
    else if (scrollSpeedUpDown < -scrollAccel)
      scrollSpeedUpDown += 2 * scrollAccel;
    else
      scrollSpeedUpDown = static_cast<float>(0.0);
  }

  // scrool speeds updated in proportion to frame time calculate how far to step in each direction 
  //scrollStepLeftRight = scrollSpeedLeftRight * (float)(gameTime - scrollRefTime)/(float)GAME_TICKS_PER_SEC;
  scrollStepLeftRight = scrollSpeedLeftRight * static_cast<float>(timeDiff) / static_cast<float>(GAME_TICKS_PER_SEC);
  //scrollStepUpDown = scrollSpeedUpDown * (float)(gameTime - scrollRefTime)/(float)GAME_TICKS_PER_SEC;
  scrollStepUpDown = scrollSpeedUpDown * static_cast<float>(timeDiff) / static_cast<float>(GAME_TICKS_PER_SEC);

  /* Get angle vector to scroll along */
  worldAngle = static_cast<uint32_t>(g_player.r.y) / DEG_1 % 360;
  direction = (360) - worldAngle;

  /* Convert to radians */
  radians = ((static_cast<float>(pi) / 180) * (direction));
  cosine = cos(radians);
  sine = sin(radians);

  /* Get x component of movement */
  xDif = ROUND(cosine * scrollStepLeftRight + sine * scrollStepUpDown);
  /* Get y component of movement */
  yDif = ROUND(sine * scrollStepLeftRight - cosine * scrollStepUpDown);

  g_player.p.x += xDif;
  g_player.p.z += yDif;

  edgeOfMap = CheckScrollLimits();

  mouseAtLeft = false;
  mouseAtRight = false;
  mouseAtTop = false;
  mouseAtBottom = false;
}

// Check a coordinate is within the scroll limits, uses object type coords ie UWORDs.
// Returns TRUE if edge hit.
//
bool CheckObjInScrollLimits(uint16_t* xPos, uint16_t* zPos)
{
  int32_t xp = static_cast<int16_t>(*xPos) - VISIBLE_XTILES * TILE_UNITS / 2;
  int32_t zp = static_cast<int16_t>(*zPos) - VISIBLE_YTILES * TILE_UNITS / 2;
  bool ret = CheckInScrollLimits(&xp, &zp);

  *xPos = static_cast<uint16_t>(xp + VISIBLE_XTILES * TILE_UNITS / 2);
  *zPos = static_cast<uint16_t>(zp + VISIBLE_YTILES * TILE_UNITS / 2);

  return ret;
}

// Check a coordinate is within the scroll limits, SDWORD version.
// Returns TRUE if edge hit.
//
bool CheckInScrollLimits(int32_t* xPos, int32_t* zPos)
{
  bool EdgeHit = false;
  int32_t minX, minY, maxX, maxY;

  minX = (scrollMinX - (visibleXTiles / 2)) * TILE_UNITS;
  maxX = ((scrollMaxX - 1) - (visibleXTiles / 2)) * TILE_UNITS;
  minY = (scrollMinY - (visibleYTiles / 2)) * TILE_UNITS;
  maxY = ((scrollMaxY - 1) - (visibleYTiles / 2)) * TILE_UNITS;

  //scroll is limited to what can be seen for current campaign
  if (*xPos < minX)
  {
    *xPos = minX;
    EdgeHit = true;
  }
  else if (*xPos >= maxX)
  {
    *xPos = maxX;
    EdgeHit = true;
  }

  if (*zPos < minY)
  {
    *zPos = minY;
    EdgeHit = true;
  }
  else if (*zPos >= maxY)
  {
    *zPos = maxY;
    EdgeHit = true;
  }

  return EdgeHit;
}

// Check the view is within the scroll limits,
// Returns TRUE if edge hit.
//
bool CheckScrollLimits(void)
{
  // need to be carefull here, player position uses SDWORD's on PC 
  int32_t xp = g_player.p.x;
  int32_t zp = g_player.p.z;
  bool ret = CheckInScrollLimits(&xp, &zp);

  g_player.p.x = xp;
  g_player.p.z = zp;

  return ret;
}

/* Do the 3D display */
void displayWorld(void)
{
  iVector pos;
  shakeUpdate();

  if (mouseDown(MOUSE_RMB) && rotActive)
  {
    if ((fabs(mX - rotX) > 8) || xMoved > 8)
    {
      xMoved += (fabs(mX - rotX));
      if (mX < rotX)
        g_player.r.y = rotInitial + (((rotX - mX) / 2) * DEG(1));
      else
        g_player.r.y = rotInitial - (((mX - rotX) / 2) * DEG(1));
    }
    if ((fabs(mY - rotY) > 8) || yMoved > 8)
    {
      yMoved += (fabs(mY - rotY));
      if (bInvertMouse)
      {
        if (mY < rotY)
          g_player.r.x = rotInitialUp + (((rotY - mY) / 3) * DEG(1));
        else
          g_player.r.x = rotInitialUp - (((mY - rotY) / 3) * DEG(1));
      }
      else
      {
        if (mY < rotY)
          g_player.r.x = rotInitialUp - (((rotY - mY) / 3) * DEG(1));
        else
          g_player.r.x = rotInitialUp + (((mY - rotY) / 3) * DEG(1));
      }
      if (g_player.r.x > DEG(360 + MAX_PLAYER_X_ANGLE))
        g_player.r.x = DEG(360 + MAX_PLAYER_X_ANGLE);
      if (g_player.r.x < DEG(360 + MIN_PLAYER_X_ANGLE))
        g_player.r.x = DEG(360 + MIN_PLAYER_X_ANGLE);

      setDesiredPitch(g_player.r.x / DEG_1);
    }
  }

  if (mouseReleased(MOUSE_RMB) && rotActive)
  {
    rotActive = false;
    xMoved = yMoved = 0;
    ignoreRMBC = true;
    pos.x = g_player.r.x;
    pos.y = g_player.r.y;
    pos.z = g_player.r.z;
    camInformOfRotation(&pos);
    bRadarDragging = false;
  }

  draw3DScene();
}

void mouseSetMXMY(void)
{
  mX = mouseX();
  mY = mouseY();
}

bool mouseInBox(int32_t x0, int32_t y0, int32_t x1, int32_t y1)
{
  if (mX > x0 && mX < x1)
    if (mY > y0 && mY < y1)
      return true;

  return false;
}

bool DrawnInLastFrame(int32_t Frame)
{
  if (Frame >= static_cast<int32_t>(StartOfLastFrame))
    return true;
  return false;
}

/*	
	Returns what the mouse was clicked on. Only called if there was a mouse pressed message
	on MOUSE_LMB. We aren't concerned here with setting selection flags - just what it 
	actually was 
*/

BASE_OBJECT* mouseTarget(void)
{
  uint32_t i;
  BASE_OBJECT* psReturn;
  DROID* psDroid;
  uint32_t dispX, dispY, dispR;

  if ((mouseTileX < 0) || (mouseTileY < 0) || (mouseTileX > static_cast<int32_t>(mapWidth - 1)) || (mouseTileY > static_cast<int32_t>(mapHeight - 1)))
    return (nullptr);

  /* We haven't found anything yet */
  psReturn = nullptr;

  /* First have a look through the droid lists */
  for (i = 0; i < MAX_PLAYERS; i++)
    /* Note the !psObject check isn't really necessary as the goto will jump out */
    for (DROID* psDroid : apsDroidLists[i])
    {
      dispX = psDroid->sDisplay.screenX;
      dispY = psDroid->sDisplay.screenY;
      //#ifdef _WIN32
      dispR = psDroid->sDisplay.screenR;
      //#else
      //			dispR = psDroid->sDisplay.screenR*4;
      //#endif
      /* Only check droids that're on screen */

      // Has the droid been drawn since the start of the last frame
      if (psDroid->visible[selectedPlayer] && DrawnInLastFrame(psDroid->sDisplay.frameNumber) == true)
        // 			if(psDroid->sDisplay.frameNumber+1 == currentFrame)
        if (mouseInBox(dispX - dispR, dispY - dispR, dispX + dispR, dispY + dispR))
        {
          /* We HAVE clicked on droid! */
          psReturn = (BASE_OBJECT*)psDroid;
          /* There's no point in checking other object types */
          return (psReturn);
        }
    }
  // end of checking for droids

  /*	Not a droid, so maybe a structure or feature? 
    If still NULL after this then nothing */
  psReturn = getTileOccupier(mouseTileX, mouseTileY);

  /* Send the result back - if it's null then we clicked on an area of terrain */
  return (psReturn);
}

uint16_t lastangle;	// debugging only

// Dummy structure stats used for positioning delivery points.
static STRUCTURE_STATS ReposStats;
static bool ReposValid = false;
static bool BVReposValid = false;
static FLAG_POSITION* ReposFlag;
static BASE_OBJECT ReposObj;

void StartTacticalScroll(bool driveActive)
{
  UNUSEDPARAMETER(driveActive);
}

void StartTacticalScrollObj(bool driveActive, BASE_OBJECT* psObj)
{
  UNUSEDPARAMETER(driveActive);
  UNUSEDPARAMETER(psObj);
}

void CancelTacticalScroll(void) {}

void displayInitVars(void)
{
  ReposValid = false;
  BVReposValid = false;
}

// Start repositioning a delivery point.
//
void StartDeliveryPosition(OBJECT_POSITION* psLocation, bool driveActive)
{
  FLAG_POSITION* psFlagPos;
  UNUSEDPARAMETER(driveActive);
  /* clear the selection */
  //	clearSelection();
  //clear the Deliv Point if one
  for (psFlagPos = apsFlagPosLists[selectedPlayer]; psFlagPos; psFlagPos = psFlagPos->psNext)
    psFlagPos->selected = false;

  //set this object position to be highlighted
  psLocation->selected = true;

  if (bInTutorial)
    eventFireCallbackTrigger(static_cast<TRIGGER_TYPE>(CALL_DELIVPOINTMOVED));

  // Setup dummy structure stats for positioning a delivery point.
  ReposValid = false;
  ReposFlag = nullptr;
  ReposStats.baseWidth = 1;
  ReposStats.baseBreadth = 1;
  ReposStats.ref = 0;//REF_STRUCTURE_START;

  //set up the buildSite variable for drawing
  buildSite.xTL = static_cast<uint16_t>(psLocation->screenX);
  buildSite.yTL = static_cast<uint16_t>(psLocation->screenY);
  buildSite.xBR = static_cast<uint16_t>(buildSite.xTL - 1);
  buildSite.yBR = static_cast<uint16_t>(buildSite.yTL - 1);

  init3DBuilding((BASE_STATS*)&ReposStats, FinishDeliveryPosition, psLocation);
}

// Finished repositioning a delivery point.
//
void FinishDeliveryPosition(uint32_t xPos, uint32_t yPos, void* UserData)
{
  //This deals with adding waypoints and moving the primary
  processDeliveryPoint(static_cast<FLAG_POSITION*>(UserData)->player, xPos << TILE_SHIFT, yPos << TILE_SHIFT);

  //deselect it
  static_cast<FLAG_POSITION*>(UserData)->selected = false;

  CancelDeliveryRepos();
}

// Is there a valid delivery point repositioning going on.
//
bool DeliveryReposValid(void)
{
  if (driveModeActive())
    return ReposValid && (ReposFlag != nullptr);
  return BVReposValid;
}

// Cancel repositioning of the delivery point without moving it.
//
void CancelDeliveryRepos(void)
{
  if ((ReposValid) && (ReposFlag != nullptr))
  {
    if (driveModeActive())
    {
      DROID* Driven = driveGetDriven();
      if (Driven != nullptr)
      {
        //				Driven->selected = TRUE;
        SelectDroid(Driven);
        camAllignWithTarget((BASE_OBJECT*)Driven);
      }
      driveEnableControl();
    }
    ReposValid = false;
    ReposFlag = nullptr;
  }

  BVReposValid = false;
}

// check whether a clicked on droid is in a command group or assigned to a sensor
bool droidHasLeader(DROID* psDroid)
{
  BASE_OBJECT* psLeader;

  if (psDroid->droidType == DROID_COMMAND || psDroid->droidType == DROID_SENSOR)
    return false;

  psLeader = nullptr;
  if ((psDroid->psGroup != nullptr) && (psDroid->psGroup->type == GT_COMMAND))
    psLeader = (BASE_OBJECT*)psDroid->psGroup->psCommander;
  else
    //psLeader can be either a droid or a structure
    orderStateObj(psDroid, DORDER_FIRESUPPORT, &psLeader);

  if (psLeader != nullptr)
  {
    //		psLeader->selected = TRUE;
    if (psLeader->type == OBJ_DROID)
      SelectDroid((DROID*)psLeader);
    assignSensorTarget(psLeader);
    return true;
  }

  return false;
}

// deal with selecting a droid
void dealWithDroidSelect(DROID* psDroid, bool bDragBox)
{
  DROID* psD;

  /*	Toggle selection on and off - allows you drag around a big
		area of droids and then exclude certain individuals */
  if (!bDragBox && psDroid->selected == true)
  {
    //		psDroid->selected = FALSE;
    DeSelectDroid(psDroid);
    psDroid->group = UINT8_MAX;
  }
  else if (keyDown(KEY_LCTRL) || keyDown(KEY_RCTRL) || keyDown(KEY_LSHIFT) || keyDown(KEY_RSHIFT) || !droidHasLeader(psDroid))
  {
    bool bGotGroup;
    int32_t groupNumber;

    bGotGroup = false;
    for (DROID* psD : apsDroidLists[selectedPlayer])
      if (psD->selected && (psD->group != UINT8_MAX))
      {
        bGotGroup = true;
        groupNumber = psD->group;
        break;
      }
    if (bGotGroup && (keyDown(KEY_LCTRL) || keyDown(KEY_RCTRL) || keyDown(KEY_LSHIFT) || keyDown(KEY_RSHIFT)))
    {
      psDroid->group = static_cast<uint8_t>(groupNumber);
      secondarySetAverageGroupState(selectedPlayer, static_cast<uint32_t>(groupNumber));
    }

    if (keyDown(KEY_LALT) || keyDown(KEY_RALT))
    {
      /* We only want to select weapon units if ALT is down on a drag */
      if (psDroid->asWeaps[0].nStat > 0)
        SelectDroid(psDroid);
    }
    else
      SelectDroid(psDroid);
    if (bInTutorial)
    {
      psCBSelectedDroid = psDroid;
      eventFireCallbackTrigger(static_cast<TRIGGER_TYPE>(CALL_DROID_SELECTED));
      psCBSelectedDroid = nullptr;
    }
  }
}

void FeedbackOrderGiven(void)
{
  static uint32_t LastFrame = 0;
  uint32_t ThisFrame = frameGetFrameNumber();

  // Ensure only played once per game cycle.
  if (ThisFrame != LastFrame)
  {
    audio_PlayTrack(ID_SOUND_SELECT);
    LastFrame = ThisFrame;
  }
}

void FeedbackClickedOn(void) { FeedbackOrderGiven(); }

// check whether the queue order keys are pressed
bool ctrlShiftDown(void) { return keyDown(KEY_LCTRL) || keyDown(KEY_RCTRL) || keyDown(KEY_LSHIFT) || keyDown(KEY_RSHIFT); }

void BeepMessage(uint32_t StringID)
{
  static uint32_t LastFrame = 0;
  uint32_t ThisFrame = frameGetFrameNumber();

  // Ensure only done once per game cycle.
  if (ThisFrame != LastFrame)
  {
    addConsoleMessage(strresGetString(psStringRes, StringID), DEFAULT_JUSTIFY);
    audio_PlayTrack(ID_SOUND_BUILD_FAIL);
    LastFrame = ThisFrame;
  }
}

void AddDerrickBurningMessage(void)
{
  addConsoleMessage(strresGetString(psStringRes, STR_GAM_DERRICK_BURNING), DEFAULT_JUSTIFY);
  audio_PlayTrack(ID_SOUND_BUILD_FAIL);
}

void dealWithLMB(void)
{
  BASE_OBJECT* psClickedOn;
  DROID* psDroid,* psCurr,* psNearestUnit;
  //BOOL			bWeapDroidSelected;
  STRUCTURE* psStructure,* psSLoop;
  FEATURE* psFeature;
  OBJECT_POSITION* psLocation;
  uint32_t i;
  SELECTION_TYPE selection;

  /* Don't process if in game options are on screen */
  if (InGameOpUp == true || widgGetFromID(psWScreen,INTINGAMEOP))
    return;

  /* What have we clicked on? */
  if (driveModeActive() && !driveTacticalActive())
    psClickedOn = targetGetCurrent();
  else
    psClickedOn = mouseTarget();

  /* If not NULL, then it's a droid or a structure */
  if (psClickedOn != nullptr)
  {
    selection = establishSelection(selectedPlayer);

    /* We've got a droid or a structure */
    if (psClickedOn->type == OBJ_DROID)
    {
      /* We clicked on droid */
      psDroid = (DROID*)psClickedOn;
      if (psDroid->player == selectedPlayer)
      {

        if (ctrlShiftDown())
          // select/deselect etc. the droid
          dealWithDroidSelect(psDroid, false);
        else
          if (psDroid->droidType == DROID_TRANSPORTER)
          {
            if (selection == SC_INVALID)
            {
              //in multiPlayer mode we RMB to get the interface up
              if (bMultiPlayer)
                psDroid->selected = true;
              else
              {
                intResetScreen(false);
                if (!getWidgetsStatus())
                  setWidgetsStatus(true);
                addTransporterInterface(psDroid, false);
              }
            }
            else
            {
              orderSelectedObj(selectedPlayer, psClickedOn);
              FeedbackOrderGiven();
            }
          }
          else if (keyDown(KEY_LALT) || keyDown(KEY_RALT))
            // try to attack your own unit
            for (DROID* psCurr : apsDroidLists[selectedPlayer])
              if ((psCurr != psDroid) && // can't attack yourself
                (psCurr->selected))
              {
                if ((psCurr->droidType == DROID_WEAPON) || (psCurr->droidType == DROID_CYBORG) || (psCurr->droidType == DROID_CYBORG_SUPER) || (psCurr
                  ->droidType == DROID_COMMAND))
                {
                  orderDroidObj(psCurr, DORDER_ATTACK, psClickedOn);
                  FeedbackOrderGiven();
                }
                else if (psCurr->droidType == DROID_SENSOR)
                {
                  orderDroidObj(psCurr, DORDER_OBSERVE, psClickedOn);
                  FeedbackOrderGiven();
                }
                else if (psCurr->droidType == DROID_REPAIR || psCurr->droidType == DROID_CYBORG_REPAIR)
                {
                  orderDroidObj(psCurr, DORDER_DROIDREPAIR, psClickedOn);
                  FeedbackOrderGiven();
                }
              }
              // Clicked on a commander? Will link to it.
              else if (psDroid->droidType == DROID_COMMAND && selection != SC_INVALID && selection != SC_DROID_COMMAND && selection !=
                SC_DROID_CONSTRUCT && !(keyDown(KEY_LCTRL) || keyDown(KEY_RCTRL)) && !(keyDown(KEY_LSHIFT) || keyDown(KEY_RSHIFT)))
              {
                turnOffMultiMsg(true);
                orderSelectedObj(selectedPlayer, psClickedOn);
                FeedbackOrderGiven();
                clearSelection();
                assignSensorTarget((BASE_OBJECT*)psDroid);
                dealWithDroidSelect(psDroid, false);
                turnOffMultiMsg(false);
              }
              // Clicked on a construction unit? Will guard it.
              else if (((psDroid->droidType == DROID_CONSTRUCT) || (psDroid->droidType == DROID_SENSOR)) && selection == SC_DROID_DIRECT)
              {
                orderSelectedObj(selectedPlayer, psClickedOn);
                FeedbackOrderGiven();
              }
              // Clicked on a damaged unit? Will repair it.
              else if (droidIsDamaged(psDroid) && repairDroidSelected(selectedPlayer))
              {
                assignDestTarget();
                orderSelectedObjAdd(selectedPlayer, psClickedOn, ctrlShiftDown());
                FeedbackOrderGiven();
              }
              // Just plain clicked on?
              else
              {
                // Display unit info.
                /* We've clicked on one of our own droids */
                if (godMode)
                {
                  CONPRINTF(ConsoleString,
                            (ConsoleString, "%s - Damage %d%% - Serial ID %d - Kills %d order %d action %d, %s", droidGetName(psDroid), 100 - PERCENT(
                              psDroid->body, psDroid->originalBody),psDroid->id,psDroid->numKills, psDroid->order, psDroid->action, getDroidLevelName(
                              psDroid)));
                  FeedbackClickedOn();
                }
                else
                {
                  if (!psDroid->selected)
                  {
                    CONPRINTF(ConsoleString, (ConsoleString, strresGetString(psStringRes,STR_GAM_DROIDSTATE),
                                /*	"%s - Damage %d%% - Kills %d, %s",*/
                                droidGetName(psDroid), 100 - PERCENT(psDroid->body, psDroid->originalBody),psDroid->numKills, getDroidLevelName(
                                  psDroid)));
                    FeedbackClickedOn();
                  }
                }

                if (psDroid->droidType == DROID_SENSOR)
                {
                  //bWeapDroidSelected = FALSE;
                  bSensorAssigned = false;
                  for (DROID* psCurr : apsDroidLists[selectedPlayer])
                    //must be indirect weapon droid or VTOL weapon droid
                    if ((psCurr->droidType == DROID_WEAPON) && (psCurr->selected)
                      //&& (psCurr->numWeaps) && 
                      && (psCurr->asWeaps[0].nStat > 0) && ((!proj_Direct(&asWeaponStats[psCurr->asWeaps[0].nStat])) || vtolDroid(psCurr)) &&
                      droidSensorDroidWeapon((BASE_OBJECT*)psDroid, psCurr))
                    {
                      //bWeapDroidSelected = TRUE;
                      bSensorAssigned = true;
                      orderDroidObj(psCurr, DORDER_FIRESUPPORT, (BASE_OBJECT*)psDroid);
                      FeedbackOrderGiven();
                    }
                  //if(bWeapDroidSelected)
                  if (bSensorAssigned)
                    //assignSensorTarget(psDroid);
                    assignSensorTarget((BASE_OBJECT*)psDroid);
                }

                //cannot have LasSat struct and Droid selected
                bLasSatStruct = false;

                // select/deselect etc. the droid
                if (!ctrlShiftDown())
                {
                  clearSelection();
                  dealWithDroidSelect(psDroid, false);
                }
              }
      }
      else
      {
        /* We've clicked on somebody else's droid */
        //				addConsoleMessage("Clicked on another player's droid",DEFAULT_JUSTIFY);
        orderSelectedObjAdd(selectedPlayer, psClickedOn, ctrlShiftDown());

        //lasSat structure can select a target - in multiPlayer only
        if (bMultiPlayer && bLasSatStruct)
          if (aiCheckAlliances(selectedPlayer, psClickedOn->player) == false)
            orderStructureObj(selectedPlayer, psClickedOn);

        FeedbackOrderGiven();
        driveDisableTactical();
      }
    }	// end if its a droid
    else if (psClickedOn->type == OBJ_STRUCTURE)
    {
      //			clearSelection();	// Clear droid selection.

      psStructure = (STRUCTURE*)psClickedOn;
      if (psStructure->player == selectedPlayer)
      {
        /* We've clicked on our own building */

        //print some info at the top of the screen for the specific structure
        printStructureInfo(psStructure);

        /* Got to be built. Also, you can't 'select' derricks */
        if ((psStructure->status == SS_BUILT) && (psStructure->pStructureType->type != REF_RESOURCE_EXTRACTOR))
        {
          // now only display interface if nothing selected
          if (!anyDroidSelected(selectedPlayer))
          {
            intObjectSelected((BASE_OBJECT*)psStructure);
            FeedbackClickedOn();
          }
          // We don't actually wan't to select structures, just inform the interface we've clicked on it,
          // might wan't to do this on PC as well as it fixes the problem with the interface locking multiple
          // buttons in the object window.
          if (selection == SC_INVALID)
          {
            /* Clear old building selection(s) - should only be one */
            for (STRUCTURE* psSLoop : apsStructLists[selectedPlayer])
              psSLoop->selected = false;
            /* Establish new one */
            psStructure->selected = true;
          }
          //determine if LasSat structure has been selected
          bLasSatStruct = false;
          if (lasSatStructSelected(psStructure))
            bLasSatStruct = true;
        }
        else if ((psStructure->status == SS_BUILT) && (psStructure->pStructureType->type == REF_RESOURCE_EXTRACTOR))
        {
          if (selection == SC_INVALID)
          {
            /* Clear old building selection(s) - should only be one */
            for (STRUCTURE* psSLoop : apsStructLists[selectedPlayer])
              psSLoop->selected = false;
            /* Establish new one */
            psStructure->selected = true;
          }
        }
        if (keyDown(KEY_LALT) || keyDown(KEY_RALT))
        {
          // try to attack your own structure
          for (DROID* psCurr : apsDroidLists[selectedPlayer])
            if (psCurr->selected)
            {
              //if ((psCurr->droidType == DROID_WEAPON) || (psCurr->droidType == DROID_CYBORG) ||
              if ((psCurr->droidType == DROID_WEAPON) || cyborgDroid(psCurr) || (psCurr->droidType == DROID_COMMAND))
              {
                orderDroidObj(psCurr, DORDER_ATTACK, psClickedOn);
                FeedbackOrderGiven();
              }
              else if (psCurr->droidType == DROID_SENSOR)
              {
                orderDroidObj(psCurr, DORDER_OBSERVE, psClickedOn);
                FeedbackOrderGiven();
              }
            }
        }
        else
        {
          bSensorAssigned = false;
          orderSelectedObjAdd(selectedPlayer, psClickedOn, ctrlShiftDown());
          FeedbackOrderGiven();
          if (bSensorAssigned)
          {
            clearSelection();
            assignSensorTarget((BASE_OBJECT*)psStructure);
          }
        }
      }
      else
      {
        /* We've clicked on somebody else's building */
        //				addConsoleMessage("Clicked on another player's building",DEFAULT_JUSTIFY);
        orderSelectedObjAdd(selectedPlayer, psClickedOn, ctrlShiftDown());
        //lasSat structure can select a target - in multiPlayer only
        if (bMultiPlayer && bLasSatStruct)
          orderStructureObj(selectedPlayer, psClickedOn);
        FeedbackOrderGiven();
      }
      driveDisableTactical();
    }	// end if its a structure

    else if (psClickedOn->type == OBJ_FEATURE)
    {
      //some features are targetable
      psFeature = (FEATURE*)psClickedOn;
#ifdef	_DEBUG
      CONPRINTF(ConsoleString, (ConsoleString,"%s -  ID %d",psFeature->psStats->pName, psFeature->id));
#endif
      //check for constructor droid trying to remove wrecked building first
      if (psFeature->psStats->subType == FEAT_BUILD_WRECK && (constructorDroidSelected(selectedPlayer) != nullptr))
      {
        orderSelectedObjAdd(selectedPlayer, psClickedOn, ctrlShiftDown());
        FeedbackOrderGiven();
      }

      //go on to check for 
      if (psFeature->psStats->damageable)
      {
        orderSelectedObjAdd(selectedPlayer, psClickedOn, ctrlShiftDown());
        //lasSat structure can select a target - in multiPlayer only
        if (bMultiPlayer && bLasSatStruct)
          orderStructureObj(selectedPlayer, psClickedOn);
        FeedbackOrderGiven();
      }

      //clicking an oil field should start a build..
      //if(psFeature->subType == FEAT_OIL_RESOURCE)
      if (psFeature->psStats->subType == FEAT_OIL_RESOURCE)
      {
        // find any construction droids. and order them to build an oil resource.

        // first find the derrick.
        for (i = 0; (i < numStructureStats) && (asStructureStats[i].type != REF_RESOURCE_EXTRACTOR); i++);

        if ((i < numStructureStats) && (apStructTypeLists[selectedPlayer][i] == AVAILABLE))	// dont go any further if no derrick stat found.
          // for each droid
          for (DROID* psDroid : apsDroidLists[selectedPlayer])
            //if((droidType(psDroid) == DROID_CONSTRUCT) && (psDroid->selected))
            if ((droidType(psDroid) == DROID_CONSTRUCT || droidType(psDroid) == DROID_CYBORG_CONSTRUCT) && (psDroid->selected))
            {
              if (!fireOnLocation(psFeature->x, psFeature->y))
              {
                if (ctrlShiftDown())
                  orderDroidStatsLocAdd(psDroid, DORDER_BUILD, (BASE_STATS*)&asStructureStats[i], psFeature->x, psFeature->y);
                else
                  orderDroidStatsLoc(psDroid, DORDER_BUILD, (BASE_STATS*)&asStructureStats[i], psFeature->x, psFeature->y);
                addConsoleMessage(strresGetString(psStringRes, STR_GAM_DERRICK), DEFAULT_JUSTIFY);
                //				"Construction vehicle ordered to build a Derrick.",DEFAULT_JUSTIFY);
                FeedbackOrderGiven();
              }
              else	// can't build because it's burning
              {
                AddDerrickBurningMessage();
                break;
              }
            }
      }

      else
        switch (psFeature->psStats->subType)
        {
          case FEAT_GEN_ARTE:
          case FEAT_OIL_DRUM:
            //#ifdef _WIN32
            psNearestUnit = getNearestDroid(mouseTileX * TILE_UNITS + TILE_UNITS / 2, mouseTileY * TILE_UNITS + TILE_UNITS / 2,true);
          /* If so then find the nearest unit! */
            if (psNearestUnit)	// bloody well should be!!!
            {
              //						orderDroidLoc(psNearestUnit,DORDER_MOVE, mouseTileX*TILE_UNITS+TILE_UNITS/2,mouseTileY*TILE_UNITS+TILE_UNITS/2);
              orderDroidObj(psNearestUnit, DORDER_RECOVER, psClickedOn);
              FeedbackOrderGiven();
            }
            else
            {
              //						orderSelectedLoc(selectedPlayer, psFeature->x,psFeature->y);	// recover it.
              orderSelectedObj(selectedPlayer, psClickedOn);
              FeedbackOrderGiven();
            }
            break;
          case FEAT_BOULDER:
            break;
          case FEAT_BUILD_WRECK:
            break;
          case FEAT_HOVER:
            break;
          case FEAT_OIL_RESOURCE:
          case FEAT_VEHICLE: default:
            //					addConsoleMessage("Clicked on an Obstacle",DEFAULT_JUSTIFY);
            break;
        }

      driveDisableTactical();
    }
    else
      ASSERT_TEXT(false,"Weirdy selection from LMB?!");
  }
  else if (!driveModeActive() || driveTacticalActive())
  {
    /*Check for a Delivery Point or a Proximity Message*/
    psLocation = nullptr;
    psLocation = checkMouseLoc();
    if (psLocation && !driveModeActive() && !selNumSelected(selectedPlayer))
      switch (psLocation->type)
      {
        case POS_DELIVERY:
          if (psLocation->player == selectedPlayer)
            StartDeliveryPosition(psLocation,false);
          break;
        default: Fatal("Unknown type from checkMouseLoc");
      }
    else
    {
      // now changed to use the multiple order stuff
      if (ctrlShiftDown())		// shift clicked a destination, add an order
        orderSelectedLocAdd(selectedPlayer, mouseTileX * TILE_UNITS + TILE_UNITS / 2, mouseTileY * TILE_UNITS + TILE_UNITS / 2, true);
      else		// clicked on a destination.
      {
        /* Otherwise send them all */
        orderSelectedLoc(selectedPlayer, mouseTileX * TILE_UNITS + TILE_UNITS / 2, mouseTileY * TILE_UNITS + TILE_UNITS / 2);
        //DBPRINTF(("orderSelectedLoc(%d,%d,%d)\n",selectedPlayer, mouseTileX*TILE_UNITS+TILE_UNITS/2,mouseTileY*TILE_UNITS+TILE_UNITS/2));
        if (getNumDroidsSelected())
        {
          assignDestTarget();
          audio_PlayTrack(ID_SOUND_SELECT);
        }

        if (godMode && (mouseTileX >= 0) && (mouseTileX < static_cast<int32_t>(mapWidth)) && (mouseTileY >= 0) && (mouseTileY < static_cast<int32_t>(
          mapHeight)))
        {
          DBCONPRINTF(ConsoleString,
                      (ConsoleString,"Tile Coords : %d,%d (%d,%d) Zone :%d", mouseTileX,mouseTileY, mouseTileX*TILE_UNITS + TILE_UNITS/2, mouseTileY*
                        TILE_UNITS + TILE_UNITS/2, gwGetZone(mouseTileX, mouseTileY)));
        }

        //addConsoleMessage("Droid ordered to new location",DEFAULT_JUSTIFY);
      }
      driveDisableTactical();
    }
  }
}

bool getRotActive(void) { return (rotActive); }

int32_t getDesiredPitch(void) { return (desiredPitch); }

void setDesiredPitch(int32_t pitch) { desiredPitch = pitch; }

// process LMB double clicks
void dealWithLMBDClick(void)
{
  BASE_OBJECT* psClickedOn;
  DROID* psDroid;

  /* What have we clicked on? */
  psClickedOn = mouseTarget();
  /* If not NULL, then it's a droid or a structure */
  if (psClickedOn != nullptr)
    /* We've got a droid or a structure */
    if (psClickedOn->type == OBJ_DROID)
    {
      /* We clicked on droid */
      psDroid = (DROID*)psClickedOn;
      if (psDroid->player == selectedPlayer)
      {
        /* If we've double clicked on a constructor droid, activate build menu */
        //if (psDroid->droidType == DROID_CONSTRUCT)
        if (psDroid->droidType == DROID_CONSTRUCT || psDroid->droidType == DROID_CYBORG_CONSTRUCT)
        {
          intResetScreen(true);
          intConstructorSelected(psDroid);
        }
        else if (psDroid->droidType == DROID_COMMAND)
        {
          intResetScreen(true);
          intCommanderSelected(psDroid);
        }
        else
        /* Otherwise, activate the droid's group (if any) */
        //					activateGroup(selectedPlayer,psDroid->group);
        // Now selects all of smae type on screen
          selDroidSelection(selectedPlayer, DS_BY_TYPE, DST_ALL_SAME,true);
      }
    }
}

/*This checks to see if the mouse was over a delivery point or a proximity message
  when the mouse button was pressed */
OBJECT_POSITION* checkMouseLoc(void)
{
  OBJECT_POSITION* psReturn;
  FLAG_POSITION* psPoint;
  //PROXIMITY_DISPLAY	*psProxDisp;
  uint32_t i;
  uint32_t dispX, dispY, dispR;

  // We haven't found anything yet 
  psReturn = nullptr;

  // First have a look through the DeliveryPoint lists
  for (i = 0; i < MAX_PLAYERS; i++)
    //new way, handles multiple points.
    for (psPoint = apsFlagPosLists[i]; psPoint; psPoint = psPoint->psNext)
    {
      dispX = psPoint->screenX;
      dispY = psPoint->screenY;
      dispR = psPoint->screenR;
      if (DrawnInLastFrame(psPoint->frameNumber) == true)	// Only check DP's that are on screen 
        if (mouseInBox(dispX - dispR, dispY - dispR, dispX + dispR, dispY + dispR))
        {
          // We HAVE clicked on DP!
          psReturn = (OBJECT_POSITION*)psPoint;
          //There's no point in checking other object types 
          return (psReturn);
        }
    }
  return nullptr;
}

void dealWithRMB(void)
{
  BASE_OBJECT* psClickedOn;
  DROID* psDroid;
  STRUCTURE* psStructure;
  STRUCTURE* psSLoop;
  OBJECT_POSITION* psLocation;

  //printf("dealWithRMB %d\n",mouseOverRadar);

  if (driveModeActive())
    return;

  if (mouseOverRadar)
    return;

  //RMB will always cancel the selection of the Las Sat struct
  bLasSatStruct = false;

  /* What have we clicked on? */
  psClickedOn = mouseTarget();
  /* If not NULL, then it's a droid or a structure */
  if (psClickedOn != nullptr)
  {
    /* We've got a droid or a structure */
    if (psClickedOn->type == OBJ_DROID)
    //			if(radarCheckForHQ(selectedPlayer))	// removed by Jim, well kind of, he asked 19 oct 98
    {
      /* We clicked on droid */
      psDroid = (DROID*)psClickedOn;
      if (psDroid->player == selectedPlayer)
      {
        //ignore RMB on a Transporter - for now?
        if ((psDroid->droidType != DROID_TRANSPORTER))
        {
          /* We've clicked on one of our own droids */
          //				addGameMessage("Right clicked on own droid",1000,TRUE);
          //					addConsoleMessage("Right click detected on own droid",DEFAULT_JUSTIFY);

          if (psDroid->selected == true)
          //					psDroid->selected = FALSE;
          //					intObjectSelected(NULL);
            intObjectSelected((BASE_OBJECT*)psDroid);
          else
          {
            clearSelection();
            //							psDroid->selected = TRUE;
            SelectDroid(psDroid);
            intObjectSelected((BASE_OBJECT*)psDroid);
          }
        }
        //it was only just 'for now'!!!
        else
        {
          if (bMultiPlayer)
          {
            intResetScreen(false);
            if (!getWidgetsStatus())
              setWidgetsStatus(true);
            addTransporterInterface(psDroid, false);
          }
        }
      }
      else
      {
        if (bMultiPlayer)
          if (isHumanPlayer(psDroid->player))
          {
            CONPRINTF(ConsoleString, (ConsoleString,"%s",droidGetName(psDroid)));
            FeedbackClickedOn();
          }
      }
    }
    // end if its a droid
    else if (psClickedOn->type == OBJ_STRUCTURE)
    {
      psStructure = (STRUCTURE*)psClickedOn;
      if (psStructure->player == selectedPlayer)
      {
        /* We've clicked on our own building */
        //				addGameMessage("Right clicked on own building",1000,TRUE);
        //				addConsoleMessage("Right clicked on own building",DEFAULT_JUSTIFY);

        if (psStructure->selected == true)
        {
          psStructure->selected = false;
          intObjectSelected(nullptr);
        }
        else
        {
          // We don't actually wan't to select structures, just inform the interface weve clicked on it,
          // might wan't to do this on PC as well as it fixes the problem with the interface locking multiple
          // buttons in the object window.
          //					clearSelection();
          /* Clear old building selection(s) - should only be one */
          for (STRUCTURE* psSLoop : apsStructLists[selectedPlayer])
            psSLoop->selected = false;

          //					psStructure->selected = TRUE;
          //if a factory go to deliv point rather than setting up the interface
          if (StructIsFactory(psStructure))
          {
            setViewPos(((FACTORY*)psStructure->pFunctionality)->psAssemblyPoint->coords.x >> TILE_SHIFT,
                       ((FACTORY*)psStructure->pFunctionality)->psAssemblyPoint->coords.y >> TILE_SHIFT,true);
            //pop up the order interface for the factory - AB 21/04/99 Patch v1.2->
            intAddFactoryOrder(psStructure);
          }
          else if (psStructure->pStructureType->type == REF_REPAIR_FACILITY)
            setViewPos(((REPAIR_FACILITY*)psStructure->pFunctionality)->psDeliveryPoint->coords.x >> TILE_SHIFT,
                       ((REPAIR_FACILITY*)psStructure->pFunctionality)->psDeliveryPoint->coords.y >> TILE_SHIFT,true);
          else
            intObjectSelected((BASE_OBJECT*)psStructure);
        }
      }
    }	// end if its a structure
    /* And if it's not a feature, then we're in trouble! */
    else if (psClickedOn->type != OBJ_FEATURE)
      ASSERT_TEXT(false,"Weirdy selection from RMB?!");
  }
  else
  {
    /*Check for a Delivery Point*/
    psLocation = nullptr;
    psLocation = checkMouseLoc();
    if (psLocation)
      switch (psLocation->type)
      {
        case POS_DELIVERY:
          if (psLocation->player == selectedPlayer)
          {
            //centre the view on the owning Factory
            psStructure = findDeliveryFactory((FLAG_POSITION*)psLocation);
            if (psStructure)
              setViewPos(psStructure->x >> TILE_SHIFT, psStructure->y >> TILE_SHIFT,true);
          }
          break;
        default: Fatal("Unknown type from checkMouseLoc");
      }
    else
    {
      clearSelection();
      intObjectSelected(nullptr);
    }
  }
}

// wrapper functions ... for psx
void ResetMouseBoundryConditions(void)
{
  mouseAtLeft = false;
  mouseAtRight = false;
  mouseAtTop = false;
  mouseAtBottom = false;
}

bool IsMouseAtLeft(void) { return mouseAtLeft; }
bool IsMouseAtRight(void) { return mouseAtRight; }
bool IsMouseAtTop(void) { return mouseAtTop; }
bool IsMouseAtBottom(void) { return mouseAtBottom; }

/* if there is a valid object under the mouse this routine returns not only the type of the object in the
return code, but also a pointer to the BASE_OBJECT) ... well if your going to be "object orientated" you might as well do it right
  - it sets it to null if we don't find anything
*/
static MOUSE_TARGET itemUnderMouse(BASE_OBJECT** ppObjectUnderMouse)
{
  uint32_t i;
  MOUSE_TARGET retVal;
  BASE_OBJECT* psNotDroid;
  DROID* psDroid;
  uint32_t dispX, dispY, dispR;
  STRUCTURE* psStructure;

  *ppObjectUnderMouse = nullptr;

  if (!driveModeActive() || driveTacticalActive())
    if ((mouseTileX < 0) || (mouseTileY < 0) || (mouseTileX > static_cast<int32_t>(mapWidth - 1)) || (mouseTileY > static_cast<int32_t>(mapHeight - 1)))
    {
      retVal = MT_BLOCKING;
      return (retVal);
    }

  //DBPRINTF(("%d %d\n",mouseTileX,mouseTileY);

  /* We haven't found anything yet */
  retVal = MT_NOTARGET;

  if (driveModeActive() && !driveTacticalActive())
  {
    BASE_OBJECT* psObj = targetGetCurrent();
    if (psObj != nullptr)
      if (psObj->type == OBJ_DROID)
      {
        psDroid = (DROID*)psObj;
        if (psDroid->player == selectedPlayer)
        {
          *ppObjectUnderMouse = psObj;
          // need to check for command droids here as well
          if (psDroid->droidType == DROID_SENSOR)
            //	DBPRINTF(("MT_SENSOR\n");
            return MT_SENSOR;
          if (psDroid->droidType == DROID_TRANSPORTER)
          {
            //	DBPRINTF(("MT_TRANDROID\n");
            //check the transporter is not full
            if (calcRemainingCapacity(psDroid))
              return MT_TRANDROID;
            return MT_BLOCKING;
          }
          if (psDroid->droidType == DROID_CONSTRUCT || psDroid->droidType == DROID_CYBORG_CONSTRUCT)
            return MT_CONSTRUCT;
          if (psDroid->droidType == DROID_COMMAND)
            //	DBPRINTF(("MT_COMMAND\n");
            return MT_COMMAND;
          if (droidIsDamaged(psDroid))
            //	DBPRINTF(("MT_OWNDROIDDAM\n");
            return MT_OWNDROIDDAM;//							return MT_OWNDROID;
        }
        else
        //	DBPRINTF(("MT_ENEMYDROID\n");
          return MT_ENEMYDROID;
      }

    //			if( (psObj->type == OBJ_DROID) && (psObj->player != selectedPlayer) ) {
    //				return MT_ENEMYDROID;
    //			}
  }
  else
  /* First have a look through the droid lists */
    for (i = 0; i < MAX_PLAYERS; i++)
      /* Note the !psObject check isn't really necessary as the goto will jump out */
      for (DROID* psDroid : apsDroidLists[i])
      {
        dispX = psDroid->sDisplay.screenX;
        dispY = psDroid->sDisplay.screenY;
        dispR = psDroid->sDisplay.screenR;
        /* Only check droids that're on screen */
        if (psDroid->sDisplay.frameNumber + 1 == currentFrame && psDroid->visible[selectedPlayer])
          if (mouseInBox(dispX - dispR, dispY - dispR, dispX + dispR, dispY + dispR))
          {
            /* We HAVE clicked on droid! */
            if (psDroid->player == selectedPlayer)
            {
              *ppObjectUnderMouse = (BASE_OBJECT*)psDroid;
              // need to check for command droids here as well
              if (psDroid->droidType == DROID_SENSOR)
                retVal = MT_SENSOR;
              else if (psDroid->droidType == DROID_TRANSPORTER)
              {
                //check the transporter is not full
                if (calcRemainingCapacity(psDroid))
                  retVal = MT_TRANDROID;
                else
                  retVal = MT_BLOCKING;
              }
              else if (psDroid->droidType == DROID_CONSTRUCT || psDroid->droidType == DROID_CYBORG_CONSTRUCT)
                return MT_CONSTRUCT;
              else if (psDroid->droidType == DROID_COMMAND)
                retVal = MT_COMMAND;
              else
              {
                if (droidIsDamaged(psDroid))
                  retVal = MT_OWNDROIDDAM;
                else
                  retVal = MT_OWNDROID;
              }
            }
            else
            {
              *ppObjectUnderMouse = (BASE_OBJECT*)psDroid;
              //printf("Enemy Droid %d %d %d\n",dispX,dispY,dispR);
              retVal = MT_ENEMYDROID;
            }
            /* There's no point in checking other object types */
            return (retVal);
          }
      }
  // end of checking for droids

  /*	Not a droid, so maybe a structure or feature? 
      If still NULL after this then nothing */
  if (driveModeActive() && !driveTacticalActive())
    psNotDroid = targetGetCurrent();
  else
    psNotDroid = getTileOccupier(mouseTileX, mouseTileY);

  if (psNotDroid != nullptr)
  {
    *ppObjectUnderMouse = psNotDroid;

    if (psNotDroid->type == OBJ_FEATURE)
    {
      if ((((FEATURE*)psNotDroid)->psStats->subType == FEAT_GEN_ARTE) || (((FEATURE*)psNotDroid)->psStats->subType == FEAT_OIL_DRUM))
        retVal = MT_ARTIFACT;
      else if (((FEATURE*)psNotDroid)->psStats->damageable)	//make damageable features return 'target' mouse pointer
        //printf("Damagable Feature %d %d\n",mouseTileX,mouseTileY);
        retVal = MT_DAMFEATURE;
      else if (((FEATURE*)psNotDroid)->psStats->subType == FEAT_OIL_RESOURCE)
        retVal = MT_RESOURCE;
      else if (((FEATURE*)psNotDroid)->psStats->subType == FEAT_BUILD_WRECK)
        retVal = MT_WRECKFEATURE;
      else
        retVal = MT_BLOCKING;
    }
    else if (psNotDroid->type == OBJ_STRUCTURE)
    {
      psStructure = (STRUCTURE*)psNotDroid;

      if (psNotDroid->player == selectedPlayer)
      {
        if (psStructure->status == SS_BEING_BUILT)
          retVal = MT_OWNSTRINCOMP;
          // repair center.
        else if (psStructure->pStructureType->type == REF_REPAIR_FACILITY)
        {
          if (buildingDamaged(psStructure))
            retVal = MT_REPAIRDAM;
          else
            retVal = MT_REPAIR;
        }
        //sensor tower
        else if ((psStructure->pStructureType->pSensor) && (psStructure->pStructureType->pSensor->location == LOC_TURRET))
        {
          if (buildingDamaged(psStructure))
            retVal = MT_SENSORSTRUCT;
          else
            retVal = MT_SENSORSTRUCTDAM;
        }

        // standard buildings. - check for buildingDamaged BEFORE upgrades
        else if (buildingDamaged(psStructure))
          retVal = MT_OWNSTRDAM;
          // if factory/powgen/research and not upgraded. make build icon available..
        else if ((psStructure->pStructureType->type == REF_FACTORY && ((FACTORY*)psStructure->pFunctionality)->capacity < NUM_FACTORY_MODULES) || (
          psStructure->pStructureType->type == REF_VTOL_FACTORY && ((FACTORY*)psStructure->pFunctionality)->capacity < NUM_FACTORY_MODULES) || (
          psStructure->pStructureType->type == REF_POWER_GEN && ((POWER_GEN*)psStructure->pFunctionality)->capacity < NUM_POWER_MODULES) || (
          psStructure->pStructureType->type == REF_RESEARCH && ((RESEARCH_FACILITY*)psStructure->pFunctionality)->capacity < NUM_RESEARCH_MODULES))
          retVal = MT_OWNSTRINCOMP;

          // standard buildings.
          //else if(buildingDamaged(psStructure))
          //{
          //	retVal = MT_OWNSTRDAM;
          //}
        else
          /* All the different stages of construction */
          retVal = MT_OWNSTROK;
      }
      else
        retVal = MT_ENEMYSTR;	// enemy structure
    }
  }

  /* Send the result back - if it's null then we clicked on an area of terrain */
  /* make unseen objects just look like terrain. */
  if (retVal == MT_NOTARGET || !(psNotDroid->visible[selectedPlayer]))
    retVal = MT_TERRAIN;
  return (retVal);
}

// Indicates the priority given to any given droid
// type in a multiple droid selection, the larger the
// number, the lower the priority. The order of entries
// corresponds to the order of droid types in the DROID_TYPE
// enum in DroidDef.h
//
//#define NUM_DROID_WEIGHTS (10)
#define NUM_DROID_WEIGHTS (13)
uint8_t DroidSelectionWeights[NUM_DROID_WEIGHTS] = {
  3,	//DROID_WEAPON,		
  1,	//DROID_SENSOR,		
  2,	//DROID_ECM,			
  4,	//DROID_CONSTRUCT,	
  3,	//DROID_PERSON,		
  3,	//DROID_CYBORG,		
  9,	//DROID_TRANSPORTER,	
  0,	//DROID_COMMAND,		
  4,	//DROID_REPAIR,		
  5,	//DROID_DEFAULT,		
  4,	//DROID_CYBORG_CONSTRUCT,		
  4,	//DROID_CYBORG_REPAIR,		
  3,	//DROID_CYBORG_SUPER,		
};

/* Only deals with one type of droid being selected!!!! */
/*	We'll have to make it assesss which selection is to be dominant in the case
	of multiple selections */
SELECTION_TYPE establishSelection(uint32_t selectedPlayer)
{
  DROID* psDroid,* psDominant = nullptr;
  uint8_t CurrWeight;
  //BOOL			gotWeapon = FALSE;
  //DROID			*psWeapDroid = NULL;
  bool atLeastOne;
  SELECTION_TYPE selectionClass;

  atLeastOne = false;
  selectionClass = SC_INVALID;
  CurrWeight = UINT8_MAX;

  for (DROID* psDroid : apsDroidLists[selectedPlayer])
    // This works, uses the DroidSelectionWeights[] table to priorities the different
    // droid types and find the dominant selection.
    if (psDroid->selected)
    {
      ASSERT_TEXT(psDroid->droidType < NUM_DROID_WEIGHTS, "establishSelection : droidType exceeds NUM_DROID_WEIGHTS");

      atLeastOne = true;
      if (DroidSelectionWeights[psDroid->droidType] < CurrWeight)
      {
        CurrWeight = DroidSelectionWeights[psDroid->droidType];
        psDominant = psDroid;
      }
    }

  if (atLeastOne)
  {
    psDominantSelected = psDominant;
    switch (psDominant->droidType)
    {
      case DROID_WEAPON:
        if (proj_Direct(&asWeaponStats[psDominant->asWeaps[0].nStat]))
          selectionClass = SC_DROID_DIRECT;
        else
          selectionClass = SC_DROID_INDIRECT;
        break;

      case DROID_PERSON:
        selectionClass = SC_DROID_DIRECT;
        break;
      case DROID_CYBORG:
      case DROID_CYBORG_SUPER:
        selectionClass = SC_DROID_DIRECT;
        break;
      case DROID_TRANSPORTER:
        //can remove this is NEVER going to select the Transporter to move
        //Never say Never!! cos here we go in multiPlayer!!
        selectionClass = SC_DROID_TRANSPORTER;
        break;
      case DROID_SENSOR:
        selectionClass = SC_DROID_SENSOR;
        break;

      case DROID_ECM:
        selectionClass = SC_DROID_ECM;
        break;

      case DROID_CONSTRUCT:
      case DROID_CYBORG_CONSTRUCT:
        /* Re-written to allow demolish order to be added to the queuing system
  if ((psDominant->psTarget == NULL && psDominant->psTarStats == 
            (BASE_STATS *) structGetDemolishStat())*/
        if (intDemolishSelectMode())
          selectionClass = SC_DROID_DEMOLISH;			// demolish mode.
        else
          selectionClass = SC_DROID_CONSTRUCT;		// ordinary mode.
        break;

      case DROID_COMMAND:
        selectionClass = SC_DROID_COMMAND;
        break;

      case DROID_REPAIR:
      case DROID_CYBORG_REPAIR:
        selectionClass = SC_DROID_REPAIR;
        break;

      default: ASSERT_TEXT(false,"Weirdy droid type on what you've clicked on!!!");
    }
  }
  return (selectionClass);
}

/* Just returns true if the building's present body points aren't 100 percent */
bool buildingDamaged(STRUCTURE* psStructure)
{
  //if( PERCENT(psStructure->body , psStructure->baseBodyPoints ) < 100)
  if (PERCENT(psStructure->body, structureBody(psStructure)) < 100)
    return (true);
  return (false);
}

/*Looks through the list of selected players droids to see if one is a repair droid*/
bool repairDroidSelected(uint32_t player)
{
  for (DROID* psCurr : apsDroidLists[player])
    //if (psCurr->selected && psCurr->droidType == DROID_REPAIR)
    if (psCurr->selected && (psCurr->droidType == DROID_REPAIR || psCurr->droidType == DROID_CYBORG_REPAIR))
      return true;

  //didn't find one...
  return false;
}

/*Looks through the list of selected players droids to see if one is a constructor droid*/
DROID* constructorDroidSelected(uint32_t player)
{
  for (DROID* psCurr : apsDroidLists[player])
    //if (psCurr->selected && psCurr->droidType == DROID_CONSTRUCT)
    if (psCurr->selected && (psCurr->droidType == DROID_CONSTRUCT || psCurr->droidType == DROID_CYBORG_CONSTRUCT))
      return psCurr;

  //didn't find one...
  return nullptr;
}

/*Looks through the list of selected players droids to see if one is a VTOL droid*/
bool vtolDroidSelected(uint32_t player)
{
  for (DROID* psCurr : apsDroidLists[player])
    if (psCurr->selected && vtolDroid(psCurr))
    {
      // horrible hack to note one of the selected vtols
      psSelectedVtol = psCurr;
      return true;
    }

  //didn't find one...
  return false;
}

/*Looks through the list of selected players droids to see if any is selected*/
bool anyDroidSelected(uint32_t player)
{
  for (DROID* psCurr : apsDroidLists[player])
    if (psCurr->selected)
      return true;

  //didn't find one...
  return false;
}

/*Looks through the list of selected players droids to see if one is a cyborg droid*/
bool cyborgDroidSelected(uint32_t player)
{
  for (DROID* psCurr : apsDroidLists[player])
    if (psCurr->selected && cyborgDroid(psCurr))
      return true;

  //didn't find one...
  return false;
}

/* Clear the selection flag for a player */
void clearSel(void)
{
  //FEATURE			*psFeat;
  FLAG_POSITION* psFlagPos;

  for (DROID* psCurrDroid : apsDroidLists[selectedPlayer])
    psCurrDroid->selected = false;
  for (STRUCTURE* psStruct : apsStructLists[selectedPlayer])
    psStruct->selected = false;
  //can a feature ever be selected?
  /*for(psFeat = apsFeatureLists[0]; psFeat;
    psFeat = psFeat->psNext)
  {
    psFeat->selected = FALSE;
  }*/
  //clear the Deliv Point if one
  for (psFlagPos = apsFlagPosLists[selectedPlayer]; psFlagPos; psFlagPos = psFlagPos->psNext)
    psFlagPos->selected = false;

  setSelectedGroup(UINT8_MAX);
  setSelectedCommander(UINT8_MAX);
  intRefreshScreen();
}

// Clear the selection and stop driver mode.
//
void clearSelection(void)
{
  StopDriverMode();	// Cancel driver mode ( if active ).
  clearSel();
}

//access function for bSensorAssigned variable
void setSensorAssigned(void) { bSensorAssigned = true; }
