#include "pch.h"
#include "Component.h"
#include "BaseObj.h"
#include "Droid.h"

#include "Lighting.h"
#include "action.h"
#include "geo.h" //ivis matrix code
#include "ivisdef.h" //ivis matrix code
#include "pieState.h" //ivis render code
#include "piedef.h" //ivis matrix code

#define TESTLOWPOLY

#define GAME2PSX(x) (((x)*4096)/360)

#ifdef _WIN32
#define GetRadius(x) ((x)->sradius)
#else
#define GetRadius(x) ((x)->radius)
#endif

#include "Display.h"
#include "Display3d.h"
#include "E3Demo.h"
#include "Effects.h"
#include "FindPath.h"
#include "GTime.h"
#include "IntDisplay.h"
#include "Loop.h"
#include "Map.h"
#include "MiscImd.h"
#include "PieMode.h"
#include "Projectile.h"
#include "Stats.h"
#include "Transporter.h"
#include "bspfunc.h"
#include "ivispatch.h"

void unsetMatrix(void);
void setMatrix(const iVector* Position, const iVector* Rotation, iVector* CameraPos, BOOL RotXYZ);
void SetBSPObjectRot(SDWORD Yaw, SDWORD Pitch);

#define MAX_GROUP_SIZE	10

#define NUM_GIBLETS	5
#define BLIP_ANIM_DURATION			200

#define	DEFAULT_COMPONENT_TRANSLUCENCY	128

#define	DROID_EMP_SPREAD	(20 - rand()%40)

#ifdef PSX
#define NO_VTOL_TURRETS 	// don't draw turret if it's not a VTOL because they look crap.

static PIE PieParams;
static SDWORD ShadowSizeX=0;
static SDWORD ShadowSizeZ=0;
static BOOL bDrawShadow=TRUE;
static BOOL bInButton;
static BOOL ComponentTransparent;
static UWORD ComponentTransMode;
#endif

UDWORD droidScale = 100;
void displayComponentTemplate(DROID_TEMPLATE* psTemplate);
//void displayComponentObject(BASE_OBJECT *psObj);
#ifdef _WIN32
static void displayCompObj(BASE_OBJECT* psObj, iVector* mountRotation, BOOL bButton);
#else
// Returns false if nothing rendered.
static BOOL displayCompObj(BASE_OBJECT *psObj,iVector *mountRotation, BOOL bButton);
#endif
static iIMDShape* getLeftPropulsionIMD(const DROID* psDroid);
static iIMDShape* getRightPropulsionIMD(const DROID* psDroid);

static UDWORD getStructureHeight(const STRUCTURE* psStructure);

BOOL leftFirst;

SDWORD droidLightLevel = 224;
UDWORD lightInterval = 15;
UDWORD lightLastChanged;
SDWORD lightSpeed = 2;
extern UDWORD selectedPlayer;

UBYTE PlayerColour[MAX_PLAYERS];// = {0,1,2,3,4,5,6,7}

// Colour Lookups
// use col = MAX_PLAYERS for anycolour (see multiint.c)
BOOL setPlayerColour(const UDWORD _player, const UDWORD col)
{
  if (_player > MAX_PLAYERS || col > MAX_PLAYERS)
  {
    Fatal("setplayercolour: wrong values");
  }
  PlayerColour[(UBYTE)_player] = (UBYTE)col;
  return TRUE;
}

UBYTE getPlayerColour(const UDWORD pl) { return PlayerColour[pl]; }

void initPlayerColours(void)
{
  for (UBYTE i = 0; i < MAX_PLAYERS; i++)
    PlayerColour[i] = i;
}

void updateLightLevels(void)
{
  if (gameTime > lightLastChanged + lightInterval)
  {
    droidLightLevel += lightSpeed;
    lightLastChanged = gameTime;
    if (droidLightLevel > 255 OR droidLightLevel < 128)
    {
      if (lightSpeed > 0)
        lightSpeed = -lightSpeed;
      else
        lightSpeed = -lightSpeed;
    }
  }
}

#ifdef _WIN32
void setMatrix(const iVector* Position, const iVector* Rotation, iVector* CameraPos, const BOOL RotXYZ)
{
  iVector BSPCameraPos;
  OBJPOS Camera = {0, 0, 0};

  Camera.pitch = -45;
  Camera.yaw = 0;

  //	Rotation->y=0;

  GetRealCameraPos(&Camera, Position->z, &BSPCameraPos);
  //	SetBSPCameraPos(BSPCameraPos.x,BSPCameraPos.y,BSPCameraPos.z);	
  // Fixes BSP drawing in buttons. eg Player HQ.
  SetBSPCameraPos(BSPCameraPos.x, 500, BSPCameraPos.z);
  SetBSPObjectPos(0, 0, 0);			// For imd button the bsp is sourced at 0,0,0

  SetBSPObjectRot(DEG(-Rotation->y), 0);								// Droid rotation

  pie_MatBegin();

  pie_TRANSLATE(Position->x, Position->y, Position->z);

  if (RotXYZ)
  {
    pie_MatRotX(DEG(Rotation->x));
    pie_MatRotY(DEG(Rotation->y));
    pie_MatRotZ(DEG(Rotation->z));
  }
  else
  {
    pie_MatRotY(DEG(Rotation->y));
    pie_MatRotX(DEG(Rotation->x));
    pie_MatRotZ(DEG(Rotation->z));
  }
}

void unsetMatrix(void) { pie_MatEnd(); }
#else

static UWORD ButtonOTIndex = ORDERING_BUTTONRENDERING;


void setComponentButtonOTIndex(UWORD OTIndex)
{
	ButtonOTIndex = OTIndex;
}


void setMatrix(iVector *Position,iVector *Rotation,iVector *CameraPos,BOOL RotXYZ)
{
	iVector BSPCameraPos;
	OBJPOS Camera = {0,0,0};

	Camera.pitch=-45;
	Camera.yaw=0;

//	Rotation->y=0;

	GetRealCameraPos(&Camera,Position->z,&BSPCameraPos);
//	SetBSPCameraPos(BSPCameraPos.x,BSPCameraPos.y,BSPCameraPos.z);	
	// Fixes BSP drawing in buttons. eg Player HQ.
	SetBSPCameraPos(BSPCameraPos.x,500,BSPCameraPos.z);	
	SetBSPObjectPos(0,0,0);			// For imd button the bsp is sourced at 0,0,0


	SetBSPObjectRot(GAME2PSX(-Rotation->y),0);								// Droid rotation

	psxPushMatrix();
	psxiV_MatrixBegin();
	psxiV_MatrixAspectCorrect();

	geomTranslate(Position);
//	psxiV_TRANSLATE(Position->x,Position->y,Position->z);

	if(RotXYZ) {
		geomRotateMatrixYXZDeg(Rotation);
//		psxiV_MatrixRotateY(DEG(Rotation->y));
//		psxiV_MatrixRotateX(DEG(Rotation->x));
//		psxiV_MatrixRotateZ(DEG(Rotation->z));
	} else {
		geomRotateMatrixXYZDeg(Rotation);
//		psxiV_MatrixRotateX(DEG(Rotation->x));
//		psxiV_MatrixRotateY(DEG(Rotation->y));
//		psxiV_MatrixRotateZ(DEG(Rotation->z));
	}

	psxiv_SetIMDZ(ButtonOTIndex);
	psxUseMatrix();
}


void unsetMatrix(void)
{
	psxPopMatrix();
}
#endif

UDWORD getComponentDroidRadius(const DROID* psDroid)
{
  UNUSEDPARAMETER(psDroid);

  return 100;
}

UDWORD getComponentDroidTemplateRadius(const DROID_TEMPLATE* psDroid)
{
  UNUSEDPARAMETER(psDroid);

  return 100;
}

UDWORD getComponentRadius(BASE_STATS* psComponent)
{
  iIMDShape* ComponentIMD = NULL;
  iIMDShape* MountIMD = NULL;

  SDWORD compID = StatIsComponent(psComponent);
  if (compID > 0)
  {
    StatGetComponentIMD(psComponent, compID, &ComponentIMD, &MountIMD);
    //		ComponentIMD = StatGetComponentIMD(psComponent, compID);
    if (ComponentIMD)
      return GetRadius(ComponentIMD);// NULL component,should this be an error?
  }

  //	Fatal("Not a valid component");
  /* VTOL bombs are only stats allowed to have NULL ComponentIMD */
  if (StatIsComponent(psComponent) != COMP_WEAPON || ((WEAPON_STATS*)psComponent)->weaponSubClass != WSC_BOMB)
    DebugTrace("ComponentPIE == NULL : File : %s Line : %d\n",__FILE__,__LINE__);

#ifdef _WIN32
  return COMPONENT_RADIUS;
#else
	return PSX_BUTTON_SCALE;		// ffs 
#endif
}

UDWORD getResearchRadius(BASE_STATS* Stat)
{
  iIMDShape* ResearchIMD = ((RESEARCH*)Stat)->pIMD;

  if (ResearchIMD)
    return GetRadius(ResearchIMD);

  //	Fatal("Null IMD in getResearchRadius()");
  DebugTrace("ResearchPIE == NULL : File : %s Line : %d\n",__FILE__,__LINE__);

  return 100;
}

//#ifdef _WIN32
UDWORD getStructureSize(const STRUCTURE* psStructure)
{
  //radius based on base plate size

  UDWORD size = psStructure->pStructureType->baseWidth;
  if (psStructure->pStructureType->baseBreadth > size)
    size = psStructure->pStructureType->baseBreadth;
  return size;
}

//#else
UDWORD getStructureRadius(const STRUCTURE* psStructure)
{
  SDWORD Radius = GetRadius(psStructure->sDisplay.imd);

  iIMDShape* baseImd = psStructure->pStructureType->pBaseIMD;
  if (baseImd != NULL)
  {
    if (GetRadius(baseImd) > Radius)
      Radius = GetRadius(baseImd);
  }

  return Radius;
}

//#endif

//#ifdef _WIN32
UDWORD getStructureStatSize(const STRUCTURE_STATS* Stats)
{
  //radius based on base plate size

  UDWORD size = Stats->baseWidth;
  if (Stats->baseBreadth > size)
    size = Stats->baseBreadth;
  return size;
}

//#else
UDWORD getStructureStatRadius(const STRUCTURE_STATS* Stats, const UDWORD Player)
{
  SDWORD Radius = GetRadius(Stats->pIMD);

  UNUSEDPARAMETER(Player);

  iIMDShape* baseImd = Stats->pBaseIMD;
  if (baseImd != NULL)
  {
    if (GetRadius(baseImd) > Radius)
      Radius = GetRadius(baseImd);
  }

  return Radius;
}

//#endif

UDWORD getStructureHeight(const STRUCTURE* psStructure) { return getStructureStatHeight(psStructure->pStructureType); }

UDWORD getStructureStatHeight(STRUCTURE_STATS* psStat)
{
  if (psStat->pIMD)
  {
#ifdef _WIN32
    return psStat->pIMD->ymax - psStat->pIMD->ymin;
#else
        return (psStat->pIMD->ymax);
#endif
  }
  return 0;
}

void displayIMDButton(iIMDShape* IMDShape, const iVector* Rotation, const iVector* Position, const BOOL RotXYZ, const SDWORD scale)
{
  iVector TmpCamPos = {0, 0, 0};

  setMatrix(Position, Rotation, &TmpCamPos, RotXYZ);
  scaleMatrix(scale);
#ifdef PSX
	
	psxUseMatrix();



#endif

#ifdef _WIN32
  pie_SetFogStatus(FALSE);
  pie_Draw3DShape(IMDShape, 0, getPlayerColour(selectedPlayer), pie_MAX_BRIGHT_LEVEL, 0, pie_BUTTON,
                  0); // ajl changed 0 to selectedPlayer
#else
	if(IMDShape) {
		DrawPie(IMDShape,NULL);
	}
#endif
  unsetMatrix();
}

void displayStructureButton(STRUCTURE* psStructure, const iVector* Rotation, iVector* Position, const BOOL RotXYZ,
                            const SDWORD scale)
{
  iIMDShape *baseImd, *strImd, *mountImd, *weaponImd;
  UDWORD nWeaponStat;
  iVector TmpCamPos = {0, 0, 0};

  /*HACK HACK HACK! 
  if its a 'tall thin (ie tower)' structure with something on the top - offset the 
  position to show the object on top*/
  if (psStructure->pStructureType->pIMD->nconnectors AND scale == SMALL_STRUCT_SCALE AND getStructureHeight(psStructure) >
    TOWER_HEIGHT)
  {
#ifdef _WIN32
    Position->y -= 20;
#else
        Position->y += 20;	// Not sure why but need to negate it on PSX.
#endif
  }

#ifdef _WIN32
  SetBSPObjectPos(0, 0, 0);
#endif
  setMatrix(Position, Rotation, &TmpCamPos, RotXYZ);
  scaleMatrix(scale);
#ifdef PSX
	psxUseMatrix();
#endif

  /* Draw the building's base first */
  baseImd = psStructure->pStructureType->pBaseIMD;
#ifdef _WIN32
  if (baseImd != NULL)
    pie_Draw3DShape(baseImd, 0, getPlayerColour(selectedPlayer), pie_MAX_BRIGHT_LEVEL, 0, pie_BUTTON,
                    0);		// ajl changed 0 to selectedPlayer
  pie_Draw3DShape(psStructure->sDisplay.imd, 0, getPlayerColour(selectedPlayer), pie_MAX_BRIGHT_LEVEL, 0, pie_BUTTON,
                  0);	// ajl changed 0 to selectedPlayer
  //and draw the turret
  if (psStructure->sDisplay.imd->nconnectors)
  {
    weaponImd = NULL;//weapon is gun ecm or sensor
    mountImd = NULL;
    strImd = psStructure->sDisplay.imd;
    //get an imd to draw on the connector priority is weapon, ECM, sensor
    //check for weapon
    //if (psStructure->numWeaps > 0)
    if (psStructure->asWeaps[0].nStat > 0)
    {
      nWeaponStat = psStructure->asWeaps[0].nStat;
      weaponImd = asWeaponStats[nWeaponStat].pIMD;
      mountImd = asWeaponStats[nWeaponStat].pMountGraphic;
    }

    if (weaponImd == NULL)
    {
      //check for ECM
      if (psStructure->pStructureType->pECM != NULL)
      {
        weaponImd = psStructure->pStructureType->pECM->pIMD;
        mountImd = psStructure->pStructureType->pECM->pMountGraphic;
      }
    }

    if (weaponImd == NULL)
    {
      //check for sensor
      if (psStructure->pStructureType->pSensor != NULL)
      {
        weaponImd = psStructure->pStructureType->pSensor->pIMD;
        mountImd = psStructure->pStructureType->pSensor->pMountGraphic;
      }
    }

    //draw Weapon/ECM/Sensor for structure
    if (weaponImd != NULL)
    {
      iV_MatrixBegin();
      iV_TRANSLATE(strImd->connectors->x, strImd->connectors->z, strImd->connectors->y);
      pie_MatRotY(DEG(-(SDWORD)psStructure->turretRotation));
      if (mountImd != NULL)
      {
        pie_Draw3DShape(mountImd, 0, getPlayerColour(selectedPlayer), pie_MAX_BRIGHT_LEVEL, 0, pie_BUTTON, 0);
        if (mountImd->nconnectors)
          iV_TRANSLATE(mountImd->connectors->x, mountImd->connectors->z, mountImd->connectors->y);
      }
      iV_MatrixRotateX(DEG(psStructure->turretPitch));
      pie_Draw3DShape(weaponImd, 0, getPlayerColour(selectedPlayer), pie_MAX_BRIGHT_LEVEL, 0, pie_BUTTON, 0);
      //we have a droid weapon so do we draw a muzzle flash
      iV_MatrixEnd();
    }
  }
#else	// PSX version.
	renderStructureConnectors(psStructure,NULL,TRUE);
	if(psStructure->sDisplay.imd) {
		DrawPie(psStructure->sDisplay.imd,NULL);
	}
	if(baseImd!=NULL) {
		DrawPie(baseImd,NULL);
	}
#endif
  unsetMatrix();
}

void displayStructureStatButton(STRUCTURE_STATS* Stats, UDWORD Player, iVector* Rotation, iVector* Position, BOOL RotXYZ,
                                SDWORD scale)
{
#ifdef _WIN32
  iVector TmpCamPos = {0, 0, 0};
  //UDWORD			nWeaponStat;

  UNUSEDPARAMETER(Player);

  /*HACK HACK HACK! 
  if its a 'tall thin (ie tower)' structure stat with something on the top - offset the 
  position to show the object on top*/
  if (Stats->pIMD->nconnectors AND scale == SMALL_STRUCT_SCALE AND getStructureStatHeight(Stats) > TOWER_HEIGHT)
    Position->y -= 20;

  setMatrix(Position, Rotation, &TmpCamPos, RotXYZ);
  scaleMatrix(scale);

  /* Draw the building's base first */
  iIMDShape* baseImd = Stats->pBaseIMD;

  if (baseImd != NULL)
    pie_Draw3DShape(baseImd, 0, getPlayerColour(selectedPlayer), pie_MAX_BRIGHT_LEVEL, 0, pie_BUTTON,
                    0);// ajl changed 0 to selectedPlayer
  pie_Draw3DShape(Stats->pIMD, 0, getPlayerColour(selectedPlayer), pie_MAX_BRIGHT_LEVEL, 0, pie_BUTTON,
                  0);// ajl changed 0 to selectedPlayer

  //and draw the turret
  if (Stats->pIMD->nconnectors)
  {
    iIMDShape* weaponImd = NULL;//weapon is gun ecm or sensor
    iIMDShape* mountImd = NULL;
    iIMDShape* strImd = Stats->pIMD;
    //get an imd to draw on the connector priority is weapon, ECM, sensor
    //check for weapon
    //if (Stats->numWeaps > 0)
    //can only have the one
    if (Stats->psWeapStat != NULL)
    {
      /*nWeaponStat = Stats->defaultWeap;
      weaponImd =  Stats->asWeapList[nWeaponStat]->pIMD;
      mountImd =  Stats->asWeapList[nWeaponStat]->pMountGraphic;*/
      weaponImd = Stats->psWeapStat->pIMD;
      mountImd = Stats->psWeapStat->pMountGraphic;
    }

    if (weaponImd == NULL)
    {
      //check for ECM
      if (Stats->pECM != NULL)
      {
        weaponImd = Stats->pECM->pIMD;
        mountImd = Stats->pECM->pMountGraphic;
      }
    }

    if (weaponImd == NULL)
    {
      //check for sensor
      if (Stats->pSensor != NULL)
      {
        weaponImd = Stats->pSensor->pIMD;
        mountImd = Stats->pSensor->pMountGraphic;
      }
    }

    //draw Weapon/ECM/Sensor for structure
    if (weaponImd != NULL)
    {
      iV_MatrixBegin();
      iV_TRANSLATE(strImd->connectors->x, strImd->connectors->z, strImd->connectors->y);
      pie_MatRotY(DEG(0));
      if (mountImd != NULL)
      {
        pie_Draw3DShape(mountImd, 0, getPlayerColour(selectedPlayer), pie_MAX_BRIGHT_LEVEL, 0, pie_BUTTON, 0);
        if (mountImd->nconnectors)
          iV_TRANSLATE(mountImd->connectors->x, mountImd->connectors->z, mountImd->connectors->y);
      }
      iV_MatrixRotateX(DEG(0));
      pie_Draw3DShape(weaponImd, 0, getPlayerColour(selectedPlayer), pie_MAX_BRIGHT_LEVEL, 0, pie_BUTTON, 0);
      //we have a droid weapon so do we draw a muzzle flash
      iV_MatrixEnd();
    }
  }

  unsetMatrix();
#else
 	iIMDShape		*baseImd;
	iVector TmpCamPos = {0,0,0};

	UNUSEDPARAMETER(Player);

    /*HACK HACK HACK! 
    if its a 'tall thin (ie tower)' structure stat with something on the top - offset the 
    position to show the object on top*/
    if (Stats->pIMD->nconnectors AND scale == SMALL_STRUCT_SCALE AND 
        getStructureStatHeight(Stats) > TOWER_HEIGHT)
    {
        Position->y += 20;
    }

	setMatrix(Position,Rotation,&TmpCamPos,RotXYZ);
	scaleMatrix(scale);

	psxUseMatrix();


	/* Draw the building's base first */
	baseImd = Stats->pBaseIMD;

	PieParams.Flags = 0;
	if(ComponentTransparent) {
		PieParams.Flags |= PIE_TRANSPARENT;
		PieParams.TransMode = ComponentTransMode;
	}

	if(Stats->pIMD) {
		renderStructureStatConnectors(Stats);
		DrawPie(Stats->pIMD,&PieParams);
	}
	if(baseImd!=NULL) {
		DrawPie(baseImd,&PieParams);
	}

	unsetMatrix();
#endif
}

// Render a component given a BASE_STATS structure.
//
void displayComponentButton(BASE_STATS* Stat, const iVector* Rotation, const iVector* Position, const BOOL RotXYZ,
                            const SDWORD scale)
{
  iIMDShape* ComponentIMD = NULL;
  iIMDShape* MountIMD = NULL;
  SDWORD compID;
  iVector TmpCamPos = {0, 0, 0};

  setMatrix(Position, Rotation, &TmpCamPos, RotXYZ);
  scaleMatrix(scale);
#ifdef PSX
	psxUseMatrix();
#endif

  compID = StatIsComponent(Stat);
  if (compID > 0)
  {
    StatGetComponentIMD(Stat, compID, &ComponentIMD, &MountIMD);
    //		ComponentIMD = StatGetComponentIMD(Stat, compID);
  }
  else
  {
    unsetMatrix();
    return;
  }

  /* VTOL bombs are only stats allowed to have NULL ComponentIMD */
  if (ComponentIMD == NULL && (StatIsComponent(Stat) != COMP_WEAPON || ((WEAPON_STATS*)Stat)->weaponSubClass != WSC_BOMB))
  {
    DebugTrace("ComponentPIE == NULL : File : %s Line : %d\n",__FILE__,__LINE__);
    //		Fatal("ComponentIMD == NULL");
  }

#ifdef _WIN32
  if (MountIMD)
    pie_Draw3DShape(MountIMD, 0, getPlayerColour(selectedPlayer), pie_MAX_BRIGHT_LEVEL, 0, pie_BUTTON,
                    0);// ajl changed 0 to selectedPlayer
  if (ComponentIMD)
    pie_Draw3DShape(ComponentIMD, 0, getPlayerColour(selectedPlayer), pie_MAX_BRIGHT_LEVEL, 0, pie_BUTTON,
                    0);// ajl changed 0 to selectedPlayer
#else
//	if( (Rotation->y % 360 > 270) || (Rotation->y % 360 < 90) ) {
		PieParams.Flags = 0;
		if(ComponentTransparent) {
			PieParams.Flags |= PIE_TRANSPARENT;
			PieParams.TransMode = ComponentTransMode;
		}

		if(ComponentIMD) {
			DrawPie(ComponentIMD,&PieParams);
		}
		if(MountIMD) {
			DrawPie(MountIMD,&PieParams);
		}
//	} else {
//		if(MountIMD) {
//			DrawPie(MountIMD,NULL);
//		}
//		DrawPie(ComponentIMD,NULL);
//	}

#endif

  unsetMatrix();
}

// Render a research item given a BASE_STATS structure.
//
void displayResearchButton(BASE_STATS* Stat, const iVector* Rotation, const iVector* Position, const BOOL RotXYZ,
                           const SDWORD scale)
{
  iIMDShape* ResearchIMD = ((RESEARCH*)Stat)->pIMD;
  iIMDShape* MountIMD = ((RESEARCH*)Stat)->pIMD2;
  iVector TmpCamPos = {0, 0, 0};

  if (ResearchIMD)
  {
    setMatrix(Position, Rotation, &TmpCamPos, RotXYZ);
    scaleMatrix(scale);
#ifdef PSX
		psxUseMatrix();

		PieParams.Flags = 0;
		if(ComponentTransparent) {
			PieParams.Flags |= PIE_TRANSPARENT;
			PieParams.TransMode = ComponentTransMode;
		}
#endif

    if (MountIMD)
    {
#ifdef _WIN32
      pie_Draw3DShape(MountIMD, 0, getPlayerColour(selectedPlayer), pie_MAX_BRIGHT_LEVEL, 0, pie_BUTTON,
                      0);	// ajl, added colourthing using selectedPlayer
#else
			DrawPie(MountIMD,&PieParams);
#endif
    }
#ifdef _WIN32
    pie_Draw3DShape(ResearchIMD, 0, getPlayerColour(selectedPlayer), pie_MAX_BRIGHT_LEVEL, 0, pie_BUTTON,
                    0);		//ajl, added colourthing using selectedPlayer
#else
		DrawPie(ResearchIMD,&PieParams);
#endif

    unsetMatrix();
  }

  //	Fatal("Null IMD in displayResearchButton()");
}

// Render a composite droid given a DROID_TEMPLATE structure.
//
void displayComponentButtonTemplate(DROID_TEMPLATE* psTemplate, const iVector* Rotation, const iVector* Position, const BOOL RotXYZ,
                                    const SDWORD scale)
{
  static DROID Droid;	// Made static to reduce stack usage.
  SDWORD difference;
  iVector mountRotation = {0, 0, 0};
  iVector TmpCamPos = {0, 0, 0};

  /* init to NULL */
  memset(&Droid, 0, sizeof(DROID));

  setMatrix(Position, Rotation, &TmpCamPos, RotXYZ);
  scaleMatrix(scale);
#ifdef PSX
	psxUseMatrix();
#endif

  // Decide how to sort it.

  difference = Rotation->y % 360;

  if ((difference > 0 AND difference < 180) OR difference < -180)
    leftFirst = FALSE;
  else
    leftFirst = TRUE;

  droidSetBits(psTemplate, &Droid);
  Droid.player = (UBYTE)selectedPlayer;

  Droid.x = Droid.y = Droid.z = 0;	// important for psx stuff ...

  //draw multi component object as a button object
  displayCompObj((BASE_OBJECT*)&Droid, &mountRotation,TRUE);

  unsetMatrix();
}

// Render a composite droid given a DROID structure.
//
void displayComponentButtonObject(DROID* psDroid, const iVector* Rotation, const iVector* Position, const BOOL RotXYZ,
                                  const SDWORD scale)
{
  SDWORD difference;
  iVector mountRotation = {0, 0, 0};
  iVector TmpCamPos = {0, 0, 0};

  setMatrix(Position, Rotation, &TmpCamPos, RotXYZ);
  scaleMatrix(scale);
#ifdef PSX
	psxUseMatrix();
#endif

  // Decide how to sort it.
  difference = Rotation->y % 360;

  if ((difference > 0 AND difference < 180) OR difference < -180)
    leftFirst = FALSE;
  else
    leftFirst = TRUE;

  // And render the composite object.
  //draw multi component object as a button object
  displayCompObj((BASE_OBJECT*)psDroid, &mountRotation,TRUE);

  unsetMatrix();
}

/* Assumes matrix context is already set */
void displayComponentObject(BASE_OBJECT* psObj)
{
  iVector position, rotation, mountRotation;	//,null;
  DROID* psDroid = (DROID*)psObj;
  UDWORD worldAngle = (UDWORD)g_player.r.y / DEG_1 % 360;
  SDWORD difference = worldAngle - psObj->direction;

  if ((difference > 0 AND difference < 180) OR difference < -180)
    leftFirst = FALSE;
  else
    leftFirst = TRUE;

  /* Push the matrix */
  pie_MatBegin();

  /* Get internal tile units coordinates */
  int32 xShift = g_player.p.x & TILE_UNITS - 1;
  int32 zShift = g_player.p.z & TILE_UNITS - 1;

  /* Mask out to tile_units resolution */
  pie_TRANSLATE(xShift, 0, -zShift);

  /* Get the real position */
  position.x = psDroid->x - g_player.p.x - terrainMidX * TILE_UNITS;
  position.z = terrainMidY * TILE_UNITS - (psDroid->y - g_player.p.z);
  position.y = psDroid->z;

  if (psDroid->droidType == DROID_TRANSPORTER)
    position.y += bobTransporterHeight();

  /* Get all the pitch,roll,yaw info */
  rotation.y = -(SDWORD)psDroid->direction;
  rotation.x = psDroid->pitch;
  rotation.z = psDroid->roll;

  /* Get rotation info for the mounting too (holds the gun */
  mountRotation.y = -(SDWORD)psDroid->turretRotation;
  mountRotation.x = psDroid->turretPitch;
  mountRotation.z = 0;

  /* Translate origin */
  pie_TRANSLATE(position.x, position.y, position.z);

  /* Rotate for droid */
  pie_MatRotY(DEG(rotation.y));
  pie_MatRotX(DEG(rotation.x));
  pie_MatRotZ(DEG(rotation.z));

  if (gameTime - psDroid->timeLastHit < GAME_TICKS_PER_SEC AND psDroid->lastHitWeapon == WSC_ELECTRONIC)
    objectShimmy((BASE_OBJECT*)psDroid);

  if (psDroid->lastHitWeapon == WSC_EMP AND gameTime - psDroid->timeLastHit < EMP_DISABLE_TIME)
  {
    iVector position;

    //add an effect on the droid
    position.x = psDroid->x + DROID_EMP_SPREAD;
    position.y = psDroid->z + rand() % 8;
    position.z = psDroid->y + DROID_EMP_SPREAD;
    effectGiveAuxVar(90 + rand() % 20);
    addEffect(&position, EFFECT_EXPLOSION, EXPLOSION_TYPE_PLASMA,FALSE,NULL, 0);
  }

  if (godMode || psDroid->visible[selectedPlayer] == UBYTE_MAX OR demoGetStatus())
  {
    //ingame not button object
    displayCompObj(psObj, &mountRotation,FALSE);
  }
  else
  {
    // make sure it's not over water.
    UDWORD tileX = psDroid->x / TILE_UNITS;
    UDWORD tileY = psDroid->y / TILE_UNITS;
    // double check it's on map
    if (tileX >= 0 AND tileY >= 0 AND tileX < mapWidth AND tileY < mapHeight)
    {
      MAPTILE* psTile = mapTile(tileX, tileY);
      if (TERRAIN_TYPE(psTile) != TER_WATER)
      {
        SDWORD frame = gameTime / BLIP_ANIM_DURATION + psDroid->id; //visible[selectedPlayer];
        pie_Draw3DShape(getImdFromIndex(MI_BLIP), frame, 0, pie_MAX_BRIGHT_LEVEL, 0, pie_ADDITIVE,
                        psDroid->visible[selectedPlayer] / 2);
      }
    }
  }
  pie_MatEnd();
}

/* Assumes matrix context is already set */
void displayCompObj(BASE_OBJECT* psObj, iVector* mountRotation, const BOOL bButton)
{
  iVector null;
  iPoint screenCoords;
  SDWORD iConnector;
  SDWORD pieFlag, iPieData;
  UDWORD brightness, specular;
  UDWORD colour;

  /* Cast the droid pointer */
  DROID* psDroid = (DROID*)psObj;
  if (gameTime - psDroid->timeLastHit < GAME_TICKS_PER_SEC / 4 AND psDroid->lastHitWeapon == WSC_ELECTRONIC AND !gamePaused())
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
  {
    brightness = lightDoFogAndIllumination(psDroid->illumination, getCentreX() - psDroid->x, getCentreZ() - psDroid->y, &specular);
  }
  else
  {
    brightness = pie_MAX_BRIGHT_LEVEL;
    specular = 0;
  }

  //	/* No auxilliary rotation */
  null.x = null.y = null.z = 0;

  /* set default components transparent */
  if (psDroid->asBits[COMP_PROPULSION].nStat == 0)
  {
    pieFlag |= pie_TRANSLUCENT;
    iPieData = DEFAULT_COMPONENT_TRANSLUCENCY;
  }
  else
    iPieData = 0;

  iIMDShape* psShape = leftFirst ? getLeftPropulsionIMD(psDroid) : getRightPropulsionIMD(psDroid);
  if (psShape != NULL)
    pie_Draw3DShape(psShape, 0, 0, brightness, specular, pieFlag, iPieData);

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
  if (psShape != NULL)
  {
    // FIXME
    if (psDroid->droidType == DROID_PERSON)
    {
      /* draw body if not animating */
      if (psDroid->psCurAnim == NULL || psDroid->psCurAnim->bVisible == FALSE)
      {
        // FIXME - hideous....!!!!
        scaleMatrix(75);
        if (pie_GetRenderEngine() == ENGINE_GLIDE)
          pie_Draw3DShape(psShape, 0, psDroid->player - 6, brightness, specular, pieFlag | pie_NO_BILINEAR, iPieData);
        else
          pie_Draw3DShape(psShape, 0, psDroid->player - 6, brightness, specular, pieFlag, iPieData);
      }
    }
    //else if( psDroid->droidType == DROID_CYBORG)
    else if (cyborgDroid(psDroid))
    {
      /* draw body if cyborg not animating */
      if (psDroid->psCurAnim == NULL || psDroid->psCurAnim->bVisible == FALSE)
        pie_Draw3DShape(psShape, 0, colour/*getPlayerColour(psDroid->player)*/, brightness, specular, pieFlag, iPieData);
    }
    else
      pie_Draw3DShape(psShape, 0, colour/*getPlayerColour(psDroid->player)*/, brightness, specular, pieFlag, iPieData);
  }

  /* get propulsion stats */
  PROPULSION_STATS* psPropStats = asPropulsionStats + psDroid->asBits[COMP_PROPULSION].nStat;
  
  /* render vtol jet if flying - horrible hack - GJ */
  if (psPropStats->propulsionType == LIFT &&
    //(psDroid->droidType != DROID_CYBORG)) && (!bButton))
    !cyborgDroid(psDroid) && !bButton)
  {
    /* show flame if above ground */
    if (psDroid->sMove.Status != MOVEINACTIVE)
    {
      /* draw flame if found  */

      /* GJ TODO: add flame-finding code here */
      iIMDShape* psJet = asBodyStats[psDroid->asBits[COMP_BODY].nStat].pFlameIMD;

      if (psJet != NULL)
        pie_Draw3DShape(psJet, getStaticTimeValueRange(100, psJet->numFrames), colour /*getPlayerColour(psDroid->player)*/,
                        brightness, specular, pie_ADDITIVE, 200);
    }
  }

  //don't change the screen coords of an object if drawing it in a button
  if (!bButton)
  {
    /* set up all the screen coords stuff - need to REMOVE FROM THIS LOOP */
    calcScreenCoords(psDroid);
  }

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
    pie_MatBegin();
    if (psShape->nconnectors)
    {
      /* vtol weapons attach to connector 2 (underneath);
       * all others to connector 1 */
      if (psPropStats->propulsionType == LIFT && psDroid->droidType == DROID_WEAPON)
        iConnector = 1;
      else
        iConnector = 0;

      /* Now we need to move for the mount point */
      pie_TRANSLATE(psShape->connectors[iConnector].x, psShape->connectors[iConnector].z, psShape->connectors[iConnector].y);

      /* Rotate the turret */
      pie_MatRotY(DEG(mountRotation->y));
      //dont pitch the turret
      //			pie_MatRotZ(DEG(mountRotation->z));

      /* vtol weapons inverted */
      if (iConnector == 1)
        pie_MatRotZ(DEG_360 / 2);//this might affect gun rotation

      //SEPERATE Mount IMDs now...
      /*	Get the mounting graphic - we've already moved to the right position 
        Allegedly - all droids will have a mount graphic so this shouldn't
        fall on it's arse......*/
      //psShape = MOUNT_IMD(psDroid,psDroid->player);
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
          if (psDroid->asWeaps[0].nStat > 0 OR psDroid->droidType == DROID_DEFAULT)
          {
            psShape = WEAPON_MOUNT_IMD(psDroid, psDroid->player);
            /* Draw it */
            //if(psDroid->numWeaps) already done this check above?!
            {
              pie_TRANSLATE(0, 0, psDroid->asWeaps[0].recoilValue/3);
            }
            if (psShape)
              pie_Draw3DShape(psShape, 0, colour/*getPlayerColour(psDroid->player)*/, brightness, specular, pieFlag, iPieData);

            //if(psDroid->numWeaps) already done this check above?!
            {
              pie_TRANSLATE(0, 0, psDroid->asWeaps[0].recoilValue);
            }

            /* translate for weapon mount point if cyborg */
            //if( psDroid->droidType == DROID_CYBORG &&
            if (cyborgDroid(psDroid) && psShape && psShape->nconnectors)
            {
              pie_TRANSLATE(psShape->connectors[0].x, psShape->connectors[0].z, psShape->connectors[0].y);
            }

            /* vtol weapons inverted */
            if (iConnector == 1)
            {
              //pitch the barrel down
              pie_MatRotX(DEG(-mountRotation->x));
            }
            else
            {
              //pitch the barrel up
              pie_MatRotX(DEG(mountRotation->x));
            }

            /* Get the weapon (gun?) graphic */
            psShape = WEAPON_IMD(psDroid, psDroid->player);
            /* Draw it */
            if (psShape)
              pie_Draw3DShape(psShape, 0, colour/*getPlayerColour(psDroid->player)*/, brightness, specular, pieFlag, iPieData);
            //we have a droid weapon so do we draw a muzzle flash
            if (psShape && psShape->nconnectors)
            {
              /* Now we need to move to the end fo the barrel */
              pie_TRANSLATE(psShape->connectors[0].x, psShape->connectors[0].z, psShape->connectors[0].y);
              //and draw the muzzle flash
              //animate for the duration of the flash only
              psShape = MUZZLE_FLASH_PIE(psDroid, psDroid->player);
              if (psShape)
              {
                //assume no clan colours formuzzle effects
                if (psShape->numFrames == 0 || psShape->animInterval <= 0)//no anim so display one frame for a fixed time
                {
                  if (gameTime < psDroid->asWeaps->lastFired + BASE_MUZZLE_FLASH_DURATION)
                  {
                    pie_Draw3DShape(psShape, 0, 0, brightness, 0, pieFlag | pie_ADDITIVE, EFFECT_MUZZLE_ADDITIVE);//muzzle flash
                    //								pie_Draw3DShape(psShape, 0, 0, brightness, 0, pieFlag, 0);//muzzle flash
                  }
                }
                else
                {
                  SDWORD frame = (gameTime - psDroid->asWeaps->lastFired) / psShape->animInterval;
                  if (frame < psShape->numFrames)
                  {
                    pie_Draw3DShape(psShape, frame, 0, brightness, 0, pieFlag | pie_ADDITIVE, EFFECT_MUZZLE_ADDITIVE);//muzzle flash
                    //								pie_Draw3DShape(psShape, frame, 0, brightness, 0, pieFlag, 0);//muzzle flash
                  }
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
          {
            //					pie_MatRotY(DEG(getStaticTimeValueRange(7920,360)));
            //					pie_MatRotY(DEG(psDroid->turretRotation));
            pie_Draw3DShape(psShape, 0, colour/*getPlayerColour( psDroid->player)*/, brightness, specular, pieFlag, iPieData);
          }

          /* Get the sensor graphic, assuming it's there */
          psShape = SENSOR_IMD(psDroid, psDroid->player);
          /* Draw it */
          if (psShape)
          {
            //					pie_MatRotY(DEG(getStaticTimeValueRange(7920,360)));
            //					pie_MatRotY(DEG(psDroid->turretRotation));
            pie_Draw3DShape(psShape, 0, colour/*getPlayerColour( psDroid->player)*/, brightness, specular, pieFlag, iPieData);
          }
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
            pie_TRANSLATE(psShape->connectors[0].x, psShape->connectors[0].z, psShape->connectors[0].y);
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
            pie_Draw3DShape(psShape, 0, colour/*getPlayerColour(psDroid->player)*/, brightness, specular, pieFlag, iPieData);

          /* Get the ECM graphic assuming it's there.... */
          psShape = ECM_IMD(psDroid, psDroid->player);
          /* Draw it */
          if (psShape)
            pie_Draw3DShape(psShape, 0, colour/*getPlayerColour(psDroid->player)*/, brightness, specular, pieFlag, iPieData);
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
            pie_TRANSLATE(psShape->connectors[0].x, psShape->connectors[0].z, psShape->connectors[0].y);
          }

          /* Get the Repair graphic assuming it's there.... */
          psShape = REPAIR_IMD(psDroid, psDroid->player);

          /* Draw it */
          if (psShape)
          {
            pie_Draw3DShape(psShape, 0, colour /*getPlayerColour( psDroid->player)*/, brightness, specular, pieFlag, iPieData);
            if (psShape->nconnectors AND psDroid->action == DACTION_DROIDREPAIR)
            {
              pie_TRANSLATE(psShape->connectors[0].x, psShape->connectors[0].z, psShape->connectors[0].y);
              pie_TRANSLATE(0, -20, 0);

              psShape = getImdFromIndex(MI_FLAME);

              /* Rotate for droid */
              pie_MatRotY(DEG((SDWORD)psDroid->direction));
              pie_MatRotX(DEG(-psDroid->pitch));
              pie_MatRotZ(DEG(-psDroid->roll));
              pie_MatRotY(DEG(-mountRotation->y));

              iV_MatrixRotateY(-g_player.r.y);
              iV_MatrixRotateX(-g_player.r.x);
              /* Dither on software */
              if (pie_GetRenderEngine() == ENGINE_4101)
                pie_SetDitherStatus(TRUE);

              pie_Draw3DShape(psShape, getStaticTimeValueRange(100, psShape->numFrames), 0, brightness, 0, pie_ADDITIVE, 140);
              /* Dither off software */
              if (pie_GetRenderEngine() == ENGINE_4101)
                pie_SetDitherStatus(FALSE);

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
    pie_MatEnd();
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

  psShape = leftFirst ? getRightPropulsionIMD(psDroid) : getLeftPropulsionIMD(psDroid);
  if (psShape != NULL)
    pie_Draw3DShape(psShape, 0, colour /*getPlayerColour( psDroid->player)*/, brightness, specular, pieFlag, iPieData);
}

void destroyFXDroid(const DROID* psDroid)
{
  iIMDShape* psImd = NULL;
  iVector pos;

  SDWORD widthScatter = TILE_UNITS / 4;
  SDWORD breadthScatter = TILE_UNITS / 4;
  SDWORD heightScatter = TILE_UNITS / 5;
  for (UDWORD i = 0; i < 5; i++)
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
            {
              //					psImd = debrisImds[rand()%MAX_DEBRIS];
              psImd = getRandomDebrisImd();
            }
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
            {
              //					psImd = debrisImds[rand()%MAX_DEBRIS];
              psImd = getRandomDebrisImd();
            }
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
      addEffect(&pos, EFFECT_GRAVITON, GRAVITON_TYPE_EMITTING_DR,TRUE, psImd, getPlayerColour(psDroid->player));
    else
    {
      //			addEffect(&pos,EFFECT_GRAVITON,GRAVITON_TYPE_EMITTING_DR,TRUE,debrisImds[rand()%MAX_DEBRIS],0);
      addEffect(&pos, EFFECT_GRAVITON, GRAVITON_TYPE_EMITTING_DR,TRUE, getRandomDebrisImd(), 0);
    }
  }
}

//void addBodyPartEffect(iVector *position,iIMDShape *psShape)
//{
//	velocity.x = 1-rand()%3;
//	velocity.z = 1-rand()%3;
//	velocity.y = 4+rand()%7; 
//	addEffect(position,EFFECT_GRAVITON,GRAVITON_TYPE_GIBLET,TRUE,psShape,0);
//}

void compPersonToBits(DROID* psDroid)
{
  iVector position;	//,rotation,velocity;
  iIMDShape *headImd, *legsImd, *armImd, *bodyImd;

  if (!psDroid->visible[selectedPlayer])
  {
    /* We can't see the person or cyborg - so get out */
    return;
  }
  /* get bits pointers according to whether baba or cyborg*/
  //if ( psDroid->droidType == DROID_CYBORG )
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
  UDWORD groundHeight = psDroid->z;
  position.z = psDroid->y;

  /* Tell about player colour */
  UDWORD col = getPlayerColour(psDroid->player);

  addEffect(&position, EFFECT_GRAVITON, GRAVITON_TYPE_GIBLET,TRUE, headImd, col);
  addEffect(&position, EFFECT_GRAVITON, GRAVITON_TYPE_GIBLET,TRUE, legsImd, col);
  addEffect(&position, EFFECT_GRAVITON, GRAVITON_TYPE_GIBLET,TRUE, armImd, col);
  addEffect(&position, EFFECT_GRAVITON, GRAVITON_TYPE_GIBLET,TRUE, bodyImd, col);
}

iIMDShape* getLeftPropulsionIMD(const DROID* psDroid)
{
  UDWORD bodyStat = psDroid->asBits[COMP_BODY].nStat;
  UDWORD propStat = psDroid->asBits[COMP_PROPULSION].nStat;

  iIMDShape** imd = asBodyStats[bodyStat].ppIMDList;
  imd += propStat * NUM_PROP_SIDES + LEFT_PROP;

  return *imd;
}

iIMDShape* getRightPropulsionIMD(const DROID* psDroid)
{
  UDWORD bodyStat = psDroid->asBits[COMP_BODY].nStat;
  UDWORD propStat = psDroid->asBits[COMP_PROPULSION].nStat;

  iIMDShape** imd = asBodyStats[bodyStat].ppIMDList;
  imd += propStat * NUM_PROP_SIDES + RIGHT_PROP;

  return *imd;
}

SDWORD rescaleButtonObject(const SDWORD radius, const SDWORD baseScale, const SDWORD baseRadius)
{
  SDWORD newScale = 100 * baseRadius;
  newScale /= radius;
  if (baseScale > 0)
  {
    newScale += baseScale;
    newScale /= 2;
  }
  return newScale;
}
