/* Display3D.h */

#ifndef _display3d_h
#define _display3d_h

#include "display3ddef.h"	// This should be the only place including this file on the PC ... display3d_psx.h on the playstation
#include "message.h"
#include "ObjectDef.h"
#include "PieDef.h"
#include "PieTypes.h"

extern bool xInOrder, yInOrder, yBeforeX, spinScene;

extern uint32_t mapX, mapY;
void setViewAngle(int32_t angle);
uint32_t getViewDistance(void);
void setViewDistance(uint32_t dist);
extern bool radarOnScreen;
void scaleMatrix(uint32_t percent);
void setViewPos(uint32_t x, uint32_t y, bool Pan);
void getPlayerPos(int32_t* px, int32_t* py);
void setPlayerPos(int32_t x, int32_t y);
void disp3d_setView(iView* newView);
void disp3d_getView(iView* newView);

void draw3DScene(void);
void renderDroid(DROID* psDroid);
void renderStructure(STRUCTURE* psStructure);
void renderFeature(FEATURE* psFeature);
void renderProximityMsg(PROXIMITY_DISPLAY* psProxDisp);
void drawTerrainTile(uint32_t i, uint32_t j);	//fast version - optimised
void drawTerrainWaterTile(uint32_t i, uint32_t j);
void drawTexturedTile(uint32_t i, uint32_t j);
void renderProjectile(PROJ_OBJECT* psCurr);
void renderAnimComponent(COMPONENT_OBJECT* psObj);
void renderDeliveryPoint(FLAG_POSITION* psPosition);
void debugToggleSensorDisplay(void);

void displayFeatures(void);
void displayStaticObjects(void);
void displayDynamicObjects(void);
void displayProximityMsgs(void);
void displayDelivPoints(void);
void calcScreenCoords(DROID* psDroid);
void toggleReloadBarDisplay(void);
void toggleEnergyBars(void);

bool doWeDrawRadarBlips(void);
bool doWeDrawProximitys(void);
void setBlipDraw(bool val);
void setProximityDraw(bool val);
void renderShadow(DROID* psDroid, iIMDShape* psShadowIMD);

uint32_t getSuggestedPitch(void);

bool clipXY(int32_t x, int32_t y);

bool init3DView(void);
void initViewPosition(void);
extern iView g_player, camera;
extern iVector imdRot;
extern uint32_t distance;
extern uint32_t terrainOutline;
extern int32_t mouseTileX;
extern int32_t mouseTileY;
extern uint32_t xOffset, yOffset;
extern bool selectAttempt;
extern bool draggingTile;
extern iIMDShape* g_imd;
extern uint32_t cursor3D;
extern bool droidSelected;
extern uint32_t terrainMidX, terrainMidY;
extern int32 playerXTile, playerZTile, rx, rz;

extern int32_t scrollSpeed;
extern bool gouraudShading;
extern uint32_t worldAngle;
extern uint32_t stepIndex;
//extern void	assignSensorTarget( DROID *psDroid );
void assignSensorTarget(BASE_OBJECT* psObj);
void assignDestTarget(void);
void processSensorTarget(void);
void setEnergyBarDisplay(bool val);
uint32_t getWaterTileNum(void);
void setUnderwaterTile(uint32_t num);
uint32_t getRubbleTileNum(void);
void setRubbleTile(uint32_t num);

int32_t getCentreX(void);
int32_t getCentreZ(void);

extern int32_t mouseTileX, mouseTileY;
extern bool yBeforeX;
extern uint32_t numDroidsSelected;
extern uint32_t intensity1, intensity2, intensity3;
extern uint32_t lightLevel;
extern uint32_t demoTextPage;
extern bool updateVideoCard;
//extern BOOL		bScreenClose;
//extern UDWORD closingTimeStart;
//extern UDWORD screenCloseState;
//extern BOOL	bPlayerHasHQ;

#define	INITIAL_DESIRED_PITCH		(325)
#define INITIAL_STARTING_PITCH		(-75)
#define INITIAL_DESIRED_ROTATION	(-45)

extern bool bRender3DOnly;

extern uint32_t visibleXTiles;
extern uint32_t visibleYTiles;

// Expanded PIEVERTEX.
struct SVMESH
{
  // PIEVERTEX.
  int32_t sx, sy, sz;
  uint16_t tu, tv;
  PIELIGHT light, specular;
  // Extra data for water.
  int32_t wx, wy, wz;
  PIELIGHT wlight;
  uint8_t drawInfo;
  uint8_t bWater;
  // Model-space land- and water-vertex positions (DX12 GPU world path).
  int32_t mx, my, mz;
  int32_t wmx, wmy, wmz;
};

extern SVMESH tileScreenInfo[LAND_YGRD][LAND_XGRD];

/* load IMDs AFTER RESOURCE FILE */
bool loadExtraIMDs(void);

/*returns the graphic ID for a droid rank*/
uint32_t getDroidRankGraphic(DROID* psDroid);

#define	BASE_MUZZLE_FLASH_DURATION	(GAME_TICKS_PER_SEC/10)
#define	EFFECT_MUZZLE_ADDITIVE		128

#define CLOSING_TIME	800
#define LINE_TIME		600
#define DOT_TIME		200
#define SC_INACTIVE		1
#define SC_CLOSING_DOWN	2
#define SC_CLOSING_IN	3
#define SC_WAITING		4
#define SC_DOT_KILL		5

#define BAR_FULL	0
#define BAR_BASIC	1
#define BAR_DOT		2

extern uint32_t barMode;

extern uint32_t geoOffset;
extern uint32_t texPage;
#endif
