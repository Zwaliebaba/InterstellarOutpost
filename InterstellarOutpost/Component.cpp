#include "pch.h"
#include "Component.h"
#include "Base.h"
#include "Bspimd.h"
#include "Droid.h"
#include "action.h"
#include "Lighting.h"
#include "ivisdef.h"  
#include "Transform.h" 
#include "Renderer.h"    // New unified API
#include "piedef.h" 
#include "Display.h"
#include "Display3d.h"
#include "Effects.h"
#include "FindPath.h"
#include "GTime.h"
#include "IntDisplay.h"
#include "Loop.h"
#include "Map.h"
#include "MiscImd.h"
#include "Projectile.h"
#include "Stats.h"
#include "Transporter.h"
#include "ivispatch.h"

#define TESTLOWPOLY
#define GetRadius(x) ((x)->sradius)

void unsetMatrix(void);
void setMatrix(iVector* Position, iVector* Rotation, iVector* CameraPos, bool RotXYZ);

#define MAX_GROUP_SIZE	10

#define NUM_GIBLETS	5
#define BLIP_ANIM_DURATION			200

#define	DEFAULT_COMPONENT_TRANSLUCENCY	128

#define	DROID_EMP_SPREAD	(20 - rand()%40)

uint32_t droidScale = 100;
void displayComponentTemplate(DROID_TEMPLATE* psTemplate);
//void displayComponentObject(BASE_OBJECT *psObj);
static void displayCompObj(BASE_OBJECT* psObj, iVector* mountRotation, bool bButton);
static iIMDShape* getLeftPropulsionIMD(DROID* psDroid);
static iIMDShape* getRightPropulsionIMD(DROID* psDroid);

static uint32_t getStructureHeight(STRUCTURE* psStructure);

bool leftFirst;

int32_t droidLightLevel = 224;
uint32_t lightInterval = 15;
uint32_t lightLastChanged;
int32_t lightSpeed = 2;
extern uint32_t selectedPlayer;

uint8_t PlayerColour[MAX_PLAYERS];// = {0,1,2,3,4,5,6,7}

// Colour Lookups
// use col = MAX_PLAYERS for anycolour (see multiint.c)
bool setPlayerColour(uint32_t player, uint32_t col)
{
  if (player > MAX_PLAYERS || col > MAX_PLAYERS)
  {
    Fatal ("setplayercolour: wrong values");
  }
  PlayerColour[static_cast<uint8_t>(player)] = static_cast<uint8_t>(col);
  return true;
}

uint8_t getPlayerColour(uint32_t pl) { return PlayerColour[pl]; }

void initPlayerColours(void)
{
  for (uint8_t i = 0; i < MAX_PLAYERS; i++)
    PlayerColour[i] = i;
}

void updateLightLevels(void)
{
  if (gameTime > (lightLastChanged + lightInterval))
  {
    droidLightLevel += lightSpeed;
    lightLastChanged = gameTime;
    if (droidLightLevel > 255 || droidLightLevel < 128)
    {
      if (lightSpeed > 0)
        lightSpeed = -lightSpeed;
      else
        lightSpeed = -lightSpeed;
    }
  }
}

void SetBSPObjectRot(int32_t Yaw, int32_t Pitch);

void setMatrix(iVector* Position, iVector* Rotation, iVector* CameraPos, bool RotXYZ)
{
  iVector BSPCameraPos;
  OBJPOS Camera = {0, 0, 0};

  Camera.pitch = -45;
  Camera.yaw = 0;

  GetRealCameraPos(&Camera, Position->z, &BSPCameraPos);
  // Fixes BSP drawing in buttons. eg Player HQ.
  SetBSPCameraPos(BSPCameraPos.x, 500, BSPCameraPos.z);
  SetBSPObjectPos(0, 0, 0);			// For imd button the bsp is sourced at 0,0,0

  SetBSPObjectRot(DEG(-Rotation->y), 0);								// Droid rotation

  Transform::Push();

  Transform::Translate(Position->x, Position->y, Position->z);

  if (RotXYZ)
  {
    Transform::RotateX(DEG(Rotation->x));
    Transform::RotateY(DEG(Rotation->y));
    Transform::RotateZ(DEG(Rotation->z));
  }
  else
  {
    Transform::RotateY(DEG(Rotation->y));
    Transform::RotateX(DEG(Rotation->x));
    Transform::RotateZ(DEG(Rotation->z));
  }
}

void unsetMatrix(void) { Transform::Pop(); }

uint32_t getComponentDroidRadius(DROID* psDroid)
{
  UNUSEDPARAMETER(psDroid);

  return 100;
}

uint32_t getComponentDroidTemplateRadius(DROID_TEMPLATE* psDroid)
{
  UNUSEDPARAMETER(psDroid);

  return 100;
}

uint32_t getComponentRadius(BASE_STATS* psComponent)
{
  iIMDShape* ComponentIMD = nullptr;
  iIMDShape* MountIMD = nullptr;

  int32_t compID = StatIsComponent(psComponent);
  if (compID > 0)
  {
    StatGetComponentIMD(psComponent, compID, &ComponentIMD, &MountIMD);
    if (ComponentIMD)
      return GetRadius(ComponentIMD);// NULL component,should this be an error?
  }

  /* VTOL bombs are only stats allowed to have NULL ComponentIMD */
  if ((StatIsComponent(psComponent) != COMP_WEAPON) || ((WEAPON_STATS*)psComponent)->weaponSubClass != WSC_BOMB)
    DebugTrace("ComponentPIE == NULL : File : {} Line : {}\n", __FILE__, __LINE__);

  return COMPONENT_RADIUS;
}

uint32_t getResearchRadius(BASE_STATS* Stat)
{
  iIMDShape* ResearchIMD = ((RESEARCH*)Stat)->pIMD;

  if (ResearchIMD)
    return GetRadius(ResearchIMD);

  DebugTrace("ResearchPIE == NULL : File : {} Line : {}\n", __FILE__, __LINE__);

  return 100;
}

uint32_t getStructureSize(STRUCTURE* psStructure)
{
  //radius based on base plate size

  uint32_t size = psStructure->pStructureType->baseWidth;
  if (psStructure->pStructureType->baseBreadth > size)
    size = psStructure->pStructureType->baseBreadth;
  return (size);
}

uint32_t getStructureRadius(STRUCTURE* psStructure)
{
  int32_t Radius = GetRadius(psStructure->sDisplay.imd);

  iIMDShape* baseImd = psStructure->pStructureType->pBaseIMD;
  if (baseImd != nullptr)
  {
    if (GetRadius(baseImd) > Radius)
      Radius = GetRadius(baseImd);
  }

  return Radius;
}

uint32_t getStructureStatSize(STRUCTURE_STATS* Stats)
{
  //radius based on base plate size

  uint32_t size = Stats->baseWidth;
  if (Stats->baseBreadth > size)
    size = Stats->baseBreadth;
  return (size);
}

uint32_t getStructureStatRadius(STRUCTURE_STATS* Stats, uint32_t Player)
{
  int32_t Radius = GetRadius(Stats->pIMD);

  UNUSEDPARAMETER(Player);

  iIMDShape* baseImd = Stats->pBaseIMD;
  if (baseImd != nullptr)
  {
    if (GetRadius(baseImd) > Radius)
      Radius = GetRadius(baseImd);
  }

  return Radius;
}

uint32_t getStructureHeight(STRUCTURE* psStructure) { return (getStructureStatHeight(psStructure->pStructureType)); }

uint32_t getStructureStatHeight(STRUCTURE_STATS* psStat)
{
  if (psStat->pIMD)
    return (psStat->pIMD->ymax - psStat->pIMD->ymin);
  return 0;
}

void displayIMDButton(iIMDShape* IMDShape, iVector* Rotation, iVector* Position, bool RotXYZ, int32_t scale)
{
  iVector TmpCamPos = {0, 0, 0};

  setMatrix(Position, Rotation, &TmpCamPos, RotXYZ);
  scaleMatrix(scale);

  Renderer::SetFogEnabled(false);
  pie_Draw3DShape(IMDShape, 0, getPlayerColour(selectedPlayer), pie_MAX_BRIGHT_LEVEL, 0, pie_BUTTON,
                  0); // ajl changed 0 to selectedPlayer
  unsetMatrix();
}

void displayStructureButton(STRUCTURE* psStructure, iVector* Rotation, iVector* Position, bool RotXYZ, int32_t scale)
{
  iIMDShape *baseImd, *strImd, *mountImd, *weaponImd;
  uint32_t nWeaponStat;
  iVector TmpCamPos = {0, 0, 0};

  /*HACK HACK HACK!
  if its a 'tall thin (ie tower)' structure with something on the top - offset the
  position to show the object on top*/
  if (psStructure->pStructureType->pIMD->nconnectors && scale == SMALL_STRUCT_SCALE && getStructureHeight(psStructure) >
    TOWER_HEIGHT)
    Position->y -= 20;

  SetBSPObjectPos(0, 0, 0);
  setMatrix(Position, Rotation, &TmpCamPos, RotXYZ);
  scaleMatrix(scale);

  /* Draw the building's base first */
  baseImd = psStructure->pStructureType->pBaseIMD;

  if (baseImd != nullptr)
    pie_Draw3DShape(baseImd, 0, getPlayerColour(selectedPlayer), pie_MAX_BRIGHT_LEVEL, 0, pie_BUTTON,
                    0);		// ajl changed 0 to selectedPlayer
  pie_Draw3DShape(psStructure->sDisplay.imd, 0, getPlayerColour(selectedPlayer), pie_MAX_BRIGHT_LEVEL, 0, pie_BUTTON,
                  0);	// ajl changed 0 to selectedPlayer
  //and draw the turret
  if (psStructure->sDisplay.imd->nconnectors)
  {
    weaponImd = nullptr;//weapon is gun ecm or sensor
    mountImd = nullptr;
    strImd = psStructure->sDisplay.imd;
    //get an imd to draw on the connector priority is weapon, ECM, sensor
    //check for weapon
    if (psStructure->asWeaps[0].nStat > 0)
    {
      nWeaponStat = psStructure->asWeaps[0].nStat;
      weaponImd = asWeaponStats[nWeaponStat].pIMD;
      mountImd = asWeaponStats[nWeaponStat].pMountGraphic;
    }

    if (weaponImd == nullptr)
    {
      //check for ECM
      if (psStructure->pStructureType->pECM != nullptr)
      {
        weaponImd = psStructure->pStructureType->pECM->pIMD;
        mountImd = psStructure->pStructureType->pECM->pMountGraphic;
      }
    }

    if (weaponImd == nullptr)
    {
      //check for sensor
      if (psStructure->pStructureType->pSensor != nullptr)
      {
        weaponImd = psStructure->pStructureType->pSensor->pIMD;
        mountImd = psStructure->pStructureType->pSensor->pMountGraphic;
      }
    }

    //draw Weapon/ECM/Sensor for structure
    if (weaponImd != nullptr)
    {
      iV_MatrixBegin();
      iV_TRANSLATE(strImd->connectors->x, strImd->connectors->z, strImd->connectors->y);
      Transform::RotateY(DEG(-(static_cast<int32_t>(psStructure->turretRotation))));
      if (mountImd != nullptr)
      {
        pie_Draw3DShape(mountImd, 0, getPlayerColour(selectedPlayer), pie_MAX_BRIGHT_LEVEL, 0, pie_BUTTON, 0);
        if (mountImd->nconnectors) { iV_TRANSLATE(mountImd->connectors->x, mountImd->connectors->z, mountImd->connectors->y); }
      }
      iV_MatrixRotateX(DEG(psStructure->turretPitch));
      pie_Draw3DShape(weaponImd, 0, getPlayerColour(selectedPlayer), pie_MAX_BRIGHT_LEVEL, 0, pie_BUTTON, 0);
      //we have a droid weapon so do we draw a muzzle flash
      iV_MatrixEnd();
    }
  }
  unsetMatrix();
}

void displayStructureStatButton(STRUCTURE_STATS* Stats, uint32_t Player, iVector* Rotation, iVector* Position, bool RotXYZ,
                                int32_t scale)
{
  iVector TmpCamPos = {0, 0, 0};

  /*HACK HACK HACK!
  if its a 'tall thin (ie tower)' structure stat with something on the top - offset the
  position to show the object on top*/
  if (Stats->pIMD->nconnectors && scale == SMALL_STRUCT_SCALE && getStructureStatHeight(Stats) > TOWER_HEIGHT)
    Position->y -= 20;

  setMatrix(Position, Rotation, &TmpCamPos, RotXYZ);
  scaleMatrix(scale);

  /* Draw the building's base first */
  iIMDShape* baseImd = Stats->pBaseIMD;

  if (baseImd != nullptr)
    pie_Draw3DShape(baseImd, 0, getPlayerColour(selectedPlayer), pie_MAX_BRIGHT_LEVEL, 0, pie_BUTTON,
                    0);// ajl changed 0 to selectedPlayer
  pie_Draw3DShape(Stats->pIMD, 0, getPlayerColour(selectedPlayer), pie_MAX_BRIGHT_LEVEL, 0, pie_BUTTON,
                  0);// ajl changed 0 to selectedPlayer

  //and draw the turret
  if (Stats->pIMD->nconnectors)
  {
    iIMDShape* weaponImd = nullptr;//weapon is gun ecm or sensor
    iIMDShape* mountImd = nullptr;
    iIMDShape* strImd = Stats->pIMD;

    if (Stats->psWeapStat != nullptr)
    {
      weaponImd = Stats->psWeapStat->pIMD;
      mountImd = Stats->psWeapStat->pMountGraphic;
    }

    if (weaponImd == nullptr)
    {
      //check for ECM
      if (Stats->pECM != nullptr)
      {
        weaponImd = Stats->pECM->pIMD;
        mountImd = Stats->pECM->pMountGraphic;
      }
    }

    if (weaponImd == nullptr)
    {
      //check for sensor
      if (Stats->pSensor != nullptr)
      {
        weaponImd = Stats->pSensor->pIMD;
        mountImd = Stats->pSensor->pMountGraphic;
      }
    }

    //draw Weapon/ECM/Sensor for structure
    if (weaponImd != nullptr)
    {
      iV_MatrixBegin();
      iV_TRANSLATE(strImd->connectors->x, strImd->connectors->z, strImd->connectors->y);
      Transform::RotateY(DEG(0));
      if (mountImd != nullptr)
      {
        pie_Draw3DShape(mountImd, 0, getPlayerColour(selectedPlayer), pie_MAX_BRIGHT_LEVEL, 0, pie_BUTTON, 0);
        if (mountImd->nconnectors) { iV_TRANSLATE(mountImd->connectors->x, mountImd->connectors->z, mountImd->connectors->y); }
      }
      iV_MatrixRotateX(DEG(0));
      pie_Draw3DShape(weaponImd, 0, getPlayerColour(selectedPlayer), pie_MAX_BRIGHT_LEVEL, 0, pie_BUTTON, 0);
      //we have a droid weapon so do we draw a muzzle flash
      iV_MatrixEnd();
    }
  }

  unsetMatrix();
}

// Render a component given a BASE_STATS structure.
//
void displayComponentButton(BASE_STATS* Stat, iVector* Rotation, iVector* Position, bool RotXYZ, int32_t scale)
{
  iIMDShape* ComponentIMD = nullptr;
  iIMDShape* MountIMD = nullptr;
  int32_t compID;
  iVector TmpCamPos = {0, 0, 0};

  setMatrix(Position, Rotation, &TmpCamPos, RotXYZ);
  scaleMatrix(scale);

  compID = StatIsComponent(Stat);
  if (compID > 0)
    StatGetComponentIMD(Stat, compID, &ComponentIMD, &MountIMD);
  else
  {
    unsetMatrix();
    return;
  }

  /* VTOL bombs are only stats allowed to have NULL ComponentIMD */
  if ((ComponentIMD == nullptr) && ((StatIsComponent(Stat) != COMP_WEAPON) || ((WEAPON_STATS*)Stat)->weaponSubClass != WSC_BOMB))
    DebugTrace("ComponentPIE == NULL : File : {} Line : {}\n", __FILE__, __LINE__);

  if (MountIMD)
    pie_Draw3DShape(MountIMD, 0, getPlayerColour(selectedPlayer), pie_MAX_BRIGHT_LEVEL, 0, pie_BUTTON,
                    0);// ajl changed 0 to selectedPlayer
  if (ComponentIMD)
    pie_Draw3DShape(ComponentIMD, 0, getPlayerColour(selectedPlayer), pie_MAX_BRIGHT_LEVEL, 0, pie_BUTTON,
                    0);// ajl changed 0 to selectedPlayer

  unsetMatrix();
}

// Render a research item given a BASE_STATS structure.
//
void displayResearchButton(BASE_STATS* Stat, iVector* Rotation, iVector* Position, bool RotXYZ, int32_t scale)
{
  iIMDShape* ResearchIMD = ((RESEARCH*)Stat)->pIMD;
  iIMDShape* MountIMD = ((RESEARCH*)Stat)->pIMD2;
  iVector TmpCamPos = {0, 0, 0};

  if (ResearchIMD)
  {
    setMatrix(Position, Rotation, &TmpCamPos, RotXYZ);
    scaleMatrix(scale);

    if (MountIMD) { pie_Draw3DShape(MountIMD, 0, getPlayerColour(selectedPlayer), pie_MAX_BRIGHT_LEVEL, 0, pie_BUTTON, 0); }
    pie_Draw3DShape(ResearchIMD, 0, getPlayerColour(selectedPlayer), pie_MAX_BRIGHT_LEVEL, 0, pie_BUTTON, 0);

    unsetMatrix();
  }
}

// Render a composite droid given a DROID_TEMPLATE structure.
//
void displayComponentButtonTemplate(DROID_TEMPLATE* psTemplate, iVector* Rotation, iVector* Position, bool RotXYZ, int32_t scale)
{
  static DROID Droid = {};	// Made static to reduce stack usage.
  iVector mountRotation = {0, 0, 0};
  iVector TmpCamPos = {0, 0, 0};

  setMatrix(Position, Rotation, &TmpCamPos, RotXYZ);
  scaleMatrix(scale);

  // Decide how to sort it.

  int32_t difference = Rotation->y % 360;

  if ((difference > 0 && difference < 180) || difference < -180)
    leftFirst = false;
  else
    leftFirst = true;

  droidSetBits(psTemplate, &Droid);
  Droid.player = static_cast<uint8_t>(selectedPlayer);

  Droid.x = Droid.y = Droid.z = 0;	// important for psx stuff ...

  //draw multi component object as a button object
  displayCompObj((BASE_OBJECT*)&Droid, &mountRotation, true);

  unsetMatrix();
}

// Render a composite droid given a DROID structure.
//
void displayComponentButtonObject(DROID* psDroid, iVector* Rotation, iVector* Position, bool RotXYZ, int32_t scale)
{
  int32_t difference;
  iVector mountRotation = {0, 0, 0};
  iVector TmpCamPos = {0, 0, 0};

  setMatrix(Position, Rotation, &TmpCamPos, RotXYZ);
  scaleMatrix(scale);

  // Decide how to sort it.
  difference = Rotation->y % 360;

  if ((difference > 0 && difference < 180) || difference < -180)
    leftFirst = false;
  else
    leftFirst = true;

  // And render the composite object.
  //draw multi component object as a button object
  displayCompObj((BASE_OBJECT*)psDroid, &mountRotation, true);

  unsetMatrix();
}

/* Assumes matrix context is already set */
void displayComponentObject(BASE_OBJECT* psObj)
{
  //iIMDShape	*psShape;
  iVector position, rotation, mountRotation;	//,null;

  auto psDroid = (DROID*)psObj;

  // (DX12 diagnostics) sample soldier-type droids to see whether they reach
  // rendering with a valid body IMD.
  if (psDroid->droidType == DROID_PERSON || cyborgDroid(psDroid))
  {
    static uint32_t s_dbgSoldier = 0;
    if ((s_dbgSoldier++ % 64) == 0)
    {
      iIMDShape* dbgBody = BODY_IMD(psDroid, psDroid->player);
      DebugTrace("soldier: type={} player={} vis={} body={} npolys={} npoints={}\n",
                 static_cast<int>(psDroid->droidType), static_cast<int>(psDroid->player),
                 static_cast<int>(psDroid->visible[selectedPlayer]), dbgBody ? "ok" : "NULL",
                 dbgBody ? dbgBody->npolys : -1, dbgBody ? dbgBody->npoints : -1);
    }
  }

  uint32_t worldAngle = static_cast<uint32_t>(g_player.r.y) / DEG_1 % 360;
  int32_t difference = (worldAngle - psObj->direction);

  if ((difference > 0 && difference < 180) || difference < -180)
    leftFirst = false;
  else
    leftFirst = true;

  /* Push the matrix */
  Transform::Push();

  /* Get internal tile units coordinates */
  int32 xShift = g_player.p.x & (TILE_UNITS - 1);
  int32 zShift = g_player.p.z & (TILE_UNITS - 1);

  /* Mask out to tile_units resolution */
  Transform::Translate(xShift, 0, -zShift);

  /* Get the real position */
  position.x = (psDroid->x - g_player.p.x) - terrainMidX * TILE_UNITS;
  position.z = terrainMidY * TILE_UNITS - (psDroid->y - g_player.p.z);
  position.y = psDroid->z;

  //{
  //	position.y += bobTransporterHeight();
  //}
  //if(psPropStats->propulsionType == LIFT)
  if (psDroid->droidType == DROID_TRANSPORTER)
    position.y += bobTransporterHeight();

  /* Get all the pitch,roll,yaw info */
  rotation.y = -static_cast<int32_t>(psDroid->direction);
  rotation.x = psDroid->pitch;
  rotation.z = psDroid->roll;

  /* Get rotation info for the mounting too (holds the gun */
  mountRotation.y = -static_cast<int32_t>(psDroid->turretRotation);
  mountRotation.x = psDroid->turretPitch;
  mountRotation.z = 0;

  /* Translate origin */
  Transform::Translate(position.x, position.y, position.z);

  /* Rotate for droid */
  Transform::RotateY(DEG(rotation.y));
  Transform::RotateX(DEG(rotation.x));
  Transform::RotateZ(DEG(rotation.z));

  if ((gameTime - psDroid->timeLastHit < GAME_TICKS_PER_SEC) && psDroid->lastHitWeapon == WSC_ELECTRONIC)
    objectShimmy((BASE_OBJECT*)psDroid);

  if (psDroid->lastHitWeapon == WSC_EMP &&(gameTime - psDroid->timeLastHit < EMP_DISABLE_TIME))
  {
    iVector position;

    //add an effect on the droid
    position.x = psDroid->x + DROID_EMP_SPREAD;
    position.y = psDroid->z + rand() % 8;
    position.z = psDroid->y + DROID_EMP_SPREAD;
    effectGiveAuxVar(90 + rand() % 20);
    addEffect(&position, EFFECT_EXPLOSION, EXPLOSION_TYPE_PLASMA, false, nullptr, 0);
  }

  if (godMode || (psDroid->visible[selectedPlayer] == UINT8_MAX))
  //ingame not button object
    displayCompObj(psObj, &mountRotation, false);
  else
  {
    // make sure it's not over water.
    uint32_t tileX = psDroid->x / TILE_UNITS;
    uint32_t tileY = psDroid->y / TILE_UNITS;
    // double check it's on map
    if ((tileX >= 0) &&(tileY >= 0) &&(tileX < mapWidth) &&(tileY < mapHeight))
    {
      MAPTILE* psTile = mapTile(tileX, tileY);
      if (TERRAIN_TYPE(psTile) != TER_WATER)
      {
        int32_t frame = gameTime / BLIP_ANIM_DURATION + psDroid->id; //visible[selectedPlayer];
        pie_Draw3DShape(getImdFromIndex(MI_BLIP), frame, 0, pie_MAX_BRIGHT_LEVEL, 0, pie_ADDITIVE,
                        (psDroid->visible[selectedPlayer] / 2));
      }
    }
  }
  Transform::Pop();
}

/* Assumes matrix context is already set */
void displayCompObj(BASE_OBJECT* psObj, iVector* mountRotation, bool bButton)
{
  iVector null;
  iPoint screenCoords;
  int32_t iConnector;
  int32_t pieFlag, iPieData;
  uint32_t brightness, specular;
  uint32_t colour;

  /* Cast the droid pointer */
  auto psDroid = (DROID*)psObj;
  if ((gameTime - psDroid->timeLastHit < GAME_TICKS_PER_SEC / 4) && psDroid->lastHitWeapon == WSC_ELECTRONIC && !gamePaused())
  {
    colour = getPlayerColour(rand() % MAX_PLAYERS);
  }
  else
    colour = getPlayerColour(psDroid->player);

  //set pieflag for button object or ingame object
  if (bButton)
    pieFlag = pie_BUTTON;
  else
    pieFlag = 0;

  if (!pieFlag)
    brightness = lightDoFogAndIllumination(psDroid->illumination, getCentreX() - psDroid->x, getCentreZ() - psDroid->y, &specular);
  else
  {
    brightness = pie_MAX_BRIGHT_LEVEL;
    specular = 0;
  }

  //	/* No auxilliary rotation */
  null.x = null.y = null.z = 0;

  /* We've got a z value here _and_ screen coords of origin */
  pie_RotProj(&null, &screenCoords);

  /* set default components transparent */
  if (psDroid->asBits[COMP_PROPULSION].nStat == 0)
  {
    pieFlag |= pie_TRANSLUCENT;
    iPieData = DEFAULT_COMPONENT_TRANSLUCENCY;
  }
  else
    iPieData = 0;

  iIMDShape* psShape = (leftFirst ? getLeftPropulsionIMD(psDroid) : getRightPropulsionIMD(psDroid));
  if (psShape != nullptr)
    pie_Draw3DShape(psShape, 0, colour, brightness, specular, pieFlag, iPieData);

  /* set default components transparent */
  if (psDroid->asBits[COMP_BODY].nStat == 0)
  {
    pieFlag |= pie_TRANSLUCENT;
    iPieData = DEFAULT_COMPONENT_TRANSLUCENCY;
  }
  else
  {
    pieFlag &= ~pie_TRANSLUCENT;
    iPieData = 0;
  }

  /* Get the body graphic now*/
  psShape = BODY_IMD(psDroid, psDroid->player);
  if (psShape != nullptr)
  {
    if (psDroid->droidType == DROID_PERSON)
    {
      /* draw body if not animating */
      if (psDroid->psCurAnim == nullptr || psDroid->psCurAnim->bVisible == false)
      {
        scaleMatrix(75);
        pie_Draw3DShape(psShape, 0, psDroid->player - 6, brightness, specular, pieFlag, iPieData);
      }
    }
    else if (cyborgDroid(psDroid))
    {
      /* draw body if cyborg not animating */
      if (psDroid->psCurAnim == nullptr || psDroid->psCurAnim->bVisible == false)
        pie_Draw3DShape(psShape, 0, colour, brightness, specular, pieFlag, iPieData);
    }
    else
      pie_Draw3DShape(psShape, 0, colour, brightness, specular, pieFlag, iPieData);
  }

  /* get propulsion stats */
  PROPULSION_STATS* psPropStats = &asPropulsionStats[psDroid->asBits[COMP_PROPULSION].nStat];

  /* render vtol jet if flying - horrible hack - GJ */
  if (((psPropStats->propulsionType == LIFT) && (!cyborgDroid(psDroid))) && (!bButton))
  {
    /* show flame if above ground */
    if (psDroid->sMove.Status != MOVEINACTIVE)
    {
      /* draw flame if found  */

      /* GJ TODO: add flame-finding code here */
      iIMDShape* psJet = asBodyStats[psDroid->asBits[COMP_BODY].nStat].pFlameIMD;

      if (psJet != nullptr)
      {
        pie_Draw3DShape(psJet, getStaticTimeValueRange(100, psJet->numFrames), colour ,
                        brightness, specular, pie_ADDITIVE, 200);
      }
    }
  }

  //don't change the screen coords of an object if drawing it in a button
  if (!bButton)
    /* set up all the screen coords stuff - need to REMOVE FROM THIS LOOP */
    calcScreenCoords(psDroid);

  /* set default components transparent */
  if (psDroid->asWeaps[0].nStat == 0 && psDroid->asBits[COMP_SENSOR].nStat == 0 && psDroid->asBits[COMP_ECM].nStat == 0 && psDroid->
    asBits[COMP_BRAIN].nStat == 0 && psDroid->asBits[COMP_REPAIRUNIT].nStat == 0 && psDroid->asBits[COMP_CONSTRUCT].nStat == 0)
  {
    pieFlag |= pie_TRANSLUCENT;
    iPieData = DEFAULT_COMPONENT_TRANSLUCENCY;
  }
  else
  {
    pieFlag &= ~pie_TRANSLUCENT;
    iPieData = 0;
  }

  /* Indenting here is only to show new matrix context */
  {
    psShape = BODY_IMD(psDroid, psDroid->player);
    Transform::Push();
    if (psShape->nconnectors)
    {
      /* vtol weapons attach to connector 2 (underneath);
       * all others to connector 1 */
      if ((psPropStats->propulsionType == LIFT) && psDroid->droidType == DROID_WEAPON)
        iConnector = 1;
      else
        iConnector = 0;

      /* Now we need to move for the mount point */
      Transform::Translate(psShape->connectors[iConnector].x, psShape->connectors[iConnector].z, psShape->connectors[iConnector].y);

      /* Rotate the turret */
      Transform::RotateY(DEG(mountRotation->y));

      /* vtol weapons inverted */
      if (iConnector == 1)
        Transform::RotateZ(DEG_360 / 2);//this might affect gun rotation

      /* Draw it */
      switch (psDroid->droidType)
      {
        case DROID_DEFAULT:
        case DROID_TRANSPORTER:
        case DROID_CYBORG:
        case DROID_CYBORG_SUPER:
        case DROID_WEAPON:
        case DROID_COMMAND:		// command droids have a weapon to store all the graphics
          /*	Get the mounting graphic - we've already moved to the right position
          Allegedly - all droids will have a mount graphic so this shouldn't
          fall on it's arse......*/
          /* Double check that the weapon droid actually has any */
          //if(psDroid->numWeaps)
          if (psDroid->asWeaps[0].nStat > 0 || psDroid->droidType == DROID_DEFAULT)
          {
            psShape = WEAPON_MOUNT_IMD(psDroid, psDroid->player);
            /* Draw it */
            //if(psDroid->numWeaps) already done this check above?!
            {
              Transform::Translate(0, 0, psDroid->asWeaps[0].recoilValue / 3);
            }
            if (psShape)
              pie_Draw3DShape(psShape, 0, colour, brightness, specular, pieFlag, iPieData);

            //if(psDroid->numWeaps) already done this check above?!
            {
              Transform::Translate(0, 0, psDroid->asWeaps[0].recoilValue);
            }

            /* translate for weapon mount point if cyborg */
            //if( psDroid->droidType == DROID_CYBORG &&
            if (cyborgDroid(psDroid) && psShape && psShape->nconnectors)
            {
              Transform::Translate(psShape->connectors[0].x, psShape->connectors[0].z, psShape->connectors[0].y);
            }

            /* vtol weapons inverted */
            if (iConnector == 1)
              //pitch the barrel down
              Transform::RotateX(DEG(-mountRotation->x));
            else
              //pitch the barrel up
              Transform::RotateX(DEG(mountRotation->x));

            /* Get the weapon (gun?) graphic */
            psShape = WEAPON_IMD(psDroid, psDroid->player);
            /* Draw it */
            if (psShape)
              pie_Draw3DShape(psShape, 0, colour, brightness, specular, pieFlag, iPieData);
            //we have a droid weapon so do we draw a muzzle flash
            if (psShape && psShape->nconnectors)
            {
              /* Now we need to move to the end fo the barrel */
              Transform::Translate(psShape->connectors[0].x, psShape->connectors[0].z, psShape->connectors[0].y);
              //and draw the muzzle flash
              //animate for the duration of the flash only
              psShape = MUZZLE_FLASH_PIE(psDroid, psDroid->player);
              if (psShape)
              {
                //assume no clan colours formuzzle effects
                if ((psShape->numFrames == 0) || (psShape->animInterval <= 0))//no anim so display one frame for a fixed time
                {
                  if (gameTime < (psDroid->asWeaps->lastFired + BASE_MUZZLE_FLASH_DURATION))
                    pie_Draw3DShape(psShape, 0, 0, brightness, 0, pieFlag | pie_ADDITIVE, EFFECT_MUZZLE_ADDITIVE);//muzzle flash
                }
                else
                {
                  int32_t frame = (gameTime - psDroid->asWeaps->lastFired) / psShape->animInterval;
                  if (frame < psShape->numFrames)
                    pie_Draw3DShape(psShape, frame, 0, brightness, 0, pieFlag | pie_ADDITIVE, EFFECT_MUZZLE_ADDITIVE);//muzzle flash
                }
              }
            }
          }
          break;

        case DROID_SENSOR:
          /*	Get the mounting graphic - we've already moved to the right position
          Allegedly - all droids will have a mount graphic so this shouldn't
          fall on it's arse......*/
          psShape = SENSOR_MOUNT_IMD(psDroid, psDroid->player);
          /* Draw it */
          if (psShape)
            pie_Draw3DShape(psShape, 0, colour/*getPlayerColour( psDroid->player)*/, brightness, specular, pieFlag, iPieData);

          /* Get the sensor graphic, assuming it's there */
          psShape = SENSOR_IMD(psDroid, psDroid->player);
          /* Draw it */
          if (psShape)
            //					Transform::RotateY(DEG(getStaticTimeValueRange(7920,360)));
            //					Transform::RotateY(DEG(psDroid->turretRotation));
            pie_Draw3DShape(psShape, 0, colour/*getPlayerColour( psDroid->player)*/, brightness, specular, pieFlag, iPieData);
          break;

        case DROID_CONSTRUCT:
        case DROID_CYBORG_CONSTRUCT:
          /*	Get the mounting graphic - we've already moved to the right position
          Allegedly - all droids will have a mount graphic so this shouldn't
          fall on it's arse......*/
          psShape = CONSTRUCT_MOUNT_IMD(psDroid, psDroid->player);
          /* Draw it */
          if (psShape)
            pie_Draw3DShape(psShape, 0, colour/*getPlayerColour( psDroid->player)*/, brightness, specular, pieFlag, iPieData);

          /* translate for construct mount point if cyborg */
          if (cyborgDroid(psDroid) && psShape && psShape->nconnectors)
          {
            Transform::Translate(psShape->connectors[0].x, psShape->connectors[0].z, psShape->connectors[0].y);
          }

          /* Get the construct graphic assuming it's there */
          psShape = CONSTRUCT_IMD(psDroid, psDroid->player);

          /* Draw it */
          if (psShape)
            pie_Draw3DShape(psShape, 0, colour/*getPlayerColour( psDroid->player)*/, brightness, specular, pieFlag, iPieData);

          break;
        case DROID_ECM:
          /*	Get the mounting graphic - we've already moved to the right position
          Allegedly - all droids will have a mount graphic so this shouldn't
          fall on it's arse......*/
          psShape = ECM_MOUNT_IMD(psDroid, psDroid->player);
          /* Draw it */
          if (psShape)
            pie_Draw3DShape(psShape, 0, colour, brightness, specular, pieFlag, iPieData);

          /* Get the ECM graphic assuming it's there.... */
          psShape = ECM_IMD(psDroid, psDroid->player);
          /* Draw it */
          if (psShape)
            pie_Draw3DShape(psShape, 0, colour, brightness, specular, pieFlag, iPieData);
          break;
        case DROID_REPAIR:
        case DROID_CYBORG_REPAIR:
          /*	Get the mounting graphic - we've already moved to the right position
          Allegedly - all droids will have a mount graphic so this shouldn't
          fall on it's arse......*/
          psShape = REPAIR_MOUNT_IMD(psDroid, psDroid->player);
          /* Draw it */
          if (psShape)
            pie_Draw3DShape(psShape, 0, colour /*getPlayerColour( psDroid->player)*/, brightness, specular, pieFlag, iPieData);

          /* translate for construct mount point if cyborg */
          if (cyborgDroid(psDroid) && psShape && psShape->nconnectors)
          {
            Transform::Translate(psShape->connectors[0].x, psShape->connectors[0].z, psShape->connectors[0].y);
          }

          /* Get the Repair graphic assuming it's there.... */
          psShape = REPAIR_IMD(psDroid, psDroid->player);

          /* Draw it */
          if (psShape)
          {
            pie_Draw3DShape(psShape, 0, colour /*getPlayerColour( psDroid->player)*/, brightness, specular, pieFlag, iPieData);
            if (psShape->nconnectors && psDroid->action == DACTION_DROIDREPAIR)
            {
              Transform::Translate(psShape->connectors[0].x, psShape->connectors[0].z, psShape->connectors[0].y);
              Transform::Translate(0, -20, 0);

              psShape = getImdFromIndex(MI_FLAME);

              /* Rotate for droid */
              Transform::RotateY(DEG(static_cast<int32_t>(psDroid->direction)));
              Transform::RotateX(DEG(-psDroid->pitch));
              Transform::RotateZ(DEG(-psDroid->roll));
              Transform::RotateY(DEG(-mountRotation->y));

              iV_MatrixRotateY(-g_player.r.y);
              iV_MatrixRotateX(-g_player.r.x);

              pie_Draw3DShape(psShape, getStaticTimeValueRange(100, psShape->numFrames), 0, brightness, 0, pie_ADDITIVE, 140);

              iV_MatrixRotateX(g_player.r.x);
              iV_MatrixRotateY(g_player.r.y);
            }
          }
          break;
        case DROID_PERSON:
          // no extra mounts for people
          break;
        default:
          Fatal("Whoa! Weirdy type of droid found in drawComponentObject!!!");
          break;
      }
    }
    /*	We've also got a handle on the psShape here for the weapon which has a connector to point to
      muzzle flash attachment points - just grab it from psShape->connectors->[x|y|z] */

    /* Pop Matrix */
    Transform::Pop();
  } // end of illustrative indentation - see above

  /* set default components transparent */
  if (psDroid->asBits[COMP_PROPULSION].nStat == 0)
  {
    pieFlag |= pie_TRANSLUCENT;
    iPieData = DEFAULT_COMPONENT_TRANSLUCENCY;
  }
  else
  {
    pieFlag &= ~pie_TRANSLUCENT;
    iPieData = 0;
  }

  psShape = (leftFirst ? getRightPropulsionIMD(psDroid) : getLeftPropulsionIMD(psDroid));
  if (psShape != nullptr)
    pie_Draw3DShape(psShape, 0, colour /*getPlayerColour( psDroid->player)*/, brightness, specular, pieFlag, iPieData);
}

void destroyFXDroid(DROID* psDroid)
{
  iIMDShape* psImd = nullptr;
  iVector pos;

  int32_t widthScatter = TILE_UNITS / 4;
  int32_t breadthScatter = TILE_UNITS / 4;
  int32_t heightScatter = TILE_UNITS / 5;
  for (uint32_t i = 0; i < 5; i++)
  {
    pos.x = psDroid->x + widthScatter - rand() % (2 * widthScatter);
    pos.z = psDroid->y + breadthScatter - rand() % (2 * breadthScatter);
    pos.y = psDroid->z + 16 + heightScatter;
    switch (i)
    {
      case 0:
        switch (psDroid->droidType)
        {
          case DROID_DEFAULT:
          case DROID_CYBORG:
          case DROID_CYBORG_SUPER:
          case DROID_CYBORG_CONSTRUCT:
          case DROID_CYBORG_REPAIR:
          case DROID_WEAPON:
          case DROID_COMMAND:
            //if(psDroid->numWeaps)
            if (psDroid->asWeaps[0].nStat > 0)
              psImd = WEAPON_MOUNT_IMD(psDroid, psDroid->player);
            else
              //					psImd = debrisImds[rand()%MAX_DEBRIS];
              psImd = getRandomDebrisImd();
            break;
          default:
            //				psImd = debrisImds[rand()%MAX_DEBRIS];
            psImd = getRandomDebrisImd();
            break;
        }
        break;
      case 1:
        switch (psDroid->droidType)
        {
          case DROID_DEFAULT:
          case DROID_CYBORG:
          case DROID_CYBORG_SUPER:
          case DROID_CYBORG_CONSTRUCT:
          case DROID_CYBORG_REPAIR:
          case DROID_WEAPON:
          case DROID_COMMAND:
            //if(psDroid->numWeaps)
            if (psDroid->asWeaps[0].nStat > 0)
              psImd = WEAPON_IMD(psDroid, psDroid->player);
            else
              //					psImd = debrisImds[rand()%MAX_DEBRIS];
              psImd = getRandomDebrisImd();
            break;
          default:
            //				psImd = debrisImds[rand()%MAX_DEBRIS];
            psImd = getRandomDebrisImd();
            break;
        }
        break;
      case 2:
      case 3:
      case 4:
        //			psImd = debrisImds[rand()%MAX_DEBRIS];
        psImd = getRandomDebrisImd();
        break;
    }
    if (psImd)
      addEffect(&pos, EFFECT_GRAVITON, GRAVITON_TYPE_EMITTING_DR, true, psImd, getPlayerColour(psDroid->player));
    else
      addEffect(&pos, EFFECT_GRAVITON, GRAVITON_TYPE_EMITTING_DR, true, getRandomDebrisImd(), 0);
  }
}

void compPersonToBits(DROID* psDroid)
{
  iVector position;	//,rotation,velocity;
  iIMDShape *headImd, *legsImd, *armImd, *bodyImd;

  if (!psDroid->visible[selectedPlayer])
    /* We can't see the person or cyborg - so get out */
    return;
  /* get bits pointers according to whether baba or cyborg*/
  if (cyborgDroid(psDroid))
  {
    headImd = getImdFromIndex(MI_CYBORG_HEAD);
    legsImd = getImdFromIndex(MI_CYBORG_LEGS);
    armImd = getImdFromIndex(MI_CYBORG_ARM);
    bodyImd = getImdFromIndex(MI_CYBORG_BODY);
  }
  else
  {
    headImd = getImdFromIndex(MI_BABA_HEAD);
    legsImd = getImdFromIndex(MI_BABA_LEGS);
    armImd = getImdFromIndex(MI_BABA_ARM);
    bodyImd = getImdFromIndex(MI_BABA_BODY);
  }

  /* Get where he's at */
  position.x = psDroid->x;
  position.y = psDroid->z + 1;
  position.z = psDroid->y;

  /* Tell about player colour */
  uint32_t col = getPlayerColour(psDroid->player);

  addEffect(&position, EFFECT_GRAVITON, GRAVITON_TYPE_GIBLET, true, headImd, col);
  addEffect(&position, EFFECT_GRAVITON, GRAVITON_TYPE_GIBLET, true, legsImd, col);
  addEffect(&position, EFFECT_GRAVITON, GRAVITON_TYPE_GIBLET, true, armImd, col);
  addEffect(&position, EFFECT_GRAVITON, GRAVITON_TYPE_GIBLET, true, bodyImd, col);
}

iIMDShape* getLeftPropulsionIMD(DROID* psDroid)
{
  uint32_t bodyStat = psDroid->asBits[COMP_BODY].nStat;
  uint32_t propStat = psDroid->asBits[COMP_PROPULSION].nStat;

  iIMDShape** imd = asBodyStats[bodyStat].ppIMDList;
  imd += (propStat * NUM_PROP_SIDES + LEFT_PROP);

  return *imd;
}

iIMDShape* getRightPropulsionIMD(DROID* psDroid)
{
  uint32_t bodyStat = psDroid->asBits[COMP_BODY].nStat;
  uint32_t propStat = psDroid->asBits[COMP_PROPULSION].nStat;

  iIMDShape** imd = asBodyStats[bodyStat].ppIMDList;
  imd += (propStat * NUM_PROP_SIDES + RIGHT_PROP);

  return *imd;
}

int32_t rescaleButtonObject(int32_t radius, int32_t baseScale, int32_t baseRadius)
{
  int32_t newScale = 100 * baseRadius;
  newScale /= radius;
  if (baseScale > 0)
  {
    newScale += baseScale;
    newScale /= 2;
  }
  return newScale;
}
