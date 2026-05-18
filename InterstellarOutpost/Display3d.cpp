#include "pch.h"
#include "Debug.h"  // (DX12 diagnostics) DebugTrace
#include "Action.h"
#include "AdvVis.h"
#include "Atmos.h"
#include "Bspimd.h"
#include "CmdDroid.h"
#include "Combat.h"
#include "Component.h"
#include "Console.h"
#include "Display.h"
#include "Display3D.h"
#include "Edit3D.h"
#include "Effects.h"
#include "Environ.h"
#include "Findpath.h"
#include "GTime.h"
#include "Geometry.h"
#include "HCI.h"
#include "IntDisplay.h"
#include "IntImage.h"
#include "KeyBind.h"
#include "KeyMap.h"
#include "LegacyAudio.h"
#include "Levels.h"
#include "Lighting.h"
#include "Loop.h"
#include "Map.h"
#include "MapDisplay.h"
#include "Message.h"
#include "MiscImd.h"
#include "Order.h"
#include "Radar.h"
#include "RayCast.h"
#include "Renderer.h"// New unified rendering API
#include "DX12DrawLayer.h"
#include "Scores.h"
#include "TextDraw.h"
#include "Texture.h"
#include "Transporter.h"
#include "Visibility.h"
#include "WarCAM.h"
#include "anim_id.h"
#include "animobj.h"
#include "audio_id.h"
#include "bucket3d.h"
#include "drive.h"
#include "fractions.h"
#include "ivispatch.h"
#include "messageDef.h"
#include "multiplay.h"
#include "pieBlitFunc.h"
#include "Transform.h"
#include "pieMode.h"
#include "pieState.h"
#include "pieclip.h"
#include "piedef.h"
#include "piefunc.h"
#include "projectile.h"
#include "rendmode.h"
#include "resource.h"
#include "target.h"
#include "warzoneConfig.h"

#define SPOTLIGHT

#define ENABLE_WATER // Enable transparent water.
#define WATER_TILE 17// ID of water tile.
#define BED_TILE 5   // ID of river bed tile.
//#define ADDITIVE_WATER	1		// Additive transparency on water ( 1 = YES ).

#if (ADDITIVE_WATER)
#define WATER_TRANS_MODE pie_ADDITIVE// Transparency mode for water (pie_TRANSLUCENT or pie_ADDITIVE)
#define WATER_ALPHA_LEVEL 164        //was 164	// Amount to alpha blend water.
#else
#define WATER_TRANS_MODE pie_TRANSLUCENT// Transparency mode for water (pie_TRANSLUCENT or pie_ADDITIVE)
#define WATER_ALPHA_LEVEL 160           // Amount to alpha blend water.
#endif
#define WATER_ZOFFSET 32     // Sorting offset for main water tile.
#define WATER_EDGE_ZOFFSET 64// Sorting offset for water edge tiles.
#define WATER_DEPTH 127      // Amount to push terrain below water.

static uint16_t WaterTileID = WATER_TILE;
static uint16_t RiverBedTileID = BED_TILE;
static FRACT waterRealValue = static_cast<FRACT>(0);
static int32_t waterAlphaValue = 168;//jps 15Apr99 for d3d only
#define WAVE_SPEED 4
static int16_t vOffset = 1;
#define MAX_FIRE_STAGE 32
static FRACT separation = static_cast<FRACT>(0);
static int32_t acceleration = 0;
static int32_t heightSpeed = 0;
static FRACT aSep;
static int32_t aAccel = 0;
static int32_t aSpeed = 0;

uint32_t barMode = BAR_FULL;

//remove this~!
uint32_t getTargettingGfx(void);
void drawDroidGroupNumber(DROID *psDroid);
void toggleEnergyBars(void);
void toggleReloadBarDisplay(void);
void trackHeight(int32_t desiredHeight);
void setViewAngle(int32_t angle);
void setViewDistance(uint32_t dist);
void getDefaultColours(void);
void showShadePalette(void);
/* Function prototypes:- */
void scaleMatrix(uint32_t percent);
void screenSlideDown(void);
void locateMouse(void);
void preprocessTiles(void);
bool renderWallSection(STRUCTURE *psStructure);
void buildTileTextures(void);
void draw3dLine(iVector *src, iVector *dest, uint32_t col);
uint32_t getSuggestedPitch(void);
void drawDragBox(void);
void setViewPos(uint32_t x, uint32_t y, bool Pan);
void calcScreenCoords(DROID *psDroid);
void calcFlagPosScreenCoords(int32_t *pX, int32_t *pY, int32_t *pR);
bool clipDroid(DROID *psDroid);
bool clipXY(int32_t x, int32_t y);
void moveDroids(void);
void adjustTileHeight(MAPTILE *psTile, int32_t adjust);
int makeTileTextures(void);
int remakeTileTextures(void);
void flipsAndRots(int texture);
void displayTerrain(void);
void draw3DScene(void);
iIMDShape *flattenImd(iIMDShape *imd, uint32_t structX, uint32_t structY, uint32_t direction);
void RenderCompositeDroid(uint32_t Index, iVector *Rotation, iVector *Position, iVector *TurretRotation, DROID *psDroid, bool RotXYZ);
void drawTiles(iView *camera, iView *player);
void display3DProjectiles(void);

void displaySprites(void);
void drawDroidSelections(void);
void drawStructureSelections(void);
void drawBuildingLines(void);

void displayAnimation(ANIM_OBJECT *psAnimObj, bool bHoldOnFirstFrame);

void assignDestTarget(void);
void processSensorTarget(void);
void processDestinationTarget(void);
uint32_t getWaterTileNum(void);
bool eitherSelected(DROID *psDroid);
bool bRender3DOnly;
void testEffect(void);
void showDroidSensorRanges(void);
void showSensorRange1(DROID *psDroid);
void showSensorRange2(BASE_OBJECT *psObj);
void debugToggleSensorDisplay(void);
bool bSensorDisplay = false;
bool doWeDrawRadarBlips(void);
bool doWeDrawProximitys(void);
void drawDroidRank(DROID *psDroid);
void drawDroidSensorLock(DROID *psDroid);
void drawDroidCmndNo(DROID *psDroid);
static void addConstructionLine(DROID *psDroid, STRUCTURE *psStructure);
static void doConstructionLines(void);
void showDroidSelection(DROID *psDroid);
void renderDefensiveStructure(STRUCTURE *psStructure);
void drawDeliveryPointSelection(void);

bool bDrawBlips = true;
bool bDrawProximitys = true;

void setBlipDraw(bool val);
void setProximityDraw(bool val);
bool godMode;
/* Info for Kev.. */
bool bDullInfo = false;
uint32_t texPage = 0;
/* Module variables - need to be wrapped up into specific structures*/
/* Is the scene spinning round - just for showcase stuff */
bool spinScene = false;
/* Initial 3D world origins */
uint32_t mapX = 45, mapY = 80;
/* Have we made a selection by clicking the mouse - used for dragging etc */
bool selectAttempt = false;
/* Vectors that hold the player and camera directions and positions */
iView g_player, camera;
/* Temporary rotation vectors to store rotations for droids etc */
iVector imdRot, imdRot2;
/* How far away are we from the terrain */
uint32_t distance = START_DISTANCE;//(DISTANCE - (DISTANCE/6));
/* Are we outlining the terrain tile triangles */
uint32_t terrainOutline = false;
/* Stores the screen coordinates of the transformed terrain tiles */
//PIEVERTEX		tileScreenInfo[LAND_YGRD][LAND_XGRD];

SVMESH tileScreenInfo[LAND_YGRD][LAND_XGRD];

/* Stores the tilepointers for rendered tiles */
TILE_BUCKET tileIJ[LAND_YGRD][LAND_XGRD];
/* File size - used for any loads. Move to another specific file handling module? */
int32_t fileSize;
/* Stores the texture for a specific tile */
/* Points for flipping the texture around if the tile is flipped or rotated */
extern POINT sP1, sP2, sP3, sP4;
extern POINT *psP1;
extern POINT *psP2;
extern POINT *psP3;
extern POINT *psP4;
extern POINT *psPTemp;

/* Pointer to which tile the mouse is currently over */
MAPTILE *tile3dOver = nullptr;
/* Records the present X and Y values for the current mouse tile (in tiles */
int32_t mouseTileX, mouseTileY;
/* World coordinates that the mouse is over */
uint32_t tile3dX, tile3dY;
/* Offsets for the screen being shrunk/expanded - how far in, how far down */
uint32_t xOffset = CLIP_BORDER, yOffset = CLIP_BORDER;
/* Do we want the radar to be rendered */
bool radarOnScreen = false;
/* Are we highlighting a tile area - used for building placement */
bool tileHighlight = true;
/* Current cursur design */
uint32_t cursor3D = IDC_DEFAULT;
/* Temporary values for the terrain render - top left corner of grid to be rendered */
int32 playerXTile, playerZTile, rx, rz;
/* Is gouraud shading currently enabled? */
bool gouraudShading = true;
/* Have we located the mouse? */
bool mouseLocated = true;
/* Mouse x and y - saves reading them every time we want to use them */
extern int32_t mX, mY;
/* Index so we know how to find the tile BEHIND the one currently being processed for any view angle */
uint32_t stepIndex;
/* The box used for multiple selection - present screen coordinates */
bool done3dfxRadar = false;
uint32_t currentGameFrame;
uint32_t numTiles = 0;
int32_t tileZ = 8000;
uint32_t demoTextPage = 0;
bool updateVideoCard = false;
QUAD dragQuad;
//BOOL	bScreenClose = FALSE;
//UDWORD	screenCloseState = SC_INACTIVE;
//UDWORD	closingTimeStart;
int32_t skyShift;
uint32_t cameraHeight = 400;
//UDWORD	averageHeight;
// The maximum number of points for flattenImd
#define MAX_FLATTEN_POINTS 255
static iVector alteredPoints[MAX_FLATTEN_POINTS];
uint8_t glowValue = 192;
//number of tiles visible
uint32_t visibleXTiles;
uint32_t visibleYTiles;
uint32_t terrainMidX;
uint32_t terrainMidY;
uint32_t terrainMaxX;
uint32_t terrainMaxY;

uint32_t underwaterTile = WATER_TILE;
uint32_t rubbleTile = 67;//WATER_TILE;

uint32_t geoOffset;
static uint32_t numTilesAveraged;
static uint32_t averageCentreTerrainHeight;
static uint32_t effectsProcessed = 0;

static bool bReloadBars = true;
static bool bEnergyBars = true;
static bool bTinyBars = false;
static MAPTILE edgeTile;
// THIS HAS GOT TO BE UPDATED EACH TIME
static char disclaimer[] = "v e r s i o n g i v e n t o q a";
// THIS HAS GOT TO BE UPDATED EACH TIME

uint32_t lastTargetAssignation = 0;
uint32_t lastDestAssignation = 0;

bool bSensorTargetting = false;
bool bDestTargetting = false;

BASE_OBJECT *psSensorObj = nullptr;
uint32_t destTargetX, destTargetY;
uint32_t destTileX = 0, destTileY = 0;

#define TARGET_TO_SENSOR_TIME ((4 * (GAME_TICKS_PER_SEC)) / 5)
#define DEST_TARGET_TIME (GAME_TICKS_PER_SEC / 4)

//this is used to 'highlight' the tiles when selecting a location for a structure
#define FOUNDATION_TEXTURE 22
#define EFFECT_DELIVERY_POINT_TRANSPARENCY 128

char buildInfo[255];
uint32_t GetCameraDistance(void) { return distance; }

/* Colour strobe values for the strobing drag selection box */
uint32_t boxPulseColours[BOX_PULSE_SIZE] = {
  0xFFFFFFFFu, 0xFFEFEFEFu, 0xFFDEDEDEu, 0xFFCECECEu, 0xFFBEBEBEu,
  0xFFADADADu, 0xFF9D9D9Du, 0xFF8D8D8Du, 0xFF7C7C7Cu, 0xFF6C6C6Cu};
uint32_t lightLevel = 12;
uint32_t tCon, tIgn, tCal;

struct DEF_COLOURS
{
  uint32_t red, green, blue, yellow, purple, white, black, cyan;
};

DEF_COLOURS defaultColours;

int32_t pitch;

void displayMultiChat(void)
{
  uint32_t pixelLength = iV_GetTextWidth(sTextToSend);
  uint32_t pixelHeight = iV_GetTextLineSize();

  if (gameTime2 % 500 < 250)
    iV_BoxFill(RET_X + pixelLength + 3, 474 + E_H - pixelHeight / 4, RET_X + pixelLength + 10, 473 + E_H, 255);

  iV_TransBoxFill(RET_X + 1, 474 + E_H - pixelHeight, RET_X + 1 + pixelLength + 2, 473 + E_H);

  iV_DrawText(sTextToSend, RET_X + 3, 469 + E_H);
}

// Optimisation to stop it being calculated every frame
static int32_t gridCentreX, gridCentreZ, gridVarCalls;

int32_t getCentreX(void)
{
  gridVarCalls++;
  return gridCentreX;
}

int32_t getCentreZ(void) { return gridCentreZ; }

/* Render the 3D world */
void draw3DScene(void)
{
  /* Set the droids on-screen display coordinates for selection later */
  mX = mouseX();
  mY = mouseY();

  // the world centre - used for decaying lighting etc
  gridCentreX = g_player.p.x + ((visibleXTiles / 2) << TILE_SHIFT);
  gridCentreZ = g_player.p.z + ((visibleYTiles / 2) << TILE_SHIFT);

  /* What frame number are we on? */
  currentGameFrame = frameGetFrameNumber();

  /* Lock the surface */
  Renderer::BeginFrame();//only begins scene if it wasn't already begun

  /* Build the drag quad */
  if (dragBox3D.status == DRAG_RELEASED)
  {
    dragQuad.coords[0].x = dragBox3D.x1;// TOP LEFT
    dragQuad.coords[0].y = dragBox3D.y1;

    dragQuad.coords[1].x = dragBox3D.x2;// TOP RIGHT
    dragQuad.coords[1].y = dragBox3D.y1;

    dragQuad.coords[2].x = dragBox3D.x2;// BOTTOM RIGHT
    dragQuad.coords[2].y = dragBox3D.y2;

    dragQuad.coords[3].x = dragBox3D.x1;// BOTTOM LEFT
    dragQuad.coords[3].y = dragBox3D.y2;
  }

  displayTerrain();
  updateLightLevels();
  drawDroidSelections();
  /* Show the selected delivery point */
  //	drawDeliveryPointSelection(0);

  drawStructureSelections();
  //	drawBuildingLines();

  bool bPlayerHasHQ = radarCheckForHQ(selectedPlayer);

  //#ifdef _WIN32
  //	if(radarOnScreen && (bPlayerHasHQ || (bMultiPlayer && (game.type == DMATCH)) ))
  //#else
  if (radarOnScreen && bPlayerHasHQ)
  //#endif
  {
    Renderer::SetDepthMode(DepthMode::AlwaysWrite);
    Renderer::SetFogEnabled(false);
    drawRadar();
    if (doWeDrawRadarBlips())
    {
#ifndef RADAR_ROT
      drawRadarBlips();
#endif
    }
    Renderer::SetDepthMode(DepthMode::TestAndWrite);
    Renderer::SetFogEnabled(true);
  }

  if (!bRender3DOnly)
  {

    /* Ensure that any text messages are displayed at bottom of screen */
    Renderer::SetFogEnabled(false);
    displayConsoleMessages();
  }
  //	scoreDataToScreen();
  Renderer::SetDepthMode(DepthMode::Disabled);
  Renderer::SetFogEnabled(false);
  iV_SetTextColour(-1);

  //----------------------------------------------------------
  //----------------------------------------------------------
  //----------------------------------------------------------
  /* Dont remove this folks!!!! */
  if (!bAllowOtherKeyPresses)
    displayMultiChat();
  else if (!gamePaused())
  {
    iV_DrawText("Developed by Pumpkin Studios", RET_X + 3, 467 + E_H);
    iV_DrawText("Published by EIDOS Interactive", pie_GetVideoBufferWidth() - 196, 467 + E_H);
  }

  if (getDebugMappingStatus() && !gamePaused())
    iV_DrawText("_DEBUG ", RET_X + 134, 440 + E_H);
  else
  {
#ifdef _DEBUG
    if (!gamePaused())
    {
      iV_DrawText(getLevelName(), RET_X + 134, 420 + E_H);
      getAsciiTime(buildInfo, gameTime);
      iV_DrawText(buildInfo, RET_X + 134, 434 + E_H);
    }
#endif
  }

  while (g_player.r.y > DEG(360))
    g_player.r.y -= DEG(360);

  /* If we don't have an active camera track, then track terrain height! */
  if (!getWarCamStatus())
    /*	player.p.y = averageCentreTerrainHeight; */
    /* Move the autonomous camera if necessary */
    trackHeight(2 * averageCentreTerrainHeight);
  else
    processWarCam();

  processSensorTarget();
  processDestinationTarget();

  testEffect();

  if (bSensorDisplay)
    showDroidSensorRanges();
}

/* Draws the 3D textured terrain */
void displayTerrain(void)

{
  tileZ = 8000;

  camera.p.z = distance;
  camera.p.y = 0;
  camera.p.x = 0;

  /* SetUpClipping window - to below the backdrop */
  pie_Set2DClip(xOffset, yOffset, rendSurface.width - xOffset, rendSurface.height - yOffset);

  /* Set 3D world origins */
  Renderer::SetGeometricOffset(iV_SCREEN_WIDTH >> 1, geoOffset);

  /* We haven't yet located which tile mouse is over */
  mouseLocated = false;

  numTiles = 0;

  /* Setup tiles */
  preprocessTiles();

  /* Now, draw the terrain */
  drawTiles(&camera, &g_player);

  /* Show the drag Box if necessary */
  drawDragBox();

  /* Have we released the drag box? */
  if (dragBox3D.status == DRAG_RELEASED)
    dragBox3D.status = DRAG_INACTIVE;
}

// Parameter is the vector to store the camera position
void CalcBSPCameraPos(iVector *NewBSPCamera)
{
  OBJPOS Camera;

  /* The 128's should really be TILE_UNITS - sort this out later ! */
  Camera.x = g_player.p.x + terrainMidX * 128;
  Camera.y = g_player.p.y;
  Camera.z = g_player.p.z + terrainMidY * 128;

  Camera.pitch = static_cast<int16_t>(g_player.r.x);
  Camera.yaw = static_cast<int16_t>(g_player.r.y);

  GetRealCameraPos(&Camera, GetCameraDistance(), NewBSPCamera);
}

bool doWeDrawRadarBlips(void) { return bDrawBlips; }

bool doWeDrawProximitys(void) { return bDrawProximitys; }

void setBlipDraw(bool val) { bDrawBlips = val; }

void setProximityDraw(bool val) { bDrawProximitys = val; }

// (DX12) The terrain modelview matrix captured this frame for the GPU world
// path; drawTerrainTile submits tile geometry against it.
static XMFLOAT4X4 g_terrainModelView;

void drawTiles(iView *camera, iView *player)
{
  int32_t i, j;
  iVector tileXYZ;
  iVector BSPCamera;
  uint32_t specular;
  bool IsWaterTile = 0;
  bool PushedDown;
  uint8_t TileIllum;
  uint16_t TextNum;
  uint32_t shiftVal;
  uint32_t altVal;

  /* Reset the bucket system for this frame */
  bucketSetupList();

  // Animate the water texture, just cycles the V coordinate through half the tiles height.

  if (!gamePaused())
  {
    FRACT fraction = MAKEFRACT(frameTime2) / GAME_TICKS_PER_SEC;
    waterRealValue += fraction * WAVE_SPEED;
    vOffset = static_cast<int16_t>(MAKEINT(waterRealValue));
    if (vOffset >= 64 / 2)
    {
      vOffset = 0;
      waterRealValue = static_cast<FRACT>(0);
    }
  }
  /* Is the scene spinning? - showcase demo stuff */
  if (spinScene)
    player->r.y += DEG(3);

  /* ---------------------------------------------------------------- */
  /* Do boundary and extent checking                                  */
  /* ---------------------------------------------------------------- */
  /* Get the mid point of the grid */
  terrainMidX = visibleXTiles >> 1;
  terrainMidY = visibleYTiles >> 1;

  CalcBSPCameraPos(&BSPCamera);
  SetBSPCameraPos(BSPCamera.x, BSPCamera.y, BSPCamera.z);

  /* Find our position in tile coordinates */
  playerXTile = player->p.x >> TILE_SHIFT;
  playerZTile = player->p.z >> TILE_SHIFT;

  /* Get the x,z translation components */
  rx = player->p.x & TILE_UNITS - 1;
  rz = player->p.z & TILE_UNITS - 1;

  /* ---------------------------------------------------------------- */
  /* Set up the geometry                                              */
  /* ---------------------------------------------------------------- */

  /* ---------------------------------------------------------------- */
  /* Push identity matrix onto stack */
  Transform::Push();
  // Now, scale the world according to what resolution we're running in
  scaleMatrix(pie_GetResScalingFactor());
  // Now, scale the world according to what resolution we're running in
  /* Set the camera position */
  Transform::SetTranslation(camera->p.x, camera->p.y, camera->p.z);
  /* Rotate for the player */
  Transform::RotateZ(player->r.z);
  Transform::RotateX(player->r.x);
  Transform::RotateY(player->r.y);
  /* Translate */
  Transform::Translate(-rx, -player->p.y, rz);

  // (DX12) Capture the terrain modelview and projection for the GPU world
  // path. The vertex shader applies the same focal-length / screen-centre
  // projection the CPU pie_RotProj does below.
  if (Renderer::GetRenderMode() == Renderer::RenderMode::DX12)
  {
    g_terrainModelView = Transform::GetMatrixF();
    // DX9 depth: sz = eyeZ/4, then sz * INV_MAX_Z (1/32000) -> ndc.z.
    const float depthScale = 1.0f / 128000.0f;
    DX12DrawLayer::SetWorldProjection(static_cast<float>(1 << rendSurface.xpshift),
                                      static_cast<float>(1 << rendSurface.ypshift),
                                      static_cast<float>(rendSurface.xcentre),
                                      static_cast<float>(rendSurface.ycentre),
                                      depthScale);
  }

  /* ---------------------------------------------------------------- */
  /* Rotate and project all the tiles within the grid                 */
  /* ---------------------------------------------------------------- */
  /*	We track the height here - so make sure we get the average heights
    of the tiles in the grid
  */
  averageCentreTerrainHeight = 0;
  numTilesAveraged = 0;
  for (i = 0; i < static_cast<int32_t>(visibleYTiles) + 1; i++)
  {
    /* Go through the x's */
    for (j = 0; j < static_cast<int32_t>(visibleXTiles) + 1; j++)
    {
      tileScreenInfo[i][j].bWater = false;
      if (playerXTile + j<0 || playerZTile + i<0 || playerXTile + j> static_cast<int32_t>(mapWidth - 1) || playerZTile +
                          i> static_cast<int32_t>(mapHeight - 1))
      {
        uint32_t edgeX = playerXTile + j;
        uint32_t edgeY = playerZTile + i;
        if (playerXTile + j < 0)
          edgeX = 0;
        else if (playerXTile + j > static_cast<int32_t>(mapWidth - 1))
          edgeX = mapWidth - 1;
        if (playerZTile + i < 0)
          edgeY = 0;
        else if (playerZTile + i > static_cast<int32_t>(mapHeight - 1))
          edgeY = mapHeight - 1;

        tileXYZ.x = (j - terrainMidX) << TILE_SHIFT;
        tileXYZ.y = 0;//map_TileHeight(edgeX,edgeY);
        tileXYZ.z = (terrainMidY - i) << TILE_SHIFT;
        tileScreenInfo[i][j].mx = tileXYZ.x;
        tileScreenInfo[i][j].my = tileXYZ.y;
        tileScreenInfo[i][j].mz = tileXYZ.z;
        tileScreenInfo[i][j].wmx = tileXYZ.x;
        tileScreenInfo[i][j].wmy = tileXYZ.y;
        tileScreenInfo[i][j].wmz = tileXYZ.z;
        tileScreenInfo[i][j].sz = pie_RotProj(&tileXYZ, (iPoint *) &tileScreenInfo[i][j].sx);

        if (pie_GetFogEnabled())
        {
          tileScreenInfo[i][j].light.argb = 0xff030303;
          // Edge tiles fade fully to the fog colour. Hardware fog reads
          // specular alpha as "amount of vertex visible" (0 = full fog), so
          // mask the high byte to 0 explicitly even if the stored fog colour
          // already has alpha=0.
          tileScreenInfo[i][j].specular.argb = pie_GetFogColour() & 0x00FFFFFF;
        }
        else
        {
          tileScreenInfo[i][j].light.argb = lightDoFogAndIllumination(mapTile(edgeX, edgeY)->illumination, rx - tileXYZ.x,
                                                                      rz - ((i - terrainMidY) << TILE_SHIFT), &specular);
        }

        if (playerXTile + j<-1 || playerZTile + i<-1 || playerXTile + j> static_cast<int32_t>(mapWidth - 1) || playerZTile + i> static_cast<int32_t>(mapHeight - 1))
          tileScreenInfo[i][j].drawInfo = false;
        else
          tileScreenInfo[i][j].drawInfo = true;
      }
      else
      {
        tileScreenInfo[i][j].drawInfo = true;

        MAPTILE *psTile = mapTile(playerXTile + j, playerZTile + i);
        /* Get a pointer to the tile at this location */
        tileXYZ.x = (j - terrainMidX) << TILE_SHIFT;
        if (TERRAIN_TYPE(psTile) == TER_WATER)
          tileScreenInfo[i][j].bWater = true;

        tileXYZ.y = map_TileHeight(playerXTile + j, playerZTile + i);
        tileXYZ.z = (terrainMidY - i) << TILE_SHIFT;

        /* Is it in the centre and therefore worth averaging height over? */
        if (i > MIN_TILE_Y && i<MAX_TILE_Y && j> MIN_TILE_X && j < MAX_TILE_X)
        {
          averageCentreTerrainHeight += tileXYZ.y;
          numTilesAveraged++;
        }
        uint32_t realX = playerXTile + j;
        uint32_t realY = playerZTile + i;
        bool bEdgeTile = false;
        if (realX <= 1 || realY <= 1 || realX >= mapWidth - 2 || realY >= mapHeight - 2)
          bEdgeTile = true;

        if (getRevealStatus())
          if (godMode)
            TileIllum = psTile->illumination;
          else
            TileIllum = psTile->level == UINT8_MAX ? 1 : psTile->level;//avGetTileLevel(realX,realY);
        else
          TileIllum = psTile->illumination;

        if (bDisplaySensorRange)
          TileIllum = psTile->inRange;

#ifdef ENABLE_WATER
        TextNum = static_cast<uint16_t>(psTile->texture & TILE_NUMMASK);
        IsWaterTile = TERRAIN_TYPE(psTile) == TER_WATER;
        // If it's the main water tile then..
        PushedDown = false;
        if (TextNum == WaterTileID && !bEdgeTile)
        {
          // Push the terrain down for the river bed.
          PushedDown = true;
          shiftVal = WATER_DEPTH + 3 * environGetData(playerXTile + j, playerZTile + i) / 2;
          altVal = 0;//environGetValue(playerXTile+j,playerZTile+i);
          tileXYZ.y -= shiftVal + altVal;
          // And darken it.
          TileIllum = static_cast<uint8_t>(TileIllum * 3 / 4);
        }
#endif
        tileScreenInfo[i][j].mx = tileXYZ.x;
        tileScreenInfo[i][j].my = tileXYZ.y;
        tileScreenInfo[i][j].mz = tileXYZ.z;
        tileScreenInfo[i][j].sz = pie_RotProj(&tileXYZ, (iPoint *) &tileScreenInfo[i][j].sx);

        tileScreenInfo[i][j].light.argb = lightDoFogAndIllumination(TileIllum, rx - tileXYZ.x,
                                                                    rz - ((i - terrainMidY) << TILE_SHIFT), &specular);

        tileScreenInfo[i][j].specular.argb = specular;

        // If it's any water tile..
        if (IsWaterTile)
        {
          // If it's the main water tile then bring it back up because it was pushed down
          // for the river bed calc.
          if (PushedDown)//TextNum == WaterTileID) {
            tileXYZ.y += shiftVal + 2 * altVal;

          // Transform it into the wx,wy mesh members.
          tileScreenInfo[i][j].wmx = tileXYZ.x;
          tileScreenInfo[i][j].wmy = tileXYZ.y;
          tileScreenInfo[i][j].wmz = tileXYZ.z;
          tileScreenInfo[i][j].wz = pie_RotProj(&tileXYZ, (iPoint *) &tileScreenInfo[i][j].wx);
          tileScreenInfo[i][j].wlight.argb = lightDoFogAndIllumination(TileIllum, rx - tileXYZ.x,// cos altval can go to 20
                                                                       rz - ((i - terrainMidY) << TILE_SHIFT), &specular);
        }
        else
        {
          // If it was'nt a water tile then need to ensure wx,wy are valid because
          // a water tile might be sharing verticies with it.
          tileScreenInfo[i][j].wx = tileScreenInfo[i][j].sx;
          tileScreenInfo[i][j].wy = tileScreenInfo[i][j].sy;
          tileScreenInfo[i][j].wz = tileScreenInfo[i][j].sz;
          tileScreenInfo[i][j].wmx = tileScreenInfo[i][j].mx;
          tileScreenInfo[i][j].wmy = tileScreenInfo[i][j].my;
          tileScreenInfo[i][j].wmz = tileScreenInfo[i][j].mz;
        }
      }
    }
  }

  /* Work out the average height */
  if (numTilesAveraged)// might not be if off map
    averageCentreTerrainHeight /= numTilesAveraged;
  else
    averageCentreTerrainHeight = 128 * ELEVATION_SCALE;
  /* This is done here as effects can light the terrain - pause mode problems though */
  processEffects();
  atmosUpdateSystem();

  if (getRevealStatus())
    avUpdateTiles();

  /* ---------------------------------------------------------------- */
  /* Draw all the tiles or add them to bucket sort                     */
  /* ---------------------------------------------------------------- */
  uint32_t tilesRejected = 0;
  for (i = 0; i < static_cast<int32_t>(visibleYTiles); i++)
  {
    for (j = 0; j < static_cast<int32_t>(visibleXTiles); j++)
    {
      if (tileScreenInfo[i][j].drawInfo == true)
      {
        tileIJ[i][j].i = i;
        tileIJ[i][j].j = j;
        //get distance of furthest corner
        int32_t zMax = pie_MAX(tileScreenInfo[i][j].sz, tileScreenInfo[i + 1][j].sz);
        zMax = pie_MAX(zMax, tileScreenInfo[i + 1][j + 1].sz);
        zMax = pie_MAX(zMax, tileScreenInfo[i][j + 1].sz);
        tileIJ[i][j].depth = zMax;
        if (static_cast<uint32_t>(i) > mapHeight || static_cast<uint32_t>(j) > mapWidth)
          Fatal("Weirdy tile coords");

        bucketAddTypeToList(RENDER_TILE, &tileIJ[i][j]);
        bucketAddTypeToList(RENDER_WATERTILE, &tileIJ[i][j]);
      }
      else
        tilesRejected++;
    }
  }

  targetOpenList((BASE_OBJECT *) driveGetDriven());

  /* ---------------------------------------------------------------- */
  /* Now display all the static objects                               */
  /* ---------------------------------------------------------------- */
  displayStaticObjects(); 
  displayFeatures();      
  displayDynamicObjects();
  if (doWeDrawProximitys())
    displayProximityMsgs();
  displayDelivPoints();    
  display3DProjectiles();  

  drawEffects();
  atmosDrawParticles();
  bucketRenderCurrentList();

  targetCloseList();

  if (driveModeActive())
  {
    // If were in driving mode then mark the current target.
    BASE_OBJECT *psObj = targetGetCurrent();
    if (psObj != nullptr)
      targetMarkCurrent();
  }
  if (!gamePaused())
    doConstructionLines();

  // (DX12) Replay the deferred translucent / additive world geometry now that
  // every opaque world draw of the frame is complete.
  if (Renderer::GetRenderMode() == Renderer::RenderMode::DX12)
    DX12DrawLayer::FlushWorldTransparent();

  /* Clear the matrix stack */
  iV_MatrixEnd();
  locateMouse();
}

bool init3DView(void)
{
  // the world centre - used for decaying lighting etc
  gridCentreX = g_player.p.x + ((visibleXTiles / 2) << TILE_SHIFT);
  gridCentreZ = g_player.p.z + ((visibleYTiles / 2) << TILE_SHIFT);

  pie_SetGammaValue(gamma);

  edgeTile.texture = 0;

  bEnergyBars = true;

  /* Base Level */
  geoOffset = 192;

  //set up how many tiles to draw
  visibleXTiles = VISIBLE_XTILES;
  visibleYTiles = VISIBLE_YTILES;

  /* There are no drag boxes */
  dragBox3D.status = DRAG_INACTIVE;

  /* Arbitrary choice - from direct read! */
  theSun.x = 0;
  theSun.y = -3441;
  theSun.z = 2619;

  /* Make sure and change these to comply with map.c */
  imdRot.x = -35;
  /* Maximum map size */
  terrainMaxX = 128;
  terrainMaxY = 128;

  /* Get all the init stuff out of here? */
  initWarCam();

  /* Init the game messaging system */
  initConsoleMessages();

  atmosInitSystem();

  /* Set up the sine table for the bullets */
  initBulletTable();

  getDefaultColours();

  /* No initial rotations */
  imdRot2.x = 0;
  imdRot.y = 0;
  imdRot2.z = 0;

  bRender3DOnly = false;

  targetInitialize();

  /* Set up the fog tbale for the 3dfx */
  return true;
}

// set the view position from save game
void disp3d_setView(iView *newView) { memcpy(&g_player, newView, sizeof(iView)); }

// get the view position for save game
void disp3d_getView(iView *newView) { memcpy(newView, &g_player, sizeof(iView)); }

/* John's routine - deals with flipping around the vertex ordering for source textures
   when flips and rotations are being done */
void flipsAndRots(int texture)
{
  /* Store the source rect as four points */
  sP1.x = 1;
  sP1.y = 1;
  sP2.x = 63;
  sP2.y = 1;
  sP3.x = 63;
  sP3.y = 63;
  sP4.x = 1;
  sP4.y = 63;

  /* Store pointers to the points */
  psP1 = &sP1;
  psP2 = &sP2;
  psP3 = &sP3;
  psP4 = &sP4;

  if (texture & TILE_XFLIP)
  {
    psPTemp = psP1;
    psP1 = psP2;
    psP2 = psPTemp;
    psPTemp = psP3;
    psP3 = psP4;
    psP4 = psPTemp;
  }
  if (texture & TILE_YFLIP)
  {
    psPTemp = psP1;
    psP1 = psP4;
    psP4 = psPTemp;
    psPTemp = psP2;
    psP2 = psP3;
    psP3 = psPTemp;
  }

  switch ((texture & TILE_ROTMASK) >> TILE_ROTSHIFT)
  {
    case 1:
      psPTemp = psP1;
      psP1 = psP4;
      psP4 = psP3;
      psP3 = psP2;
      psP2 = psPTemp;
      break;
    case 2:
      psPTemp = psP1;
      psP1 = psP3;
      psP3 = psPTemp;
      psPTemp = psP4;
      psP4 = psP2;
      psP2 = psPTemp;
      break;
    case 3:
      psPTemp = psP1;
      psP1 = psP2;
      psP2 = psP3;
      psP3 = psP4;
      psP4 = psPTemp;
      break;
  }
}

/* Establishes whether it's worth trying to render a droid - is it actually on the grid? */
bool clipDroid(DROID *psDroid)
{
  if (psDroid->x >= static_cast<uint32_t>(g_player.p.x) && psDroid->x < static_cast<uint32_t>(g_player.p.x) + visibleXTiles * TILE_UNITS
                                                                                                                               && psDroid->y >=
      static_cast<uint32_t>(g_player.p.z) && psDroid->y < static_cast<uint32_t>(g_player.p.z) + visibleYTiles *
                                                                                                 TILE_UNITS)
    return true;
  return false;
}

/* Clips anything - not necessarily a droid */
bool clipXY(int32_t x, int32_t y)
{
  if (x > g_player.p.x && x<static_cast<int32_t>(g_player.p.x + visibleXTiles * TILE_UNITS) && y> g_player.p.z && y < static_cast<
                                                                                                                            int32_t>(g_player.p.z + visibleYTiles * TILE_UNITS))
    return true;
  return false;
}

/*	Get the onscreen corrdinates of a Object Position so we can draw a 'button' in 
the Intelligence screen.  VERY similar to above function*/
void calcFlagPosScreenCoords(int32_t *pX, int32_t *pY, int32_t *pR)
{
  int32_t centY, centZ;
  int32_t cX, cY;

  /* Ensure correct context */
  pie_SETUP_ROTATE_PROJECT;

  /* Get it's absolute dimensions */
  int32_t centX = centY = centZ = 0;
  /* How big a box do we want - will ultimately be calculated using xmax, ymax, zmax etc */
  uint32_t radius = 22;

  /* Pop matrices and get the screen coordinates for last point*/
  pie_ROTATE_PROJECT(centX, centY, centZ, cX, cY);

  /*store the coords*/
  *pX = cX;
  *pY = cY;
  *pR = radius;
}

/* Renders the bullets and their effects in 3D */
void display3DProjectiles(void)
{
  PROJ_OBJECT *psObj = proj_GetFirst();

  while (psObj != nullptr)
  {
    switch (psObj->state)
    {
      case PROJ_INFLIGHT:
        if (gfxVisible(psObj))
        {
          if (gameTime != psObj->born)
          {
            renderProjectile(psObj);
          }
        }
        break;

      case PROJ_IMPACT:
        break;

      case PROJ_POSTIMPACT:
        break;

      default:
        break;
    } /* end switch */
    psObj = proj_GetNext();
  }
} /* end of function display3DProjectiles */

void renderProjectile(PROJ_OBJECT *psCurr)
{
  iVector dv;
  uint32_t specular;

  WEAPON_STATS *psStats = psCurr->psWStats;
  /* Reject flame or command since they have interim drawn fx */
  if (psStats->weaponSubClass == WSC_FLAME || psStats->weaponSubClass == WSC_COMMAND ||// || psStats->weaponSubClass == WSC_ENERGY)
                                                                             psStats->weaponSubClass == WSC_ELECTRONIC || psStats->weaponSubClass == WSC_EMP ||(bMultiPlayer && psStats->weaponSubClass == WSC_LAS_SAT))
    //		|| psStats->weaponSubClass == WSC_ROCKET)
    /* We don't do projectiles from these guys, cos there's an effect instead */
    return;

  //the weapon stats holds the reference to which graphic to use
  /*Need to draw the graphic depending on what the projectile is doing - hitting target, 
  missing target, in flight etc - JUST DO IN FLIGHT FOR NOW! */
  iIMDShape *pIMD = psStats->pInFlightGraphic;

  if (clipXY(psCurr->x, psCurr->y))
  {
    /* Get bullet's x coord */
    dv.x = psCurr->x - g_player.p.x - terrainMidX * TILE_UNITS;

    /* Get it's y coord (z coord in the 3d world */
    dv.z = terrainMidY * TILE_UNITS - (psCurr->y - g_player.p.z);

    /* What's the present height of the bullet? */
    dv.y = psCurr->z;
    /* Set up the matrix */
    iV_MatrixBegin();

    /* Translate to the correct position */
    iV_TRANSLATE(dv.x, dv.y, dv.z);
    /* Get the x,z translation components */
    rx = g_player.p.x & TILE_UNITS - 1;
    rz = g_player.p.z & TILE_UNITS - 1;

    /* Translate */
    iV_TRANSLATE(rx, 0, -rz);

    /* Rotate it to the direction it's facing */
    imdRot2.y = DEG(psCurr->direction);
    iV_MatrixRotateY(-imdRot2.y);

    /* pitch it */
    imdRot2.x = DEG(psCurr->pitch);
    iV_MatrixRotateX(imdRot2.x);

    /* Spin the bullet around - remove later */
    //		centreX = ( player.p.x + ((visibleXTiles/2)<<TILE_SHIFT) );
    //		centreZ = ( player.p.z + ((visibleYTiles/2)<<TILE_SHIFT) );

    uint32_t brightness = lightDoFogAndIllumination(pie_MAX_BRIGHT_LEVEL, getCentreX() - psCurr->x, getCentreZ() - psCurr->y,
                                                  &specular);
    if (psStats->weaponSubClass == WSC_ROCKET || psStats->weaponSubClass == WSC_MISSILE || psStats->weaponSubClass == WSC_SLOWROCKET || psStats->weaponSubClass == WSC_SLOWMISSILE)
      pie_Draw3DShape(pIMD, 0, 0, brightness, 0, pie_ADDITIVE, 164);

    //			pie_Draw3DShape(pIMD, 0, 0, brightness, specular, pie_NO_BILINEAR, 0);
    else
      pie_Draw3DShape(pIMD, 0, 0, brightness, specular, pie_NO_BILINEAR, 0);

    iV_MatrixEnd();
  }
  /* Flush matrices */
}

void renderAnimComponent(COMPONENT_OBJECT *psObj)
{
  iVector dv;
  int32_t iPlayer;
  auto psParentObj = static_cast<BASE_OBJECT *>(psObj->psParent);
  uint32_t brightness, specular;

  /* only draw visible bits */
  if (psParentObj->type == OBJ_DROID && !godMode)
  {
    if (((DROID *) psParentObj)->visible[selectedPlayer] != UINT8_MAX)
      return;
  }

  int32_t posX = psParentObj->x + psObj->position.x;
  int32_t posY = psParentObj->y + psObj->position.y;
  int32_t posZ = psParentObj->z + psObj->position.z;

  /* render */
  if (clipXY(posX, posY))
  {
    psParentObj->sDisplay.frameNumber = currentGameFrame;
    /* Push the indentity matrix */
    iV_MatrixBegin();

    /* get parent object translation */
    dv.x = psParentObj->x - g_player.p.x - terrainMidX * TILE_UNITS;
    dv.z = terrainMidY * TILE_UNITS - (psParentObj->y - g_player.p.z);
    dv.y = psParentObj->z;

    /* parent object translation */
    iV_TRANSLATE(dv.x, dv.y, dv.z);

    /* Get the x,z translation components */
    rx = g_player.p.x & TILE_UNITS - 1;
    rz = g_player.p.z & TILE_UNITS - 1;

    /* Translate */
    iV_TRANSLATE(rx, 0, -rz);

    /* parent object rotations */
    imdRot2.y = DEG(psParentObj->direction);
    iV_MatrixRotateY(-imdRot2.y);
    imdRot2.x = DEG(psParentObj->pitch);
    iV_MatrixRotateX(imdRot2.x);

    /* object (animation) translations - ivis z and y flipped */
    iV_TRANSLATE(psObj->position.x, psObj->position.z, psObj->position.y);

    /* object (animation) rotations */
    iV_MatrixRotateY(-psObj->orientation.z);
    iV_MatrixRotateZ(-psObj->orientation.y);
    iV_MatrixRotateX(-psObj->orientation.x);

    /* Set frame numbers - look into this later?? FIXME!!!!!!!! */
    if (psParentObj->type == OBJ_DROID)
    {
      auto psDroid = (DROID *) psParentObj;
      if (psDroid->droidType == DROID_PERSON)
      {
        iPlayer = psParentObj->player - 6;
        scaleMatrix(75);
      }
      else
        iPlayer = getPlayerColour(psParentObj->player);

      /* Get the onscreen coordinates so we can draw a bounding box */
      calcScreenCoords(psDroid);
      targetAdd((BASE_OBJECT *) psDroid);
    }
    else
      iPlayer = getPlayerColour(psParentObj->player);

    //brightness and fog calculation
    if (psParentObj->type == OBJ_STRUCTURE)
    {
      auto psStructure = (STRUCTURE *) psParentObj;
      brightness = 200 - (100 - PERCENT(psStructure->body,
                                        //		psStructure->baseBodyPoints ));
                                        structureBody(psStructure)));
      {
        int32_t sX, sY;
        pie_SETUP_ROTATE_PROJECT;
        pie_ROTATE_PROJECT(0, 0, 0, sX, sY);
        psStructure->sDisplay.screenX = sX;
        psStructure->sDisplay.screenY = sY;
      }
      targetAdd((BASE_OBJECT *) psStructure);
    }
    else
      brightness = pie_MAX_BRIGHT_LEVEL;

    if (getRevealStatus() && !godMode)
      brightness = avGetObjLightLevel(psParentObj, brightness);
    brightness = lightDoFogAndIllumination(brightness, getCentreX() - posX, getCentreZ() - posY, &specular);

    pie_Draw3DShape(psObj->psShape, 0, iPlayer, brightness, specular, pie_NO_BILINEAR, 0);

    /* clear stack */
    iV_MatrixEnd();
  }
}

/*	Renders ONE terrain tile and any droids, structures, features that are on it. Sorts the objects though, so's there
	only drawn once and drawn at the appropriate time so tles aren't drawn over them */
void drawTexturedTile(uint32_t i, uint32_t j)
{

  iVertex p[4];

  MAPTILE *psTile;
  uint32_t topL, botL, topR, botR;
  iPoint offset;

  bool bEdgeTile = false;
  /* Get the actual tile to render */
  uint32_t realX = playerXTile + j;
  uint32_t realY = playerZTile + i;

  /* Get a pointer to the tile we're going to render */
  if (realX<0 || realY<0 || realX> mapWidth - 2 || realY> mapHeight - 2)
  {
    psTile = &edgeTile;
    bEdgeTile = true;
    CLEAR_TILE_HIGHLIGHT(psTile);
  }
  else
    psTile = mapTile(realX, realY);

  if (!TILE_DRAW(psTile))
    /* Bomb out if we're not supposed to draw this tile! */
    return;

  // tiles are always visible for now - john.
  //	if ( TEST_TILE_VISIBLE(selectedPlayer, psTile) || godMode)
  {
    bool tileOutlined = false;
    uint32_t tileNumber;
    numTiles++;

    if (bEdgeTile)
      topL = botL = botR = topR = 0;
    else
    {
      topL = tileScreenInfo[i + 0][j + 0].light.argb;
      botL = tileScreenInfo[i + 1][j + 0].light.argb;
      botR = tileScreenInfo[i + 1][j + 1].light.argb;
      topR = tileScreenInfo[i + 0][j + 1].light.argb;
    }
    /* get the appropriate tile texture */
    if (TILE_HIGHLIGHT(psTile))
    {
      CLEAR_TILE_HIGHLIGHT(psTile);
      //tileNumber = psTile->texture;
      tileNumber = FOUNDATION_TEXTURE;
      tileOutlined = true;
    }
    else
      tileNumber = psTile->texture;

    pie_SetTexturePage(tileTexInfo[tileNumber & TILE_NUMMASK].texPage);

    /* Check for flipped and rotated tiles */
    flipsAndRots(tileNumber & ~TILE_NUMMASK);

    if (TRI_FLIPPED(psTile))
    {
      /* Get the screen coordinates to render into for the texturer */
      p[0].x = tileScreenInfo[i + 0][j + 0].sx;
      p[0].y = tileScreenInfo[i + 0][j + 0].sy;
      p[0].z = tileScreenInfo[i + 0][j + 0].sz;
      p[1].x = tileScreenInfo[i + 0][j + 1].sx;
      p[1].y = tileScreenInfo[i + 0][j + 1].sy;
      p[1].z = tileScreenInfo[i + 0][j + 1].sz;
      p[2].x = tileScreenInfo[i + 1][j + 0].sx;
      p[2].y = tileScreenInfo[i + 1][j + 0].sy;
      p[2].z = tileScreenInfo[i + 1][j + 0].sz;

      /* Get the U,V values for the indexing into the texture */
      p[0].u = psP1->x;
      p[0].v = psP1->y;
      p[1].u = psP2->x;
      p[1].v = psP2->y;
      p[2].u = psP4->x;
      p[2].v = psP4->y;

      /* Get the intensity values	for shading */
      p[0].g = static_cast<uint8_t>(topL);
      p[1].g = static_cast<uint8_t>(topR);
      p[2].g = static_cast<uint8_t>(botL);
    }
    else
    {
      /* Get the screen coordinates to render into for the texturer */
      p[0].x = tileScreenInfo[i + 0][j + 0].sx;
      p[0].y = tileScreenInfo[i + 0][j + 0].sy;
      p[0].z = tileScreenInfo[i + 0][j + 0].sz;
      p[1].x = tileScreenInfo[i + 0][j + 1].sx;
      p[1].y = tileScreenInfo[i + 0][j + 1].sy;
      p[1].z = tileScreenInfo[i + 0][j + 1].sz;
      p[2].x = tileScreenInfo[i + 1][j + 1].sx;
      p[2].y = tileScreenInfo[i + 1][j + 1].sy;
      p[2].z = tileScreenInfo[i + 1][j + 1].sz;

      /* Get the U,V values for the indexing into the texture */
      p[0].u = psP1->x;
      p[0].v = psP1->y;
      p[1].u = psP2->x;
      p[1].v = psP2->y;
      p[2].u = psP3->x;
      p[2].v = psP3->y;

      /* Get the intensity values	for shading */
      p[0].g = static_cast<uint8_t>(topL);
      p[1].g = static_cast<uint8_t>(topR);
      p[2].g = static_cast<uint8_t>(botR);
    }

    uint32_t renderFlag = 0;

    pie_DrawTriangle(p, renderFlag, &offset);

    if (TRI_FLIPPED(psTile))
    {
      /* Set up the texel coordinates */
      p[0].x = tileScreenInfo[i + 0][j + 1].sx;
      p[0].y = tileScreenInfo[i + 0][j + 1].sy;
      p[0].z = tileScreenInfo[i + 0][j + 1].sz;
      p[1].x = tileScreenInfo[i + 1][j + 1].sx;
      p[1].y = tileScreenInfo[i + 1][j + 1].sy;
      p[1].z = tileScreenInfo[i + 1][j + 1].sz;
      p[2].x = tileScreenInfo[i + 1][j + 0].sx;
      p[2].y = tileScreenInfo[i + 1][j + 0].sy;
      p[2].z = tileScreenInfo[i + 1][j + 0].sz;

      /* Set up U,V */
      p[0].u = psP2->x;
      p[0].v = psP2->y;
      p[1].u = psP3->x;
      p[1].v = psP3->y;
      p[2].u = psP4->x;
      p[2].v = psP4->y;

      /* Set up shading vars */
      p[0].g = static_cast<uint8_t>(topR);
      p[1].g = static_cast<uint8_t>(botR);
      p[2].g = static_cast<uint8_t>(botL);
    }
    else
    {
      /* Set up the texel coordinates */
      p[0].x = tileScreenInfo[i + 0][j + 0].sx;
      p[0].y = tileScreenInfo[i + 0][j + 0].sy;
      p[0].z = tileScreenInfo[i + 0][j + 0].sz;
      p[1].x = tileScreenInfo[i + 1][j + 1].sx;
      p[1].y = tileScreenInfo[i + 1][j + 1].sy;
      p[1].z = tileScreenInfo[i + 1][j + 1].sz;
      p[2].x = tileScreenInfo[i + 1][j + 0].sx;
      p[2].y = tileScreenInfo[i + 1][j + 0].sy;
      p[2].z = tileScreenInfo[i + 1][j + 0].sz;

      /* Set up U,V */
      p[0].u = psP1->x;
      p[0].v = psP1->y;
      p[1].u = psP3->x;
      p[1].v = psP3->y;
      p[2].u = psP4->x;
      p[2].v = psP4->y;

      /* Set up shading vars */
      p[0].g = static_cast<uint8_t>(topL);
      p[1].g = static_cast<uint8_t>(botR);
      p[2].g = static_cast<uint8_t>(botL);
    }

    pie_DrawTriangle(p, renderFlag, &offset);
    // end tile-draw

    // -------------------------------------------------------------------------
    if (terrainOutline || tileOutlined)
    {
      iV_Line(tileScreenInfo[i + 0][j + 0].sx, tileScreenInfo[i + 0][j + 0].sy, tileScreenInfo[i + 0][j + 1].sx,
              tileScreenInfo[i + 0][j + 1].sy, outlineColour3D);
      iV_Line(tileScreenInfo[i + 0][j + 1].sx, tileScreenInfo[i + 0][j + 1].sy, tileScreenInfo[i + 1][j + 1].sx,
              tileScreenInfo[i + 1][j + 1].sy, outlineColour3D);
      iV_Line(tileScreenInfo[i + 1][j + 1].sx, tileScreenInfo[i + 1][j + 1].sy, tileScreenInfo[i + 1][j + 0].sx,
              tileScreenInfo[i + 1][j + 0].sy, outlineColour3D);
      iV_Line(tileScreenInfo[i + 1][j + 0].sx, tileScreenInfo[i + 1][j + 0].sy, tileScreenInfo[i + 0][j + 0].sx,
              tileScreenInfo[i + 0][j + 0].sy, outlineColour3D);
    }
  }
}

/* Draw the buildings */
void displayStaticObjects(void)
{
  uint32_t test = 0;
  ANIM_OBJECT *psAnimObj;

  /* Go through all the players */
  for (uint32_t clan = 0; clan < MAX_PLAYERS; clan++)
  {
    /* Now go all buildings for that player */
    for (STRUCTURE *psStructure : apsStructLists[clan])
    {
      test++;
      /* Worth rendering the structure? */
      if (clipXY(psStructure->x, psStructure->y))
        renderStructure(psStructure);
    }
  }
}

//draw Factory Delivery Points
void displayDelivPoints(void)
{
  //only do the selected players'
  /* go through all DPs for that player */
  for (FLAG_POSITION *psDelivPoint = apsFlagPosLists[selectedPlayer]; psDelivPoint != nullptr; psDelivPoint = psDelivPoint->psNext)
    if (clipXY(psDelivPoint->coords.x, psDelivPoint->coords.y))
      renderDeliveryPoint(psDelivPoint);
}

/* Draw the features */
void displayFeatures(void)
{
  /* player can only be 0 for the features */
  uint32_t clan = 0;

  /* Go through all the features */
  for (FEATURE *psFeature : apsFeatureLists[clan])
  {
    /* Is the feature worth rendering? */
    if (clipXY(psFeature->x, psFeature->y))
      renderFeature(psFeature);
  }
}

/* Draw the Proximity messages for the **SELECTED PLAYER ONLY***/
void displayProximityMsgs(void)
{
  uint32_t x, y;

  /* Go through all the proximity Displays*/
  for (PROXIMITY_DISPLAY *psProxDisp = apsProxDisp[selectedPlayer]; psProxDisp != nullptr; psProxDisp = psProxDisp->psNext)
  {
    if (!(VIEW_PROXIMITY *) psProxDisp->psMessage->read && psProxDisp->psMessage->pViewData)
    {
      if (psProxDisp->type == POS_PROXDATA)
      {
        auto pViewProximity = static_cast<VIEW_PROXIMITY *>(((VIEWDATA *) psProxDisp->psMessage->pViewData)->pData);
        x = pViewProximity->x;
        y = pViewProximity->y;
      }
      else
      {
        x = ((BASE_OBJECT *) psProxDisp->psMessage->pViewData)->x;
        y = ((BASE_OBJECT *) psProxDisp->psMessage->pViewData)->y;
      }

      if (clipXY(x, y))
        renderProximityMsg(psProxDisp);
    }
  }
}

void displayAnimation(ANIM_OBJECT *psAnimObj, bool bHoldOnFirstFrame)
{
  uint16_t uwFrame;
  VECTOR3D vecPos, vecRot, vecScale;
  COMPONENT_OBJECT *psComp;

  for (uint16_t i = 0; i < psAnimObj->psAnim->uwObj; i++)
  {
    if (bHoldOnFirstFrame == true)
    {
      uwFrame = 0;
      vecPos.x = vecPos.y = vecPos.z = 0;
      vecRot.x = vecRot.y = vecRot.z = 0;
      vecScale.x = vecScale.y = vecScale.z = 0;
    }
    else
      uwFrame = animObj_GetFrame3D(psAnimObj, i, &vecPos, &vecRot, &vecScale);

    if (uwFrame != ANIM_DELAYED)
    {
      if (psAnimObj->psAnim->animType == ANIM_3D_TRANS)
        psComp = &psAnimObj->apComponents[i];
      else
        psComp = &psAnimObj->apComponents[uwFrame];

      psComp->position.x = vecPos.x;
      psComp->position.y = vecPos.y;
      psComp->position.z = vecPos.z;

      psComp->orientation.x = vecRot.x;
      psComp->orientation.y = vecRot.y;
      psComp->orientation.z = vecRot.z;

      bucketAddTypeToList(RENDER_ANIMATION, psComp);
    }
  }
}

/* Draw the droids */
void displayDynamicObjects(void)
{
  /* Need to go through all the droid lists */
  for (uint32_t clan = 0; clan < MAX_PLAYERS; clan++)
  {
    for (DROID *psDroid : apsDroidLists[clan])
    {
      // (DX12 diagnostics) sample every droid in every clan's list, before the
      // clip / visibility filters, to see why enemy droids never get rendered.
      {
        static uint32_t s_dbgDyn = 0;
        if ((s_dbgDyn++ % 16) == 0)
          DebugTrace("dynobj: clan={} player={} type={} clip={} vis={} died={}\n",
                     clan, static_cast<int>(psDroid->player),
                     static_cast<int>(psDroid->droidType),
                     clipXY(psDroid->x, psDroid->y) ? 1 : 0,
                     static_cast<int>(psDroid->visible[selectedPlayer]),
                     static_cast<unsigned>(psDroid->died));
      }
      /* Find out whether the droid is worth rendering */
      if (clipXY(psDroid->x, psDroid->y))
      {
        /* No point in adding it if you can't see it? */
        if (psDroid->visible[selectedPlayer] || godMode)
        {
          psDroid->sDisplay.frameNumber = currentGameFrame;
          renderDroid(psDroid);
        }
      }
    }
  }
  // end clipDroid
  // end for
  // end for clan
}// end Fn

/* Sets the player's position and view angle - defaults player rotations as well */
void setViewPos(uint32_t x, uint32_t y, bool Pan)
{
  /* Find centre of grid thats actually DRAWN */
  int32_t midX = x - visibleXTiles / 2;
  int32_t midY = y - visibleYTiles / 2;

  g_player.p.x = midX * TILE_UNITS;
  g_player.p.z = midY * TILE_UNITS;
  g_player.r.z = 0;

  if (getWarCamStatus())
    camToggleStatus();

  SetRadarStrobe(midX, midY);
  scroll();
}

void getPlayerPos(int32_t *px, int32_t *py)
{
  *px = g_player.p.x + visibleXTiles / 2 * TILE_UNITS;
  *py = g_player.p.z + visibleYTiles / 2 * TILE_UNITS;
}

void setPlayerPos(int32_t x, int32_t y)
{
  ASSERT_TEXT(x > 0 && (x < (int32_t) (mapWidth * TILE_UNITS)) && y > 0 && (y < (int32_t) (mapHeight * TILE_UNITS)),
              "setPlayerPos: position off map");

  // Find centre of grid thats actually DRAWN
  int32_t midX = (x >> TILE_SHIFT) - visibleXTiles / 2;
  int32_t midY = (y >> TILE_SHIFT) - visibleYTiles / 2;

  g_player.p.x = midX * TILE_UNITS;
  g_player.p.z = midY * TILE_UNITS;
  g_player.r.z = 0;

  SetRadarStrobe(midX, midY);
}

void setViewAngle(int32_t angle) { g_player.r.x = DEG(360 + angle); }

uint32_t getViewDistance(void) { return distance; }

void setViewDistance(uint32_t dist) { dist = distance; }

void renderFeature(FEATURE *psFeature)
{
  //SDWORD		centreX,centreZ;
  uint32_t specular;
  iVector dv;

  //	if(psFeature->psStats->subType == FEAT_BUILD_WRECK)
  //	{
  //		return;//don't draw 'em
  //	}

  bool bForceDraw = !getRevealStatus() && psFeature->psStats->visibleAtStart;

  if (psFeature->visible[selectedPlayer] || godMode || bForceDraw)
  {
    psFeature->sDisplay.frameNumber = currentGameFrame;
    /* Get it's x and y coordinates so we don't have to deref. struct later */
    uint32_t featX = psFeature->x;
    uint32_t featY = psFeature->y;
    /* Daft hack to get around the oild derrick issue */
    if (!TILE_HAS_FEATURE(mapTile(featX >> TILE_SHIFT, featY >> TILE_SHIFT)))
      return;
    dv.x = featX - g_player.p.x - terrainMidX * TILE_UNITS;
    dv.z = terrainMidY * TILE_UNITS - (featY - g_player.p.z);

    /* features sits at the height of the tile it's centre is on */
    dv.y = psFeature->z;
    SetBSPObjectPos(featX, dv.y, featY);// world x,y,z coord of structure ... this is needed for the BSP code

    /* Push the indentity matrix */
    iV_MatrixBegin();

    /* Translate the feature  - N.B. We can also do rotations here should we require
       buildings to face different ways - Don't know if this is necessary - should be IMO */
    iV_TRANSLATE(dv.x, dv.y, dv.z);
    /* Get the x,z translation components */
    rx = g_player.p.x & TILE_UNITS - 1;
    rz = g_player.p.z & TILE_UNITS - 1;

    /* Translate */
    iV_TRANSLATE(rx, 0, -rz);
    int32_t rotation = DEG(psFeature->direction);

    iV_MatrixRotateY(-rotation);

    uint32_t brightness = 200;//? HUH?

    if (psFeature->psStats->subType == FEAT_SKYSCRAPER)
      objectShimmy((BASE_OBJECT *) psFeature);

    if (godMode || bForceDraw)
      brightness = 200;
    else if (getRevealStatus())
      brightness = avGetObjLightLevel((BASE_OBJECT *) psFeature, brightness);

    brightness = lightDoFogAndIllumination(brightness, getCentreX() - featX, getCentreZ() - featY, &specular);
    if (psFeature->psStats->subType == FEAT_OIL_RESOURCE)
    {
      iVector* vecTemp = psFeature->sDisplay.imd->points;
      flattenImd(psFeature->sDisplay.imd, psFeature->x, psFeature->y, 0);
      /* currentGameFrame/2 set anim running - GJ hack */
      pie_Draw3DShape(psFeature->sDisplay.imd, currentGameFrame / 2, 0, brightness, specular, 0, 0);
      psFeature->sDisplay.imd->points = vecTemp;
    }
    else
      pie_Draw3DShape(psFeature->sDisplay.imd, 0, 0, brightness, specular, 0,
                      0);//pie_TRANSLUCENT, psFeature->visible[selectedPlayer]);

    {
      int32_t sX, sY;
      pie_SETUP_ROTATE_PROJECT;
      pie_ROTATE_PROJECT(0, 0, 0, sX, sY);
      psFeature->sDisplay.screenX = sX;
      psFeature->sDisplay.screenY = sY;
      targetAdd((BASE_OBJECT *) psFeature);
    }

    iV_MatrixEnd();
  }
}

void renderProximityMsg(PROXIMITY_DISPLAY *psProxDisp)
{
  uint32_t msgX, msgY;
  iVector dv;
  VIEW_PROXIMITY *pViewProximity = nullptr;
  int32_t x, y, r;
  iIMDShape *proxImd = nullptr;
  //	SDWORD		centreX,centreZ;
  uint32_t specular;

  //store the frame number for when deciding what has been clicked on
  psProxDisp->frameNumber = currentGameFrame;

  /* Get it's x and y coordinates so we don't have to deref. struct later */
  if (psProxDisp->type == POS_PROXDATA)
  {
    pViewProximity = static_cast<VIEW_PROXIMITY *>(((VIEWDATA *) psProxDisp->psMessage->pViewData)->pData);
    if (pViewProximity)
    {
      msgX = pViewProximity->x;
      msgY = pViewProximity->y;
      /* message sits at the height specified at input*/
      dv.y = pViewProximity->z + 64;
    }
  }
  else if (psProxDisp->type == POS_PROXOBJ)
  {
    msgX = ((BASE_OBJECT *) psProxDisp->psMessage->pViewData)->x;
    msgY = ((BASE_OBJECT *) psProxDisp->psMessage->pViewData)->y;
    /* message sits at the height specified at input*/
    dv.y = ((BASE_OBJECT *) psProxDisp->psMessage->pViewData)->z + 64;
  }
  else
    Fatal("Buggered proximity message type");
  //	centreX = ( player.p.x + ((visibleXTiles/2)<<TILE_SHIFT) );
  //	centreZ = ( player.p.z + ((visibleYTiles/2)<<TILE_SHIFT) );
  uint32_t brightness = lightDoFogAndIllumination(pie_MAX_BRIGHT_LEVEL, getCentreX() - msgX, getCentreZ() - msgY, &specular);

  dv.x = msgX - g_player.p.x - terrainMidX * TILE_UNITS;
  dv.z = terrainMidY * TILE_UNITS - (msgY - g_player.p.z);

  /* Push the indentity matrix */
  iV_MatrixBegin();

  /* Translate the message */
  iV_TRANSLATE(dv.x, dv.y, dv.z);
  /* Get the x,z translation components */
  rx = g_player.p.x & TILE_UNITS - 1;
  rz = g_player.p.z & TILE_UNITS - 1;

  /* Translate */
  iV_TRANSLATE(rx, 0, -rz);
  //get the appropriate IMD
  if (pViewProximity)
  {
    switch (pViewProximity->proxType)
    {
      case PROX_ENEMY:
        proxImd = getImdFromIndex(MI_BLIP_ENEMY);
        break;
      case PROX_RESOURCE:
        proxImd = getImdFromIndex(MI_BLIP_RESOURCE);
        break;
      case PROX_ARTEFACT:
        proxImd = getImdFromIndex(MI_BLIP_ARTEFACT);
        break;
      default:
        Fatal("Buggered proximity message type");
        break;
    }
  }
  else
  {
    //object Proximity displays are for oil resources and artefacts
    ASSERT_TEXT(((BASE_OBJECT *) psProxDisp->psMessage->pViewData)->type == OBJ_FEATURE, "renderProximityMsg: invalid feature");

    if (((FEATURE *) psProxDisp->psMessage->pViewData)->psStats->subType == FEAT_OIL_RESOURCE)
      //resource
      proxImd = getImdFromIndex(MI_BLIP_RESOURCE);
    else
      //artefact
      proxImd = getImdFromIndex(MI_BLIP_ARTEFACT);
  }

  //	iV_MatrixRotateY(DEG(gameTime/10));
  iV_MatrixRotateY(-g_player.r.y);
  iV_MatrixRotateX(-g_player.r.x);

  if (!gamePaused())
    pie_Draw3DShape(proxImd, getTimeValueRange(1000, 4), 0, brightness, specular, pie_ADDITIVE, 192);
  else
    pie_Draw3DShape(proxImd, 0, 0, brightness, specular, pie_ADDITIVE, 192);

  //get the screen coords for determining when clicked on
  calcFlagPosScreenCoords(&x, &y, &r);
  psProxDisp->screenX = x;
  psProxDisp->screenY = y;
  psProxDisp->screenR = r;
  //storeProximityScreenCoords(psMessage, x, y);

  iV_MatrixEnd();
}

#define STRUCTURE_ANIM_RATE 4

#define ELEC_DAMAGE_DURATION (GAME_TICKS_PER_SEC / 5)

void renderStructure(STRUCTURE *psStructure)
{
  //MAPTILE		*psTile;
  int32_t structX, structY;
  int32_t sX, sY;
  iIMDShape *baseImd, *strImd, *mountImd, *weaponImd, *flashImd;
  int32_t rotation;
  int32_t frame;
  int32_t playerFrame;
  int32_t animFrame;
  uint32_t nWeaponStat;
  //UDWORD			stage;
  uint32_t buildingBrightness, specular;
  //SDWORD			centreX,centreZ;
  iVector dv;
  int32_t i;
  iIMDShape *lImd, *imd;
  iVector *temp = nullptr;
  int32_t brightVar;
  bool bHitByElectronic = false;
  int32_t yVar;
  iIMDShape *pRepImd;
  REPAIR_FACILITY *psRepairFac = nullptr;

  //REF_DEFENSE no longer drawn as sloping wall
  //if(psStructure->pStructureType->type>=REF_WALL &&
  //	psStructure->pStructureType->type<=REF_TOWER4)
  if (psStructure->pStructureType->type == REF_WALL || psStructure->pStructureType->type == REF_WALLCORNER)
  {
    renderWallSection(psStructure);
    return;
  }

  if (psStructure->pStructureType->type == REF_DEFENSE)
  {
    renderDefensiveStructure(psStructure);
    return;
  }

  // -------------------------------------------------------------------------------
  /* Power stations and factories have pulsing lights  */
  if (psStructure->sDisplay.imd->numFrames > 0)
  {
    /*OK, so we've got a hack for a new structure - its a 2x2 wall but 
    we've called it a BLAST_DOOR cos we don't want it to use the wallDrag code
    So its got clan colour trim and not really an anim - these HACKS just keep
    coming back to haunt us hey? - AB 02/09/99*/
    if (bMultiPlayer && psStructure->pStructureType->type == REF_BLASTDOOR)
      animFrame = getPlayerColour(psStructure->player);
    else
      //calculate an animation frame
      animFrame = gameTime % 4000 / 1000;//(gameTime * STRUCTURE_ANIM_RATE)/GAME_TICKS_PER_SEC;//one frame per second
  }
  else
    animFrame = 0;
  playerFrame = getPlayerColour(psStructure->player);// psStructure->player

  // -------------------------------------------------------------------------------

  if (psStructure->visible[selectedPlayer] || godMode)
  {
    psStructure->sDisplay.frameNumber = currentGameFrame;
    /* Get it's x and y coordinates so we don't have to deref. struct later */
    structX = psStructure->x;
    structY = psStructure->y;
    dv.x = structX - g_player.p.x - terrainMidX * TILE_UNITS;
    dv.z = terrainMidY * TILE_UNITS - (structY - g_player.p.z);

    dv.y = map_TileHeight(structX >> TILE_SHIFT, structY >> TILE_SHIFT);
    SetBSPObjectPos(structX, dv.y, structY);// world x,y,z coord of structure ... this is needed for the BSP code
    /* Push the indentity matrix */
    iV_MatrixBegin();

    /* Translate the building  - N.B. We can also do rotations here should we require
       buildings to face different ways - Don't know if this is necessary - should be IMO */
    iV_TRANSLATE(dv.x, dv.y, dv.z);
    /* Get the x,z translation components */
    rx = g_player.p.x & TILE_UNITS - 1;
    rz = g_player.p.z & TILE_UNITS - 1;

    /* Translate */
    iV_TRANSLATE(rx, 0, -rz);
    /* OK - here is where we establish which IMD to draw for the building - luckily static objects,
    buildings in other words are NOT made up of components - much quicker! */

    rotation = DEG(psStructure->direction);
    iV_MatrixRotateY(-rotation);
    //		centreX = ( player.p.x + ((visibleXTiles/2)<<TILE_SHIFT) );
    //		centreZ = ( player.p.z + ((visibleYTiles/2)<<TILE_SHIFT) );

    bHitByElectronic = false;
    if (gameTime2 - psStructure->timeLastHit < ELEC_DAMAGE_DURATION && psStructure->lastHitWeapon == WSC_ELECTRONIC)
      bHitByElectronic = true;

    buildingBrightness = 200 - (100 - PERCENT(psStructure->body, structureBody(psStructure)));

    if (psStructure->selected)
    {
      if (!gamePaused())
      {
        brightVar = getStaticTimeValueRange(990, 110);
        if (brightVar > 55)
          brightVar = 110 - brightVar;
      }
      else
        brightVar = 55;

      buildingBrightness = 200 + brightVar;
    }

    if (godMode)
      buildingBrightness = buildingBrightness;
    else if (getRevealStatus())
      buildingBrightness = avGetObjLightLevel((BASE_OBJECT *) psStructure, buildingBrightness);
    buildingBrightness = lightDoFogAndIllumination(buildingBrightness, getCentreX() - structX, getCentreZ() - structY, &specular);

    /* Draw the building's base first */
    baseImd = psStructure->pStructureType->pBaseIMD;

    if (baseImd != nullptr)
      pie_Draw3DShape(baseImd, 0, 0, buildingBrightness, specular, 0, 0);

    // override
    if (bHitByElectronic)
      buildingBrightness = 150;

    imd = psStructure->sDisplay.imd;

    if (imd != nullptr && bHitByElectronic)
    {
      // Get a copy of the points
      memcpy(alteredPoints, imd->points, imd->npoints * sizeof(iVector));
      for (i = 0; i < imd->npoints; i++)
      {
        yVar = 10 - rand() % 20;
        alteredPoints[i].x += yVar - rand() % 2 * yVar;
        alteredPoints[i].z += yVar - rand() % 2 * yVar;
      }
      temp = imd->points;
      imd->points = alteredPoints;
    }

    //first check if partially built - ANOTHER HACK!
    if (psStructure->status == SS_BEING_BUILT || psStructure->status == SS_BEING_DEMOLISHED ||(psStructure->status == SS_BEING_BUILT && psStructure->pStructureType->type == REF_RESOURCE_EXTRACTOR))
    {
      pie_Draw3DShape(imd, 0, playerFrame, buildingBrightness, specular, pie_HEIGHT_SCALED,
                      static_cast<int32_t>(structHeightScale(psStructure) * pie_RAISE_SCALE));
      if (bHitByElectronic)
        imd->points = temp;
    }
    else if (psStructure->status == SS_BUILT)
    {
      /* They're already built!!!! */
      pie_Draw3DShape(imd, animFrame, 0, buildingBrightness, specular, 0, 0);
      if (bHitByElectronic)
        imd->points = temp;

      if (psStructure->sDisplay.imd->nconnectors == 1)
      {
        weaponImd = nullptr;
        mountImd = nullptr;
        flashImd = nullptr;
        strImd = psStructure->sDisplay.imd;

        if (psStructure->asWeaps[0].nStat > 0)
        {
          nWeaponStat = psStructure->asWeaps[0].nStat;
          weaponImd = asWeaponStats[nWeaponStat].pIMD;
          mountImd = asWeaponStats[nWeaponStat].pMountGraphic;
          flashImd = asWeaponStats[nWeaponStat].pMuzzleGraphic;
        }

        if (weaponImd == nullptr)
        {
          //check for ECM
          if (psStructure->pStructureType->pECM != nullptr)
          {
            weaponImd = psStructure->pStructureType->pECM->pIMD;
            mountImd = psStructure->pStructureType->pECM->pMountGraphic;
            flashImd = nullptr;
          }
        }

        if (weaponImd == nullptr)
        {
          //check for sensor
          if (psStructure->pStructureType->pSensor != nullptr)
          {
            weaponImd = psStructure->pStructureType->pSensor->pIMD;
            /* No recoil for sensors */
            psStructure->asWeaps[0].recoilValue = 0;
            mountImd = psStructure->pStructureType->pSensor->pMountGraphic;
            flashImd = nullptr;
          }
        }

        //draw Weapon/ECM/Sensor for structure
        if (weaponImd != nullptr)
        {
          iV_MatrixBegin();
          iV_TRANSLATE(strImd->connectors->x, strImd->connectors->z, strImd->connectors->y);
          Transform::RotateY(DEG(-static_cast<int32_t>(psStructure->turretRotation)));
          if (mountImd != nullptr)
          {
            Transform::Translate(0, 0, psStructure->asWeaps[0].recoilValue / 3);

            pie_Draw3DShape(mountImd, animFrame, 0, buildingBrightness, specular, 0,
                            0);//pie_TRANSLUCENT, psStructure->visible[selectedPlayer]);
            if (mountImd->nconnectors) iV_TRANSLATE(mountImd->connectors->x, mountImd->connectors->z, mountImd->connectors->y);
          }
          iV_MatrixRotateX(DEG(psStructure->turretPitch));
          Transform::Translate(0, 0, psStructure->asWeaps[0].recoilValue);

          pie_Draw3DShape(weaponImd, playerFrame, 0, buildingBrightness, specular, 0,
                          0);//pie_TRANSLUCENT, psStructure->visible[selectedPlayer]);
          if (psStructure->pStructureType->type == REF_REPAIR_FACILITY)
          {
            psRepairFac = (REPAIR_FACILITY *) psStructure->pFunctionality;
            //draw repair flash if the Repair Facility has a target which it has started work on
            if (weaponImd->nconnectors && psRepairFac->psObj != nullptr && psRepairFac->psObj->type == OBJ_DROID &&((DROID *) psRepairFac->psObj)->action == DACTION_WAITDURINGREPAIR)
            {
              iV_TRANSLATE(weaponImd->connectors->x, weaponImd->connectors->z - 12, weaponImd->connectors->y);
              pRepImd = getImdFromIndex(MI_FLAME);

              Transform::RotateY(DEG(static_cast<int32_t>(psStructure->turretRotation)));

              iV_MatrixRotateY(-g_player.r.y);
              iV_MatrixRotateX(-g_player.r.x);
              pie_Draw3DShape(pRepImd, getStaticTimeValueRange(100, pRepImd->numFrames), 0, buildingBrightness, 0, pie_ADDITIVE,
                              192);

              iV_MatrixRotateX(g_player.r.x);
              iV_MatrixRotateY(g_player.r.y);
              Transform::RotateY(DEG(static_cast<int32_t>(psStructure->turretRotation)));
            }
          }
          //we have a droid weapon so do we draw a muzzle flash
          else if (weaponImd->nconnectors && psStructure->visible[selectedPlayer] > UINT8_MAX / 2)
          {
            /* Now we need to move to the end fo the barrel */
            Transform::Translate(weaponImd->connectors[0].x, weaponImd->connectors[0].z, weaponImd->connectors[0].y);
            //and draw the muzzle flash
            //animate for the duration of the flash only
            if (flashImd)
            {
              //assume no clan colours formuzzle effects
              if (flashImd->numFrames == 0 || flashImd->animInterval <= 0)//no anim so display one frame for a fixed time
              {
                if (gameTime < psStructure->asWeaps->lastFired + BASE_MUZZLE_FLASH_DURATION)
                  pie_Draw3DShape(flashImd, 0, 0, buildingBrightness, specular, pie_ADDITIVE, 12);//muzzle flash
              }

              else
              {
                frame = (gameTime - psStructure->asWeaps->lastFired) / flashImd->animInterval;
                if (frame < flashImd->numFrames)
                  pie_Draw3DShape(flashImd, frame, 0, buildingBrightness, specular, pie_ADDITIVE, 12);//muzzle flash
              }
            }
          }
          iV_MatrixEnd();
        }
      }
      else if (psStructure->sDisplay.imd->nconnectors > 1)// add some lights if we have the connectors for it
      {
        for (i = 0; i < psStructure->sDisplay.imd->nconnectors; i++)
        {
          iV_MatrixBegin();
          iV_TRANSLATE(psStructure->sDisplay.imd->connectors->x, psStructure->sDisplay.imd->connectors->z,
                       psStructure->sDisplay.imd->connectors->y);
          lImd = getImdFromIndex(MI_LANDING);
          pie_Draw3DShape(lImd, getStaticTimeValueRange(1024, lImd->numFrames), 0, buildingBrightness, specular, 0,
                          0);//pie_TRANSLUCENT, psStructure->visible[selectedPlayer]);
          iV_MatrixEnd();
        }
      }
      else//its a baba machine gun
        if (psStructure->asWeaps[0].nStat > 0)
        {
          flashImd = nullptr;
          strImd = psStructure->sDisplay.imd;
          //get an imd to draw on the connector priority is weapon, ECM, sensor
          //check for weapon
          nWeaponStat = psStructure->asWeaps[0].nStat;
          flashImd = asWeaponStats[nWeaponStat].pMuzzleGraphic;
          //draw Weapon/ECM/Sensor for structure
          if (flashImd != nullptr)
          {
            iV_MatrixBegin();
            if (strImd->ymax > 80)//babatower
            {
              iV_TRANSLATE(0, 80, 0);
              Transform::RotateY(DEG(-static_cast<int32_t>(psStructure->turretRotation)));
              iV_TRANSLATE(0, 0, -20);
            }
            else//baba bunker
            {
              iV_TRANSLATE(0, 10, 0);
              Transform::RotateY(DEG(-static_cast<int32_t>(psStructure->turretRotation)));
              iV_TRANSLATE(0, 0, -40);
            }
            iV_MatrixRotateX(DEG(psStructure->turretPitch));
            //and draw the muzzle flash
            //animate for the duration of the flash only
            //assume no clan colours formuzzle effects
            if (flashImd->numFrames == 0 || flashImd->animInterval <= 0)//no anim so display one frame for a fixed time
            {
              if (gameTime < psStructure->asWeaps->lastFired + BASE_MUZZLE_FLASH_DURATION)
                pie_Draw3DShape(flashImd, 0, 0, buildingBrightness, specular, 0, 0);//muzzle flash
            }
            else
            {
              frame = (gameTime - psStructure->asWeaps->lastFired) / flashImd->animInterval;
              if (frame < flashImd->numFrames)
                pie_Draw3DShape(flashImd, 0, 0, buildingBrightness, specular, 0, 0);//muzzle flash
            }
            iV_MatrixEnd();
          }
        }
    }
    {
      pie_SETUP_ROTATE_PROJECT;
      pie_ROTATE_PROJECT(0, 0, 0, sX, sY);
      psStructure->sDisplay.screenX = sX;
      psStructure->sDisplay.screenY = sY;
    }
    iV_MatrixEnd();

    targetAdd((BASE_OBJECT *) psStructure);
  }
}

//---
void renderDefensiveStructure(STRUCTURE *psStructure)
{
  int32_t sX, sY;
  iIMDShape *strImd, *flashImd;
  int32_t frame;
  uint32_t nWeaponStat;
  uint32_t specular;
  //SDWORD			centreX,centreZ;
  iVector dv;
  int32_t i;
  iVector *temp;
  int32_t brightVar;

  int32_t playerFrame = getPlayerColour(psStructure->player);// psStructure->player
  int32_t animFrame = playerFrame;
  // -------------------------------------------------------------------------------
  if (psStructure->visible[selectedPlayer] || godMode)
  {
    /* Mark it as having been drawn */
    psStructure->sDisplay.frameNumber = currentGameFrame;
    /* Get it's x and y coordinates so we don't have to deref. struct later */
    int32_t structX = psStructure->x;
    int32_t structY = psStructure->y;
    /* Get coordinates of world centre - hmmm. optimise this out? */
    //		centreX = ( player.p.x + ((visibleXTiles/2)<<TILE_SHIFT) );
    //		centreZ = ( player.p.z + ((visibleYTiles/2)<<TILE_SHIFT) );
    // Play with the imd so its flattened
    iIMDShape *imd = psStructure->sDisplay.imd;
    if (imd != nullptr)
    {
      // Get a copy of the points
      memcpy(alteredPoints, imd->points, imd->npoints * sizeof(iVector));
      // Get the height of the centre point for reference
      int32_t strHeight = psStructure->z;//map_Height(structX,structY) + 64;
      //	 Now we got through the shape looking for vertices on the edge
      for (i = 0; i < imd->npoints; i++)
      {
        if (alteredPoints[i].y <= 0)
        {
          int32_t pointHeight = map_Height(structX + alteredPoints[i].x, structY - alteredPoints[i].z);
          int32_t shift = strHeight - pointHeight;
          alteredPoints[i].y -= shift;
        }
      }
    }

    dv.x = structX - g_player.p.x - terrainMidX * TILE_UNITS;
    dv.z = terrainMidY * TILE_UNITS - (structY - g_player.p.z);
    dv.y = psStructure->z;//map_TileHeight(structX>>TILE_SHIFT, structY>>TILE_SHIFT)+64;

    SetBSPObjectPos(structX, dv.y, structY);// world x,y,z coord of structure ... this is needed for the BSP code
    /* Push the indentity matrix */
    iV_MatrixBegin();

    /* Translate the building  - N.B. We can also do rotations here should we require
       buildings to face different ways - Don't know if this is necessary - should be IMO */
    iV_TRANSLATE(dv.x, dv.y, dv.z);
    /* Get the x,z translation components */
    rx = g_player.p.x & TILE_UNITS - 1;
    rz = g_player.p.z & TILE_UNITS - 1;

    /* Translate */
    iV_TRANSLATE(rx, 0, -rz);

    int32_t rotation = DEG(psStructure->direction);
    iV_MatrixRotateY(-rotation);

    /* Get the buildings brightness level - proportional to how damaged it is */
    uint32_t buildingBrightness = 200 - (100 - PERCENT(psStructure->body, structureBody(psStructure)));
    /* If it's selected, then it's brighter */
    if (psStructure->selected)
    {
      if (!gamePaused())
      {
        brightVar = getStaticTimeValueRange(990, 110);
        if (brightVar > 55)
          brightVar = 110 - brightVar;
      }
      else
        brightVar = 55;

      buildingBrightness = 200 + brightVar;
    }
    if (godMode)
      buildingBrightness = buildingBrightness;
    else if (getRevealStatus())
      buildingBrightness = avGetObjLightLevel((BASE_OBJECT *) psStructure, buildingBrightness);
    uint32_t brightness = lightDoFogAndIllumination(buildingBrightness, getCentreX() - structX, getCentreZ() - structY, &specular);

    //first check if partially built - ANOTHER HACK!
    if (psStructure->status == SS_BEING_BUILT || psStructure->status == SS_BEING_DEMOLISHED)
    {
      temp = imd->points;
      imd->points = alteredPoints;
      pie_Draw3DShape(imd, 0, playerFrame, brightness, specular, pie_HEIGHT_SCALED,
                      static_cast<int32_t>(structHeightScale(psStructure) * pie_RAISE_SCALE));
      imd->points = temp;
    }
    else if (psStructure->status == SS_BUILT)
    {
      temp = imd->points;
      imd->points = alteredPoints;
      pie_Draw3DShape(imd, animFrame, 0, brightness, specular, 0, 0);
      imd->points = temp;

      // It might have weapons on it
      if (psStructure->sDisplay.imd->nconnectors == 1)
      {
        iIMDShape* weaponImd = nullptr;//weapon is gun ecm or sensor
        iIMDShape* mountImd = nullptr;
        flashImd = nullptr;
        strImd = psStructure->sDisplay.imd;
        //get an imd to draw on the connector priority is weapon, ECM, sensor
        //check for weapon
        if (psStructure->asWeaps[0].nStat > 0)
        {
          nWeaponStat = psStructure->asWeaps[0].nStat;
          weaponImd = asWeaponStats[nWeaponStat].pIMD;
          mountImd = asWeaponStats[nWeaponStat].pMountGraphic;
          flashImd = asWeaponStats[nWeaponStat].pMuzzleGraphic;
        }

        if (weaponImd == nullptr)
        {
          //check for ECM
          if (psStructure->pStructureType->pECM != nullptr)
          {
            weaponImd = psStructure->pStructureType->pECM->pIMD;
            mountImd = psStructure->pStructureType->pECM->pMountGraphic;
            flashImd = nullptr;
          }
        }

        if (weaponImd == nullptr)
        {
          //check for sensor
          if (psStructure->pStructureType->pSensor != nullptr)
          {
            weaponImd = psStructure->pStructureType->pSensor->pIMD;
            /* No recoil for sensors */
            psStructure->asWeaps[0].recoilValue = 0;
            mountImd = psStructure->pStructureType->pSensor->pMountGraphic;
            flashImd = nullptr;
          }
        }

        //draw Weapon/ECM/Sensor for structure
        if (weaponImd != nullptr)
        {
          iV_MatrixBegin();
          iV_TRANSLATE(strImd->connectors->x, strImd->connectors->z, strImd->connectors->y);
          Transform::RotateY(DEG(-static_cast<int32_t>(psStructure->turretRotation)));
          if (mountImd != nullptr)
          {
            Transform::Translate(0, 0, psStructure->asWeaps[0].recoilValue / 3);

            pie_Draw3DShape(mountImd, animFrame, 0, brightness, specular, 0, 0);
            if (mountImd->nconnectors) iV_TRANSLATE(mountImd->connectors->x, mountImd->connectors->z, mountImd->connectors->y);
          }
          iV_MatrixRotateX(DEG(psStructure->turretPitch));
          Transform::Translate(0, 0, psStructure->asWeaps[0].recoilValue);

          pie_Draw3DShape(weaponImd, animFrame, 0, brightness, specular, 0, 0);
          //we have a droid weapon so do we draw a muzzle flash
          if (weaponImd->nconnectors && psStructure->visible[selectedPlayer] > UINT8_MAX / 2)
          {
            /* Now we need to move to the end fo the barrel */
            Transform::Translate(weaponImd->connectors[0].x, weaponImd->connectors[0].z, weaponImd->connectors[0].y);
            //and draw the muzzle flash
            //animate for the duration of the flash only
            if (flashImd)
            {
              //assume no clan colours formuzzle effects
              if (flashImd->numFrames == 0 || flashImd->animInterval <= 0)//no anim so display one frame for a fixed time
              {
                if (gameTime < psStructure->asWeaps->lastFired + BASE_MUZZLE_FLASH_DURATION)
                  pie_Draw3DShape(flashImd, 0, 0, brightness, specular, pie_ADDITIVE, 128);//muzzle flash
              }

              else
              {
                frame = (gameTime - psStructure->asWeaps->lastFired) / flashImd->animInterval;
                if (frame < flashImd->numFrames)
                  pie_Draw3DShape(flashImd, frame, 0, brightness, specular, pie_ADDITIVE, 20);//muzzle flash
              }
            }
          }
          iV_MatrixEnd();
        }
      }
      else if (psStructure->sDisplay.imd->nconnectors > 1)// add some lights if we have the connectors for it
      {
        for (i = 0; i < psStructure->sDisplay.imd->nconnectors; i++)
        {
          iV_MatrixBegin();
          iV_TRANSLATE(psStructure->sDisplay.imd->connectors->x, psStructure->sDisplay.imd->connectors->z,
                       psStructure->sDisplay.imd->connectors->y);
          iIMDShape* lImd = getImdFromIndex(MI_LANDING);
          pie_Draw3DShape(lImd, getStaticTimeValueRange(1024, lImd->numFrames), 0, brightness, specular, 0,
                          0);//pie_TRANSLUCENT, psStructure->visible[selectedPlayer]);
          iV_MatrixEnd();
        }
      }
      else//its a baba machine gun
        if (psStructure->asWeaps[0].nStat > 0)
        {
          flashImd = nullptr;
          strImd = psStructure->sDisplay.imd;
          //get an imd to draw on the connector priority is weapon, ECM, sensor
          //check for weapon
          nWeaponStat = psStructure->asWeaps[0].nStat;
          flashImd = asWeaponStats[nWeaponStat].pMuzzleGraphic;
          //draw Weapon/ECM/Sensor for structure
          if (flashImd != nullptr)
          {
            iV_MatrixBegin();
            //horrendous hack
            if (strImd->ymax > 80)//babatower
            {
              iV_TRANSLATE(0, 80, 0);
              Transform::RotateY(DEG(-static_cast<int32_t>(psStructure->turretRotation)));
              iV_TRANSLATE(0, 0, -20);
            }
            else//baba bunker
            {
              iV_TRANSLATE(0, 10, 0);
              Transform::RotateY(DEG(-static_cast<int32_t>(psStructure->turretRotation)));
              iV_TRANSLATE(0, 0, -40);
            }
            iV_MatrixRotateX(DEG(psStructure->turretPitch));
            //and draw the muzzle flash
            //animate for the duration of the flash only
            //assume no clan colours formuzzle effects
            if (flashImd->numFrames == 0 || flashImd->animInterval <= 0)//no anim so display one frame for a fixed time
            {
              if (gameTime < psStructure->asWeaps->lastFired + BASE_MUZZLE_FLASH_DURATION)
                pie_Draw3DShape(flashImd, 0, 0, brightness, specular, 0, 0);//muzzle flash
            }
            else
            {
              frame = (gameTime - psStructure->asWeaps->lastFired) / flashImd->animInterval;
              if (frame < flashImd->numFrames)
                pie_Draw3DShape(flashImd, 0, 0, brightness, specular, 0, 0);//muzzle flash
            }
            iV_MatrixEnd();
          }
        }
    }
    imd = psStructure->sDisplay.imd;
    temp = imd->points;

    {
      pie_SETUP_ROTATE_PROJECT;
      pie_ROTATE_PROJECT(0, 0, 0, sX, sY);
      psStructure->sDisplay.screenX = sX;
      psStructure->sDisplay.screenY = sY;
    }
    iV_MatrixEnd();

    targetAdd((BASE_OBJECT *) psStructure);
  }
}

/*draw the delivery points */
void renderDeliveryPoint(FLAG_POSITION *psPosition)
{
  iVector dv;
  int32_t x, y, r;
  iVector *temp = nullptr;
  int32_t specular;
  //store the frame number for when deciding what has been clicked on
  psPosition->frameNumber = currentGameFrame;

  dv.x = psPosition->coords.x - g_player.p.x - terrainMidX * TILE_UNITS;
  dv.z = terrainMidY * TILE_UNITS - (psPosition->coords.y - g_player.p.z);
  dv.y = psPosition->coords.z;

  /* Push the indentity matrix */
  iV_MatrixBegin();

  iV_TRANSLATE(dv.x, dv.y, dv.z);

  /* Get the x,z translation components */
  rx = g_player.p.x & TILE_UNITS - 1;
  rz = g_player.p.z & TILE_UNITS - 1;

  /* Translate */
  iV_TRANSLATE(rx, 0, -rz);

  //quick check for invalid data
  ASSERT_TEXT(psPosition->factoryType < NUM_FLAG_TYPES && psPosition->factoryInc < MAX_FACTORY, "Invalid assembly point");

  if (!psPosition->selected)
  {
    temp = pAssemblyPointIMDs[psPosition->factoryType][psPosition->factoryInc]->points;
    flattenImd(pAssemblyPointIMDs[psPosition->factoryType][psPosition->factoryInc], psPosition->coords.x, psPosition->coords.y, 0);
  }

  scaleMatrix(50);//they are all big now so make this one smaller too

  int32_t buildingBrightness = pie_MAX_BRIGHT_LEVEL;

  buildingBrightness = lightDoFogAndIllumination(buildingBrightness, getCentreX() - psPosition->coords.x,
                                                 getCentreZ() - psPosition->coords.y, (uint32_t *) &specular);

  pie_Draw3DShape(pAssemblyPointIMDs[psPosition->factoryType][psPosition->factoryInc], 0, 0, buildingBrightness, specular,
                  pie_NO_BILINEAR, 0);

  if (!psPosition->selected)
    pAssemblyPointIMDs[psPosition->factoryType][psPosition->factoryInc]->points = temp;

  //get the screen coords for the DP
  calcFlagPosScreenCoords(&x, &y, &r);
  psPosition->screenX = x;
  psPosition->screenY = y;
  psPosition->screenR = r;

  iV_MatrixEnd();
}

bool renderWallSection(STRUCTURE *psStructure)
{
  //	SDWORD			centreX,centreZ;
  iVector dv;
  iVector *temp;
  uint32_t specular;
  int32_t sX, sY;
  int32_t brightVar;

  if (psStructure->visible[selectedPlayer] || godMode)
  {
    psStructure->sDisplay.frameNumber = currentGameFrame;
    /* Get it's x and y coordinates so we don't have to deref. struct later */
    int32_t structX = psStructure->x;
    int32_t structY = psStructure->y;
    //		centreX = ( player.p.x + ((visibleXTiles/2)<<TILE_SHIFT) );
    //		centreZ = ( player.p.z + ((visibleYTiles/2)<<TILE_SHIFT) );
    uint32_t buildingBrightness = 200 - (100 - PERCENT(psStructure->body, structureBody(psStructure)));

    if (psStructure->selected)
    {
      if (!gamePaused())
      {
        brightVar = getStaticTimeValueRange(990, 110);
        if (brightVar > 55)
          brightVar = 110 - brightVar;
      }
      else
        brightVar = 55;

      buildingBrightness = 200 + brightVar;
    }

    if (godMode)
    {
      /* NOP */
    }
    else if (getRevealStatus())
      buildingBrightness = avGetObjLightLevel((BASE_OBJECT *) psStructure, buildingBrightness);

    uint32_t brightness = lightDoFogAndIllumination(buildingBrightness, getCentreX() - structX, getCentreZ() - structY, &specular);

    //	brightness = lightDoFogAndIllumination(pie_MAX_BRIGHT_LEVEL,centreX-structX,centreZ-structY);
    /* 
    Right, now the tricky bit, we need to bugger about with the coordinates of the imd to make it
    fit tightly to the ground and to neighbours. 
    */
    iIMDShape* imd = psStructure->pStructureType->pBaseIMD;
    if (imd != nullptr)
    {
      // Get a copy of the points
      memcpy(alteredPoints, imd->points, imd->npoints * sizeof(iVector));
      // Get the height of the centre point for reference
      uint32_t centreHeight = map_Height(structX, structY);
      //	 Now we got through the shape looking for vertices on the edge
      for (uint32_t i = 0; i < static_cast<uint32_t>(imd->npoints); i++)
      {
        uint32_t pointHeight = map_Height(structX + alteredPoints[i].x, structY - alteredPoints[i].z);
        int32_t shift = centreHeight - pointHeight;
        alteredPoints[i].y -= shift;
      }
    }
    /* Establish where it is in the world */
    dv.x = structX - g_player.p.x - terrainMidX * TILE_UNITS;
    dv.z = terrainMidY * TILE_UNITS - (structY - g_player.p.z);
    dv.y = map_Height(structX, structY);

    SetBSPObjectPos(structX, dv.y, structY);// world x,y,z coord of structure ... this is needed for the BSP code

    /* Push the indentity matrix */
    iV_MatrixBegin();

    /* Translate */
    iV_TRANSLATE(dv.x, dv.y, dv.z);

    /* Get the x,z translation components */
    rx = g_player.p.x & TILE_UNITS - 1;
    rz = g_player.p.z & TILE_UNITS - 1;

    /* Translate */
    iV_TRANSLATE(rx, 0, -rz);

    int32_t rotation = DEG(psStructure->direction);
    iV_MatrixRotateY(-rotation);
    //	objectShimmy((BASE_OBJECT*)psStructure);
    if (imd != nullptr)
    {
      // Make the imd pointer to the vertex list point to ours
      temp = imd->points;
      imd->points = alteredPoints;
      // Actually render it
      pie_Draw3DShape(imd, 0, getPlayerColour(psStructure->player), brightness, specular, 0, 0);
      imd->points = temp;
    }

    imd = psStructure->sDisplay.imd;
    temp = imd->points;

    flattenImd(imd, structX, structY, psStructure->direction);

    /* Actually render it */
    if (psStructure->status == SS_BEING_BUILT || psStructure->status == SS_BEING_DEMOLISHED ||(psStructure->status == SS_BEING_BUILT && psStructure->pStructureType->type == REF_RESOURCE_EXTRACTOR))
      pie_Draw3DShape(psStructure->sDisplay.imd, 0, getPlayerColour(psStructure->player), brightness, specular, pie_HEIGHT_SCALED,
                      static_cast<int32_t>(structHeightScale(psStructure) * pie_RAISE_SCALE));
    else if (psStructure->status == SS_BUILT)
      pie_Draw3DShape(imd, 0, getPlayerColour(psStructure->player), brightness, specular, 0, 0);

    imd->points = temp;
    {
      // Macro definition declares variables so this needs to be bracketed and indented.
      pie_SETUP_ROTATE_PROJECT;
      pie_ROTATE_PROJECT(0, 0, 0, sX, sY);
      psStructure->sDisplay.screenX = sX;
      psStructure->sDisplay.screenY = sY;
    }
    iV_MatrixEnd();

    return true;
  }
  return true;
}

/* renderShadow: draws shadow under droid */
void renderShadow(DROID *psDroid, iIMDShape *psShadowIMD)
{
  iVector dv;
  uint32_t specular;
  //	SDWORD centreX, centreZ;

  dv.x = psDroid->x - g_player.p.x - terrainMidX * TILE_UNITS;
  if (psDroid->droidType == DROID_TRANSPORTER)
    dv.x -= bobTransporterHeight() / 2;
  dv.z = terrainMidY * TILE_UNITS - (psDroid->y - g_player.p.z);
  dv.y = map_Height(psDroid->x, psDroid->y);

  /* Push the indentity matrix */
  iV_MatrixBegin();

  iV_TRANSLATE(dv.x, dv.y, dv.z);

  /* Get the x,z translation components */
  rx = g_player.p.x & TILE_UNITS - 1;
  rz = g_player.p.z & TILE_UNITS - 1;

  /* Translate */
  iV_TRANSLATE(rx, 0, -rz);

  if (psDroid->droidType == DROID_TRANSPORTER)
    iV_MatrixRotateY(DEG(-psDroid->direction));

  iVector *pVecTemp = psShadowIMD->points;
  if (psDroid->droidType == DROID_TRANSPORTER)
  {
    flattenImd(psShadowIMD, psDroid->x, psDroid->y, 0);
    int32_t shadowScale = 100 - psDroid->z / 100;
    if (shadowScale < 50)
      shadowScale = 50;
  }
  else
  {
    Transform::RotateY(DEG(-psDroid->direction));
    Transform::RotateX(DEG(psDroid->pitch));
    Transform::RotateZ(DEG(psDroid->roll));
  }

  // set up lighting
  //	centreX = ( player.p.x + ((visibleXTiles/2)<<TILE_SHIFT) );
  //	centreZ = ( player.p.z + ((visibleYTiles/2)<<TILE_SHIFT) );

  uint32_t brightness = lightDoFogAndIllumination(pie_MAX_BRIGHT_LEVEL, getCentreX() - psDroid->x, getCentreZ() - psDroid->y,
                                                &specular);

  pie_Draw3DShape(psShadowIMD, 0, 0, brightness, specular, pie_TRANSLUCENT, 128);
  psShadowIMD->points = pVecTemp;

  iV_MatrixEnd();
}

/* Draw the droids */
void renderDroid(DROID *psDroid)
{
  displayComponentObject((BASE_OBJECT *) psDroid);
  targetAdd((BASE_OBJECT *) psDroid);
}// end Fn

/* Draws the strobing 3D drag box that is used for multiple selection */
void drawDragBox(void)
{
  if (dragBox3D.status == DRAG_DRAGGING && buildState == BUILD3D_NONE)
  {
    if (gameTime - dragBox3D.lastTime > BOX_PULSE_SPEED)
    {
      dragBox3D.boxColourIndex++;
      if (dragBox3D.boxColourIndex >= BOX_PULSE_SIZE)
        dragBox3D.boxColourIndex = 0;
      dragBox3D.lastTime = gameTime;
    }
    Renderer::SetDepthMode(DepthMode::Disabled);
    iV_Box(dragBox3D.x1 + dragBox3D.boxColourIndex / 2, dragBox3D.y1 + dragBox3D.boxColourIndex / 2,
           mX - dragBox3D.boxColourIndex / 2, mY - dragBox3D.boxColourIndex / 2, boxPulseColours[dragBox3D.boxColourIndex]);
    if (war_GetTranslucent())
      Renderer::DrawTransBoxColored(dragBox3D.x1 + dragBox3D.boxColourIndex / 2 + 1, dragBox3D.y1 + dragBox3D.boxColourIndex / 2 + 1,
                          mX - dragBox3D.boxColourIndex / 2 - 1, mY - dragBox3D.boxColourIndex / 2 - 1, 0xffffffff, 16);
    Renderer::SetDepthMode(DepthMode::TestAndWrite);
  }
}

// display reload bars for structures and droids
void drawWeaponReloadBar(BASE_OBJECT *psObj, WEAPON *psWeap)
{
  uint32_t firingStage, damLevel;
  int32_t scrX, scrY, scrR;
  STRUCTURE *psStruct;

  /* ****************/
  // display unit resistance instead of reload!
  FRACT mulH;

  if (ctrlShiftDown() && psObj->type == OBJ_DROID)
  {
    auto psDroid = (DROID *) psObj;
    scrX = psObj->sDisplay.screenX;
    scrY = psObj->sDisplay.screenY;
    scrR = psObj->sDisplay.screenR;
    scrY += scrR + 2;

    if (psDroid->resistance)
      mulH = MAKEFRACT(psDroid->resistance) / MAKEFRACT(droidResistance(psDroid));
    else
      mulH = 100;
    firingStage = MAKEINT(mulH);
    firingStage = 2 * scrR * 10000 / 100 * firingStage / 10000;
    if (firingStage >= static_cast<uint32_t>(2 * scrR))
      firingStage = 2 * scrR - 1;

    Renderer::DrawFilledBox(scrX - scrR - 1, 6 + scrY + 0, scrX - scrR + 2 * scrR, 6 + scrY + 3, 0xff020202);
    Renderer::DrawFilledBox(scrX - scrR, 6 + scrY + 1, scrX - scrR + firingStage, 6 + scrY + 2, 0xffffffff);
    return;
  }
  /* ******** ********/

  if (psWeap->nStat == 0)
    // no weapon
    return;

  WEAPON_STATS *psStats = &asWeaponStats[psWeap->nStat];

  /* Justifiable only when greater than a one second reload 
    or intra salvo time  */
  bool bSalvo = false;
  if (psStats->numRounds > 1)
    bSalvo = true;
  if ((bSalvo && psStats->reloadTime > GAME_TICKS_PER_SEC) || psStats->firePause > GAME_TICKS_PER_SEC ||(psObj->type ==
                                                                                                              OBJ_DROID &&
                                                                                                          vtolDroid((DROID *) psObj)))
  {
    int32_t scale;
    uint32_t interval;
    if (psObj->type == OBJ_DROID && vtolDroid((DROID *) psObj))
    {
      //deal with VTOLs
      firingStage = getNumAttackRuns((DROID *) psObj) - ((DROID *) psObj)->sMove.iAttackRuns;
      //compare with max value
      interval = getNumAttackRuns((DROID *) psObj);
    }
    else
    {
      firingStage = gameTime - psWeap->lastFired;
      if (bSalvo)
        interval = psStats->reloadTime;
      else
        interval = weaponFirePause(psStats, psObj->player);

      //we haven't calculated the damLevel yet! DOH!
      /*if (damLevel < HEAVY_DAMAGE_LEVEL)
      {
        interval += interval;
      }*/
    }

    scrX = psObj->sDisplay.screenX;
    scrY = psObj->sDisplay.screenY;
    scrR = psObj->sDisplay.screenR;
    switch (psObj->type)
    {
      case OBJ_DROID:
        damLevel = PERCENT(((DROID *) psObj)->body, ((DROID *) psObj)->originalBody);
        scrY += scrR + 2;
        break;
      case OBJ_STRUCTURE:
        psStruct = (STRUCTURE *) psObj;
        damLevel = PERCENT(psStruct->body, structureBody(psStruct));
        scale = std::max(psStruct->pStructureType->baseWidth, psStruct->pStructureType->baseBreadth);
        scrY += scale * 10 - 1;
        scrR = scale * 20;
        break;
      default:
        Fatal("drawWeaponReloadBars: invalid object type");
        damLevel = 100;
        break;
    }

    //now we know what it is!!
    if (damLevel < HEAVY_DAMAGE_LEVEL)
      interval += interval;

    if (firingStage < interval)
    {
      /* Get a percentage */
      firingStage = PERCENT(firingStage, interval);

      /* Scale it into an appropriate range */
      firingStage = 2 * scrR * 10000 / 100 * firingStage / 10000;
      if (firingStage >= static_cast<uint32_t>(2 * scrR))
        firingStage = 2 * scrR - 1;
      /* Power bars */
      Renderer::DrawFilledBox(scrX - scrR - 1, 6 + scrY + 0, scrX - scrR + 2 * scrR, 6 + scrY + 3, 0xff020202);
      Renderer::DrawFilledBox(scrX - scrR, 6 + scrY + 1, scrX - scrR + firingStage, 6 + scrY + 2, 0xffffffff);
    }
  }
}

void drawStructureSelections(void)
{
  STRUCTURE *psStruct;
  int32_t scrX, scrY, scrR;
  uint32_t longPowerCol;
  uint32_t powerCol;
  uint32_t health, width;
  uint32_t scale;
  bool bMouseOverStructure = false;
  bool bMouseOverOwnStructure = false;
  FRACT mulH;

  BASE_OBJECT *psClickedOn = mouseTarget();
  if (psClickedOn != nullptr && psClickedOn->type == OBJ_STRUCTURE)
  {
    bMouseOverStructure = true;
    if (psClickedOn->player == selectedPlayer)
      bMouseOverOwnStructure = true;
  }
  Renderer::SetDepthMode(DepthMode::AlwaysWrite);
  Renderer::SetFogEnabled(false);
  /* Go thru' all the buildings */
  for (STRUCTURE *psStruct : apsStructLists[selectedPlayer])
  {
    if (clipXY(psStruct->x, psStruct->y))
    {
      /* If it's selected */
      if (psStruct->selected || bMouseOverOwnStructure && psStruct == (STRUCTURE *) psClickedOn &&((STRUCTURE *) psClickedOn)->status == SS_BUILT
                                                                                                                                               /* If it was clipped - reject it */
                                                                                                                                               && psStruct->sDisplay.frameNumber == currentGameFrame)
      {
        //----
        scale = std::max(psStruct->pStructureType->baseWidth, psStruct->pStructureType->baseBreadth);
        width = scale * 20;
        scrX = psStruct->sDisplay.screenX;
        scrY = psStruct->sDisplay.screenY + scale * 10;
        scrR = width;
        //health = PERCENT(psStruct->body, psStruct->baseBodyPoints);
        if (ctrlShiftDown())
        {
          //show resistance values if CTRL/SHIFT depressed
          uint32_t resistance = structureResistance(psStruct->pStructureType, psStruct->player);
          if (resistance)
            health = PERCENT(psStruct->resistance, resistance);
          else
            health = 100;
        }
        else
          //show body points
          health = PERCENT(psStruct->body, structureBody(psStruct));
        if (health > 100)
          health = 100;

        if (health > REPAIRLEV_HIGH)
          longPowerCol = 0xff00ff00;//green
        else if (health >= REPAIRLEV_LOW)
          longPowerCol = 0xffffff00;//yellow
        else
          longPowerCol = 0xffff0000;//red

        mulH = MAKEFRACT(health) / 100;
        mulH *= MAKEFRACT(width);
        health = MAKEINT(mulH);

        if (health > width)
          health = width;
        health *= 2;

        Renderer::DrawFilledBox(scrX - scrR - 1, scrY - 1, scrX + scrR + 1, scrY + 2, 0xff020202);
        Renderer::DrawFilledBox(scrX - scrR, scrY, scrX - scrR + health, scrY + 1, longPowerCol);

        drawWeaponReloadBar((BASE_OBJECT *) psStruct, psStruct->asWeaps);
      }
      else if (psStruct->status == SS_BEING_BUILT && psStruct->sDisplay.frameNumber == currentGameFrame)
      {
        scale = std::max(psStruct->pStructureType->baseWidth, psStruct->pStructureType->baseBreadth);
        width = scale * 20;
        scrX = psStruct->sDisplay.screenX;
        scrY = psStruct->sDisplay.screenY + scale * 10;
        scrR = width;

        health = PERCENT(psStruct->currentBuildPts, psStruct->pStructureType->buildPoints);
        if (health >= 100)
          health = 100;// belt and braces

        powerCol = Color::YELLOW;
        mulH = MAKEFRACT(health) / 100;
        mulH *= MAKEFRACT(width);
        health = MAKEINT(mulH);

        if (health > width)
          health = width;
        health *= 2;
        Renderer::DrawFilledBoxIndex(scrX - scrR - 1, scrY - 1, scrX + scrR + 1, scrY + 2, Color::BLACK);
        Renderer::DrawFilledBoxIndex(scrX - scrR, scrY, scrX - scrR + health, scrY + 1, powerCol);
      }
    }
  }

  for (uint32_t i = 0; i < MAX_PLAYERS; i++)
  {
    /* Go thru' all the buildings */
    for (STRUCTURE *psStruct : apsStructLists[i])
    {
      if (i != selectedPlayer)// only see enemy buildings being targetted, not yours!
      {
        if (clipXY(psStruct->x, psStruct->y))
        {
          /* If it's targetted and on-screen */
          if (psStruct->targetted)
          {
            if (psStruct->sDisplay.frameNumber == currentGameFrame)
            {
              psStruct->targetted = 0;
              scrX = psStruct->sDisplay.screenX;
              scrY = psStruct->sDisplay.screenY - psStruct->sDisplay.imd->ymax / 4;
              iV_DrawTransImage(IntImages, getTargettingGfx(), scrX, scrY);
            }
          }
        }
      }
    }
  }

  if (bMouseOverStructure && !bMouseOverOwnStructure)
  {
    if (mouseDown(MOUSE_RMB))
    {
      psStruct = (STRUCTURE *) psClickedOn;
      if (psStruct->status == SS_BUILT)
      {
        //----
        scale = std::max(psStruct->pStructureType->baseWidth, psStruct->pStructureType->baseBreadth);
        width = scale * 20;
        scrX = psStruct->sDisplay.screenX;
        scrY = psStruct->sDisplay.screenY + scale * 10;
        scrR = width;
        //health = PERCENT(psStruct->body, psStruct->baseBodyPoints);
        if (ctrlShiftDown())
        {
          //show resistance values if CTRL/SHIFT depressed
          uint32_t resistance = structureResistance(psStruct->pStructureType, psStruct->player);
          if (resistance)
            health = PERCENT(psStruct->resistance, resistance);
          else
            health = 100;
        }
        else
          //show body points
          health = PERCENT(psStruct->body, structureBody(psStruct));

        if (health > REPAIRLEV_HIGH)
          longPowerCol = 0xff00ff00;//green
        else if (health > REPAIRLEV_LOW)
          longPowerCol = 0xffffff00;//yellow
        else
          longPowerCol = 0xffff0000;//red

        health = width * 10000 / 100 * health / 10000;
        health *= 2;

        Renderer::DrawFilledBox(scrX - scrR - 1, scrY - 1, scrX + scrR + 1, scrY + 2, 0xff020202);
        Renderer::DrawFilledBox(scrX - scrR, scrY, scrX - scrR + health, scrY + 1, longPowerCol);
      }
      else if (psStruct->status == SS_BEING_BUILT)
      {
        scale = std::max(psStruct->pStructureType->baseWidth, psStruct->pStructureType->baseBreadth);
        width = scale * 20;
        scrX = psStruct->sDisplay.screenX;
        scrY = psStruct->sDisplay.screenY + scale * 10;
        scrR = width;
        //				health = PERCENT(psStruct->body, psStruct->baseBodyPoints);
        health = PERCENT(psStruct->currentBuildPts, psStruct->pStructureType->buildPoints);
        powerCol = Color::GREEN;
        health = width * 10000 / 100 * health / 10000;
        health *= 2;
        Renderer::DrawFilledBoxIndex(scrX - scrR - 1, scrY - 1, scrX + scrR + 1, scrY + 2, Color::BLACK);
        Renderer::DrawFilledBoxIndex(scrX - scrR - 1, scrY, scrX - scrR + health, scrY + 1, powerCol);
      }
    }
  }

  Renderer::SetDepthMode(DepthMode::TestAndWrite);
}

uint32_t getTargettingGfx(void)
{
  uint32_t index = getTimeValueRange(1000, 10);

  switch (index)
  {
    case 0:
    case 1:
    case 2:
      return IMAGE_TARGET1 + index;
      break;
    default:
    {
      if (index & 0x01)
        return IMAGE_TARGET4;
      return IMAGE_TARGET5;
    }
    break;
  }
}

bool eitherSelected(DROID *psDroid)
{
  BASE_OBJECT *psObj;

  bool retVal = false;
  if (psDroid->selected)
    retVal = true;

  if (psDroid->psGroup)
  {
    if (psDroid->psGroup->psCommander)
    {
      if (psDroid->psGroup->psCommander->selected)
        retVal = true;
    }
  }

  if (orderStateObj(psDroid, DORDER_FIRESUPPORT, &psObj))
  {
    if (psObj != nullptr && psObj->selected)
      retVal = true;
  }
  return retVal;
}

void drawDroidPowerBar(DROID *psDroid) {}

void drawDroidRanking(DROID *psDroid) {}

void drawDroidReloadBar(DROID *psDroid) {}

bool doHighlight(DROID *psDroid) { return true; }

void showDroidSelection(DROID *psDroid)
{
  /* First, let's see if we need to - Get out if it's not selected and no appropriate to highlight */
  if (!psDroid->selected && !doHighlight(psDroid))
    /* No need - so get out now */
    return;

  /* Right, we're going to process this one, so first do power bars */
  drawDroidPowerBar(psDroid);

  /* Now, display it's rank */
  drawDroidRanking(psDroid);

  /* And the reload bars... */
  drawDroidReloadBar(psDroid);
}

void drawDeliveryPointSelection(void)
{
  //draw the selected Delivery Point if any
  for (FLAG_POSITION *psDelivPoint = apsFlagPosLists[selectedPlayer]; psDelivPoint; psDelivPoint = psDelivPoint->psNext)
  {
    if (psDelivPoint->selected && psDelivPoint->frameNumber == currentGameFrame)
    {
      int32_t scrX = psDelivPoint->screenX;
      int32_t scrY = psDelivPoint->screenY;
      int32_t scrR = psDelivPoint->screenR;

      /* Three DFX clips properly right now - not sure if software does */
      if (scrX + scrR > 0 && scrY + scrR > 0 && scrX - scrR < DISP_WIDTH() && scrY - scrR < DISP_HEIGHT)
        iV_Box(scrX - scrR, scrY - scrR, scrX + scrR, scrY + scrR, 110);
    }
  }
}

void drawDroidSelections(void)
{
  int32_t scrX, scrY, scrR;
  DROID *psDroid;
  uint32_t damage;
  uint32_t powerCol;
  uint32_t longPowerCol;
  uint32_t boxCol;
  uint32_t longBoxCol;
  bool bMouseOverDroid = false;
  bool bMouseOverOwnDroid = false;
  FRACT mulH;

  BASE_OBJECT *psClickedOn = mouseTarget();
  if (psClickedOn != nullptr && psClickedOn->type == OBJ_DROID)
  {
    bMouseOverDroid = true;
    if (psClickedOn->player == selectedPlayer && !psClickedOn->selected)
      bMouseOverOwnDroid = true;
  }

  switch (barMode)
  {
    case BAR_FULL:
      bEnergyBars = true;
      bTinyBars = false;
      break;
    case BAR_BASIC:
      bEnergyBars = false;
      bTinyBars = false;
      break;
    case BAR_DOT:
      bEnergyBars = false;
      bTinyBars = true;
      break;
    default:
      Fatal("Invalid energy bar display value");
      break;
  }

  Renderer::SetDepthMode(DepthMode::AlwaysWrite);
  Renderer::SetFogEnabled(false);
  for (DROID *psDroid : apsDroidLists[selectedPlayer])
  {
    bool bBeingTracked = false;
    /* If it's selected and on screen or it's the one the mouse is over ||*/
    // ABSOLUTELY MAD LOGICAL EXPRESSION!!! :-)
    if ((eitherSelected(psDroid) && psDroid->sDisplay.frameNumber == currentGameFrame) ||(bMouseOverOwnDroid && psDroid == (DROID *) psClickedOn) ||(droidUnderRepair(psDroid) && psDroid->sDisplay.frameNumber == currentGameFrame))
    {
      damage = PERCENT(psDroid->body, psDroid->originalBody);

      if (damage > REPAIRLEV_HIGH)
        longPowerCol = 0xff00ff00;//green
      else if (damage > REPAIRLEV_LOW)
        longPowerCol = 0xffffff00;//yellow
      else
        longPowerCol = 0xffff0000;//red

      mulH = MAKEFRACT(psDroid->body) / MAKEFRACT(psDroid->originalBody);

      damage = MAKEINT(mulH * MAKEFRACT(psDroid->sDisplay.screenR));
      if (damage > psDroid->sDisplay.screenR)
        damage = psDroid->sDisplay.screenR;

      damage *= 2;
      scrX = psDroid->sDisplay.screenX;
      scrY = psDroid->sDisplay.screenY;
      scrR = psDroid->sDisplay.screenR;

      if (!driveModeActive() || driveIsDriven(psDroid))
      {
        boxCol = defaultColours.white;
        longBoxCol = 0xffffffff;
      }
      else
      {
        boxCol = defaultColours.green;
        longBoxCol = 0xff00ff00;
      }

      if (psDroid->selected)
      {
        /* Selection Lines */
        if (bEnergyBars)
        {
          Renderer::DrawFilledBox(scrX - scrR, scrY + scrR, scrX - scrR + 1, scrY + scrR - 7, longBoxCol);
          Renderer::DrawFilledBox(scrX - scrR, scrY + scrR, scrX - scrR + 7, scrY + scrR + 1, longBoxCol);
          Renderer::DrawFilledBox(scrX + scrR - 7, scrY + scrR, scrX + scrR, scrY + scrR + 1, longBoxCol);
          Renderer::DrawFilledBox(scrX + scrR, scrY + scrR + 1, scrX + scrR + 1, scrY + scrR - 7, longBoxCol);
        }
        else if (bTinyBars)
        {
          Renderer::DrawFilledBox(scrX - scrR - 3, scrY - 3, scrX - scrR + 3, scrY + 3, 0xff010101);
          Renderer::DrawFilledBox(scrX - scrR - 2, scrY - 2, scrX - scrR + 2, scrY + 2, longPowerCol);
        }
        else
        {
          Renderer::DrawFilledBox(scrX - scrR, scrY + scrR, scrX - scrR + 1, scrY + scrR - 7, longPowerCol);
          Renderer::DrawFilledBox(scrX - scrR, scrY + scrR, scrX - scrR + 7, scrY + scrR + 1, longPowerCol);
          Renderer::DrawFilledBox(scrX + scrR - 7, scrY + scrR, scrX + scrR, scrY + scrR + 1, longPowerCol);
          Renderer::DrawFilledBox(scrX + scrR, scrY + scrR + 1, scrX + scrR + 1, scrY + scrR - 7, longPowerCol);
        }
      }
      if (bEnergyBars)
      {
        /* Power bars */
        Renderer::DrawFilledBox(scrX - scrR - 1, scrY + scrR + 2, scrX + scrR + 1, scrY + scrR + 5, 0xff020202);
        Renderer::DrawFilledBox(scrX - scrR, scrY + scrR + 3, scrX - scrR + damage, scrY + scrR + 4, longPowerCol);
      }

      /* Write the droid rank out */
      if (scrX + scrR > 0 && scrY + scrR > 0 && scrX - scrR < DISP_WIDTH() && scrY - scrR < DISP_HEIGHT)
      {
        drawDroidRank(psDroid);
        drawDroidSensorLock(psDroid);

        if (psDroid->droidType == DROID_COMMAND || (psDroid->psGroup != nullptr && psDroid->psGroup->type == GT_COMMAND))
          drawDroidCmndNo(psDroid);
        else if (psDroid->group != UINT8_MAX)
          drawDroidGroupNumber(psDroid);
      }

      if (bReloadBars)
        drawWeaponReloadBar((BASE_OBJECT *) psDroid, psDroid->asWeaps);
    }
  }

  /* Are we over an enemy droid */
  if (bMouseOverDroid && !bMouseOverOwnDroid)
  {
    if (mouseDown(MOUSE_RMB))
    {
      if (psClickedOn->player != selectedPlayer && psClickedOn->sDisplay.frameNumber == currentGameFrame)
      {
        psDroid = (DROID *) psClickedOn;
        //show resistance values if CTRL/SHIFT depressed
        if (ctrlShiftDown())
          if (psDroid->resistance)
            damage = PERCENT(psDroid->resistance, droidResistance(psDroid));
          else
            damage = 100;
        else
          damage = PERCENT(psDroid->body, psDroid->originalBody);

        if (damage > REPAIRLEV_HIGH)
          longPowerCol = 0xff00ff00;//green
        else if (damage > REPAIRLEV_LOW)
          longPowerCol = 0xffffff00;//yellow
        else
          longPowerCol = 0xffff0000;//red

        //show resistance values if CTRL/SHIFT depressed
        if (ctrlShiftDown())
          if (psDroid->resistance)
            mulH = MAKEFRACT(psDroid->resistance) / MAKEFRACT(droidResistance(psDroid));
          else
            mulH = 100;
        else
          mulH = MAKEFRACT(psDroid->body) / MAKEFRACT(psDroid->originalBody);
        damage = MAKEINT(mulH * MAKEFRACT(psDroid->sDisplay.screenR));

        if (damage > psDroid->sDisplay.screenR)
          damage = psDroid->sDisplay.screenR;
        damage *= 2;
        scrX = psDroid->sDisplay.screenX;
        scrY = psDroid->sDisplay.screenY;
        scrR = psDroid->sDisplay.screenR;

        /* Yeah, yeah yeah - hardcoded palette entries - need to change to #defined colour names */
        /* Three DFX clips properly right now - not sure if software does */
        if (scrX + scrR > 0 && scrY + scrR > 0 && scrX - scrR < DISP_WIDTH() && scrY - scrR < DISP_HEIGHT)
        {
          //we always want to show the enemy health/resistance as energyBar - AB 18/06/99
          /* Power bars */
          Renderer::DrawFilledBox(scrX - scrR - 1, scrY + scrR + 2, scrX + scrR + 1, scrY + scrR + 5, 0xff020202);
          Renderer::DrawFilledBox(scrX - scrR, scrY + scrR + 3, scrX - scrR + damage, scrY + scrR + 4, longPowerCol);
        }
      }
    }
  }

  for (uint32_t i = 0; i < MAX_PLAYERS; i++)
  {
    /* Go thru' all the droidss */
    for (DROID *psDroid : apsDroidLists[i])
    {
      if (i != selectedPlayer && !psDroid->died && psDroid->sDisplay.frameNumber == currentGameFrame)
      {
        /* If it's selected */
        if (psDroid->bTargetted && psDroid->visible[selectedPlayer] == UINT8_MAX)
        {
          psDroid->bTargetted = false;
          scrX = psDroid->sDisplay.screenX;
          scrY = psDroid->sDisplay.screenY - 8;
          uint32_t index = IMAGE_BLUE1 + getTimeValueRange(1020, 5);
          iV_DrawTransImage(IntImages, index, scrX, scrY);
        }
      }
    }
  }

  for (FEATURE *psFeature : apsFeatureLists[0])
  {
    if (!psFeature->died && psFeature->sDisplay.frameNumber == currentGameFrame)
    {
      if (psFeature->bTargetted)
      {
        psFeature->bTargetted = false;
        scrX = psFeature->sDisplay.screenX;
        scrY = psFeature->sDisplay.screenY - psFeature->sDisplay.imd->ymax / 4;
        iV_DrawTransImage(IntImages, getTargettingGfx(), scrX, scrY);
      }
    }
  }

  Renderer::SetDepthMode(DepthMode::TestAndWrite);
}

/* ---------------------------------------------------------------------------- */
void drawBuildingLines(void)
{
  iVector first, second;

  if (buildState == BUILD3D_VALID || buildState == BUILD3D_POS)
  {
    Renderer::SetDepthMode(DepthMode::AlwaysWrite);
    Renderer::SetFogEnabled(false);
    first.x = 1000;//buildSite.xTL * 128;
    first.y = 116;
    first.z = 1000;//buildSite.yTL * 128;

    second.x = 3000;//mouseTileX<<TILE_SHIFT;//buildSite.xBR * 128;
    second.y = 116;
    second.z = 3000;//mouseTileY<<TILE_SHIFT;//buildSite.yBR * 128;

    draw3dLine(&first, &second, Color::FROM_RGBA(rand() % 256, rand() % 256, rand() % 256, 255));

    Renderer::SetDepthMode(DepthMode::TestAndWrite);
  }
}

/* ---------------------------------------------------------------------------- */
#define GN_X_OFFSET (28)
#define GN_Y_OFFSET (17)

void drawDroidGroupNumber(DROID *psDroid)
{
  uint32_t id2;

  bool bDraw = true;

  uint16_t id = id2 = UINT32_MAX;

  /* Is the unit in a group? */
  if (psDroid->psGroup && psDroid->psGroup->type == GT_COMMAND)
    id2 = IMAGE_GN_STAR;
  //else
  {
    switch (psDroid->group)
    {
      case 0:
        id = IMAGE_GN_0;
        break;
      case 1:
        id = IMAGE_GN_1;
        break;
      case 2:
        id = IMAGE_GN_2;
        break;
      case 3:
        id = IMAGE_GN_3;
        break;
      case 4:
        id = IMAGE_GN_4;
        break;
      case 5:
        id = IMAGE_GN_5;
        break;
      case 6:
        id = IMAGE_GN_6;
        break;
      case 7:
        id = IMAGE_GN_7;
        break;
      case 8:
        id = IMAGE_GN_8;
        break;
      case 9:
        id = IMAGE_GN_9;
        break;
      default:
        bDraw = false;
        break;
    }
  }
  if (bDraw)
  {
    int32_t xShift = GN_X_OFFSET;// yeah yeah, I know
    int32_t yShift = GN_Y_OFFSET;
    xShift = xShift * pie_GetResScalingFactor() / 100;
    yShift = yShift * pie_GetResScalingFactor() / 100;
    iV_DrawTransImage(IntImages, id, psDroid->sDisplay.screenX - xShift, psDroid->sDisplay.screenY + yShift);
    if (id2 != UINT32_MAX)
      iV_DrawTransImage(IntImages, id2, psDroid->sDisplay.screenX - xShift, psDroid->sDisplay.screenY + yShift - 8);
  }
}

/* ---------------------------------------------------------------------------- */
void drawDroidCmndNo(DROID *psDroid)
{
  uint32_t id2;

  bool bDraw = true;

  uint16_t id = id2 = UINT32_MAX;

  id2 = IMAGE_GN_STAR;
  int32_t index = INT32_MAX;
  if (psDroid->droidType == DROID_COMMAND)
    index = cmdDroidGetIndex(psDroid);
  else if (psDroid->psGroup && psDroid->psGroup->type == GT_COMMAND)
    index = cmdDroidGetIndex(psDroid->psGroup->psCommander);
  switch (index)
  {
    case 1:
      id = IMAGE_GN_1;
      break;
    case 2:
      id = IMAGE_GN_2;
      break;
    case 3:
      id = IMAGE_GN_3;
      break;
    case 4:
      id = IMAGE_GN_4;
      break;
    case 5:
      id = IMAGE_GN_5;
      break;
    case 6:
      id = IMAGE_GN_6;
      break;
    case 7:
      id = IMAGE_GN_7;
      break;
    case 8:
      id = IMAGE_GN_8;
      break;
    case 9:
      id = IMAGE_GN_9;
      break;
    default:
      bDraw = false;
      break;
  }

  if (bDraw)
  {
    int32_t xShift = GN_X_OFFSET;// yeah yeah, I know
    int32_t yShift = GN_Y_OFFSET;
    xShift = xShift * pie_GetResScalingFactor() / 100;
    yShift = yShift * pie_GetResScalingFactor() / 100;
    iV_DrawTransImage(IntImages, id2, psDroid->sDisplay.screenX - xShift - 6, psDroid->sDisplay.screenY + yShift);
    iV_DrawTransImage(IntImages, id, psDroid->sDisplay.screenX - xShift, psDroid->sDisplay.screenY + yShift);
  }
}

/* ---------------------------------------------------------------------------- */

/* ---------------------------------------------------------------------------- */
void draw3dLine(iVector *src, iVector *dest, uint32_t col)
{
  iVector null, vec;
  iPoint srcS, destS;

  null.x = null.y = null.z = 0;
  vec.x = src->x - g_player.p.x - terrainMidX * TILE_UNITS;
  vec.z = terrainMidY * TILE_UNITS - (src->z - g_player.p.z);
  vec.y = src->y;

  Transform::Push();

  /* Translate */
  Transform::Translate(vec.x, vec.y, vec.z);
  rx = g_player.p.x & TILE_UNITS - 1;
  rz = g_player.p.z & TILE_UNITS - 1;

  /* Translate */
  Transform::Translate(rx, 0, -rz);

  /* Project - no rotation being done */
  pie_RotProj(&null, &srcS);
  Transform::Pop();

  vec.x = dest->x - g_player.p.x - terrainMidX * TILE_UNITS;
  vec.z = terrainMidY * TILE_UNITS - (dest->z - g_player.p.z);
  vec.y = dest->y;

  iV_MatrixBegin();

  /* Translate */
  Transform::Translate(vec.x, vec.y, vec.z);
  rx = g_player.p.x & TILE_UNITS - 1;
  rz = g_player.p.z & TILE_UNITS - 1;

  /* Translate */
  Transform::Translate(rx, 0, -rz);

  /* Project - no rotation being done */
  pie_RotProj(&null, &destS);
  Transform::Pop();

  iV_Line(srcS.x, srcS.y, destS.x, destS.y, col);
}

/*	Get the onscreen corrdinates of a droid - so we can draw a bounding box - this need to be severely
	speeded up and the accuracy increased to allow variable size bouding boxes */
void calcScreenCoords(DROID *psDroid)
{
  //BOOL	setMouse = FALSE;
  int32_t centY, centZ;
  int32_t cX, cY;
  uint32_t radius;
  POINT pt;

  /* Ennsure correct context */
  pie_SETUP_ROTATE_PROJECT;

  /* which IMD are we using? */
  iIMDShape *imd = psDroid->sDisplay.imd;

  /* Get it's absolute dimensions */
  int32_t centX = centY = centZ = 0;

  /* How big a box do we want - will ultimately be calculated using xmax, ymax, zmax etc */
  if (psDroid->droidType == DROID_TRANSPORTER)
    radius = 45;
  else
    radius = 22;

  radius = radius * pie_GetResScalingFactor() / 100;

  /* Pop matrices and get the screen corrdinates */
  pie_ROTATE_PROJECT(centX, centY, centZ, cX, cY);

  /* Deselect all the droids if we've released the drag box */
  if (dragBox3D.status == DRAG_RELEASED)
  {
    pt.x = cX;
    pt.y = cY;
    if (inQuad(&pt, &dragQuad) && psDroid->player == selectedPlayer)
    {
      //don't allow Transporter Droids to be selected here
      //unless we're in multiPlayer mode!!!!
      if (psDroid->droidType != DROID_TRANSPORTER || bMultiPlayer)
        dealWithDroidSelect(psDroid, true);
    }
    /*				psDroid->selected = TRUE;
    if (bInTutorial)
    {
      psCBSelectedDroid = psDroid;
      eventFireCallbackTrigger(CALL_DROID_SELECTED);
      psCBSelectedDroid = NULL;
    }*/
  }
  cY -= 4;
  /* Store away the screen coordinates so we can select the droids without doing a trasform */
  psDroid->sDisplay.screenX = cX;
  psDroid->sDisplay.screenY = cY;
  psDroid->sDisplay.screenR = radius;
}

void preprocessTiles(void)
{
  uint32_t i, j;
  uint32_t left, right, up, down, size;
  //UDWORD	tileCount;

  /* Set up the highlights if we're putting down a wall */
  if (wallDrag.status == DRAG_PLACING || wallDrag.status == DRAG_DRAGGING)
  {
    /* Ensure the start point is always shown */
    SET_TILE_HIGHLIGHT(mapTile(wallDrag.x1, wallDrag.y1));
    if (wallDrag.x1 == wallDrag.x2 || wallDrag.y1 == wallDrag.y2)
    {
      /* First process the ones inside the wall dragging area */
      left = std::min(wallDrag.x1, wallDrag.x2);
      right = std::max(wallDrag.x1, wallDrag.x2) + 1;
      up = std::min(wallDrag.y1, wallDrag.y2);
      down = std::max(wallDrag.y1, wallDrag.y2) + 1;

      for (i = left; i < right; i++)
        for (j = up; j < down; j++)
          SET_TILE_HIGHLIGHT(mapTile(i, j));
    }
  }
  else
    /* Only bother if we're placing a building */
    if (buildState == BUILD3D_VALID || buildState == BUILD3D_POS)
    {
      /* Now do the ones inside the building highlight */
      left = buildSite.xTL;
      right = buildSite.xBR + 1;
      up = buildSite.yTL;
      down = buildSite.yBR + 1;

      for (i = left; i < right; i++)
        for (j = up; j < down; j++)
          SET_TILE_HIGHLIGHT(mapTile(i, j));
      //				tileCount++;
      //				averageHeight+=map_TileHeight(i,j);
    }

    //don't display until we're releasing this feature in an update!
#ifndef DISABLE_BUILD_QUEUE
  if (intBuildSelectMode())
  {
    //and there may be multiple building sites that need highlighting - AB 26/04/99
    if (ctrlShiftDown())
    //this just highlights the current interface selected unit
    //psObj = getCurrentSelected();
    //if (psObj && psObj->type == OBJ_DROID)

    {
      //this highlights ALL constructor units' build sites
      for (DROID *psDroid : apsDroidLists[selectedPlayer])
      {
        //psDroid = (DROID *)psObj;
        if (psDroid->droidType == DROID_CONSTRUCT || psDroid->droidType == DROID_CYBORG_CONSTRUCT)
        {
          //draw the current build site if its a line of structures
          if (psDroid->order == DORDER_LINEBUILD)
          {
            left = psDroid->orderX >> TILE_SHIFT;
            right = (psDroid->orderX2 >> TILE_SHIFT) + 1;
            if (left > right)
            {
              size = left;
              left = right;
              right = size;
            }
            up = psDroid->orderY >> TILE_SHIFT;
            down = (psDroid->orderY2 >> TILE_SHIFT) + 1;
            if (up > down)
            {
              size = up;
              up = down;
              down = size;
            }
            //hilight the tiles
            for (i = left; i < right; i++)
              for (j = up; j < down; j++)
                SET_TILE_HIGHLIGHT(mapTile(i, j));
          }
          //now look thru' the list of orders to see if more building sites
          for (int32_t order = 0; order < psDroid->listSize; order++)
          {
            if (psDroid->asOrderList[order].order == DORDER_BUILD)
            {
              //set up coords for tiles
              size = static_cast<STRUCTURE_STATS *>(psDroid->asOrderList[order].psOrderTarget)->baseWidth;
              left = (psDroid->asOrderList[order].x >> TILE_SHIFT) - size / 2;
              right = left + size;
              size = static_cast<STRUCTURE_STATS *>(psDroid->asOrderList[order].psOrderTarget)->baseBreadth;
              up = (psDroid->asOrderList[order].y >> TILE_SHIFT) - size / 2;
              down = up + size;
              //hilight the tiles
              for (i = left; i < right; i++)
                for (j = up; j < down; j++)
                  SET_TILE_HIGHLIGHT(mapTile(i, j));
            }
            else if (psDroid->asOrderList[order].order == DORDER_LINEBUILD)
            {
              //need to highlight the length of the wall
              left = psDroid->asOrderList[order].x >> TILE_SHIFT;
              right = psDroid->asOrderList[order].x2 >> TILE_SHIFT;
              if (left > right)
              {
                size = left;
                left = right;
                right = size;
              }
              up = psDroid->asOrderList[order].y >> TILE_SHIFT;
              down = psDroid->asOrderList[order].y2 >> TILE_SHIFT;
              if (up > down)
              {
                size = up;
                up = down;
                down = size;
              }
              //hilight the tiles
              for (i = left; i <= right; i++)
                for (j = up; j <= down; j++)
                  SET_TILE_HIGHLIGHT(mapTile(i, j));
            }
          }
        }
      }
    }
  }
#endif
  //	if(tileCount)
  //	{

  //		averageHeight = averageHeight/tileCount;
  //	}
}

//this never gets called!
/*void	postprocessTiles(void)
{
UDWORD	i,j;
UDWORD	left,right,up,down;
MAPTILE	*psTile;

	// Clear the highlights if we're putting down a wall
	if(wallDrag.status == DRAG_PLACING || wallDrag.status == DRAG_DRAGGING)
	{
		// Only show valid walls
		if( (wallDrag.x1 == wallDrag.x2) || (wallDrag.y1 == wallDrag.y2) )
		{
			// First process the ones inside the wall dragging area
			left = min(wallDrag.x1,wallDrag.x2);
			right = max(wallDrag.x1,wallDrag.x2);
			up = min(wallDrag.y1,wallDrag.y2);
			down = max(wallDrag.y1,wallDrag.y2);

			for(i=left; i<right; i++)
			{
				for(j=up; j<down; j++)
				{
					psTile = mapTile(i,j);
					CLEAR_TILE_HIGHLIGHT(psTile);
				}
			}
		}
	}
	// Now do the ones inside the building highlight
	left = buildSite.xTL;
	right = buildSite.xBR;
	up = buildSite.yTL;
	down = buildSite.yBR;
	
	for(i=left; i<right; i++)
	{
		for(j=up; j<down; j++)
		{
			psTile = mapTile(i,j);
			CLEAR_TILE_HIGHLIGHT(psTile);
		}
	}
}*/

/* This is slow - speed it up */

void locateMouse(void)
{
  POINT pt;
  QUAD quad;
  int32_t nearestZ = INT32_MAX;
  //UDWORD	bX,bY;

  pt.x = mX;
  pt.y = mY;
  for (uint32_t i = 0; i < visibleXTiles; i++)
  {
    for (uint32_t j = 0; j < visibleYTiles; j++)
    {
      bool bWaterTile = tileScreenInfo[i][j].bWater;

      int32_t tileZ = bWaterTile ? tileScreenInfo[i][j].wz : tileScreenInfo[i][j].sz;
      if (tileZ <= nearestZ)
      {
        quad.coords[0].x = bWaterTile ? tileScreenInfo[i][j].wx : tileScreenInfo[i][j].sx;
        quad.coords[0].y = bWaterTile ? tileScreenInfo[i][j].wy : tileScreenInfo[i][j].sy;

        quad.coords[1].x = bWaterTile ? tileScreenInfo[i][j + 1].wx : tileScreenInfo[i][j + 1].sx;
        quad.coords[1].y = bWaterTile ? tileScreenInfo[i][j + 1].wy : tileScreenInfo[i][j + 1].sy;

        quad.coords[2].x = bWaterTile ? tileScreenInfo[i + 1][j + 1].wx : tileScreenInfo[i + 1][j + 1].sx;
        quad.coords[2].y = bWaterTile ? tileScreenInfo[i + 1][j + 1].wy : tileScreenInfo[i + 1][j + 1].sy;

        quad.coords[3].x = bWaterTile ? tileScreenInfo[i + 1][j].wx : tileScreenInfo[i + 1][j].sx;
        quad.coords[3].y = bWaterTile ? tileScreenInfo[i + 1][j].wy : tileScreenInfo[i + 1][j].sy;

        /* We've got a match for our mouse coords */
        if (inQuad(&pt, &quad))
        {
          mouseTileX = playerXTile + j;
          mouseTileY = playerZTile + i;
          if (mouseTileX < 0)
            mouseTileX = 0;
          if (mouseTileX > mapWidth - 1)
            mouseTileX = mapWidth - 1;
          if (mouseTileY < 0)
            mouseTileY = 0;
          if (mouseTileY > mapHeight - 1)
            mouseTileY = mapHeight - 1;

          tile3dX = playerXTile + j;
          tile3dY = playerZTile + i;
          if (tile3dX > 0 && tile3dY > 0 && tile3dX <= mapWidth - 1 && tile3dY <= mapHeight - 1)

            tile3dOver = mapTile(tile3dX, tile3dY);
          /* Store away z value */
          nearestZ = tileZ;
        }
      }
    }
  }
}

/*
This needs to be dumped into IVIS - shouldn't be in here - Alex
*/
void scaleMatrix(uint32_t percent)
{
  if (percent == 100)
    return;

  float scaleFactor = static_cast<float>(percent) / 100.0f;

  // Use Transform::Scale for clean API
  Transform::Scale(scaleFactor);
}

/* Flattens an imd to the landscape and handles 4 different rotations */
iIMDShape *flattenImd(iIMDShape *imd, uint32_t structX, uint32_t structY, uint32_t direction)
{
  uint32_t i;
  uint32_t pointHeight;
  int32_t shift;

  // CHECK WHETHER THE NUMBER OF POINTS IN THE IMD WILL FIT IN THE ARRAY

  ASSERT_TEXT(imd->npoints < MAX_FLATTEN_POINTS, "flattenImd: too many points in the PIE to flatten it");

  /* Get a copy of the points */
  memcpy(alteredPoints, imd->points, imd->npoints * sizeof(iVector));
  /* Get the height of the centre point for reference */
  uint32_t centreHeight = map_Height(structX, structY);
  /* Now we go through the shape looking for vertices on the edge */
  /* Flip reference coords if we're on a vertical wall */

  /* Little hack below 'cos sometimes they're not exactly 90 degree alligned. */
  direction /= 90;
  direction *= 90;

  switch (direction)
  {
    case 0:
      for (i = 0; i < static_cast<uint32_t>(imd->npoints); i++)
      {
        if (fabs(alteredPoints[i].x) >= 63 || fabs(alteredPoints[i].z) >= 63)
        {
          pointHeight = map_Height(structX + alteredPoints[i].x, structY - alteredPoints[i].z);
          shift = centreHeight - pointHeight;
          alteredPoints[i].y -= shift - 4;
        }
      }
      break;
    case 90:
      for (i = 0; i < static_cast<uint32_t>(imd->npoints); i++)
      {
        if (fabs(alteredPoints[i].x) >= 63 || fabs(alteredPoints[i].z) >= 63)
        {
          pointHeight = map_Height(structX - alteredPoints[i].z, structY - alteredPoints[i].x);
          shift = centreHeight - pointHeight;
          alteredPoints[i].y -= shift - 4;
        }
      }
      break;

    case 180:
      for (i = 0; i < static_cast<uint32_t>(imd->npoints); i++)
      {
        if (fabs(alteredPoints[i].x) >= 63 || fabs(alteredPoints[i].z) >= 63)
        {
          pointHeight = map_Height(structX - alteredPoints[i].x, structY + alteredPoints[i].z);
          shift = centreHeight - pointHeight;
          alteredPoints[i].y -= shift - 4;
        }
      }
      break;
    case 270:
      for (i = 0; i < static_cast<uint32_t>(imd->npoints); i++)
      {
        if (fabs(alteredPoints[i].x) >= 63 || fabs(alteredPoints[i].z) >= 63)
        {
          pointHeight = map_Height(structX + alteredPoints[i].z, structY + alteredPoints[i].x);
          shift = centreHeight - pointHeight;
          alteredPoints[i].y -= shift - 4;
        }
      }
      break;

    default:
      Fatal("Weirdy direction for a structure in renderWall");
  }
  imd->points = alteredPoints;
  return imd;
}

void getDefaultColours(void)
{
  defaultColours.red = iV_PaletteNearestColour(255, 0, 0);
  defaultColours.green = iV_PaletteNearestColour(0, 255, 0);
  defaultColours.blue = iV_PaletteNearestColour(0, 0, 255);
  defaultColours.yellow = iV_PaletteNearestColour(255, 255, 0);
  defaultColours.purple = iV_PaletteNearestColour(255, 0, 255);
  defaultColours.cyan = iV_PaletteNearestColour(0, 255, 255);
  defaultColours.black = iV_PaletteNearestColour(0, 0, 0);
  defaultColours.white = iV_PaletteNearestColour(255, 255, 255);
}

#ifdef JOHN
//#define SHOW_ZONES
//#define SHOW_GATEWAYS
#endif

/* New improved (and much faster) tile drawer */

void drawTerrainTile(uint32_t i, uint32_t j)//hardware only
{
  int32_t actualX, actualY;
  MAPTILE *psTile;
  bool bOutlined;
  uint32_t tileNumber;
  uint32_t renderFlag;
  iPoint offset;
  PIEVERTEX aVrts[3];
  BYTE oldColours[4];
  uint32_t oldColoursWord[4];
#if defined(SHOW_ZONES) || defined(SHOW_GATEWAYS)
  int32_t zone;
#endif

  /* Get the correct tile index for the x coordinate */
  actualX = playerXTile + j;
  /* Get the correct tile index for the y coordinate */
  actualY = playerZTile + i;

  //	ASSERT_TEXT(actualX<mapWidth,"X Coordinate invalid in tile draw"));
  //	ASSERT_TEXT(actualY<mapWidth,"Y Coordinate invalid in tile draw"));

#ifdef SHOW_ZONES
  zone = 0;
#endif

  /* Let's just get out now if we're not supposed to draw it */
  if (actualX<0 || actualY<0 || actualX> mapWidth - 1 || actualY> mapHeight - 1)
  {
    psTile = &edgeTile;
    CLEAR_TILE_HIGHLIGHT(psTile);
  }
  else
  {
    psTile = mapTile(actualX, actualY);
#ifdef SHOW_ZONES
    if (!fpathBlockingTile(actualX, actualY) || TERRAIN_TYPE(psTile) == TER_WATER) zone = gwGetZone(actualX, actualY);
#endif
#ifdef SHOW_GATEWAYS
    if (psTile->tileInfoBits & BITS_GATEWAY) zone = gwGetZone(actualX, actualY);
#endif
  }

  if (!TILE_DRAW(psTile))
    /* This tile isn't being drawn */
    return;
  /* what tile texture number is it? */
  tileNumber = psTile->texture;

  // If it's a water tile then force it to be the river bed texture.
  if (TERRAIN_TYPE(psTile) == TER_WATER)
    tileNumber = RiverBedTileID;

#if defined(SHOW_ZONES)
  if (zone != 0) tileNumber = zone;
#elif defined(SHOW_GATEWAYS)
  if (psTile->tileInfoBits & BITS_GATEWAY)
    tileNumber = 55;//zone;
#endif

  /* Is the tile highlighted? Perhaps because there's a building foundation on it */
  bOutlined = false;
  if (TILE_HIGHLIGHT(psTile))
  {
    /* Clear it for next time round */
    CLEAR_TILE_HIGHLIGHT(psTile);
    bOutlined = true;
    //set tilenumber
    //		tileNumber = FOUNDATION_TEXTURE;
    if (i < LAND_XGRD - 1 && j < LAND_YGRD - 1)// FIXME
    {
      if (outlineColour3D == outlineOK3D)
      {
        oldColoursWord[0] = tileScreenInfo[i + 0][j + 0].light.argb;
        oldColoursWord[1] = tileScreenInfo[i + 0][j + 1].light.argb;
        oldColoursWord[2] = tileScreenInfo[i + 1][j + 1].light.argb;
        oldColoursWord[3] = tileScreenInfo[i + 1][j + 0].light.argb;
        /*
        tileScreenInfo[i+0][j+0].light.argb = 0x00f0f0f0;
        tileScreenInfo[i+0][j+1].light.argb = 0x00f0f0f0;
        tileScreenInfo[i+1][j+1].light.argb = 0x00f0f0f0;
        tileScreenInfo[i+1][j+0].light.argb = 0x00f0f0f0;
        */
        tileScreenInfo[i + 0][j + 0].light.byte.b = 255;
        tileScreenInfo[i + 0][j + 1].light.byte.b = 255;
        tileScreenInfo[i + 1][j + 1].light.byte.b = 255;
        tileScreenInfo[i + 1][j + 0].light.byte.b = 255;

        tileScreenInfo[i + 0][j + 0].light.byte.g = 255;
        tileScreenInfo[i + 0][j + 1].light.byte.g = 255;
        tileScreenInfo[i + 1][j + 1].light.byte.g = 255;
        tileScreenInfo[i + 1][j + 0].light.byte.g = 255;

        tileScreenInfo[i + 0][j + 0].light.byte.r = 255;
        tileScreenInfo[i + 0][j + 1].light.byte.r = 255;
        tileScreenInfo[i + 1][j + 1].light.byte.r = 255;
        tileScreenInfo[i + 1][j + 0].light.byte.r = 255;
      }
      else
      {
        oldColours[0] = tileScreenInfo[i + 0][j + 0].light.byte.r;
        oldColours[1] = tileScreenInfo[i + 0][j + 1].light.byte.r;
        oldColours[2] = tileScreenInfo[i + 1][j + 1].light.byte.r;
        oldColours[3] = tileScreenInfo[i + 1][j + 0].light.byte.r;
        tileScreenInfo[i + 0][j + 0].light.byte.r = 255;
        tileScreenInfo[i + 0][j + 1].light.byte.r = 255;
        tileScreenInfo[i + 1][j + 1].light.byte.r = 255;
        tileScreenInfo[i + 1][j + 0].light.byte.r = 255;
      }
    }
  }

  /* 3dfx is pre stored and indexed */
  pie_SetTexturePage(tileTexInfo[tileNumber & TILE_NUMMASK].texPage);

  /* set up the texture size info */
  renderFlag = 0;
  offset.x = tileTexInfo[tileNumber & TILE_NUMMASK].xOffset * 64;
  offset.y = tileTexInfo[tileNumber & TILE_NUMMASK].yOffset * 64;

  /* Check for rotations and flips - this sets up the coordinates for texturing */
  flipsAndRots(tileNumber & ~TILE_NUMMASK);

  tileScreenInfo[i + 0][j + 0].tu = static_cast<uint16_t>(psP1->x + offset.x);
  tileScreenInfo[i + 0][j + 0].tv = static_cast<uint16_t>(psP1->y + offset.y);

  tileScreenInfo[i + 0][j + 1].tu = static_cast<uint16_t>(psP2->x + offset.x);
  tileScreenInfo[i + 0][j + 1].tv = static_cast<uint16_t>(psP2->y + offset.y);

  tileScreenInfo[i + 1][j + 1].tu = static_cast<uint16_t>(psP3->x + offset.x);
  tileScreenInfo[i + 1][j + 1].tv = static_cast<uint16_t>(psP3->y + offset.y);

  tileScreenInfo[i + 1][j + 0].tu = static_cast<uint16_t>(psP4->x + offset.x);
  tileScreenInfo[i + 1][j + 0].tv = static_cast<uint16_t>(psP4->y + offset.y);

  // (DX12) Submit the tile's two triangles to the GPU world path using the
  // stored model-space corners; the vertex shader transforms and projects.
  if (Renderer::GetRenderMode() == Renderer::RenderMode::DX12)
  {
    auto corner = [&](int ci, int cj) -> DX12DrawLayer::World3DVertex {
      const SVMESH& m = tileScreenInfo[ci][cj];
      return {static_cast<float>(m.mx), static_cast<float>(m.my), static_cast<float>(m.mz),
              m.light.argb, static_cast<float>(m.tu), static_cast<float>(m.tv)};
    };

    DX12DrawLayer::World3DVertex tri[6];
    if (TRI_FLIPPED(psTile))
    {
      tri[0] = corner(i + 0, j + 0);
      tri[1] = corner(i + 0, j + 1);
      tri[2] = corner(i + 1, j + 0);
      tri[3] = corner(i + 0, j + 1);
      tri[4] = corner(i + 1, j + 1);
      tri[5] = corner(i + 1, j + 0);
    }
    else
    {
      tri[0] = corner(i + 0, j + 0);
      tri[1] = corner(i + 0, j + 1);
      tri[2] = corner(i + 1, j + 1);
      tri[3] = corner(i + 0, j + 0);
      tri[4] = corner(i + 1, j + 1);
      tri[5] = corner(i + 1, j + 0);
    }
    DX12DrawLayer::DrawWorldGeometry(tri, 6, &g_terrainModelView.m[0][0],
                                    tileTexInfo[tileNumber & TILE_NUMMASK].texPage,
                                    DX12DrawLayer::BlendMode::Opaque);
    return;
  }

  /* The first triangle */
  if (TRI_FLIPPED(psTile))
  {
    memcpy(&aVrts[0], &tileScreenInfo[i + 0][j + 0], sizeof(PIEVERTEX));
    memcpy(&aVrts[1], &tileScreenInfo[i + 0][j + 1], sizeof(PIEVERTEX));
    memcpy(&aVrts[2], &tileScreenInfo[i + 1][j + 0], sizeof(PIEVERTEX));
    pie_DrawPoly(3, aVrts, tileTexInfo[tileNumber & TILE_NUMMASK].texPage, nullptr);
  }
  else
  {
    memcpy(&aVrts[0], &tileScreenInfo[i + 0][j + 0], sizeof(PIEVERTEX));
    memcpy(&aVrts[1], &tileScreenInfo[i + 0][j + 1], sizeof(PIEVERTEX));
    memcpy(&aVrts[2], &tileScreenInfo[i + 1][j + 1], sizeof(PIEVERTEX));
    pie_DrawPoly(3, aVrts, tileTexInfo[tileNumber & TILE_NUMMASK].texPage, nullptr);
  }

  /* The second triangle */
  if (TRI_FLIPPED(psTile))
  {
    memcpy(&aVrts[0], &tileScreenInfo[i + 0][j + 1], sizeof(PIEVERTEX));
    memcpy(&aVrts[1], &tileScreenInfo[i + 1][j + 1], sizeof(PIEVERTEX));
    memcpy(&aVrts[2], &tileScreenInfo[i + 1][j + 0], sizeof(PIEVERTEX));
    pie_DrawPoly(3, aVrts, tileTexInfo[tileNumber & TILE_NUMMASK].texPage, nullptr);
  }
  else
  {
    memcpy(&aVrts[0], &tileScreenInfo[i + 0][j + 0], sizeof(PIEVERTEX));
    memcpy(&aVrts[1], &tileScreenInfo[i + 1][j + 1], sizeof(PIEVERTEX));
    memcpy(&aVrts[2], &tileScreenInfo[i + 1][j + 0], sizeof(PIEVERTEX));
    pie_DrawPoly(3, aVrts, tileTexInfo[tileNumber & TILE_NUMMASK].texPage, nullptr);
  }

  /* Outline the tile if necessary */
  if (terrainOutline)
  {
    iV_Line(tileScreenInfo[i + 0][j + 0].sx, tileScreenInfo[i + 0][j + 0].sy, tileScreenInfo[i + 0][j + 1].sx,
            tileScreenInfo[i + 0][j + 1].sy, 255);
    iV_Line(tileScreenInfo[i + 0][j + 1].sx, tileScreenInfo[i + 0][j + 1].sy, tileScreenInfo[i + 1][j + 1].sx,
            tileScreenInfo[i + 1][j + 1].sy, 255);
    iV_Line(tileScreenInfo[i + 1][j + 1].sx, tileScreenInfo[i + 1][j + 1].sy, tileScreenInfo[i + 1][j + 0].sx,
            tileScreenInfo[i + 1][j + 0].sy, 255);
    iV_Line(tileScreenInfo[i + 1][j + 0].sx, tileScreenInfo[i + 1][j + 0].sy, tileScreenInfo[i + 0][j + 0].sx,
            tileScreenInfo[i + 0][j + 0].sy, 255);
  }

  if (bOutlined)
  {
    if (outlineColour3D == outlineOK3D)
    {
      tileScreenInfo[i + 0][j + 0].light.argb = oldColoursWord[0];
      tileScreenInfo[i + 0][j + 1].light.argb = oldColoursWord[1];
      tileScreenInfo[i + 1][j + 1].light.argb = oldColoursWord[2];
      tileScreenInfo[i + 1][j + 0].light.argb = oldColoursWord[3];
    }
    else
    {
      tileScreenInfo[i + 0][j + 0].light.byte.r = oldColours[0];
      tileScreenInfo[i + 0][j + 1].light.byte.r = oldColours[1];
      tileScreenInfo[i + 1][j + 1].light.byte.r = oldColours[2];
      tileScreenInfo[i + 1][j + 0].light.byte.r = oldColours[3];
    }
  }
}

// Render a water edge tile.
//
void drawTerrainWEdgeTile(uint32_t i, uint32_t j)
{
  MAPTILE *psTile;
  iPoint offset;
  PIEVERTEX aVrts[3];

  /* Get the correct tile index for the x coordinate */
  uint32_t actualX = playerXTile + j;
  /* Get the correct tile index for the y coordinate */
  uint32_t actualY = playerZTile + i;

  /* Let's just get out now if we're not supposed to draw it */
  if (actualX<0 || actualY<0 || actualX> mapWidth - 1 || actualY> mapHeight - 1)
  {
    psTile = &edgeTile;
    CLEAR_TILE_HIGHLIGHT(psTile);
  }
  else
    psTile = mapTile(actualX, actualY);

  /* what tile texture number is it? */
  uint32_t tileNumber = psTile->texture;

  /* 3dfx is pre stored and indexed */
  pie_SetTexturePage(tileTexInfo[tileNumber & TILE_NUMMASK].texPage);

  /* set up the texture size info */
  uint32_t renderFlag = 0;
  offset.x = tileTexInfo[tileNumber & TILE_NUMMASK].xOffset * 64;
  offset.y = tileTexInfo[tileNumber & TILE_NUMMASK].yOffset * 64;

  /* Check for rotations and flips - this sets up the coordinates for texturing */
  flipsAndRots(tileNumber & ~TILE_NUMMASK);

  tileScreenInfo[i + 0][j + 0].tu = static_cast<uint16_t>(psP1->x + offset.x);
  tileScreenInfo[i + 0][j + 0].tv = static_cast<uint16_t>(psP1->y + offset.y);

  tileScreenInfo[i + 0][j + 1].tu = static_cast<uint16_t>(psP2->x + offset.x);
  tileScreenInfo[i + 0][j + 1].tv = static_cast<uint16_t>(psP2->y + offset.y);

  tileScreenInfo[i + 1][j + 1].tu = static_cast<uint16_t>(psP3->x + offset.x);
  tileScreenInfo[i + 1][j + 1].tv = static_cast<uint16_t>(psP3->y + offset.y);

  tileScreenInfo[i + 1][j + 0].tu = static_cast<uint16_t>(psP4->x + offset.x);
  tileScreenInfo[i + 1][j + 0].tv = static_cast<uint16_t>(psP4->y + offset.y);

  // (DX12) Submit the opaque water-edge tile to the GPU world path from the
  // stored model-space water corners (wmx/wmy/wmz).
  if (Renderer::GetRenderMode() == Renderer::RenderMode::DX12)
  {
    auto ecorner = [&](int ci, int cj) -> DX12DrawLayer::World3DVertex {
      const SVMESH& m = tileScreenInfo[ci][cj];
      return {static_cast<float>(m.wmx), static_cast<float>(m.wmy), static_cast<float>(m.wmz),
              m.light.argb, static_cast<float>(m.tu), static_cast<float>(m.tv)};
    };

    DX12DrawLayer::World3DVertex tri[6];
    if (TRI_FLIPPED(psTile))
    {
      tri[0] = ecorner(i + 0, j + 0);
      tri[1] = ecorner(i + 0, j + 1);
      tri[2] = ecorner(i + 1, j + 0);
      tri[3] = ecorner(i + 0, j + 1);
      tri[4] = ecorner(i + 1, j + 1);
      tri[5] = ecorner(i + 1, j + 0);
    }
    else
    {
      tri[0] = ecorner(i + 0, j + 0);
      tri[1] = ecorner(i + 0, j + 1);
      tri[2] = ecorner(i + 1, j + 1);
      tri[3] = ecorner(i + 0, j + 0);
      tri[4] = ecorner(i + 1, j + 1);
      tri[5] = ecorner(i + 1, j + 0);
    }
    DX12DrawLayer::DrawWorldGeometry(tri, 6, &g_terrainModelView.m[0][0],
                                    tileTexInfo[tileNumber & TILE_NUMMASK].texPage,
                                    DX12DrawLayer::BlendMode::Opaque);
    return;
  }

  /* The first triangle */
  if (TRI_FLIPPED(psTile))
  {
    memcpy(&aVrts[0], &tileScreenInfo[i + 0][j + 0], sizeof(PIEVERTEX));
    aVrts[0].sx = tileScreenInfo[i + 0][j + 0].wx;
    aVrts[0].sy = tileScreenInfo[i + 0][j + 0].wy;
    aVrts[0].sz = tileScreenInfo[i + 0][j + 0].wz - WATER_EDGE_ZOFFSET;
    memcpy(&aVrts[1], &tileScreenInfo[i + 0][j + 1], sizeof(PIEVERTEX));
    aVrts[1].sx = tileScreenInfo[i + 0][j + 1].wx;
    aVrts[1].sy = tileScreenInfo[i + 0][j + 1].wy;
    aVrts[1].sz = tileScreenInfo[i + 0][j + 1].wz - WATER_EDGE_ZOFFSET;
    memcpy(&aVrts[2], &tileScreenInfo[i + 1][j + 0], sizeof(PIEVERTEX));
    aVrts[2].sx = tileScreenInfo[i + 1][j + 0].wx;
    aVrts[2].sy = tileScreenInfo[i + 1][j + 0].wy;
    aVrts[2].sz = tileScreenInfo[i + 1][j + 0].wz - WATER_EDGE_ZOFFSET;
    pie_DrawPoly(3, aVrts, tileTexInfo[tileNumber & TILE_NUMMASK].texPage, nullptr);
  }
  else
  {
    memcpy(&aVrts[0], &tileScreenInfo[i + 0][j + 0], sizeof(PIEVERTEX));
    aVrts[0].sx = tileScreenInfo[i + 0][j + 0].wx;
    aVrts[0].sy = tileScreenInfo[i + 0][j + 0].wy;
    aVrts[0].sz = tileScreenInfo[i + 0][j + 0].wz - WATER_EDGE_ZOFFSET;
    memcpy(&aVrts[1], &tileScreenInfo[i + 0][j + 1], sizeof(PIEVERTEX));
    aVrts[1].sx = tileScreenInfo[i + 0][j + 1].wx;
    aVrts[1].sy = tileScreenInfo[i + 0][j + 1].wy;
    aVrts[1].sz = tileScreenInfo[i + 0][j + 1].wz - WATER_EDGE_ZOFFSET;
    memcpy(&aVrts[2], &tileScreenInfo[i + 1][j + 1], sizeof(PIEVERTEX));
    aVrts[2].sx = tileScreenInfo[i + 1][j + 1].wx;
    aVrts[2].sy = tileScreenInfo[i + 1][j + 1].wy;
    aVrts[2].sz = tileScreenInfo[i + 1][j + 1].wz - WATER_EDGE_ZOFFSET;
    pie_DrawPoly(3, aVrts, tileTexInfo[tileNumber & TILE_NUMMASK].texPage, nullptr);
  }

  /* The second triangle */
  if (TRI_FLIPPED(psTile))
  {
    memcpy(&aVrts[0], &tileScreenInfo[i + 0][j + 1], sizeof(PIEVERTEX));
    aVrts[0].sx = tileScreenInfo[i + 0][j + 1].wx;
    aVrts[0].sy = tileScreenInfo[i + 0][j + 1].wy;
    aVrts[0].sz = tileScreenInfo[i + 0][j + 1].wz - WATER_EDGE_ZOFFSET;
    memcpy(&aVrts[1], &tileScreenInfo[i + 1][j + 1], sizeof(PIEVERTEX));
    aVrts[1].sx = tileScreenInfo[i + 1][j + 1].wx;
    aVrts[1].sy = tileScreenInfo[i + 1][j + 1].wy;
    aVrts[1].sz = tileScreenInfo[i + 1][j + 1].wz - WATER_EDGE_ZOFFSET;
    memcpy(&aVrts[2], &tileScreenInfo[i + 1][j + 0], sizeof(PIEVERTEX));
    aVrts[2].sx = tileScreenInfo[i + 1][j + 0].wx;
    aVrts[2].sy = tileScreenInfo[i + 1][j + 0].wy;
    aVrts[2].sz = tileScreenInfo[i + 1][j + 0].wz - WATER_EDGE_ZOFFSET;
    pie_DrawPoly(3, aVrts, tileTexInfo[tileNumber & TILE_NUMMASK].texPage, nullptr);
  }
  else
  {
    memcpy(&aVrts[0], &tileScreenInfo[i + 0][j + 0], sizeof(PIEVERTEX));
    aVrts[0].sx = tileScreenInfo[i + 0][j + 0].wx;
    aVrts[0].sy = tileScreenInfo[i + 0][j + 0].wy;
    aVrts[0].sz = tileScreenInfo[i + 0][j + 0].wz - WATER_EDGE_ZOFFSET;
    memcpy(&aVrts[1], &tileScreenInfo[i + 1][j + 1], sizeof(PIEVERTEX));
    aVrts[1].sx = tileScreenInfo[i + 1][j + 1].wx;
    aVrts[1].sy = tileScreenInfo[i + 1][j + 1].wy;
    aVrts[1].sz = tileScreenInfo[i + 1][j + 1].wz - WATER_EDGE_ZOFFSET;
    memcpy(&aVrts[2], &tileScreenInfo[i + 1][j + 0], sizeof(PIEVERTEX));
    aVrts[2].sx = tileScreenInfo[i + 1][j + 0].wx;
    aVrts[2].sy = tileScreenInfo[i + 1][j + 0].wy;
    aVrts[2].sz = tileScreenInfo[i + 1][j + 0].wz - WATER_EDGE_ZOFFSET;
    pie_DrawPoly(3, aVrts, tileTexInfo[tileNumber & TILE_NUMMASK].texPage, nullptr);
  }
}

// Render a water tile.
//
void drawTerrainWaterTile(uint32_t i, uint32_t j)//hardware only
{
  iPoint offset;
  PIEVERTEX aVrts[3];

  /* Get the correct tile index for the x coordinate */
  uint32_t actualX = playerXTile + j;
  /* Get the correct tile index for the y coordinate */
  uint32_t actualY = playerZTile + i;

  /* Let's just get out now if we're not supposed to draw it */
  if (actualX<0 || actualY<0 || actualX> mapWidth - 1 || actualY> mapHeight - 1)
    return;

  MAPTILE *psTile = mapTile(actualX, actualY);

  // If it's a water tile then draw the water
  if (TERRAIN_TYPE(psTile) == TER_WATER)
  {
    uint32_t tileNumber = getWaterTileNum();
    // Draw the main water tile.

    /* 3dfx is pre stored and indexed */
    pie_SetTexturePage(tileTexInfo[tileNumber & TILE_NUMMASK].texPage);

    offset.x = tileTexInfo[tileNumber & TILE_NUMMASK].xOffset * 64;
    offset.y = tileTexInfo[tileNumber & TILE_NUMMASK].yOffset * 64;

    tileScreenInfo[i + 0][j + 0].tu = static_cast<uint16_t>(offset.x + 1);
    tileScreenInfo[i + 0][j + 0].tv = static_cast<uint16_t>(offset.y + vOffset);

    tileScreenInfo[i + 0][j + 1].tu = static_cast<uint16_t>(offset.x + 63);
    tileScreenInfo[i + 0][j + 1].tv = static_cast<uint16_t>(offset.y + vOffset);

    tileScreenInfo[i + 1][j + 1].tu = static_cast<uint16_t>(offset.x + 63);
    tileScreenInfo[i + 1][j + 1].tv = static_cast<uint16_t>(offset.y + 31 + vOffset);

    tileScreenInfo[i + 1][j + 0].tu = static_cast<uint16_t>(offset.x + 1);
    tileScreenInfo[i + 1][j + 0].tv = static_cast<uint16_t>(offset.y + 31 + vOffset);

    // (DX12) Submit the translucent water surface to the GPU world path from
    // the stored model-space water corners (wmx/wmy/wmz).
    if (Renderer::GetRenderMode() == Renderer::RenderMode::DX12)
    {
      auto wcorner = [&](int ci, int cj) -> DX12DrawLayer::World3DVertex {
        const SVMESH& m = tileScreenInfo[ci][cj];
        const uint8_t a = pie_ByteScale(WATER_ALPHA_LEVEL, static_cast<uint8_t>(255 - m.light.byte.a));
        const uint32_t col = (m.wlight.argb & 0x00FFFFFFu) | (static_cast<uint32_t>(a) << 24);
        return {static_cast<float>(m.wmx), static_cast<float>(m.wmy), static_cast<float>(m.wmz),
                col, static_cast<float>(m.tu), static_cast<float>(m.tv)};
      };

      DX12DrawLayer::World3DVertex tri[6];
      tri[0] = wcorner(i + 0, j + 0);
      tri[1] = wcorner(i + 0, j + 1);
      tri[2] = wcorner(i + 1, j + 1);
      tri[3] = wcorner(i + 0, j + 0);
      tri[4] = wcorner(i + 1, j + 1);
      tri[5] = wcorner(i + 1, j + 0);
      DX12DrawLayer::DrawWorldGeometry(tri, 6, &g_terrainModelView.m[0][0],
                                      tileTexInfo[tileNumber & TILE_NUMMASK].texPage,
                                      DX12DrawLayer::BlendMode::Alpha);

      if ((psTile->texture & TILE_NUMMASK) != WaterTileID)
        drawTerrainWEdgeTile(i, j);
      return;
    }

    memcpy(&aVrts[0], &tileScreenInfo[i + 0][j + 0], sizeof(PIEVERTEX));
    aVrts[0].sx = tileScreenInfo[i + 0][j + 0].wx;
    aVrts[0].sy = tileScreenInfo[i + 0][j + 0].wy;
    aVrts[0].sz = tileScreenInfo[i + 0][j + 0].wz - WATER_ZOFFSET;
    aVrts[0].light = tileScreenInfo[i + 0][j + 0].wlight;
    aVrts[0].light.byte.a = pie_ByteScale(WATER_ALPHA_LEVEL, 255 - tileScreenInfo[i + 0][j + 0].light.byte.a);

    memcpy(&aVrts[1], &tileScreenInfo[i + 0][j + 1], sizeof(PIEVERTEX));
    aVrts[1].sx = tileScreenInfo[i + 0][j + 1].wx;
    aVrts[1].sy = tileScreenInfo[i + 0][j + 1].wy;
    aVrts[1].sz = tileScreenInfo[i + 0][j + 1].wz - WATER_ZOFFSET;
    aVrts[1].light = tileScreenInfo[i + 0][j + 1].wlight;
    aVrts[1].light.byte.a = pie_ByteScale(WATER_ALPHA_LEVEL, 255 - tileScreenInfo[i + 0][j + 1].light.byte.a);

    memcpy(&aVrts[2], &tileScreenInfo[i + 1][j + 1], sizeof(PIEVERTEX));
    aVrts[2].sx = tileScreenInfo[i + 1][j + 1].wx;
    aVrts[2].sy = tileScreenInfo[i + 1][j + 1].wy;
    aVrts[2].sz = tileScreenInfo[i + 1][j + 1].wz - WATER_ZOFFSET;
    aVrts[2].light = tileScreenInfo[i + 1][j + 1].wlight;
    aVrts[2].light.byte.a = pie_ByteScale(WATER_ALPHA_LEVEL, 255 - tileScreenInfo[i + 1][j + 1].light.byte.a);
    pie_DrawPoly(3, aVrts, tileTexInfo[tileNumber & TILE_NUMMASK].texPage, &waterAlphaValue);//jps 15 apr99

    memcpy(&aVrts[1], &aVrts[2], sizeof(PIEVERTEX));

    memcpy(&aVrts[2], &tileScreenInfo[i + 1][j + 0], sizeof(PIEVERTEX));
    aVrts[2].sx = tileScreenInfo[i + 1][j + 0].wx;
    aVrts[2].sy = tileScreenInfo[i + 1][j + 0].wy;
    aVrts[2].sz = tileScreenInfo[i + 1][j + 0].wz - WATER_ZOFFSET;
    aVrts[2].light = tileScreenInfo[i + 1][j + 0].wlight;
    aVrts[2].light.byte.a = pie_ByteScale(WATER_ALPHA_LEVEL, 255 - tileScreenInfo[i + 1][j + 0].light.byte.a);
    pie_DrawPoly(3, aVrts, tileTexInfo[tileNumber & TILE_NUMMASK].texPage, &waterAlphaValue);//jps 15 apr99

    if ((psTile->texture & TILE_NUMMASK) != WaterTileID)
      drawTerrainWEdgeTile(i, j);
  }
}

uint32_t getSuggestedPitch(void)
{
  int32_t pitch;

  uint32_t worldAngle = static_cast<uint32_t>(g_player.r.y) / DEG_1 % 360;
  /* Now, we need to track angle too - to avoid near z clip! */

  uint32_t xPos = g_player.p.x + visibleXTiles / 2 * TILE_UNITS;
  uint32_t yPos = g_player.p.z + visibleYTiles / 2 * TILE_UNITS;
  // 	getBestPitchToEdgeOfGrid(xPos,yPos,360-worldAngle,&pitch);
  getPitchToHighestPoint(xPos, yPos, 360 - worldAngle, 0, &pitch);

  if (pitch < fabs(MAX_PLAYER_X_ANGLE))
    pitch = fabs(MAX_PLAYER_X_ANGLE);
  if (pitch > fabs(MIN_PLAYER_X_ANGLE))
    pitch = fabs(MIN_PLAYER_X_ANGLE);

  return pitch;
}

void trackHeight(int32_t desiredHeight)
{
  int32_t angConcern;

  /* What fraction of a second did last game loop take */
  FRACT fraction = MAKEFRACT(frameTime2) / static_cast<FRACT>(GAME_TICKS_PER_SEC);

  /* How far are we from desired hieght? */
  separation = static_cast<FRACT>(desiredHeight - g_player.p.y);

  /* Work out accelertion... */
  acceleration = MAKEINT(ACCEL_CONSTANT * 2 * separation - VELOCITY_CONSTANT * static_cast<FRACT>(heightSpeed));

  /* ...and now speed */
  heightSpeed += MAKEINT(static_cast<FRACT>(acceleration) * fraction);

  /* Adjust the height accordingly */
  g_player.p.y += MAKEINT(static_cast<FRACT>(heightSpeed) * fraction);

  /* Now do auto pitch as well, but only if we're not using mouselook and not tracking */
  if (!getWarCamStatus() && !getRotActive())
  {
    /* Get the suggested pitch */
    uint32_t pitch = getSuggestedPitch();

    /* Make sure this isn't negative */
    while (g_player.r.x < 0)
      g_player.r.x += DEG(360);

    /* Or too much */
    while (g_player.r.x > DEG(360))
      g_player.r.x -= DEG(360);

    /* What's the desired pitch from the player */
    uint32_t desPitch = 360 - getDesiredPitch();

    /* Do nothing if we're within 2 degrees of optimum */
    if (fabs(pitch - desPitch) < 2)// near enough
    {
      /*NOP*/
    }

    /* Force adjust if too low - stops near z clip */
    else if (pitch > desPitch)
    {
      angConcern = DEG(360 - pitch);
      aSep = static_cast<FRACT>(angConcern - g_player.r.x);
      aAccel = MAKEINT(ACCEL_CONSTANT * aSep - VELOCITY_CONSTANT * static_cast<FRACT>(aSpeed));
      aSpeed += MAKEINT(static_cast<FRACT>(aAccel) * fraction);
      g_player.r.x += MAKEINT(static_cast<FRACT>(aSpeed) * fraction);
    }
    else
    {
      /* Else, move towards player's last selected pitch */
      angConcern = DEG(360 - desPitch);
      aSep = static_cast<FRACT>(angConcern - g_player.r.x);
      aAccel = MAKEINT(ACCEL_CONSTANT * aSep - VELOCITY_CONSTANT * static_cast<FRACT>(aSpeed));
      aSpeed += MAKEINT(static_cast<FRACT>(aAccel) * fraction);
      g_player.r.x += MAKEINT(static_cast<FRACT>(aSpeed) * fraction);
    }

    //			flushConsoleMessages();
    //			CONPRINTF(ConsoleString,(ConsoleString,"Player.r.x : %d",player.r.x/182));
    //			CONPRINTF(ConsoleString,(ConsoleString,"Pitch : %d",pitch));
  }
}

void toggleEnergyBars(void)
{
  if (++barMode > BAR_DOT)
    barMode = BAR_FULL;
  //	bEnergyBars = !bEnergyBars;
}

void toggleReloadBarDisplay(void) { bReloadBars = !bReloadBars; }

//void	assignSensorTarget( DROID *psDroid )
void assignSensorTarget(BASE_OBJECT *psObj)
{
  bSensorTargetting = true;
  lastTargetAssignation = gameTime2;
  //psSensorDroid = psDroid;
  psSensorObj = psObj;
}

void assignDestTarget(void)
{
  bDestTargetting = true;
  lastDestAssignation = gameTime2;
  destTargetX = mouseX();
  destTargetY = mouseY();
  destTileX = mouseTileX;
  destTileY = mouseTileY;
}

void processSensorTarget(void)
{
  uint32_t index;

  if (bSensorTargetting)
  {
    if (gameTime2 - lastTargetAssignation < TARGET_TO_SENSOR_TIME)
    {
      //if(!psSensorDroid->died)
      if (!psSensorObj->died && psSensorObj->sDisplay.frameNumber == currentGameFrame)
      {
        int16_t x = /*mouseX();*/ psSensorObj->sDisplay.screenX;
        int16_t y = psSensorObj->sDisplay.screenY;
        if (!gamePaused())
          index = IMAGE_BLUE1 + getStaticTimeValueRange(1020, 5);
        else
          index = IMAGE_BLUE1;
        iV_DrawTransImage(IntImages, index, x, y);

        int16_t offset = 12 + (TARGET_TO_SENSOR_TIME - (gameTime2 - lastTargetAssignation)) / 2;

        int16_t x0 = x - offset;
        int16_t y0 = y - offset;
        int16_t x1 = x + offset;
        int16_t y1 = y + offset;

        iV_Line(x0, y0, x0 + 8, y0, Color::WHITE);
        iV_Line(x0, y0, x0, y0 + 8, Color::WHITE);

        iV_Line(x1, y0, x1 - 8, y0, Color::WHITE);
        iV_Line(x1, y0, x1, y0 + 8, Color::WHITE);

        iV_Line(x1, y1, x1 - 8, y1, Color::WHITE);
        iV_Line(x1, y1, x1, y1 - 8, Color::WHITE);

        iV_Line(x0, y1, x0 + 8, y1, Color::WHITE);
        iV_Line(x0, y1, x0, y1 - 8, Color::WHITE);
      }
      else
        bSensorTargetting = false;
    }
    else
      bSensorTargetting = false;
  }
}

void processDestinationTarget(void)
{
  if (bDestTargetting)
  {
    if (gameTime2 - lastDestAssignation < DEST_TARGET_TIME)
    {
      int16_t x = destTargetX;
      int16_t y = destTargetY;

      int16_t offset = (DEST_TARGET_TIME - (gameTime2 - lastDestAssignation)) / 2;

      int16_t x0 = x - offset;
      int16_t y0 = y - offset;
      int16_t x1 = x + offset;
      int16_t y1 = y + offset;

      iV_BoxFill(x0, y0, x0 + 2, y0 + 2, Color::WHITE);
      //		iV_Line(x0,y0,x0,y0+2,Color::WHITE);

      iV_BoxFill(x1 - 2, y0 - 2, x1, y0, Color::WHITE);
      //		iV_Line(x1,y0,x1,y0+2,Color::WHITE);

      iV_BoxFill(x1 - 2, y1 - 2, x1, y1, Color::WHITE);
      //		iV_Line(x1,y1,x1,y1-2,Color::WHITE);

      iV_BoxFill(x0, y1, x0 + 2, y1 + 2, Color::WHITE);
      //		iV_Line(x0,y1,x0,y1-2,Color::WHITE);
    }
    else
      bDestTargetting = false;
  }
}

void setEnergyBarDisplay(bool val) { bEnergyBars = val; }

void setUnderwaterTile(uint32_t num) { underwaterTile = num; }

void setRubbleTile(uint32_t num) { rubbleTile = num; }

uint32_t getWaterTileNum(void) { return underwaterTile; }

uint32_t getRubbleTileNum(void) { return rubbleTile; }

uint32_t lastSpinVal;

void testEffect2(uint32_t player)
{
  int32_t val;
  int32_t radius;
  int32_t xDif, yDif;
  iVector pos;
  uint32_t gameDiv;
  uint32_t i;

  for (STRUCTURE *psStructure : apsStructLists[player])
  {
    if (psStructure->status == SS_BUILT)
    {
      if (psStructure->pStructureType->type == REF_POWER_GEN && psStructure->visible[selectedPlayer])
      {
        auto psPowerGen = (POWER_GEN *) psStructure->pFunctionality;
        uint32_t numConnected = 0;
        for (i = 0; i < NUM_POWER_MODULES; i++)
          if (psPowerGen->apResExtractors[i])
            numConnected++;
        /* No effect if nothing connected */
        if (!numConnected)
          //return;
          //keep looking for another!
          continue;
        switch (numConnected)
        {
          case 1:
          case 2:
            gameDiv = 1440;
            val = 4;
            break;
          case 3:
          case 4:
          default:
            gameDiv = 1080;
            val = 3;// really fast!!!
            break;
        }

        uint32_t angle = gameTime2 % gameDiv;
        val = angle / val;

        /* New addition - it shows how many are connected... */
        for (i = 0; i < numConnected; i++)
        {
          radius = 32 - i * 2;// around the spire
          xDif = radius * SINd(val);
          yDif = radius * COSd(val);

          pos.x = psStructure->x + static_cast<int32_t>(xDif);
          pos.z = psStructure->y + static_cast<int32_t>(yDif);
          pos.y = map_Height(pos.x, pos.z) + 64 + i * 20;// 64 up to get to base of spire
          effectGiveAuxVar(50);                          // half normal plasma size...
          addEffect(&pos, EFFECT_EXPLOSION, EXPLOSION_TYPE_LASER, false, nullptr, 0);

          pos.x = psStructure->x - static_cast<int32_t>(xDif);
          pos.z = psStructure->y - static_cast<int32_t>(yDif);
          //					pos.y = map_Height(pos.x,pos.z) + 64 + (i*20);	// 64 up to get to base of spire
          effectGiveAuxVar(50);// half normal plasma size...

          addEffect(&pos, EFFECT_EXPLOSION, EXPLOSION_TYPE_LASER, false, nullptr, 0);
        }
      }
      /* Might be a re-arm pad! */
      else if (psStructure->pStructureType->type == REF_REARM_PAD && psStructure->visible[selectedPlayer])
      {
        auto psReArmPad = (REARM_PAD *) psStructure->pFunctionality;
        BASE_OBJECT *psChosenObj = psReArmPad->psObj;
        if (psChosenObj != nullptr)
        {
          if (((DROID *) psChosenObj)->visible[selectedPlayer])
          {
            uint16_t bFXSize = 0;
            auto psDroid = (DROID *) psChosenObj;
            if (!psDroid->died && psDroid->action == DACTION_WAITDURINGREARM)
              bFXSize = 30;
            /* Then it's repairing...? */
            if (!gamePaused())
              val = lastSpinVal = getTimeValueRange(720, 360);// grab an angle - 4 seconds cyclic
            else
              val = lastSpinVal;
            radius = psStructure->sDisplay.imd->radius;
            xDif = radius * SINd(val);
            yDif = radius * COSd(val);
            pos.x = psStructure->x + static_cast<int32_t>(xDif);
            pos.z = psStructure->y + static_cast<int32_t>(yDif);
            pos.y = map_Height(pos.x, pos.z) + psStructure->sDisplay.imd->ymax;
            effectGiveAuxVar(30 + bFXSize);// half normal plasma size...
            addEffect(&pos, EFFECT_EXPLOSION, EXPLOSION_TYPE_LASER, false, nullptr, 0);
            pos.x = psStructure->x - static_cast<int32_t>(xDif);
            pos.z = psStructure->y - static_cast<int32_t>(yDif);// buildings are level!
            //				pos.y = map_Height(pos.x,pos.z) + psStructure->sDisplay->ymax;
            effectGiveAuxVar(30 + bFXSize);// half normal plasma size...
            addEffect(&pos, EFFECT_EXPLOSION, EXPLOSION_TYPE_LASER, false, nullptr, 0);
          }
        }
      }
    }
  }
}

void testEffect(void)
{
  /* effect, only if you've got additive! */
  if (war_GetAdditive())
  {
    /* Only do for player 0 power stations */

    if (bMultiPlayer)
    {
      for (uint32_t i = 0; i < MAX_PLAYERS; i++)
        if (isHumanPlayer(i) && apsStructLists[i])
          testEffect2(i);
    }
    else if (apsStructLists[0])
      testEffect2(0);
  }
}

void showDroidSensorRanges(void)
{
  for (DROID *psDroid : apsDroidLists[selectedPlayer])
    //		if(psDroid->selected)
    showSensorRange2((BASE_OBJECT *) psDroid);

  for (STRUCTURE *psStruct : apsStructLists[selectedPlayer])
    //		if(psStruct->selected)
    showSensorRange2((BASE_OBJECT *) psStruct);
}

void showSensorRange1(DROID *psDroid)
{
  iVector pos;

  uint32_t angle = gameTime % 3600;
  int32_t val = angle / 10;
  uint32_t sensorRange = asSensorStats[psDroid->asBits[COMP_SENSOR].nStat].range;
  int32_t radius = sensorRange;
  float xDif = radius * SINd(val);
  float yDif = radius * COSd(val);

  pos.x = psDroid->x - static_cast<int32_t>(xDif);
  pos.z = psDroid->y - static_cast<int32_t>(yDif);
  pos.y = map_Height(pos.x, pos.z) + 16;// 64 up to get to base of spire
  effectGiveAuxVar(80);                 // half normal plasma size...
  addEffect(&pos, EFFECT_EXPLOSION, EXPLOSION_TYPE_LASER, false, nullptr, 0);
}

void showSensorRange2(BASE_OBJECT *psObj)
{
  uint32_t sensorRange;
  iVector pos;
  bool bBuilding = false;

  for (uint32_t i = 0; i < 360; i++)
  {
    if (psObj->type == OBJ_DROID)
    {
      auto psDroid = (DROID *) psObj;
      sensorRange = asSensorStats[psDroid->asBits[COMP_SENSOR].nStat].range;
    }
    else
    {
      auto psStruct = (STRUCTURE *) psObj;
      sensorRange = psStruct->sensorRange;
      bBuilding = true;
    }

    int32_t radius = sensorRange;
    float xDif = radius * SINd(i);
    float yDif = radius * COSd(i);

    pos.x = psObj->x - static_cast<int32_t>(xDif);
    pos.z = psObj->y - static_cast<int32_t>(yDif);
    pos.y = map_Height(pos.x, pos.z) + 16;// 64 up to get to base of spire
    effectGiveAuxVar(80);                 // half normal plasma size...
    if (bBuilding)
      addEffect(&pos, EFFECT_EXPLOSION, EXPLOSION_TYPE_SMALL, false, nullptr, 0);
    else
      addEffect(&pos, EFFECT_EXPLOSION, EXPLOSION_TYPE_LASER, false, nullptr, 0);
  }
}

void debugToggleSensorDisplay(void)
{
  if (bSensorDisplay)
    bSensorDisplay = false;
  else
    bSensorDisplay = true;
}

/*returns the graphic ID for a droid rank*/
uint32_t getDroidRankGraphic(DROID *psDroid)
{
  /* Not found yet */
  uint32_t gfxId = UINT32_MAX;

  //#ifdef JOHN
  /* Establish the numerical value of the droid's rank */
  switch (getDroidLevel(psDroid))
  {
    case 0:
      break;
    case 1:
      gfxId = IMAGE_LEV_0;
      break;
    case 2:
      gfxId = IMAGE_LEV_1;
      break;
    case 3:
      gfxId = IMAGE_LEV_2;
      break;
    case 4:
      gfxId = IMAGE_LEV_3;
      break;
    case 5:
      gfxId = IMAGE_LEV_4;
      break;
    case 6:
      gfxId = IMAGE_LEV_5;
      break;
    case 7:
      gfxId = IMAGE_LEV_6;
      break;
    case 8:
      gfxId = IMAGE_LEV_7;
      break;
    default:
      Fatal("Weird droid level in drawDroidRank");
      break;
  }
  return gfxId;
}

/*	DOES : Assumes matrix context set and that z-buffer write is force enabled (Always). 
	Will render a graphic depiction of the droid's present rank.
	BY : Alex McLean.
*/
void drawDroidRank(DROID *psDroid)
{
  uint32_t gfxId = getDroidRankGraphic(psDroid);

  /* Did we get one? - We should have... */
  if (gfxId != UINT32_MAX)
    /* Render the rank graphic at the correct location */// remove hardcoded numbers?!
    iV_DrawTransImage(IntImages, gfxId, psDroid->sDisplay.screenX + 20, psDroid->sDisplay.screenY + 8);
}

/*	DOES : Assumes matrix context set and that z-buffer write is force enabled (Always). 
	Will render a graphic depiction of the droid's present rank.
*/
void drawDroidSensorLock(DROID *psDroid)
{
  //if on fire support duty - must be locked to a Sensor Droid/Structure
  if (orderState(psDroid, DORDER_FIRESUPPORT))
    /* Render the sensor graphic at the correct location - which is what?!*/
    iV_DrawTransImage(IntImages, IMAGE_GN_STAR, psDroid->sDisplay.screenX + 20, psDroid->sDisplay.screenY - 20);
}

static void doConstructionLines(void)
{
  for (uint32_t i = 0; i < MAX_PLAYERS; i++)
  {
    for (DROID *psDroid : apsDroidLists[i])
    {
      if (clipXY(psDroid->x, psDroid->y))
      {
        if (psDroid->visible[selectedPlayer] == UINT8_MAX && psDroid->sMove.Status != MOVESHUFFLE)
        {
          if (psDroid->action == DACTION_BUILD)
          {
            if (psDroid->psTarget)
            {
              if (psDroid->psTarget->type == OBJ_STRUCTURE)
                addConstructionLine(psDroid, (STRUCTURE *) psDroid->psTarget);
            }
          }

          else if (psDroid->action == DACTION_DEMOLISH || psDroid->action == DACTION_REPAIR || psDroid->action ==
                   DACTION_CLEARWRECK || psDroid->action == DACTION_RESTORE)
          {
            if (psDroid->psActionTarget)
            {
              if (psDroid->psActionTarget->type == OBJ_STRUCTURE)
                addConstructionLine(psDroid, (STRUCTURE *) psDroid->psActionTarget);
            }
          }
        }
      }
    }
  }
  Renderer::SetDepthMode(DepthMode::TestAndWrite);
}

static void addConstructionLine(DROID *psDroid, STRUCTURE *psStructure)
{
  PIEVERTEX pts[3];
  iPoint pt1, pt2, pt3;
  iVector each;
  iVector null, vec;
  uint32_t specular;
  uint32_t trans = 0;

  null.x = null.y = null.z = 0;
  each.x = psDroid->x;
  each.y = psDroid->z + 24;
  each.z = psDroid->y;

  vec.x = each.x - g_player.p.x - terrainMidX * TILE_UNITS;
  vec.z = terrainMidY * TILE_UNITS - (each.z - g_player.p.z);
  vec.y = each.y;

  Transform::Push();
  Transform::Translate(vec.x, vec.y, vec.z);
  int32_t rx = g_player.p.x & TILE_UNITS - 1;
  int32_t rz = g_player.p.z & TILE_UNITS - 1;
  Transform::Translate(rx, 0, -rz);
  uint32_t pt1Z = pie_RotProj(&null, &pt1);
  Transform::Pop();

  uint32_t pointIndex = rand() % (psStructure->sDisplay.imd->npoints - 1);
  iVector *point = &psStructure->sDisplay.imd->points[pointIndex];

  each.x = psStructure->x + point->x;
  int32_t realY = MAKEINT(structHeightScale(psStructure) * point->y);
  each.y = psStructure->z + realY;
  each.z = psStructure->y - point->z;

  if (rand() % 8 == 0)
  {
    effectSetSize(30);
    addEffect(&each, EFFECT_EXPLOSION, EXPLOSION_TYPE_SPECIFIED, true, getImdFromIndex(MI_PLASMA), 0);
  }

  vec.x = each.x - g_player.p.x - terrainMidX * TILE_UNITS;
  vec.z = terrainMidY * TILE_UNITS - (each.z - g_player.p.z);
  vec.y = each.y;

  Transform::Push();
  Transform::Translate(vec.x, vec.y, vec.z);
  rx = g_player.p.x & TILE_UNITS - 1;

  rz = g_player.p.z & TILE_UNITS - 1;
  Transform::Translate(rx, 0, -rz);
  uint32_t pt2Z = pie_RotProj(&null, &pt2);
  Transform::Pop();

  pointIndex = rand() % (psStructure->sDisplay.imd->npoints - 1);
  point = &psStructure->sDisplay.imd->points[pointIndex];

  each.x = psStructure->x + point->x;
  realY = MAKEINT(structHeightScale(psStructure) * point->y);
  each.y = psStructure->z + realY;
  each.z = psStructure->y - point->z;

  vec.x = each.x - g_player.p.x - terrainMidX * TILE_UNITS;
  vec.z = terrainMidY * TILE_UNITS - (each.z - g_player.p.z);
  vec.y = each.y;

  Transform::Push();
  Transform::Translate(vec.x, vec.y, vec.z);
  rx = g_player.p.x & TILE_UNITS - 1;
  rz = g_player.p.z & TILE_UNITS - 1;
  Transform::Translate(rx, 0, -rz);
  uint32_t pt3Z = pie_RotProj(&null, &pt3);
  Transform::Pop();

  // set the colour
  uint32_t colour = UINT8_MAX;
  colour = lightDoFogAndIllumination(colour, getCentreX() - psDroid->x, getCentreZ() - psDroid->y, &specular);

  colour &= 0xff;
  if (psDroid->action == DACTION_DEMOLISH || psDroid->action == DACTION_CLEARWRECK)
    colour <<= 16;//red
  pts[0].light.argb = 0xff000000;
  pts[1].light.argb = 0xff000000;
  pts[2].light.argb = 0xff000000;

  pts[0].sx = pt1.x;
  pts[0].sy = pt1.y;
  pts[0].sz = pt1Z;
  pts[0].tu = 0;
  pts[0].tv = 0;
  pts[0].specular.argb = colour;

  pts[1].sx = pt2.x;
  pts[1].sy = pt2.y;
  pts[1].sz = pt2Z;
  pts[1].tu = 0;
  pts[1].tv = 0;
  pts[1].specular.argb = 0;

  pts[2].sx = pt3.x;
  pts[2].sy = pt3.y;
  pts[2].sz = pt3Z;
  pts[2].tu = 0;
  pts[2].tv = 0;
  pts[2].specular.argb = 0;

  /* Only do if at least one point is on-screen */
  if ((pts[0].sx > 0 && pts[0].sx < DISP_WIDTH() && pts[0].sy > 0 && pts[0].sy < DISP_HEIGHT) ||(pts[1].sx > 0 && pts[1].sx < DISP_WIDTH() && pts[1].sy > 0 && pts[1].sy < DISP_HEIGHT) ||(pts[2].sx > 0 && pts[2].sx < DISP_WIDTH() && pts[2]
                                                                                                                                                                                                                                   .sy > 0 && pts[2].sy < DISP_HEIGHT))
    pie_TransColouredTriangle((PIEVERTEX *) &pts, colour, trans);
}
