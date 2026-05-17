/* Display3D.h */

#ifndef _display3d_h
#define _display3d_h

#include "display3ddef.h"	// This should be the only place including this file on the PC ... display3d_psx.h on the playstation
#include "message.h"
#include "ObjectDef.h"
#include "PieDef.h"
#include "PieTypes.h"

extern BOOL xInOrder, yInOrder, yBeforeX, spinScene;

extern UDWORD mapX, mapY;
void setViewAngle(SDWORD angle);
UDWORD getViewDistance(void);
void setViewDistance(UDWORD dist);
extern BOOL radarOnScreen;
void scaleMatrix(UDWORD percent);
void setViewPos(UDWORD x, UDWORD y, BOOL Pan);
void getPlayerPos(SDWORD* px, SDWORD* py);
void setPlayerPos(SDWORD x, SDWORD y);
void disp3d_setView(iView* newView);
void disp3d_getView(iView* newView);

void draw3DScene(void);
void renderDroid(DROID* psDroid);
void renderStructure(STRUCTURE* psStructure);
void renderFeature(FEATURE* psFeature);
void renderProximityMsg(PROXIMITY_DISPLAY* psProxDisp);
void drawTerrainTile(UDWORD i, UDWORD j);	//fast version - optimised
void drawTerrainWaterTile(UDWORD i, UDWORD j);
void drawTexturedTile(UDWORD i, UDWORD j);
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

BOOL doWeDrawRadarBlips(void);
BOOL doWeDrawProximitys(void);
void setBlipDraw(BOOL val);
void setProximityDraw(BOOL val);
void renderShadow(DROID* psDroid, iIMDShape* psShadowIMD);

UDWORD getSuggestedPitch(void);

BOOL clipXY(SDWORD x, SDWORD y);

int init3DView(void);
void initViewPosition(void);
extern iView g_player, camera;
extern iVector imdRot;
extern UDWORD distance;
extern UDWORD terrainOutline;
extern SDWORD mouseTileX;
extern SDWORD mouseTileY;
extern UDWORD xOffset, yOffset;
extern BOOL selectAttempt;
extern BOOL draggingTile;
extern iIMDShape* g_imd;
extern UDWORD cursor3D;
extern BOOL droidSelected;
extern UDWORD terrainMidX, terrainMidY;
extern int32 playerXTile, playerZTile, rx, rz;

extern SDWORD scrollSpeed;
extern BOOL gouraudShading;
extern UDWORD worldAngle;
extern UDWORD stepIndex;
//extern void	assignSensorTarget( DROID *psDroid );
void assignSensorTarget(BASE_OBJECT* psObj);
void assignDestTarget(void);
void processSensorTarget(void);
void setEnergyBarDisplay(BOOL val);
UDWORD getWaterTileNum(void);
void setUnderwaterTile(UDWORD num);
UDWORD getRubbleTileNum(void);
void setRubbleTile(UDWORD num);

SDWORD getCentreX(void);
SDWORD getCentreZ(void);

extern SDWORD mouseTileX, mouseTileY;
extern BOOL yBeforeX;
extern UDWORD numDroidsSelected;
extern UDWORD intensity1, intensity2, intensity3;
extern UDWORD lightLevel;
extern UDWORD demoTextPage;
extern BOOL updateVideoCard;
//extern BOOL		bScreenClose;
//extern UDWORD closingTimeStart;
//extern UDWORD screenCloseState;
//extern BOOL	bPlayerHasHQ;

#define	INITIAL_DESIRED_PITCH		(325)
#define INITIAL_STARTING_PITCH		(-75)
#define INITIAL_DESIRED_ROTATION	(-45)

extern BOOL bRender3DOnly;

extern UDWORD visibleXTiles;
extern UDWORD visibleYTiles;

// Expanded PIEVERTEX.
struct SVMESH
{
  // PIEVERTEX.
  SDWORD sx, sy, sz;
  UWORD tu, tv;
  PIELIGHT light, specular;
  // Extra data for water.
  SDWORD wx, wy, wz;
  PIELIGHT wlight;
  uint8_t drawInfo;
  uint8_t bWater;
};

extern SVMESH tileScreenInfo[LAND_YGRD][LAND_XGRD];

/* load IMDs AFTER RESOURCE FILE */
BOOL loadExtraIMDs(void);

/*returns the graphic ID for a droid rank*/
UDWORD getDroidRankGraphic(DROID* psDroid);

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

extern UDWORD barMode;

extern UDWORD geoOffset;
extern UDWORD texPage;
#endif
