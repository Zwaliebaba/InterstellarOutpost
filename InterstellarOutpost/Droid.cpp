#include "pch.h"
#include "action.h"
#include "animobj.h"
#include "anim_id.h"
#include "LegacyAudio.h"
#include "audio_id.h"
#include "Cluster.h"
#include "CmdDroid.h"
#include "CmdDroidDef.h"
#include "component.h"
#include "console.h"
#include "Difficulty.h"
#include "display.h"
#include "Display3d.h"
#include "drive.h"
#include "Edit3D.h"
#include "Effects.h"
#include "feature.h"
#include "FindPath.h"
#include "Formation.h"
#include "fPath.h"
#include "fractions.h"
#include "game.h"
#include "Gateway.h"
#include "Transform.h"
#include "Geometry.h"
#include "Group.h"
#include "GTime.h"
#include "HCI.h"
#include "Lighting.h"
#include "map.h"
#include "MapGrid.h"
#include "Mission.h"
#include "move.h"
#include "MultiPlay.h"		
#include "Objects.h"
#include "order.h"
#include "power.h"
#include "Projectile.h"
#include "Research.h"
#include "Scores.h"
#include "Script.h"
#include "ScriptCB.h"
#include "ScriptTabs.h"
#include "Selection.h"
#include "Text.h"
#include "Transporter.h"
#include "Visibility.h"
#include "WarCam.h"

#define DEFAULT_RECOIL_TIME	(GAME_TICKS_PER_SEC/4)
#define	DROID_DAMAGE_SPREAD	(16 - rand()%32)
#define	DROID_REPAIR_SPREAD	(20 - rand()%40)

/* default droid design template */
extern DROID_TEMPLATE sDefaultDesignTemplate;

//storage
DROID_TEMPLATE* apsDroidTemplates[MAX_PLAYERS];

// store the experience of recently recycled droids
uint16_t aDroidExperience[MAX_PLAYERS][MAX_RECYCLED_DROIDS];
uint32_t selectedGroup = UINT8_MAX;
uint32_t selectedCommander = UINT8_MAX;
/*Height the transporter hovers at above the terrain*/
#define TRANSPORTER_HOVER_HEIGHT	10

//how far round a repair droid looks for a damaged droid
#define REPAIR_DIST		(TILE_UNITS * 4)//8)

/* Store for the objects near the droid currently being updated
 * NAYBOR = neighbour - thanks to Keith for a great abreviation
 */
NAYBOR_INFO asDroidNaybors[MAX_NAYBORS];
uint32_t numNaybors = 0;

// the structure that was last hit
DROID* psLastDroidHit;

//determines the best IMD to draw for the droid - A TEMP MEASURE!
//static void setDroidIMD(DROID *psDroid);
void groupConsoleInformOfSelection(uint32_t groupNumber);
void groupConsoleInformOfCreation(uint32_t groupNumber);
void groupConsoleInformOfCentering(uint32_t groupNumber);
void setSelectedGroup(uint32_t groupNumber);
void assignDroidsToGroup(uint32_t playerNumber, uint32_t groupNumber);
void droidUpdateRecoil(DROID* psDroid);
bool activateGroup(uint32_t playerNumber, uint32_t groupNumber);
bool activateGroupAndMove(uint32_t playerNumber, uint32_t groupNumber);
void droidSetBits(DROID_TEMPLATE* pTemplate, DROID* psDroid);
bool pickATile2(uint32_t* x, uint32_t* y, uint32_t numIterations);
uint32_t getBound(uint32_t level);
char* getDroidNameForRank(uint32_t rank);

// initialise droid module
bool droidInit()
{
  memset(aDroidExperience, 0, sizeof(uint16_t) * MAX_PLAYERS * MAX_RECYCLED_DROIDS);
  //	memset(aLastDroidHit, 0, sizeof(UDWORD) * MAX_PLAYERS);
  psLastDroidHit = nullptr;

  return true;
}

#define UNIT_LOST_DELAY	(5*GAME_TICKS_PER_SEC)

bool droidDamage(DROID* psDroid, uint32_t damage, uint32_t weaponClass, uint32_t weaponSubClass)
{
  bool penetrated = false;
  uint32_t armour = 0;
  SECONDARY_STATE state;

  DBP1(("unitDamage(%d): body %d armour %d damage: %d\n", psDroid->id, psDroid->body, psDroid->armour[WC_KINETIC], damage));

  //EMP cannons do not do body damage
  if (weaponSubClass == WSC_EMP)
  {
    //store the time
    psDroid->timeLastHit = gameTime;
    psDroid->lastHitWeapon = weaponSubClass;
    //quit early
    return false;
  }

  //only overwrite if the last weapon to hit was not an EMP - need the time value for this
  if (psDroid->lastHitWeapon != WSC_EMP)
  {
    psDroid->timeLastHit = gameTime;
    psDroid->lastHitWeapon = weaponSubClass;
  }

  //	if(selectedPlayer==0)
  if (psDroid->player != selectedPlayer)
    // Player inflicting damage on enemy.
    damage = static_cast<uint32_t>(modifyForDifficultyLevel(static_cast<int32_t>(damage), true));
  else
    // Enemy inflicting damage on player.
    damage = static_cast<uint32_t>(modifyForDifficultyLevel(static_cast<int32_t>(damage), false));

  // vtols on the ground take triple damage
  if (vtolDroid(psDroid) && psDroid->sMove.Status == MOVEINACTIVE)
    damage *= 3;

  // reset the attack level
  if (secondaryGetState(psDroid, DSO_ATTACK_LEVEL, &state))
    if (state == DSS_ALEV_ATTACKED)
      secondarySetState(psDroid, DSO_ATTACK_LEVEL, DSS_ALEV_ALWAYS);

  switch (weaponClass)
  {
    case WC_KINETIC:
      //case WC_EXPLOSIVE:
      if (damage > psDroid->armour[WC_KINETIC])
        penetrated = true;
      armour = psDroid->armour[WC_KINETIC];
      break;
    case WC_HEAT:
      //case WC_MISC:
      if (damage > psDroid->armour[WC_HEAT])
        penetrated = true;
      armour = psDroid->armour[WC_HEAT];
      break;
  }

  clustObjectAttacked((BASE_OBJECT*)psDroid);

  if (penetrated)
  {
    /* Damage has penetrated - reduce armour and body points */
    uint32_t penDamage = damage - armour;

    int32_t level = getDroidLevel(psDroid);
    int32_t cmdLevel = cmdGetCommanderLevel(psDroid);
    if (level > cmdLevel)
      penDamage = (penDamage * (100 - 6 * level)) / 100;
    else
      penDamage = (penDamage * (100 - 6 * cmdLevel)) / 100;

    DBP1(("        penetrated: %d\n", penDamage));
    if (penDamage >= psDroid->body)
    {
      //we don't want this in multiPlayer
      if (!bMultiPlayer)
        //hack to prevent Transporter's being blown up
        if (psDroid->droidType == DROID_TRANSPORTER)
        {
          psDroid->body = 1;
          return false;
        }
      /* Droid destroyed */
      DBP1(("        DESTROYED\n"));
      if (psDroid->player == selectedPlayer)
      {
        CONPRINTF(ConsoleString, (ConsoleString, strresGetString(psStringRes, STR_GAM_UNITLOST)));
        scoreUpdateVar(WD_UNITS_LOST);
        audio_QueueTrackMinDelayPos(ID_SOUND_UNIT_DESTROYED, UNIT_LOST_DELAY, psDroid->x, psDroid->y, psDroid->z);
      }
      else
        scoreUpdateVar(WD_UNITS_KILLED);
      if (psDroid->droidType == DROID_PERSON && weaponClass == WC_HEAT)
        droidBurn(psDroid);
      else
        destroyDroid(psDroid);
      return true;
    }
    psDroid->body -= penDamage;
  }
  else
  {
    /* Do one point of damage to body */
    DBP1(("        not penetrated - 1 point damage\n"));
    if (psDroid->droidType == DROID_PERSON && weaponClass == WC_HEAT)
      droidBurn(psDroid);
    if (psDroid->body == 1)
    {
      //we don't want this in multiPlayer
      if (!bMultiPlayer)
        //hack to prevent Transporter's being blown up
        if (psDroid->droidType == DROID_TRANSPORTER)
          return false;

      if (psDroid->player == selectedPlayer)
      {
        CONPRINTF(ConsoleString, (ConsoleString, strresGetString(psStringRes, STR_GAM_UNITLOST)));
        scoreUpdateVar(WD_UNITS_LOST);
        audio_QueueTrackMinDelayPos(ID_SOUND_UNIT_DESTROYED, UNIT_LOST_DELAY, psDroid->x, psDroid->y, psDroid->z);
      }
      else
        scoreUpdateVar(WD_UNITS_KILLED);

      destroyDroid(psDroid);

      DBP1(("        DESTROYED\n"));
      return true;
    }
    psDroid->body -= 1;
  }

  DBP1(("        body left: %d armour left: %d\n", psDroid->body, psDroid->armour));

  /* now check for auto return on droid's secondary orders */
  secondaryCheckDamageLevel(psDroid);
  /* now check for scripted run-away based on health */
  orderHealthCheck(psDroid);

  //only overwrite if the last weapon to hit was not an EMP - need the time value for this
  if (psDroid->lastHitWeapon != WSC_EMP)
  {
    psDroid->timeLastHit = gameTime;
    psDroid->lastHitWeapon = weaponSubClass;
  }
  return false;
}

void droidDeleteName(DROID* psDroid)
{
  UNUSEDPARAMETER(psDroid);
}

/* droidRelease: release all resources associated with a droid -
 * should only be called by objmem - use vanishDroid preferably
 */
void droidRelease(DROID* psDroid)
{
  DROID* psNext;

  droidDeleteName(psDroid);

  if (psDroid->droidType == DROID_TRANSPORTER)
    if (psDroid->psGroup)
      //free all droids associated with this Transporter
      for (DROID* psCurr = psDroid->psGroup->psList; psCurr != nullptr && psCurr != psDroid; psCurr = psNext)
      {
        psNext = psCurr->psGrpNext;
        droidRelease(psCurr);
        delete psCurr;
      }

  // leave the current formation if any
  if (psDroid->sMove.psFormation)
    formationLeave(psDroid->sMove.psFormation, (BASE_OBJECT*)psDroid);

  // leave the current group if any
  if (psDroid->psGroup)
    grpLeave(psDroid->psGroup, psDroid);

  // remove the object from the grid
  gridRemoveObject((BASE_OBJECT*)psDroid);

  // remove the droid from the cluster systerm
  clustRemoveObject((BASE_OBJECT*)psDroid);
}

// recycle a droid (retain it's experience and some of it's cost)
void recycleDroid(DROID* psDroid)
{
  iVector position;

  // store the droids kills
  uint32_t numKills = psDroid->numKills;
  if (numKills > UINT16_MAX)
    numKills = UINT16_MAX;
  uint32_t minKills = UINT16_MAX;
  int32_t storeIndex = 0;
  for (int32_t i = 0; i < MAX_RECYCLED_DROIDS; i++)
    if (aDroidExperience[psDroid->player][i] < static_cast<uint16_t>(minKills))
    {
      storeIndex = i;
      minKills = aDroidExperience[psDroid->player][i];
    }
  aDroidExperience[psDroid->player][storeIndex] = static_cast<uint16_t>(numKills);

  // return part of the cost of the droid
  int32_t cost = calcDroidPower(psDroid);
  cost = (cost / 2) * psDroid->body / psDroid->originalBody;
  addPower(psDroid->player, static_cast<uint32_t>(cost));

  // hide the droid
  memset(psDroid->visible, 0, sizeof(psDroid->visible));
  // stop any group moral checks
  if (psDroid->psGroup)
    grpLeave(psDroid->psGroup, psDroid);

  position.x = psDroid->x;				// Add an effect
  position.z = psDroid->y;
  position.y = psDroid->z;

  //	destroyDroid(psDroid);
  vanishDroid(psDroid);

  addEffect(&position, EFFECT_EXPLOSION, EXPLOSION_TYPE_DISCOVERY, false, nullptr, false);
}

void removeDroidBase(DROID* psDel)
{
  DROID* psNext;
  bool bRet;
  DROID_GROUP* psGroup;

  if (!driveDroidKilled(psDel))
  {	// Tell the driver system it's gone.
  }

  //tell the power system its gone
  powerDestroyObject((BASE_OBJECT*)psDel);

  if (psDel->died && psDel->died != NOT_CURRENT_LIST)
    // droid has already been killed, quit
    return;

  //ajl, inform others of destruction.
  if (bMultiPlayer)
    if (!((psDel->player != selectedPlayer) && (psDel->order == DORDER_RECYCLE)))
      SendDestroyDroid(psDel);

  /* remove animation if present */
  if (psDel->psCurAnim != nullptr)
  {
    bRet = animObj_Remove(&psDel->psCurAnim, psDel->psCurAnim->psAnim->uwID);
    ASSERT_TEXT(bRet == true, "destroyUnit: animObj_Remove failed");
    psDel->psCurAnim = nullptr;
  }

  //put back the power required to maintain this droid (=power to build)
  //returnPower(psDel->player, psDel->power);

  // leave the current formation if any
  if (psDel->sMove.psFormation)
  {
    formationLeave(psDel->sMove.psFormation, (BASE_OBJECT*)psDel);
    psDel->sMove.psFormation = nullptr;
  }

  //kill all the droids inside the transporter
  if (psDel->droidType == DROID_TRANSPORTER)
    if (psDel->psGroup)
      //free all droids associated with this Transporter
      for (DROID* psCurr = psDel->psGroup->psList; psCurr != nullptr && psCurr != psDel; psCurr = psNext)
      {
        psNext = psCurr->psGrpNext;

        /* add droid to droid list then vanish it - hope this works! - GJ */
        addDroid(psCurr, apsDroidLists);
        vanishDroid(psCurr);
      }

  // check moral
  if (psDel->psGroup && psDel->psGroup->refCount > 1)
  {
    psGroup = psDel->psGroup;
    grpLeave(psDel->psGroup, psDel);
    orderGroupMoralCheck(psGroup);
  }
  //else if (psDel->player == BARB1 || psDel->player == BARB2)
  else
    orderMoralCheck(psDel->player);

  // leave the current group if any
  if (psDel->psGroup)
  {
    grpLeave(psDel->psGroup, psDel);
    psDel->psGroup = nullptr;
  }

  //PUT THIS IN removeDroidFX()
  //once a droid is destroyed - it leaves a wrecked droid FEATURE in its place
  //	buildFeature((asFeatureStats + droidFeature), psDel->x, psDel->y);
  //if( (psDel->droidType == DROID_PERSON || psDel->droidType == DROID_CYBORG) &&
  //	(psDel->order != DORDER_RUNBURN) )
  //{
  //	/* blow person up into blood and guts */
  //	compPersonToBits(psDel);
  //}

  /* Put Deliv. Pts back into world when a command droid dies */
  if (psDel->droidType == DROID_COMMAND)
    for (STRUCTURE* psStruct : apsStructLists[psDel->player])
      /* Replace the delivery points for the factories assigned to this command droid */
      //			if ( psStruct->pStructureType->type == REF_FACTORY )	/* Is it a factory? */
      //			{
      //				assignFactoryCommandDroid(psStruct, NULL);	/* Return d. pt. */
      //			}

      // alexl's stab at a right answer.
      if (StructIsFactory(psStruct) && ((FACTORY*)psStruct->pFunctionality)->psCommander == psDel)
        assignFactoryCommandDroid(psStruct, nullptr);

  //check to see if constructor droid currently trying to find a location to build
  //if (psDel->droidType == DROID_CONSTRUCT && psDel->player == 
  if ((psDel->droidType == DROID_CONSTRUCT || psDel->droidType == DROID_CYBORG_CONSTRUCT) && psDel->player == selectedPlayer && psDel->selected)
    //if currently trying to build, kill off the placement
    if (tryingToGetLocation())
      kill3DBuilding();

  // kill the command droid if any
  /*	- no seperate COMMAND_DROID structure now
    if (psDel->asBits[COMP_BRAIN].nStat != 0)
    {
      destroyCommandDroid((SDWORD)psDel->player,
                (SDWORD)psDel->asBits[COMP_BRAIN].nStat);
    }*/

  // remove the droid from the grid
  gridRemoveObject((BASE_OBJECT*)psDel);

  // remove the droid from the cluster systerm
  clustRemoveObject((BASE_OBJECT*)psDel);

  if (psDel->player == selectedPlayer)
    intRefreshScreen();

  killDroid(psDel);
}

/* Put this back in if everything starts blowing up at once!!!
// -------------------------------------------------------------------------------
UDWORD	lastDroidRemove=0;
UDWORD	droidRemoveKills=0;
// -------------------------------------------------------------------------------
*/
void removeDroidFX(DROID* psDel)
{
  iVector pos;

  // only display anything if the droid is visible
  if (!psDel->visible[selectedPlayer])
    return;

  /*
  // -------------------------------------------------------------------------------
  if(psDel->player == selectedPlayer)
  {
    if(gameTime - lastDroidRemove < 100)	//assume 10 fames a sec min
    {
      droidRemoveKills++;
      if(droidRemoveKills>=2)
      {
        ASSERT_TEXT(FALSE,"3 of your droids killed in less than a tenth of a second?"));
      }
    }
    else
    {
      droidRemoveKills = 0;
    }
    lastDroidRemove = gameTime;
  }
  // -------------------------------------------------------------------------------

  */

  //if( (psDel->droidType == DROID_PERSON || psDel->droidType == DROID_CYBORG) &&
  if ((psDel->droidType == DROID_PERSON || cyborgDroid(psDel)) && (psDel->order != DORDER_RUNBURN))
    /* blow person up into blood and guts */
    compPersonToBits(psDel);

  /* if baba and not running (on fire) then squish */
  if (psDel->droidType == DROID_PERSON)
  {
    if (psDel->order != DORDER_RUNBURN)
      if (psDel->visible[selectedPlayer])
      {
        // The babarian has been run over ...
        audio_PlayStaticTrack(psDel->x, psDel->y, ID_SOUND_BARB_SQUISH);
      }
  }
  else if (psDel->visible[selectedPlayer])
  {
    destroyFXDroid(psDel);
    pos.x = psDel->x;
    pos.z = psDel->y;
    pos.y = psDel->z;
    addEffect(&pos, EFFECT_DESTRUCTION, DESTRUCTION_TYPE_DROID, false, nullptr, 0);
    audio_PlayStaticTrack(psDel->x, psDel->y, ID_SOUND_EXPLOSION);
  }
}

void destroyDroid(DROID* psDel)
{
  if (psDel->lastHitWeapon == WSC_LAS_SAT)		// darken tile if lassat.
  {
    mapX = (psDel->x) >> TILE_SHIFT;
    mapY = (psDel->y) >> TILE_SHIFT;
    for (uint32_t width = mapX - 1; width <= mapX + 1; width++)
      for (uint32_t breadth = mapY - 1; breadth <= mapY + 1; breadth++)
      {
        MAPTILE* psTile = mapTile(width, breadth);
        if (TEST_TILE_VISIBLE(selectedPlayer, psTile))
        {
          psTile->illumination /= 2;
          if (psTile->bMaxed && psTile->level != UINT8_MAX) //only do one's already seen
            psTile->level /= 2;
        }
      }
  }

  removeDroidFX(psDel);
  removeDroidBase(psDel);
}

void vanishDroid(DROID* psDel) { removeDroidBase(psDel); }

/* Remove a droid from the List so doesn't update or get drawn etc
TAKE CARE with removeDroid() - usually want droidRemove since it deal with cluster and grid code*/
//returns FALSE if the droid wasn't removed - because it died!
bool droidRemove(DROID* psDroid, ObjectList<DROID> pList[MAX_PLAYERS])
{
  if (!driveDroidKilled(psDroid))
  {	// Tell the driver system it's gone.
  }

  //tell the power system its gone
  powerDestroyObject((BASE_OBJECT*)psDroid);

  if (psDroid->died && psDroid->died != NOT_CURRENT_LIST)
    // droid has already been killed, quit
    return false;

  // leave the current formation if any
  if (psDroid->sMove.psFormation)
  {
    formationLeave(psDroid->sMove.psFormation, (BASE_OBJECT*)psDroid);
    psDroid->sMove.psFormation = nullptr;
  }

  // leave the current group if any - not if its a Transporter droid
  if (psDroid->droidType != DROID_TRANSPORTER && psDroid->psGroup)
  {
    grpLeave(psDroid->psGroup, psDroid);
    psDroid->psGroup = nullptr;
  }

  //reset the baseStruct
  psDroid->psBaseStruct = nullptr;

  // remove the droid from the cluster systerm
  clustRemoveObject((BASE_OBJECT*)psDroid);

  // remove the droid from the grid
  gridRemoveObject((BASE_OBJECT*)psDroid);

  droidDeleteName(psDroid);

  removeDroid(psDroid, pList);

  //tell the power system its gone
  powerDestroyObject((BASE_OBJECT*)psDroid);

  if (psDroid->player == selectedPlayer)
    intRefreshScreen();

  return true;
}

void droidFlameFallCallback(ANIM_OBJECT* psObj)
{
  DROID* psDroid = static_cast<DROID*>(psObj->psParent);
  
  psDroid->psCurAnim = nullptr;

  destroyDroid(psDroid);
}

void droidBurntCallback(ANIM_OBJECT* psObj)
{
  DROID* psDroid = static_cast<DROID*>(psObj->psParent);
  
  /* add falling anim */
  psDroid->psCurAnim = animObj_Add(psDroid, ID_ANIM_DROIDFLAMEFALL, 0, 1);
  if (psDroid->psCurAnim == nullptr)
  {
    Fatal ("unitBurntCallback: couldn't add fall over anim\n");
  }

  animObj_SetDoneFunc(psDroid->psCurAnim, droidFlameFallCallback);
}

void droidBurn(DROID* psDroid)
{
  if (psDroid->droidType != DROID_PERSON)
  {
    Fatal ("unitBurn: can't burn anything except babarians currently!\n");
  }

  /* if already burning return else remove currently-attached anim if present */
  if (psDroid->psCurAnim != nullptr)
  {
    /* return if already burning */
    if (psDroid->psCurAnim->psAnim->uwID == ID_ANIM_DROIDBURN)
      return;
    bool bRet = animObj_Remove(&psDroid->psCurAnim, psDroid->psCurAnim->psAnim->uwID);
    ASSERT_TEXT(bRet == true, "unitBurn: animObj_Remove failed");
    psDroid->psCurAnim = nullptr;
  }

  /* add burning anim */
  psDroid->psCurAnim = animObj_Add(psDroid, ID_ANIM_DROIDBURN, 0, 3);
  if (psDroid->psCurAnim == nullptr)
  {
    Fatal("unitBurn: couldn't add burn anim\n");
    return;
  }

  /* set callback */
  animObj_SetDoneFunc(psDroid->psCurAnim, droidBurntCallback);

  /* add scream */
  DebugTrace("baba burn\n");
  audio_PlayObjDynamicTrack(psDroid, ID_SOUND_BARB_SCREAM + (rand() % 3), nullptr);

  /* set droid running */
  orderDroid(psDroid, DORDER_RUNBURN);
}

/* Add a new object to the naybor list */
static void addNaybor(BASE_OBJECT* psObj, uint32_t distSqr)
{
  if (numNaybors >= MAX_NAYBORS)
    //		DBPRINTF(("Naybor list maxed out for id %d\n", psObj->id));
    return;
  if (numNaybors == 0)
  {
    // No objects in the list
    asDroidNaybors[0].psObj = psObj;
    asDroidNaybors[0].distSqr = distSqr;
    numNaybors++;
  }
  else if (distSqr >= asDroidNaybors[numNaybors - 1].distSqr)
  {
    // Simple case - this is the most distant object
    asDroidNaybors[numNaybors].psObj = psObj;
    asDroidNaybors[numNaybors].distSqr = distSqr;
    numNaybors++;
  }
  else
  {
    // Move all the objects further away up the list
    uint32_t pos = numNaybors;
    while (pos > 0 && asDroidNaybors[pos - 1].distSqr > distSqr)
    {
      memcpy(asDroidNaybors + pos, asDroidNaybors + (pos - 1), sizeof(NAYBOR_INFO));
      pos--;
    }

    // Insert the object at the correct position
    asDroidNaybors[pos].psObj = psObj;
    asDroidNaybors[pos].distSqr = distSqr;
    numNaybors++;
  }

  ASSERT_TEXT(numNaybors <= MAX_NAYBORS, "addNaybor: numNaybors > MAX_NAYBORS");
}

static DROID* CurrentNaybors = nullptr;
static uint32_t nayborTime = 0;

void droidResetNaybors(void) { CurrentNaybors = nullptr; }

// macro to see if an object is in NAYBOR_RANGE
// used by droidGetNayb
#define IN_NAYBOR_RANGE(psObj) \
	xdiff = dx - (int32_t)psObj->x; \
	if (xdiff < 0) \
	{ \
		xdiff = -xdiff; \
	} \
	if (xdiff > NAYBOR_RANGE) \
	{ \
		continue; \
	} \
\
	ydiff = dy - (int32_t)psObj->y; \
	if (ydiff < 0) \
	{ \
		ydiff = -ydiff; \
	} \
	if (ydiff > NAYBOR_RANGE) \
	{ \
		continue; \
	} \
\
	distSqr = xdiff*xdiff + ydiff*ydiff; \
	if (distSqr > NAYBOR_RANGE*NAYBOR_RANGE) \
	{ \
		continue; \
	}

/* Find all the objects close to the droid */
void droidGetNaybors(DROID* psDroid)
{
  int32_t xdiff, ydiff;
  uint32_t distSqr;

  // Ensure only called max of once per droid per game cycle.
  if (CurrentNaybors == psDroid && nayborTime == gameTime)
    return;
  CurrentNaybors = psDroid;
  nayborTime = gameTime;

  // reset the naybor array
  numNaybors = 0;
  memset(asDroidNaybors, 0xcd, sizeof(asDroidNaybors));

  // search for naybor objects
  uint32_t dx = psDroid->x;
  uint32_t dy = psDroid->y;

  gridStartIterate(static_cast<int32_t>(dx), static_cast<int32_t>(dy));
  for (BASE_OBJECT* psObj = gridIterate(); psObj != nullptr; psObj = gridIterate())
    if (psObj != (BASE_OBJECT*)psDroid)
    {
      IN_NAYBOR_RANGE(psObj);

      addNaybor(psObj, distSqr);
    }
}

/* The main update routine for all droids */
void droidUpdate(DROID* psDroid)
{
  iVector dv;
  BASE_OBJECT* psBeingTargetted;

  // update the cluster of the droid
  if (psDroid->id % 20 == frameGetFrameNumber() % 20)
    clustUpdateObject((BASE_OBJECT*)psDroid);

  //may need power 
  if (droidUsesPower(psDroid))
    if (checkPower(psDroid->player, POWER_PER_CYCLE, false))
      //check if this droid is due some power
      if (getLastPowered((BASE_OBJECT*)psDroid))
        //get some power if necessary
        if (accruePower((BASE_OBJECT*)psDroid))
          updateLastPowered((BASE_OBJECT*)psDroid, psDroid->player);

  // ai update droid
  aiUpdateDroid(psDroid);

  // update the droids order
  orderUpdateDroid(psDroid);

  // update the action of the droid
  actionUpdateDroid(psDroid);

  // update the move system
  moveUpdateDroid(psDroid);

  /* Only add smoke if they're visible */
  if ((psDroid->visible[selectedPlayer]) && psDroid->droidType != DROID_PERSON)
  {
    uint32_t percentDamage = (100 - PERCENT(psDroid->body, psDroid->originalBody));
    // Is there any damage? 
    if (percentDamage >= 25)
    {
      if (percentDamage >= 100)
        percentDamage = 99;
      uint32_t emissionInterval = CALC_DROID_SMOKE_INTERVAL(percentDamage);
      if (gameTime > (psDroid->lastEmission + emissionInterval))
      {
        dv.x = psDroid->x + DROID_DAMAGE_SPREAD;
        dv.z = psDroid->y + DROID_DAMAGE_SPREAD;
        dv.y = psDroid->z;

        dv.y += (psDroid->sDisplay.imd->ymax * 2);
        addEffect(&dv, EFFECT_SMOKE, SMOKE_TYPE_DRIFTING_SMALL, false, nullptr, 0);
        // FIXFX		addExplosion(&dv,TYPE_EXPLOSION_SMOKE_CLOUD,NULL);
        psDroid->lastEmission = gameTime;
      }
    }
  }

  processVisibility((BASE_OBJECT*)psDroid);

  // -----------------
  /* Are we a sensor droid or a command droid? */
  if ((psDroid->droidType == DROID_SENSOR) ||(psDroid->droidType == DROID_COMMAND))
  {
    /* Nothing yet... */
    psBeingTargetted = nullptr;
    /* If we're attacking or sensing (observing), then... */
    if ((orderStateObj(psDroid, DORDER_ATTACK, &psBeingTargetted)) || (orderStateObj(psDroid, DORDER_OBSERVE, &psBeingTargetted)))
    {
      /* If it's a structure */
      if (psBeingTargetted->type == OBJ_STRUCTURE)
      {
        /* And it's your structure or your droid... */
        if ((((STRUCTURE*)psBeingTargetted)->player == selectedPlayer) ||(psDroid->player == selectedPlayer))
          /* Highlight the structure in question */
          ((STRUCTURE*)psBeingTargetted)->targetted = 1;
      }
      else if (psBeingTargetted->type == OBJ_DROID)
      {
        /* And it's your  your droid... */
        if ((((DROID*)psBeingTargetted)->player == selectedPlayer) ||(psDroid->player == selectedPlayer))
          ((DROID*)psBeingTargetted)->bTargetted = true;
      }
      else if (psBeingTargetted->type == OBJ_FEATURE)
        if (psDroid->player == selectedPlayer)
          ((FEATURE*)psBeingTargetted)->bTargetted = true;
    }
  }
  // -----------------
  //	visTilesUpdate((BASE_OBJECT *)psDroid);

  /* Update the fire damage data */
  if (psDroid->inFire & IN_FIRE)
  /* Still in a fire, reset the fire flag to see if we get out this turn */
    psDroid->inFire = 0;
  else
  {
    /* The fire flag has not been set so we must be out of the fire */
    if (psDroid->inFire & BURNING)
    {
      if (psDroid->burnStart + BURN_TIME < gameTime)
      {
        // stop burning
        psDroid->inFire = 0;
        psDroid->burnStart = 0;
        psDroid->burnDamage = 0;
      }
      else
      {
        // do burn damage
        int32_t damageToDo = BURN_DAMAGE * (static_cast<int32_t>(gameTime) - static_cast<int32_t>(psDroid->burnStart)) / GAME_TICKS_PER_SEC;
        damageToDo -= static_cast<int32_t>(psDroid->burnDamage);
        if (damageToDo > 0)
        {
          psDroid->burnDamage += damageToDo;
          //psDroid->damage(psDroid, damageToDo, WC_HEAT);
          (void)droidDamage(psDroid, damageToDo, WC_HEAT, WSC_FLAME);
        }
      }
    }
    else if (psDroid->burnStart != 0)
    {
      // just left the fire
      psDroid->inFire |= BURNING;
      psDroid->burnStart = gameTime;
      psDroid->burnDamage = 0;
    }
  }

  droidUpdateRecoil(psDroid);

  calcDroidIllumination(psDroid);

  //check the resistance level of the droid
  if (psDroid->id % 50 == frameGetFrameNumber() % 50)
    //zero resistance means not currently been attacked - ignore these
    if (psDroid->resistance && psDroid->resistance < droidResistance(psDroid))
      //increase over time if low
      psDroid->resistance++;

  //    ASSERT_TEXT(psDroid->x != 0 && psDroid->y != 0,
  //		"unitUpdate (end): Unit at (0,0)"));
}

/* See if a droid is next to a structure */
static bool droidNextToStruct(DROID* psDroid, BASE_OBJECT* psStruct)
{
  int32_t minX = (psDroid->x >> TILE_SHIFT) - 1;
  int32_t y = (psDroid->y >> TILE_SHIFT) - 1;
  int32_t maxX = minX + 2;
  int32_t maxY = y + 2;
  if (minX < 0)
    minX = 0;
  if (maxX >= static_cast<int32_t>(mapWidth))
    maxX = static_cast<int32_t>(mapWidth);
  if (y < 0)
    y = 0;
  if (maxY >= static_cast<int32_t>(mapHeight))
    maxY = static_cast<int32_t>(mapHeight);
  for (; y <= maxY; y++)
    for (int32_t x = minX; x <= maxX; x++)
      //psor			if (mapTile(x,y)->psObject == psStruct)
      if (TILE_HAS_STRUCTURE(mapTile(static_cast<uint16_t>(x), static_cast<uint16_t>(y))) && getTileStructure(x, y) == (STRUCTURE*)psStruct)

        return true;

  return false;
}

/* Set up a droid to build a foundation - returns true if successful */
bool droidStartFoundation(DROID* psDroid)
{
  //	SDWORD	height;

  
  /* See if we are starting a new structure */
  if (psDroid->order == DORDER_BUILD || psDroid->order == DORDER_LINEBUILD)
  {
    psDroid->actionStarted = gameTime;
    psDroid->actionPoints = 0;
    return true;
  }
  return false;
}

bool droidCheckBuildStillInProgress(AUDIO_SAMPLE* psSample)
{
  if (psSample->psObj == nullptr)
    return false;
  DROID* psDroid = static_cast<DROID*>(psSample->psObj);
  
  if (!psDroid->died && psDroid->action == DACTION_BUILD)
    return true;
  return false;
}

static bool droidBuildStartAudioCallback(AUDIO_SAMPLE* psSample)
{
  DROID* psDroid = static_cast<DROID*>(psSample->psObj);

  if (psDroid != nullptr)
  {
    
    if (psDroid->visible[selectedPlayer])
      audio_PlayObjDynamicTrack(psDroid, ID_SOUND_CONSTRUCTION_LOOP, droidCheckBuildStillInProgress);
  }

  return true;
}

/* Set up a droid to build a structure - returns true if successful */
bool droidStartBuild(DROID* psDroid)
{
  STRUCTURE* psStruct;
  //FEATURE				*psCurr;
  //MESSAGE				*psMessage;

  
  /* See if we are starting a new structure */
  if ((psDroid->psTarget == nullptr) && (psDroid->order == DORDER_BUILD || psDroid->order == DORDER_LINEBUILD))
  {
    //need to check structLimits have not been exceeded
    STRUCTURE_STATS* psStructStat = (STRUCTURE_STATS*)psDroid->psTarStats;
    if (asStructLimits[psDroid->player][psStructStat - asStructureStats].currentQuantity >= asStructLimits[psDroid->player][psStructStat -
      asStructureStats].limit)
    {
      intBuildFinished(psDroid);
      return false;
    }
    //ok to build
    psStruct = buildStructure(psStructStat, psDroid->orderX, psDroid->orderY, psDroid->player, false);
    if (!psStruct)
    {
      intBuildFinished(psDroid);
      return false;
    }
    //add one to current quantity for this player
    asStructLimits[psDroid->player][psStructStat - asStructureStats].currentQuantity++;

    //The following is done in buildStructure now - AB 3/9/98
    //if resource extractor - need to remove oil feature and prox Msg
    /*if (psStruct->pStructureType->type == REF_RESOURCE_EXTRACTOR)
    {
      //find the resource at this point
      for (psCurr = apsFeatureLists[0]; psCurr != NULL; psCurr = psCurr->psNext)
      {
        if (psCurr->psStats->subType == FEAT_OIL_RESOURCE)
        {
          if ((psCurr->x == psStruct->x) && (psCurr->y == psStruct->y))
          {
            //see if there is a proximity message at this location
            psMessage = findMessage(psCurr, MSG_PROXIMITY, psStruct->player);
            if (psMessage)
            {
              removeMessage(psMessage, psStruct->player);
            }
            //remove it from the map
            removeFeature(psCurr);
            //set the map to hold the resource extractor again
            SET_TILE_STRUCTURE(mapTile(psCurr->x >> TILE_SHIFT,
              psCurr->y >> TILE_SHIFT));
          }
        }
      }
    }*/

    //commented out for demo - 2/1/98
    //ASSERT_TEXT(droidNextToStruct(psDroid, (BASE_OBJECT *)psStruct),
    //	"droidStartBuild: did not build structure next to droid"));

    if (bMultiPlayer)
      //			psStruct->id = psDroid->buildingId;// Change the id to the constructor droids required id. 

      if (myResponsibility(psDroid->player))
        sendBuildStarted(psStruct, psDroid);
  }
  else
  {
    /* Check the structure is still there to build (joining a partially built struct) */
    psStruct = (STRUCTURE*)psDroid->psTarget;
    if (!droidNextToStruct(psDroid, (BASE_OBJECT*)psStruct))
      /* Nope - stop building */
      DebugTrace("unitStartBuild: not next to structure\n");
  }

  //check structure not already built
  if (psStruct->status != SS_BUILT)
  {
    psDroid->actionStarted = gameTime;
    psDroid->actionPoints = 0;
    psDroid->psTarget = (BASE_OBJECT*)psStruct;
    psDroid->psActionTarget = (BASE_OBJECT*)psStruct;
  }

  if (psStruct->visible[selectedPlayer])
    audio_PlayObjStaticTrackCallback(psDroid, ID_SOUND_CONSTRUCTION_START, droidBuildStartAudioCallback);

  return true;
}

static void droidAddWeldSound(iVector iVecEffect)
{
  int32_t iAudioID;

  iAudioID = ID_SOUND_CONSTRUCTION_1 + (rand() % 4);

  audio_PlayStaticTrack(iVecEffect.x, iVecEffect.z, iAudioID);
}

static void addConstructorEffect(STRUCTURE* psStruct)
{
  iVector temp;

  // We definitly still want this called on the PSX.

  //FIXME
  if ((rand() % 10 == 0) && (psStruct->visible[selectedPlayer]))
  {
    /* This needs fixing - it's an arse effect! */
    uint32_t widthRange = (psStruct->pStructureType->baseWidth * TILE_UNITS) / 4;
    uint32_t breadthRange = (psStruct->pStructureType->baseBreadth * TILE_UNITS) / 4;
    temp.x = psStruct->x + ((rand() % (2 * widthRange)) - widthRange);
    temp.y = map_TileHeight(psStruct->x >> TILE_SHIFT, psStruct->y >> TILE_SHIFT) + ((psStruct->sDisplay.imd->ymax) / 6);
    temp.z = psStruct->y + ((rand() % (2 * breadthRange)) - breadthRange);
    //FIXFX				addExplosion(&temp,TYPE_EXPLOSION_SMOKE_CLOUD,NULL);
    if (rand() % 2)
      droidAddWeldSound(temp);
  }
}

/* Update a construction droid while it is building
   returns TRUE while building continues */
bool droidUpdateBuild(DROID* psDroid)
{
  //	UDWORD		widthRange,breadthRange;
  //	iVector		temp;
  //, powerPercent, buildPercent;
  //UDWORD		mapX, mapY, i, j;
  //uint8_t		prevScale, currScale, current = 0, prev = 0;

  ASSERT_TEXT(psDroid->action == DACTION_BUILD, "unitUpdateBuild: unit is not building");
  STRUCTURE* psStruct = (STRUCTURE*)psDroid->psTarget;
  ASSERT_TEXT(psStruct->type == OBJ_STRUCTURE, "unitUpdateBuild: target is not a structure");
  ASSERT_TEXT(psDroid->asBits[COMP_CONSTRUCT].nStat < numConstructStats, "unitUpdateBuild: Invalid construct pointer for unit");

  /* Check the structure is still there to build */
  // FIXME - need to ensure construction droids move nearer to structures before building
  /*	if (!droidNextToStruct(psDroid, (BASE_OBJECT *)psStruct))
    {
      // Nope - stop building
      return FALSE;
    }*/

  //first check the structure hasn't been completed by another droid
  if (psStruct->status == SS_BUILT)
  {
    //update the interface
    intBuildFinished(psDroid);
    return false;
  }

  //for now wait until have enough power to build
  //if (psStruct->currentPowerAccrued < (SWORD)psStruct->pStructureType->powerToBuild)
  if (psStruct->currentPowerAccrued < static_cast<int16_t>(structPowerToBuild(psStruct)))
  {
    psDroid->actionStarted = gameTime;
    return true;
  }

  uint32_t constructPoints = constructorPoints(&asConstructStats[psDroid->asBits[COMP_CONSTRUCT].nStat], psDroid->player);

  uint32_t pointsToAdd = constructPoints * (gameTime - psDroid->actionStarted) / GAME_TICKS_PER_SEC;

  //these two lines needs to be removed if illumination is put pack in
  psStruct->currentBuildPts = static_cast<int16_t>(psStruct->currentBuildPts + pointsToAdd - psDroid->actionPoints);

  //store the amount just added
  psDroid->actionPoints = pointsToAdd;

  //check if structure is built
  if (psStruct->currentBuildPts > static_cast<int32_t>(psStruct->pStructureType->buildPoints))
  {
    psStruct->currentBuildPts = static_cast<int16_t>(psStruct->pStructureType->buildPoints);
    psStruct->status = SS_BUILT;
    buildingComplete(psStruct);

    intBuildFinished(psDroid);

    if ((bMultiPlayer) && myResponsibility(psStruct->player))
      SendBuildFinished(psStruct);

    //only play the sound if selected player
    if ((psStruct->player == selectedPlayer) && (psDroid->order != DORDER_LINEBUILD || (psDroid->orderX >> TILE_SHIFT == psDroid->orderX2 >>
      TILE_SHIFT && psDroid->orderY >> TILE_SHIFT == psDroid->orderY2 >> TILE_SHIFT)))
    {
      audio_QueueTrackPos(ID_SOUND_STRUCTURE_COMPLETED, psStruct->x, psStruct->y, psStruct->z);
      intRefreshScreen();		// update any open interface bars.
    }
    structureCompletedCallback(psStruct->pStructureType);

    audio_StopObjTrack(psDroid, ID_SOUND_CONSTRUCTION_LOOP);
    return false;
  }
  addConstructorEffect(psStruct);
  return true;
}

//NEW VERSION WHEREBY THE GROUND IS LEVELLED IN ONE GO
/* Update a construction droid while it is building a
   foundation. Returns TRUE whilst foundation continues */
bool droidUpdateFoundation(DROID* psDroid)
{
  ASSERT_TEXT(psDroid->action == DACTION_BUILD_FOUNDATION, "unitUpdateFoundation: unit is not building foundation");
  return false;
}

bool droidStartDemolishing(DROID* psDroid)
{
  ASSERT_TEXT(psDroid->order == DORDER_DEMOLISH, "unitStartDemolishing: unit is not demolishing");
  STRUCTURE* psStruct = (STRUCTURE*)psDroid->psTarget;
  ASSERT_TEXT(psStruct->type == OBJ_STRUCTURE, "unitStartDemolishing: target is not a structure");

  psDroid->actionStarted = gameTime;
  psDroid->actionPoints = 0;

  /* init build points Don't - could be partially demolished*/
  //psStruct->currentBuildPts = psStruct->pStructureType->buildPoints;
  psStruct->status = SS_BEING_DEMOLISHED;

  //if start to demolish a power gen need to inform the derricks
  if (psStruct->pStructureType->type == REF_POWER_GEN)
    releasePowerGen(psStruct);

  return true;
}

bool droidUpdateDemolishing(DROID* psDroid)
{
  ASSERT_TEXT(psDroid->action == DACTION_DEMOLISH, "unitUpdateDemolishing: unit is not demolishing");
  STRUCTURE* psStruct = (STRUCTURE*)psDroid->psTarget;
  ASSERT_TEXT(psStruct->type == OBJ_STRUCTURE, "unitUpdateDemolishing: target is not a structure");

  uint32_t constructPoints = constructorPoints(&asConstructStats[psDroid->asBits[COMP_CONSTRUCT].nStat], psDroid->player);

  uint32_t pointsToAdd = constructPoints * (gameTime - psDroid->actionStarted) / GAME_TICKS_PER_SEC;

  psStruct->currentBuildPts = static_cast<int16_t>(psStruct->currentBuildPts - pointsToAdd - psDroid->actionPoints);

  //store the amount just subtracted
  psDroid->actionPoints = pointsToAdd;

  /* check if structure is demolished */
  if (psStruct->currentBuildPts <= 0)
  {
    if (bMultiPlayer)
      SendDemolishFinished(psStruct, psDroid);

    if (psStruct->pStructureType->type == REF_POWER_GEN)
    {
      //can't assume it was completely built!!
      // put back all the power
      /*addPower(psStruct->player, structPowerToBuild(psStruct));
            //if it had a module attached, need to add the power for the base struct as well
            if (((POWER_GEN *)psStruct->pFunctionality)->capacity)
            {
                addPower(psStruct->player, psStruct->pStructureType->powerToBuild);
            }*/

      //if had module attached - the base must have been completely built
      if (((POWER_GEN*)psStruct->pFunctionality)->capacity)
        //so add the power required to build the base struct
        addPower(psStruct->player, psStruct->pStructureType->powerToBuild);
      //add the currentAccruedPower since this may or may not be all required
      addPower(psStruct->player, psStruct->currentPowerAccrued);
    }
    else
    {
      //if it had a module attached, need to add the power for the base struct as well
      if (StructIsFactory(psStruct))
      {
        if (((FACTORY*)psStruct->pFunctionality)->capacity)
        {
          //add half power for base struct
          addPower(psStruct->player, psStruct->pStructureType->powerToBuild / 2);
          //if large factory - add half power for one upgrade
          if (((FACTORY*)psStruct->pFunctionality)->capacity > SIZE_MEDIUM)
            addPower(psStruct->player, structPowerToBuild(psStruct) / 2);
        }
      }
      else if (psStruct->pStructureType->type == REF_RESEARCH)
        if (((RESEARCH_FACILITY*)psStruct->pFunctionality)->capacity)
          //add half power for base struct
          addPower(psStruct->player, psStruct->pStructureType->powerToBuild / 2);
      //add currentAccrued for the current layer of the structure
      addPower(psStruct->player, psStruct->currentPowerAccrued / 2);
    }
    /* remove structure and foundation */
    removeStruct(psStruct, true);

    /* reset target stats*/
    psDroid->psTarStats = nullptr;

    return false;
  }
  addConstructorEffect(psStruct);

  return true;
}

/* Set up a droid to clear a wrecked building feature - returns true if successful */
bool droidStartClearing(DROID* psDroid)
{
  ASSERT_TEXT(psDroid->order == DORDER_CLEARWRECK, "unitStartClearing: unit is not clearing wreckage");
  FEATURE* psFeature = (FEATURE*)psDroid->psTarget;
  ASSERT_TEXT(psFeature->type == OBJ_FEATURE, "unitStartClearing: target is not a feature");
  ASSERT_TEXT(psFeature->psStats->subType == FEAT_BUILD_WRECK, "unitStartClearing: feature is not a wrecked building");

  psDroid->actionStarted = gameTime;
  psDroid->actionPoints = 0;

  return true;
}

/* Update a construction droid while it is clearing
   returns TRUE while continues */
bool droidUpdateClearing(DROID* psDroid)
{
  ASSERT_TEXT(psDroid->action == DACTION_CLEARWRECK, "unitUpdateClearing: unit is not clearing wreckage");
  FEATURE* psFeature = (FEATURE*)psDroid->psTarget;
  ASSERT_TEXT(psFeature->type == OBJ_FEATURE, "unitStartClearing: target is not a feature");
  ASSERT_TEXT(psFeature->psStats->subType == FEAT_BUILD_WRECK, "unitStartClearing: feature is not a wrecked building");

  if (psFeature->body > 0)
  {
    uint32_t constructPoints = constructorPoints(&asConstructStats[psDroid->asBits[COMP_CONSTRUCT].nStat], psDroid->player);

    uint32_t pointsToAdd = constructPoints * (gameTime - psDroid->actionStarted) / GAME_TICKS_PER_SEC;

    psFeature->body -= (pointsToAdd - psDroid->actionPoints);

    //store the amount just subtracted
    psDroid->actionPoints = pointsToAdd;
  }

  /* check if structure is demolished */
  if (psFeature->body <= 0)
  {
    /* remove feature */
    removeFeature(psFeature);

    /* reset target stats */
    psDroid->psTarStats = nullptr;

    return false;
  }

  return true;
}

bool droidStartRepair(DROID* psDroid)
{
  //ASSERT_TEXT(psDroid->order == DORDER_REPAIR,
  //	"droidStartRepair: droid does not have repair order"));
  //psStruct = (STRUCTURE *)psDroid->psTarget;
  STRUCTURE* psStruct = (STRUCTURE*)psDroid->psActionTarget;
  ASSERT_TEXT(psStruct->type == OBJ_STRUCTURE, "unitStartRepair: target is not a structure");

  psDroid->actionStarted = gameTime;
  psDroid->actionPoints = 0;

  return true;
}

/*Start a Repair Droid working on a damaged droid*/
bool droidStartDroidRepair(DROID* psDroid)
{
  DROID* psDroidToRepair = (DROID*)psDroid->psActionTarget;
  ASSERT_TEXT(psDroidToRepair->type == OBJ_DROID, "unitStartUnitRepair: target is not a unit");

  psDroid->actionStarted = gameTime;
  psDroid->actionPoints = 0;

  return true;
}

/*checks a droids current body points to see if need to self repair*/
void droidSelfRepair(DROID* psDroid)
{
  if (!vtolDroid(psDroid))
    if (psDroid->body < psDroid->originalBody)
      if (psDroid->asBits[COMP_REPAIRUNIT].nStat != 0)
      {
        psDroid->action = DACTION_DROIDREPAIR;
        psDroid->psActionTarget = (BASE_OBJECT*)psDroid;
        psDroid->actionStarted = gameTime;
        psDroid->actionPoints = 0;
      }
}

/*Start a EW weapon droid working on a low resistance structure*/
bool droidStartRestore(DROID* psDroid)
{
  ASSERT_TEXT(psDroid->order == DORDER_RESTORE, "unitStartRestore: unit is not restoring");
  STRUCTURE* psStruct = (STRUCTURE*)psDroid->psTarget;
  ASSERT_TEXT(psStruct->type == OBJ_STRUCTURE, "unitStartRestore: target is not a structure");

  psDroid->actionStarted = gameTime;
  psDroid->actionPoints = 0;

  return true;
}

/*continue restoring a structure*/
bool droidUpdateRestore(DROID* psDroid)
{
  ASSERT_TEXT(psDroid->action == DACTION_RESTORE, "unitUpdateRestore: unit is not restoring");
  STRUCTURE* psStruct = (STRUCTURE*)psDroid->psTarget;
  ASSERT_TEXT(psStruct->type == OBJ_STRUCTURE, "unitUpdateRestore: target is not a structure");
  ASSERT_TEXT(psStruct->pStructureType->resistance != 0, "unitUpdateRestore: invalid structure for EW");

  //ASSERT_TEXT(psDroid->numWeaps != 0, 
  ASSERT_TEXT(psDroid->asWeaps[0].nStat > 0, "unitUpdateRestore: droid doean't have any weapons");

  WEAPON_STATS* psStats = &asWeaponStats[psDroid->asWeaps[0].nStat];

  ASSERT_TEXT(psStats->weaponSubClass == WSC_ELECTRONIC, "unitUpdateRestore: unit's weapon is not EW");

  //restorePoints = calcDamage(psStats->damage, psStats->weaponEffect,(BASE_OBJECT *)psStruct);
  uint32_t restorePoints = calcDamage(weaponDamage(psStats, psDroid->player), psStats->weaponEffect, (BASE_OBJECT*)psStruct);

  uint32_t pointsToAdd = restorePoints * (gameTime - psDroid->actionStarted) / GAME_TICKS_PER_SEC;

  psStruct->resistance = static_cast<int16_t>(psStruct->resistance + (pointsToAdd - psDroid->actionPoints));

  //store the amount just added
  psDroid->actionPoints = pointsToAdd;

  /* check if structure is restored */
  if (psStruct->resistance < static_cast<int32_t>(structureResistance(psStruct->pStructureType, psStruct->player)))
    return true;
  addConsoleMessage(strresGetString(psStringRes, STR_GAM_STRREST), DEFAULT_JUSTIFY);
  psStruct->resistance = static_cast<uint16_t>(structureResistance(psStruct->pStructureType, psStruct->player));
  return false;
}

/* Code to have the droid's weapon assembly rock back upon firing */
void droidUpdateRecoil(DROID* psDroid)
{
  uint32_t recoil;

  /* Check it's actually got a weapon */
  if (psDroid->asWeaps[0].nStat == 0)
    return;

  /* We have a weapon */
  if (gameTime > (psDroid->asWeaps[0].lastFired + DEFAULT_RECOIL_TIME))
  {
    /* Recoil effect is over */
    psDroid->asWeaps[0].recoilValue = 0;
    return;
  }

  /* Where should the assembly be? */
  uint32_t percent = PERCENT((gameTime - psDroid->asWeaps[0].lastFired), DEFAULT_RECOIL_TIME);

  /* Outward journey */
  if (percent >= 50)
    recoil = (100 - percent) / 5;
    /* Return journey */
  else
    recoil = percent / 5;

  FRACT fraction = MAKEFRACT(asWeaponStats[psDroid->asWeaps[0].nStat].recoilValue) / (MAKEFRACT(100));

  recoil = MAKEINT(MAKEFRACT(recoil) * fraction);

  /* Put it into the weapon data */
  psDroid->asWeaps[0].recoilValue = recoil;
}

bool droidUpdateRepair(DROID* psDroid)
{
  ASSERT_TEXT(psDroid->action == DACTION_REPAIR, "unitUpdateRepair: unit does not have repair order");
  STRUCTURE* psStruct = (STRUCTURE*)psDroid->psActionTarget;
  ASSERT_TEXT(psStruct->type == OBJ_STRUCTURE, "unitUpdateRepair: target is not a structure");

  uint32_t iRepairPoints = constructorPoints(&asConstructStats[psDroid->asBits[COMP_CONSTRUCT].nStat], psDroid->player);

  uint32_t iPointsToAdd = iRepairPoints * (gameTime - psDroid->actionStarted) / GAME_TICKS_PER_SEC;

  /* add points to structure */
  psStruct->body = static_cast<uint16_t>(psStruct->body + (iPointsToAdd - psDroid->actionPoints));

  /* store the amount just added */
  psDroid->actionPoints = iPointsToAdd;

  /* if not finished repair return TRUE else complete repair and return FALSE */
  //if ( psStruct->body < psStruct->baseBodyPoints )
  if (psStruct->body < structureBody(psStruct))
    return true;
  //psStruct->body = psStruct->baseBodyPoints;
  psStruct->body = static_cast<uint16_t>(structureBody(psStruct));
  return false;
}

/*Updates a Repair Droid working on a damaged droid*/
bool droidUpdateDroidRepair(DROID* psRepairDroid)
{
  uint32_t iPointsToAdd, powerCost;
  iVector iVecEffect;

  ASSERT_TEXT(psRepairDroid->action == DACTION_DROIDREPAIR, "unitUpdateUnitRepair: unit does not have unit repair order");
  ASSERT_TEXT(psRepairDroid->asBits[COMP_REPAIRUNIT].nStat != 0, "unitUpdateUnitRepair: unit does not have a repair turret");

  DROID* psDroidToRepair = (DROID*)psRepairDroid->psActionTarget;
  ASSERT_TEXT(psDroidToRepair->type == OBJ_DROID, "unitUpdateUnitRepair: target is not a unit");

  //the amount of power accrued limits how much of the work can be done
  //self-repair doesn't cost power
  if (psRepairDroid == psDroidToRepair)
    powerCost = 0;
  else
  {
    //check if enough power to do any
    //powerCost = (powerReqForDroidRepair(psDroidToRepair) - 
    powerCost = powerReqForDroidRepair(psDroidToRepair);
    if (powerCost > psDroidToRepair->powerAccrued)
      powerCost = (powerCost - psDroidToRepair->powerAccrued) / POWER_FACTOR;
    else
      powerCost = 0;
  }

  //if the power cost is 0 (due to rounding) then do for free!
  if (powerCost)
    if (!psDroidToRepair->powerAccrued)
    {
      //reset the actionStarted time and actionPoints added so the correct 
      //amount of points are added when there is more power
      psRepairDroid->actionStarted = gameTime;
      //init so repair points to add won't be huge when start up again
      psRepairDroid->actionPoints = 0;
      return true;
    }

  //iRepairPoints = asRepairStats[psRepairDroid->asBits[COMP_REPAIRUNIT].
  //	nStat].repairPoints;
  uint32_t iRepairPoints = repairPoints(&asRepairStats[psRepairDroid->asBits[COMP_REPAIRUNIT].nStat], psRepairDroid->player);

  //if self repair then add repair points depending on the time delay for the stat
  if (psRepairDroid == psDroidToRepair)
    iPointsToAdd = iRepairPoints * (gameTime - psRepairDroid->actionStarted) / (&asRepairStats[psRepairDroid->asBits[COMP_REPAIRUNIT].nStat])->time;
  else
    iPointsToAdd = iRepairPoints * (gameTime - psRepairDroid->actionStarted) / GAME_TICKS_PER_SEC;

  iPointsToAdd -= psRepairDroid->actionPoints;

  if (iPointsToAdd)
  {
    //just add the points if the power cost is negligable
    //if these points would make the droid healthy again then just add
    if (!powerCost ||(psDroidToRepair->body + iPointsToAdd >= psDroidToRepair->originalBody))
    {
      //anothe HACK but sorts out all the rounding errors when values get small
      psDroidToRepair->body += iPointsToAdd;
      psRepairDroid->actionPoints += iPointsToAdd;
    }
    else
    {
      //see if we have enough power to do this amount of repair
      powerCost = iPointsToAdd * repairPowerPoint(psDroidToRepair);
      if (powerCost <= psDroidToRepair->powerAccrued)
      {
        psDroidToRepair->body += iPointsToAdd;
        psRepairDroid->actionPoints += iPointsToAdd;
        //subtract the power cost for these points
        psDroidToRepair->powerAccrued -= powerCost;
      }
      else
      {
        /*reset the actionStarted time and actionPoints added so the correct
        amount of points are added when there is more power*/
        psRepairDroid->actionStarted = gameTime;
        psRepairDroid->actionPoints = 0;
      }
    }
  }

  /* add points to droid */
  //psDroidToRepair->body += (iPointsToAdd - psRepairDroid->actionPoints);

  /* store the amount just added */
  //psRepairDroid->actionPoints = iPointsToAdd;

  /* add plasma repair effect whilst being repaired */
  if ((rand() % 5 == 0) && (psDroidToRepair->visible[selectedPlayer]))
  {
    iVecEffect.x = psDroidToRepair->x + DROID_REPAIR_SPREAD;
    iVecEffect.y = psDroidToRepair->z + rand() % 8;
    iVecEffect.z = psDroidToRepair->y + DROID_REPAIR_SPREAD;
    effectGiveAuxVar(90 + rand() % 20);
    addEffect(&iVecEffect, EFFECT_EXPLOSION, EXPLOSION_TYPE_LASER, false, nullptr, 0);
    droidAddWeldSound(iVecEffect);
  }

  /* if not finished repair return TRUE else complete repair and return FALSE */
  if (psDroidToRepair->body < psDroidToRepair->originalBody)
    return true;
  //reset the power accrued
  psDroidToRepair->powerAccrued = 0;
  psDroidToRepair->body = psDroidToRepair->originalBody;
  return false;
}

/* load the Droid stats for the components from the Access database */
bool loadDroidTemplates(const char* pDroidData, uint32_t bufferSize)
{
  int cnt;
  uint32_t player;
  char componentName[MAX_NAME_SIZE];
  COMP_BASE_STATS* pStats;
  uint32_t size, inc, templateID;
  bool bDefaultTemplateFound = false;
  uint32_t id;

  /* init default template */
  sDefaultDesignTemplate = {};

  uint32_t NumDroids = numCR((uint8_t*)pDroidData, bufferSize);

  for (uint32_t i = 0; i < NumDroids; i++)
  {
    DROID_TEMPLATE* pDroidDesign = NEW DROID_TEMPLATE();
    *pDroidDesign = {};

    pDroidDesign->pName = nullptr;

    //read the data into the storage - the data is delimeted using comma's
    componentName[0] = '\0';
    sscanf(pDroidData, "%[^','],%d,%n", &componentName, &templateID, &cnt);
    pDroidData += cnt;

    /*ALWAYS get the name associated with the resource for PC regardless
    of STORE_RESOURCE_ID or RESOURCE_NAMES! - 25/06/98 AB*/
    if (!strresGetIDNum(psStringRes, componentName, &id))
    {
      Fatal("Unable to find string resource for {}", componentName);
    }

    //get the string from the id and copy into the Name space
    strcpy(pDroidDesign->aName, strresGetString(psStringRes, id));
    pDroidDesign->aName[DROID_MAXNAME - 1] = 0;

    //store the unique template id - NOT ON PSX
    pDroidDesign->multiPlayerID = templateID;

    //read in Body Name
    componentName[0] = '\0';
    sscanf(pDroidData, "%[^','],%n", &componentName, &cnt);
    pDroidData += cnt;

    bool found = false;
    //get the Body stats pointer
    if (!strcmp(componentName, "0"))
      pDroidDesign->asParts[COMP_BODY] = NULL_COMP;
    else
    {
      pStats = (COMP_BASE_STATS*)asBodyStats.data();
      size = sizeof(BODY_STATS);
      if (!getResourceName(componentName))
        return false;

      for (inc = 0; inc < numBodyStats; inc++)
      {
        //compare the names
        if (!strcmp(componentName, pStats->pName))
        {
          pDroidDesign->asParts[COMP_BODY] = inc;
          found = true;
          break;
        }
        pStats = ((COMP_BASE_STATS*)((uint8_t*)pStats + size));
      }
      if (!found)
      {
        Fatal("Body component not found for droid {}", getTemplateName(pDroidDesign));
      }
    }

    //read in Brain Name
    found = false;
    componentName[0] = '\0';
    sscanf(pDroidData, "%[^','],%n", &componentName, &cnt);
    pDroidData += cnt;

    //get the Brain stats pointer
    if (!strcmp(componentName, "0"))
      pDroidDesign->asParts[COMP_BRAIN] = NULL_COMP;
    else
    {
      pStats = (COMP_BASE_STATS*)asBrainStats.data();
      size = sizeof(BRAIN_STATS);
      if (!getResourceName(componentName))
        return false;
      for (inc = 0; inc < numBrainStats; inc++)
      {
        //compare the names
        if (!strcmp(componentName, pStats->pName))
        {
          pDroidDesign->asParts[COMP_BRAIN] = inc;
          found = true;
          break;
        }
        pStats = ((COMP_BASE_STATS*)((uint8_t*)pStats + size));
      }
      if (!found)
      {
        Fatal("Brain component not found for droid {}", getTemplateName(pDroidDesign));
      }
    }

    //read in Construct Name
    found = false;
    componentName[0] = '\0';
    sscanf(pDroidData, "%[^','],%n", &componentName, &cnt);
    pDroidData += cnt;

    //get the Construct stats pointer
    if (!strcmp(componentName, "0"))
      pDroidDesign->asParts[COMP_CONSTRUCT] = NULL_COMP;
    else
    {
      pStats = asConstructStats.data();
      size = sizeof(CONSTRUCT_STATS);
      if (!getResourceName(componentName))
        return false;
      for (inc = 0; inc < numConstructStats; inc++)
      {
        //compare the names
        if (!strcmp(componentName, pStats->pName))
        {
          pDroidDesign->asParts[COMP_CONSTRUCT] = inc;
          found = true;
          break;
        }
        pStats = ((COMP_BASE_STATS*)((uint8_t*)pStats + size));
      }
      if (!found)
      {
        Fatal ("Construct component not found for droid {}", getTemplateName(pDroidDesign));
      }
    }

    //read in Ecm Name
    found = false;
    componentName[0] = '\0';
    sscanf(pDroidData, "%[^','],%n", &componentName, &cnt);
    pDroidData += cnt;

    //get the Ecm stats pointer
    if (!strcmp(componentName, "0"))
      pDroidDesign->asParts[COMP_ECM] = NULL_COMP;
    else
    {
      pStats = (COMP_BASE_STATS*)asECMStats.data();
      size = sizeof(ECM_STATS);
      if (!getResourceName(componentName))
        return false;
      for (inc = 0; inc < numECMStats; inc++)
      {
        //compare the names
        if (!strcmp(componentName, pStats->pName))
        {
          pDroidDesign->asParts[COMP_ECM] = inc;
          found = true;
          break;
        }
        pStats = ((COMP_BASE_STATS*)((uint8_t*)pStats + size));
      }
      if (!found)
      {
        Fatal("ECM component not found for droid {}", getTemplateName(pDroidDesign));
      }
    }

    //read in player id - Access decides the order -crap hey?
    sscanf(pDroidData, "%d,%n", &player, &cnt);
    pDroidData += cnt;

    //read in Propulsion Name
    found = false;
    componentName[0] = '\0';
    sscanf(pDroidData, "%[^','],%n", &componentName, &cnt);
    pDroidData += cnt;

    //get the Propulsion stats pointer
    if (!strcmp(componentName, "0"))
      pDroidDesign->asParts[COMP_PROPULSION] = NULL_COMP;
    else
    {
      pStats = (COMP_BASE_STATS*)asPropulsionStats.data();
      size = sizeof(PROPULSION_STATS);
      if (!getResourceName(componentName))
        return false;
      for (inc = 0; inc < numPropulsionStats; inc++)
      {
        //compare the names
        if (!strcmp(componentName, pStats->pName))
        {
          pDroidDesign->asParts[COMP_PROPULSION] = inc;
          found = true;
          break;
        }
        pStats = ((COMP_BASE_STATS*)((uint8_t*)pStats + size));
      }
      if (!found)
      {
        Fatal("Propulsion component not found for droid {}", getTemplateName(pDroidDesign));
      }
    }

    //read in Repair Name
    found = false;
    componentName[0] = '\0';
    sscanf(pDroidData, "%[^','],%n", &componentName, &cnt);
    pDroidData += cnt;

    //get the Repair stats pointer
    if (!strcmp(componentName, "0"))
      pDroidDesign->asParts[COMP_REPAIRUNIT] = NULL_COMP;
    else
    {
      pStats = (COMP_BASE_STATS*)asRepairStats.data();
      size = sizeof(REPAIR_STATS);
      if (!getResourceName(componentName))
        return false;
      for (inc = 0; inc < numRepairStats; inc++)
      {
        //compare the names
        if (!strcmp(componentName, pStats->pName))
        {
          pDroidDesign->asParts[COMP_REPAIRUNIT] = inc;
          found = true;
          break;
        }
        pStats = ((COMP_BASE_STATS*)((uint8_t*)pStats + size));
      }
      if (!found)
      {
        Fatal("Repair component not found for droid {}", getTemplateName(pDroidDesign));
      }
    }

    //read in droid type - only interested if set to PERSON
    componentName[0] = '\0';
    sscanf(pDroidData, "%[^','],%n", &componentName, &cnt);
    pDroidData += cnt;
    if (!strcmp(componentName, "PERSON"))
      pDroidDesign->droidType = DROID_PERSON;
    if (!strcmp(componentName, "CYBORG"))
      pDroidDesign->droidType = DROID_CYBORG;
    if (!strcmp(componentName, "CYBORG_SUPER"))
      pDroidDesign->droidType = DROID_CYBORG_SUPER;
    if (!strcmp(componentName, "CYBORG_CONSTRUCT"))
      pDroidDesign->droidType = DROID_CYBORG_CONSTRUCT;
    if (!strcmp(componentName, "CYBORG_REPAIR"))
      pDroidDesign->droidType = DROID_CYBORG_REPAIR;
    if (!strcmp(componentName, "TRANSPORTER"))
      pDroidDesign->droidType = DROID_TRANSPORTER;
    if (!strcmp(componentName, "ZNULLDROID"))
    {
      pDroidDesign->droidType = DROID_DEFAULT;
      bDefaultTemplateFound = true;
    }

    //read in Sensor Name
    found = false;
    componentName[0] = '\0';
    sscanf(pDroidData, "%[^','],%n", &componentName, &cnt);
    pDroidData += cnt;

    //get the Sensor stats pointer
    if (!strcmp(componentName, "0"))
      pDroidDesign->asParts[COMP_SENSOR] = NULL_COMP;
    else
    {
      pStats = (COMP_BASE_STATS*)asSensorStats.data();
      size = sizeof(SENSOR_STATS);
      if (!getResourceName(componentName))
        return false;

      for (inc = 0; inc < numSensorStats; inc++)
      {
        //compare the names
        if (!strcmp(componentName, pStats->pName))
        {
          pDroidDesign->asParts[COMP_SENSOR] = inc;
          found = true;
          break;
        }
        pStats = ((COMP_BASE_STATS*)((uint8_t*)pStats + size));
      }
      if (!found)
      {
        Fatal("Sensor not found for droid Template: {}", pDroidDesign->aName);
      }
    }

    //read in totals
    sscanf(pDroidData, "%d", &pDroidDesign->numWeaps);
    //check that not allocating more weapons than allowed
    if (((&asBodyStats[pDroidDesign->asParts[COMP_BODY]])->weaponSlots < pDroidDesign->numWeaps) || pDroidDesign->numWeaps > DROID_MAXWEAPS)
    {
      Fatal("Too many weapons have been allocated for droid Template: {}", pDroidDesign->aName);
    }

    pDroidDesign->ref = REF_TEMPLATE_START + i;

    if (pDroidDesign->droidType == DROID_DEFAULT)
    {
      memcpy(&sDefaultDesignTemplate, pDroidDesign, sizeof(DROID_TEMPLATE));
      pDroidDesign = NEW DROID_TEMPLATE();
    }
    else
    {
      pDroidDesign->psNext = apsDroidTemplates[player];
      apsDroidTemplates[player] = pDroidDesign;
    }

    //increment the pointer to the start of the next record
    pDroidData = strchr(pDroidData, '\n') + 1;
  }

  if (bDefaultTemplateFound == false)
  {
    Fatal("loadUnitTemplates: default template not found\n");
  }

  return true;
}

/*initialise the template build and power points */
void initTemplatePoints(void)
{
  for (uint32_t player = 0; player < MAX_PLAYERS; player++)
    for (DROID_TEMPLATE* pDroidDesign = apsDroidTemplates[player]; pDroidDesign != nullptr; pDroidDesign = pDroidDesign->psNext)
    {
      //calculate the total build points
      pDroidDesign->buildPoints = calcTemplateBuild(pDroidDesign);
      //calc the total power points
      pDroidDesign->powerPoints = calcTemplatePower(pDroidDesign);
    }
}

// return whether a droid is IDF
bool idfDroid(DROID* psDroid)
{
  //add Cyborgs
  if (!(psDroid->droidType == DROID_WEAPON || psDroid->droidType == DROID_CYBORG || psDroid->droidType == DROID_CYBORG_SUPER))
    return false;

  if (proj_Direct(psDroid->asWeaps[0].nStat + asWeaponStats.data()))
    return false;

  return true;
}

// return whether a template is for an IDF droid
bool templateIsIDF(DROID_TEMPLATE* psTemplate)
{
  //add Cyborgs
  if (!(psTemplate->droidType == DROID_WEAPON || psTemplate->droidType == DROID_CYBORG || psTemplate->droidType == DROID_CYBORG_SUPER))
    return false;

  if (proj_Direct(psTemplate->asWeaps[0] + asWeaponStats.data()))
    return false;

  return true;
}

/* Return the type of a droid */
DROID_TYPE droidType(DROID* psDroid)
{
  return psDroid->droidType;
}

/* Return the type of a droid from it's template */
DROID_TYPE droidTemplateType(DROID_TEMPLATE* psTemplate)
{
  DROID_TYPE type;

  if (psTemplate->droidType == DROID_PERSON)
    type = DROID_PERSON;
  else if (psTemplate->droidType == DROID_CYBORG)
    type = DROID_CYBORG;
  else if (psTemplate->droidType == DROID_CYBORG_SUPER)
    type = DROID_CYBORG_SUPER;
  else if (psTemplate->droidType == DROID_CYBORG_CONSTRUCT)
    type = DROID_CYBORG_CONSTRUCT;
  else if (psTemplate->droidType == DROID_CYBORG_REPAIR)
    type = DROID_CYBORG_REPAIR;
  else if (psTemplate->droidType == DROID_TRANSPORTER)
    type = DROID_TRANSPORTER;
  else if (psTemplate->asParts[COMP_BRAIN] != 0)
    type = DROID_COMMAND;
  else if ((&asSensorStats[psTemplate->asParts[COMP_SENSOR]])->location == LOC_TURRET)
    type = DROID_SENSOR;
  else if ((&asECMStats[psTemplate->asParts[COMP_ECM]])->location == LOC_TURRET)
    type = DROID_ECM;
  else if (psTemplate->asParts[COMP_CONSTRUCT] != 0)
    type = DROID_CONSTRUCT;
  else if ((&asRepairStats[psTemplate->asParts[COMP_REPAIRUNIT]])->location == LOC_TURRET)
    type = DROID_REPAIR;
  else if (psTemplate->asWeaps[0] != 0)
    type = DROID_WEAPON;
  else
    type = DROID_DEFAULT;

  return type;
}

//Load the weapons assigned to Droids in the Access database
bool loadDroidWeapons(const char* pWeaponData, uint32_t bufferSize)
{
  int8_t* pStartWeaponData;
  uint32_t NumWeapons = 0, player;
  char WeaponName[MAX_NAME_SIZE], TemplateName[MAX_NAME_SIZE];
  DROID_TEMPLATE* pTemplate;
  WEAPON_STATS* pWeapons = asWeaponStats.data();
  bool recFound;
  uint16_t SkippedWeaponCount = 0;
  int32_t incW;
  //initialise the store count variable
  for (player = 0; player < MAX_PLAYERS; player++)
    for (pTemplate = apsDroidTemplates[player]; pTemplate != nullptr; pTemplate = pTemplate->psNext)
      //clear the storage flags
      pTemplate->storeCount = 0;

  NumWeapons = numCR((uint8_t*)pWeaponData, bufferSize);

  for (uint32_t i = 0; i < NumWeapons; i++)
  {
    recFound = false;
    //read the data into the storage - the data is delimeted using comma's
    TemplateName[0] = '\0';
    WeaponName[0] = '\0';
    sscanf(pWeaponData, "%[^','],%[^','],%d", &TemplateName, &WeaponName, &player);
    //loop through each droid to compare the name

    player = RemapPlayerNumber(player);	// for psx ...

    if (!getDroidResourceName(TemplateName))
      return false;
    if (!getResourceName(WeaponName))
      return false;


    if (player < MAX_PLAYERS)
    {
      for (pTemplate = apsDroidTemplates[player]; pTemplate != nullptr; pTemplate = pTemplate->psNext)
      {
        if (!(strcmp(TemplateName, pTemplate->aName)))
        {
          //Template found
          recFound = true;
          break;
        }
      }
      /* if Template not found - try default design */
      if (!recFound)
      {
        pTemplate = &sDefaultDesignTemplate;
        //if ( strcmp(TemplateName, pTemplate->pName) )
        if (strcmp(TemplateName, pTemplate->aName))
        {
          Fatal("Unable to find Template - {}", TemplateName);
          return false;
        }
      }

      incW = getCompFromName(COMP_WEAPON, WeaponName);
      //if weapon not found - error
      if (incW == -1)
      {
        Fatal("Unable to find Weapon {} for template {}", WeaponName, TemplateName);
        return false;
      }
      //Weapon found, alloc this to the current Template
      pTemplate->asWeaps[pTemplate->storeCount] = incW;
      //check not allocating more than allowed
      if (pTemplate->storeCount > static_cast<int32_t>(pTemplate->numWeaps))
      {
        Fatal("Trying to allocate more weapons than allowed for Template - {}", TemplateName);
        return false;
      }
      //check valid weapon/propulsion
      if (!checkValidWeaponForProp(pTemplate))
      {
        Fatal("Weapon is invalid for air propulsion for template {}", pTemplate->aName);
      }

      pTemplate->storeCount++;
    }
    else
      SkippedWeaponCount++;

    //increment the pointer to the start of the next record
    pWeaponData = strchr(pWeaponData, '\n') + 1;
  }

  if (SkippedWeaponCount > 0)
  {
    Fatal("Illegal player number in {} droid weapons", SkippedWeaponCount);
  }

  //	free(pStartWeaponData);
  return true;
}

//free the storage for the droid templates
bool droidTemplateShutDown()
{
  DROID_TEMPLATE* pNext;

  for (uint32_t player = 0; player < MAX_PLAYERS; player++)
  {
    for (DROID_TEMPLATE* pTemplate = apsDroidTemplates[player]; pTemplate != nullptr; pTemplate = pNext)
    {
      pNext = pTemplate->psNext;
      pTemplate = NEW DROID_TEMPLATE();
    }
    apsDroidTemplates[player] = nullptr;
  }
  return true;
}

/* Calculate the weight of a droid from it's template */
uint32_t calcDroidWeight(DROID_TEMPLATE* psTemplate)
{
  /* Get the basic component weight */
  uint32_t weight = (&asBodyStats[psTemplate->asParts[COMP_BODY]])->weight + (&asBrainStats[psTemplate->asParts[COMP_BRAIN]])->weight
    +
    //(asPowerStats + psTemplate->asParts[COMP_POWERPLANT])->weight + 
    //(asPropulsionStats + psTemplate->asParts[COMP_PROPULSION])->weight + 
    (&asSensorStats[psTemplate->asParts[COMP_SENSOR]])->weight + (&asECMStats[psTemplate->asParts[COMP_ECM]])->weight +
    //(asArmourStats + psTemplate->asParts[COMP_ARMOUR])->weight + 
    (&asRepairStats[psTemplate->asParts[COMP_REPAIRUNIT]])->weight + (&asConstructStats[psTemplate->asParts[COMP_CONSTRUCT]])->
    weight;

  /* propulsion weight is a percentage of the body weight */
  weight += (((&asPropulsionStats[psTemplate->asParts[COMP_PROPULSION]])->weight * (&asBodyStats[psTemplate->asParts[COMP_BODY]])->weight) / 100);

  /* Add the weapon weight */
  for (uint32_t i = 0; i < psTemplate->numWeaps; i++)
    weight += (&asWeaponStats[psTemplate->asWeaps[i]])->weight;

  return weight;
}

/* Calculate the body points of a droid from it's template */
uint32_t calcTemplateBody(DROID_TEMPLATE* psTemplate, uint8_t player)
{
  if (psTemplate == nullptr)
    return 0;
  /* Get the basic component body points */
  uint32_t body = (&asBodyStats[psTemplate->asParts[COMP_BODY]])->body + (&asBrainStats[psTemplate->asParts[COMP_BRAIN]])->body +
    //(asPropulsionStats + psTemplate->asParts[COMP_PROPULSION])->body + 
    (&asSensorStats[psTemplate->asParts[COMP_SENSOR]])->body + (&asECMStats[psTemplate->asParts[COMP_ECM]])->body + (&asRepairStats[psTemplate->asParts[COMP_REPAIRUNIT]])->body + (&asConstructStats[psTemplate->asParts[COMP_CONSTRUCT]])->body;

  /* propulsion body points are a percentage of the bodys' body points */
  body += (((&asPropulsionStats[psTemplate->asParts[COMP_PROPULSION]])->body * (&asBodyStats[psTemplate->asParts[COMP_BODY]])->body) / 100);

  /* Add the weapon body points */
  for (uint32_t i = 0; i < psTemplate->numWeaps; i++)
    body += (&asWeaponStats[psTemplate->asWeaps[i]])->body;

  //add on any upgrade value that may need to be applied
  body += (body * asBodyUpgrade[player]->body / 100);
  return body;
}

/* Calculate the base body points of a droid without upgrades*/
uint32_t calcDroidBaseBody(DROID* psDroid)
{
  //, i;

  if (psDroid == nullptr)
    return 0;
  /* Get the basic component body points */
  uint32_t body = (&asBodyStats[psDroid->asBits[COMP_BODY].nStat])->body + (&asBrainStats[psDroid->asBits[COMP_BRAIN].nStat])->body +
    (&asSensorStats[psDroid->asBits[COMP_SENSOR].nStat])->body + (&asECMStats[psDroid->asBits[COMP_ECM].nStat])->body + (
      &asRepairStats[psDroid->asBits[COMP_REPAIRUNIT].nStat])->body + (&asConstructStats[psDroid->asBits[COMP_CONSTRUCT].nStat])->
    body;

  /* propulsion body points are a percentage of the bodys' body points */
  body += (((&asPropulsionStats[psDroid->asBits[COMP_PROPULSION].nStat])->body * (&asBodyStats[psDroid->asBits[COMP_BODY].nStat])->body) / 100);

  /* Add the weapon body points */
  if (psDroid->asWeaps[0].nStat > 0)
    body += (&asWeaponStats[psDroid->asWeaps[0].nStat])->body;

  return body;
}

/* Calculate the base speed of a droid from it's template */
uint32_t calcDroidBaseSpeed(DROID_TEMPLATE* psTemplate, uint32_t weight, uint8_t player)
{
  uint32_t speed;

  if (psTemplate->droidType == DROID_CYBORG || psTemplate->droidType == DROID_CYBORG_SUPER || psTemplate->droidType == DROID_CYBORG_CONSTRUCT ||
    psTemplate->droidType == DROID_CYBORG_REPAIR)
    speed = (asPropulsionTypes[(&asPropulsionStats[psTemplate->asParts[COMP_PROPULSION]])->propulsionType].powerRatioMult *
      bodyPower(&asBodyStats[psTemplate->asParts[COMP_BODY]], player, CYBORG_BODY_UPGRADE)) / weight;
  else
    speed = (asPropulsionTypes[(&asPropulsionStats[psTemplate->asParts[COMP_PROPULSION]])->propulsionType].powerRatioMult *
      bodyPower(&asBodyStats[psTemplate->asParts[COMP_BODY]], player, DROID_BODY_UPGRADE)) / weight;

  // reduce the speed of medium/heavy VTOLs
  if (asPropulsionStats[psTemplate->asParts[COMP_PROPULSION]].propulsionType == LIFT)
  {
    if ((&asBodyStats[psTemplate->asParts[COMP_BODY]])->size == SIZE_HEAVY)
      speed /= 4;
    else if ((&asBodyStats[psTemplate->asParts[COMP_BODY]])->size == SIZE_MEDIUM)
      speed = 3 * speed / 4;
  }

  return speed;
}

/* Calculate the speed of a droid over a terrain */
uint32_t calcDroidSpeed(uint32_t baseSpeed, uint32_t terrainType, uint32_t propIndex)
{
  //need to ensure doesn't go over the max speed possible for this propulsion
  uint32_t droidSpeed = baseSpeed * getSpeedFactor(terrainType, (&asPropulsionStats[propIndex])->propulsionType) / 100;
  if (droidSpeed > (&asPropulsionStats[propIndex])->maxSpeed)
    droidSpeed = (&asPropulsionStats[propIndex])->maxSpeed;

  return droidSpeed;
}

/* Calculate the points required to build the template - used to calculate time*/
uint32_t calcTemplateBuild(DROID_TEMPLATE* psTemplate)
{
  uint32_t build = (&asBodyStats[psTemplate->asParts[COMP_BODY]])->buildPoints + (&asBrainStats[psTemplate->asParts[COMP_BRAIN]])->
    buildPoints +
    //(asPropulsionStats + psTemplate->asParts[COMP_PROPULSION])->buildPoints + 
    (&asSensorStats[psTemplate->asParts[COMP_SENSOR]])->buildPoints + (&asECMStats[psTemplate->asParts[COMP_ECM]])->buildPoints + (
      &asRepairStats[psTemplate->asParts[COMP_REPAIRUNIT]])->buildPoints + (&asConstructStats[psTemplate->asParts[COMP_CONSTRUCT]])
    ->buildPoints;

  /* propulsion build points are a percentage of the bodys' build points */
  build += (((&asPropulsionStats[psTemplate->asParts[COMP_PROPULSION]])->buildPoints * (&asBodyStats[psTemplate->asParts[COMP_BODY]])->buildPoints) /
    100);

  //add weapon power
  for (uint32_t i = 0; i < psTemplate->numWeaps; i++)
  {
    ASSERT_TEXT(psTemplate->asWeaps[i] < numWeaponStats,
             //"Invalid Template weapon for %s", psTemplate->pName));
             "Invalid Template weapon for %s", getTemplateName(psTemplate));
    build += (&asWeaponStats[psTemplate->asWeaps[i]])->buildPoints;
  }

  return build;
}

/* Calculate the power points required to build/maintain a template */
uint32_t calcTemplatePower(DROID_TEMPLATE* psTemplate)
{
  //get the component power
  uint32_t power = (&asBodyStats[psTemplate->asParts[COMP_BODY]])->buildPower + (&asBrainStats[psTemplate->asParts[COMP_BRAIN]])->
    buildPower +
    //(asPropulsionStats + psTemplate->asParts[COMP_PROPULSION])->buildPower + 
    (&asSensorStats[psTemplate->asParts[COMP_SENSOR]])->buildPower + (&asECMStats[psTemplate->asParts[COMP_ECM]])->buildPower + (
      &asRepairStats[psTemplate->asParts[COMP_REPAIRUNIT]])->buildPower + (&asConstructStats[psTemplate->asParts[COMP_CONSTRUCT]])->
    buildPower;

  /* propulsion power points are a percentage of the bodys' power points */
  power += (((&asPropulsionStats[psTemplate->asParts[COMP_PROPULSION]])->buildPower * (&asBodyStats[psTemplate->asParts[COMP_BODY]])->buildPower) /
    100);

  //add weapon power
  for (uint32_t i = 0; i < psTemplate->numWeaps; i++)
    power += (&asWeaponStats[psTemplate->asWeaps[i]])->buildPower;

  return power;
}

/* Calculate the power points required to build/maintain a droid */
uint32_t calcDroidPower(DROID* psDroid)
{
  //, i;

  //get the component power
  uint32_t power = (&asBodyStats[psDroid->asBits[COMP_BODY].nStat])->buildPower + (&asBrainStats[psDroid->asBits[COMP_BRAIN].nStat])->
    buildPower +
    //(asPropulsionStats + psDroid->asBits[COMP_PROPULSION])->buildPower + 
    (&asSensorStats[psDroid->asBits[COMP_SENSOR].nStat])->buildPower + (&asECMStats[psDroid->asBits[COMP_ECM].nStat])->buildPower +
    (&asRepairStats[psDroid->asBits[COMP_REPAIRUNIT].nStat])->buildPower + (&asConstructStats[psDroid->asBits[COMP_CONSTRUCT].
      nStat])->buildPower;

  /* propulsion power points are a percentage of the bodys' power points */
  power += (((&asPropulsionStats[psDroid->asBits[COMP_PROPULSION].nStat])->buildPower * (&asBodyStats[psDroid->asBits[COMP_BODY].nStat])->buildPower)
    / 100);

  //add weapon power
  if (psDroid->asWeaps[0].nStat > 0)
    power += (&asWeaponStats[psDroid->asWeaps[0].nStat])->buildPower;

  return power;
}

static int32_t TESTHHEIGHT = 50;

//Builds an instance of a Droid - the x/y passed in are in world coords.
DROID* buildDroid(DROID_TEMPLATE* pTemplate, uint32_t x, uint32_t y, uint32_t player, bool onMission)
{
  DROID* psDroid;
  DROID_GROUP* psGrp;
  uint32_t inc;
  uint32_t numKills;
  int32_t experienceLoc;

  //allocate memory
  if (!createDroid(player, &psDroid))
  {
    DebugTrace("unit build: unable to create\n");
    Fatal("Cannot get the memory for the unit");
    return nullptr;
  }

  droidSetName(psDroid, pTemplate->aName);
  // Set the droids type
  psDroid->droidType = droidTemplateType(pTemplate);

  psDroid->x = static_cast<uint16_t>(x);
  psDroid->y = static_cast<uint16_t>(y);

  //don't worry if not on homebase cos not being drawn yet
  if (!onMission)
    psDroid->z = map_Height(psDroid->x, psDroid->y);

  psDroid->cluster = 0;
  psDroid->psGroup = nullptr;
  psDroid->psGrpNext = nullptr;
  if ((psDroid->droidType == DROID_TRANSPORTER) || (psDroid->droidType == DROID_COMMAND))
  {
    if (!grpCreate(&psGrp))
    {
      DebugTrace("unit build: unable to create group\n");
      Fatal("Can't create unit because can't create group");
    }
    grpJoin(psGrp, psDroid);
  }

  psDroid->order = DORDER_NONE;
  psDroid->orderX = 0;
  psDroid->orderY = 0;
  psDroid->orderX2 = 0;
  psDroid->orderY2 = 0;
  psDroid->psTarget = nullptr;
  psDroid->psTarStats = nullptr;
  psDroid->secondaryOrder = DSS_ARANGE_DEFAULT | DSS_REPLEV_NEVER | DSS_ALEV_ALWAYS | DSS_HALT_GUARD;
  psDroid->action = DACTION_NONE;
  psDroid->actionX = 0;
  psDroid->actionY = 0;
  psDroid->psActionTarget = nullptr;

  psDroid->listSize = 0;
  memset(psDroid->asOrderList, 0, sizeof(ORDER_LIST) * ORDER_LIST_MAX);

  psDroid->iAudioID = NO_SOUND;
  psDroid->lastSync = 0;

  psDroid->psCurAnim = nullptr;
  psDroid->group = UINT8_MAX;
  psDroid->psBaseStruct = nullptr;

  // find the highest stored experience
  if ((psDroid->droidType != DROID_CONSTRUCT) && (psDroid->droidType != DROID_CYBORG_CONSTRUCT) && (psDroid->droidType != DROID_REPAIR) && (psDroid->
    droidType != DROID_CYBORG_REPAIR) && (psDroid->droidType != DROID_TRANSPORTER))
  {
    numKills = 0;
    experienceLoc = 0;
    for (int32_t i = 0; i < MAX_RECYCLED_DROIDS; i++)
      if (aDroidExperience[player][i] > numKills)
      {
        numKills = aDroidExperience[player][i];
        experienceLoc = i;
      }
    aDroidExperience[player][experienceLoc] = 0;
    psDroid->numKills = static_cast<uint16_t>(numKills);
  }
  else
    psDroid->numKills = 0;

  droidSetBits(pTemplate, psDroid);

  //calculate the droids total weight
  psDroid->weight = calcDroidWeight(pTemplate);

  // Initialize the movement stuff
  psDroid->baseSpeed = calcDroidBaseSpeed(pTemplate, psDroid->weight, static_cast<uint8_t>(player));

  initDroidMovement(psDroid);
  psDroid->direction = 0;
  psDroid->pitch = 0;
  psDroid->roll = 0;
  //psDroid->turretRotRate = 360;
  psDroid->turretRotation = 0;
  psDroid->turretPitch = 0;
  psDroid->selected = false;
  psDroid->lastEmission = 0;
  psDroid->bTargetted = false;
  psDroid->timeLastHit = UINT32_MAX;
  psDroid->lastHitWeapon = UINT32_MAX;	// no such weapon
  psDroid->sensorRange = sensorRange((&asSensorStats[pTemplate->asParts[COMP_SENSOR]]), static_cast<uint8_t>(player));
  psDroid->sensorPower = sensorPower((&asSensorStats[pTemplate->asParts[COMP_SENSOR]]), static_cast<uint8_t>(player));

  psDroid->ECMMod = ecmPower((&asECMStats[pTemplate->asParts[COMP_ECM]]), static_cast<uint8_t>(player));

  psDroid->body = calcTemplateBody(pTemplate, static_cast<uint8_t>(player));
  psDroid->originalBody = psDroid->body;

  if (cyborgDroid(psDroid))
    for (inc = 0; inc < NUM_WEAPON_CLASS; inc++)
      psDroid->armour[inc] = bodyArmour(&asBodyStats[pTemplate->asParts[COMP_BODY]], static_cast<uint8_t>(player), CYBORG_BODY_UPGRADE,
                                        static_cast<WEAPON_CLASS>(inc));
  else
    for (inc = 0; inc < NUM_WEAPON_CLASS; inc++)
      psDroid->armour[inc] = bodyArmour(&asBodyStats[pTemplate->asParts[COMP_BODY]], static_cast<uint8_t>(player), DROID_BODY_UPGRADE,
                                        static_cast<WEAPON_CLASS>(inc));

  //init the resistance to indicate no EW performed on this droid
  psDroid->resistance = ACTION_START_TIME;

  memset(psDroid->visible, 0, sizeof(psDroid->visible));
  psDroid->visible[psDroid->player] = UINT8_MAX;
  psDroid->died = 0;
  psDroid->inFire = false;
  psDroid->burnStart = 0;
  psDroid->burnDamage = 0;
  psDroid->sDisplay.screenX = OFF_SCREEN;
  psDroid->sDisplay.screenY = OFF_SCREEN;
  psDroid->sDisplay.screenR = 0;

  /* Set droid's initial illumination */
  psDroid->illumination = UINT8_MAX;
  psDroid->sDisplay.imd = BODY_IMD(psDroid, psDroid->player);

  //don't worry if not on homebase cos not being drawn yet
  if (!onMission)
  {
    /* People always stand upright */
    if (psDroid->droidType != DROID_PERSON)
      updateDroidOrientation(psDroid);
    visTilesUpdate((BASE_OBJECT*)psDroid, false);
    gridAddObject((BASE_OBJECT*)psDroid);
    clustNewDroid(psDroid);
  }

  // ajl. droid will be created, so inform others
  if (bMultiPlayer)
    if (SendDroid(pTemplate, x, y, static_cast<uint8_t>(player), psDroid->id) == false)
      return nullptr;

  /* transporter-specific stuff */
  if (psDroid->droidType == DROID_TRANSPORTER)
  {
    //add transporter launch button if selected player and not a reinforcable situation
    if (player == selectedPlayer && !missionCanReEnforce())
      (void)intAddTransporterLaunch(psDroid);

    //set droid height to be above the terrain
    psDroid->z += TRANSPORTER_HOVER_HEIGHT;

    /* reset halt secondary order from guard to hold */
    secondarySetState(psDroid, DSO_HALTTYPE, DSS_HALT_HOLD);
  }

  if (player == selectedPlayer)
    scoreUpdateVar(WD_UNITS_BUILT);

  return psDroid;
}

//initialises the droid movement model
void initDroidMovement(DROID* psDroid)
{
  memset(&psDroid->sMove, 0, sizeof(MOVE_CONTROL));

  psDroid->sMove.fx = MAKEFRACT(psDroid->x);
  psDroid->sMove.fy = MAKEFRACT(psDroid->y);
  psDroid->sMove.fz = MAKEFRACT(psDroid->z);
}

// Set the asBits in a DROID structure given it's template.
//
void droidSetBits(DROID_TEMPLATE* pTemplate, DROID* psDroid)
{
  psDroid->droidType = droidTemplateType(pTemplate);

  psDroid->direction = 0;
  psDroid->pitch = 0;
  psDroid->roll = 0;
  psDroid->turretRotation = 0;
  psDroid->turretPitch = 0;

  psDroid->body = calcTemplateBody(pTemplate, psDroid->player);
  psDroid->originalBody = psDroid->body;

  //create the droids weapons	
  psDroid->asWeaps[0].nStat = 0;
  if (pTemplate->numWeaps > 0)
  {
    //can only have one weapon now
    uint32_t inc = 0;
    {
      psDroid->asWeaps[inc].lastFired = 0;
      psDroid->asWeaps[inc].nStat = pTemplate->asWeaps[inc];
      psDroid->asWeaps[inc].hitPoints = (&asWeaponStats[psDroid->asWeaps[inc].nStat])->hitPoints;
      psDroid->asWeaps[inc].recoilValue = 0;
      psDroid->asWeaps[inc].ammo = (&asWeaponStats[psDroid->asWeaps[inc].nStat])->numRounds;
    }
  }
  //allocate the components hit points
  psDroid->asBits[COMP_BODY].nStat = static_cast<uint8_t>(pTemplate->asParts[COMP_BODY]);

  // ajl - changed this to init brains for all droids (crashed)
  psDroid->asBits[COMP_BRAIN].nStat = 0;

  // This is done by the Command droid stuff - John.
  // Not any more - John.
  psDroid->asBits[COMP_BRAIN].nStat = static_cast<uint8_t>(pTemplate->asParts[COMP_BRAIN]);

  psDroid->asBits[COMP_PROPULSION].nStat = static_cast<uint8_t>(pTemplate->asParts[COMP_PROPULSION]);

  psDroid->asBits[COMP_SENSOR].nStat = static_cast<uint8_t>(pTemplate->asParts[COMP_SENSOR]);

  psDroid->asBits[COMP_ECM].nStat = static_cast<uint8_t>(pTemplate->asParts[COMP_ECM]);
  //psDroid->asBits[COMP_ECM].hitPoints = 
  //	(asECMStats + pTemplate->asParts[COMP_ECM])->hitPoints;

  /*psDroid->asBits[COMP_ARMOUR].hitPoints =
    (asArmourStats + pTemplate->asParts[COMP_ARMOUR])->hitPoints; */

  psDroid->asBits[COMP_REPAIRUNIT].nStat = static_cast<uint8_t>(pTemplate->asParts[COMP_REPAIRUNIT]);

  psDroid->asBits[COMP_CONSTRUCT].nStat = static_cast<uint8_t>(pTemplate->asParts[COMP_CONSTRUCT]);
}

// Sets the parts array in a template given a droid.
void templateSetParts(DROID* psDroid, DROID_TEMPLATE* psTemplate)
{
  psTemplate->droidType = psDroid->droidType;

  //can only have one weapon now
  if (psDroid->asWeaps[0].nStat > 0)
  {
    psTemplate->numWeaps = 1;
    psTemplate->asWeaps[0] = psDroid->asWeaps[0].nStat;		// setup the weapon stat
  }
  else
    psTemplate->numWeaps = 0;

  psTemplate->asParts[COMP_BODY] = psDroid->asBits[COMP_BODY].nStat;

  psTemplate->asParts[COMP_BRAIN] = psDroid->asBits[COMP_BRAIN].nStat;

  psTemplate->asParts[COMP_PROPULSION] = psDroid->asBits[COMP_PROPULSION].nStat;

  psTemplate->asParts[COMP_SENSOR] = psDroid->asBits[COMP_SENSOR].nStat;

  psTemplate->asParts[COMP_ECM] = psDroid->asBits[COMP_ECM].nStat;

  psTemplate->asParts[COMP_REPAIRUNIT] = psDroid->asBits[COMP_REPAIRUNIT].nStat;

  psTemplate->asParts[COMP_CONSTRUCT] = psDroid->asBits[COMP_CONSTRUCT].nStat;
}

/*
fills the list with Templates that can be manufactured
in the Factory - based on size. There is a limit on how many can be manufactured
at any one time. Pass back the number available.
*/
uint32_t fillTemplateList(DROID_TEMPLATE** ppList, STRUCTURE* psFactory, uint32_t limit)
{
  uint32_t count = 0;
  uint32_t iCapacity = ((FACTORY*)psFactory->pFunctionality)->capacity;
  //BOOL			bCyborg = FALSE, bVtol = FALSE;

  /*if (psFactory->pStructureType->type == REF_CYBORG_FACTORY)
  {
    bCyborg = TRUE;
  }
  else if (psFactory->pStructureType->type == REF_VTOL_FACTORY)
  {
    bVtol = TRUE;
  }*/

  /* Add the templates to the list*/
  for (DROID_TEMPLATE* psCurr = apsDroidTemplates[psFactory->player]; psCurr != nullptr; psCurr = psCurr->psNext)
  {
    //must add Command Droid if currently in production
    if (!getProductionQuantity(psFactory, psCurr))
      //can only have (MAX_CMDDROIDS) in the world at any one time
      if (psCurr->droidType == DROID_COMMAND)
        if (checkProductionForCommand(psFactory->player) + checkCommandExist(psFactory->player) >= (MAX_CMDDROIDS))
          continue;

    if (!validTemplateForFactory(psCurr, psFactory))
      continue;

    //check the factory can cope with this sized body
    if (!((&asBodyStats[psCurr->asParts[COMP_BODY]])->size > iCapacity))
    {
      //cyborg templates are available when the body has been research
      //-same for Transporter in multiPlayer
      if (psCurr->droidType == DROID_CYBORG || psCurr->droidType == DROID_CYBORG_SUPER || psCurr->droidType == DROID_CYBORG_CONSTRUCT || psCurr->
        droidType == DROID_CYBORG_REPAIR || psCurr->droidType == DROID_TRANSPORTER)
        if (apCompLists[psFactory->player][COMP_BODY][psCurr->asParts[COMP_BODY]] != AVAILABLE)
          //ignore if not research yet
          continue;
      *ppList++ = psCurr;
      count++;
      //once reached the limit, stop adding any more to the list
      if (count == limit)
        return count;
    }
  }
  return count;
}

#define DROIDPLAYER1 (6)
#define DROIDPLAYER2 (7)

// set the keyboard group for a droid

/* Make all the droids for a certain player a member of a specific group */
void assignDroidsToGroup(uint32_t playerNumber, uint32_t groupNumber)
{
  bool bAtLeastOne = false;

  if (groupNumber < UINT8_MAX)
    /* Run through all the droids */
    for (DROID* psDroid : apsDroidLists[playerNumber])
    {
      /* Clear out the old ones */
      if (psDroid->group == groupNumber)
        psDroid->group = UINT8_MAX;

      /* Only assign the currently selected ones */
      if (psDroid->selected)
      {
        /* Set them to the right group - they can only be a member of one group */
        psDroid->group = static_cast<uint8_t>(groupNumber);
        bAtLeastOne = true;
      }
    }
  if (bAtLeastOne)
  {
    setSelectedGroup(groupNumber);
    //clear the Deliv Point if one
    for (FLAG_POSITION* psFlagPos = apsFlagPosLists[selectedPlayer]; psFlagPos; psFlagPos = psFlagPos->psNext)
      psFlagPos->selected = false;
    groupConsoleInformOfCreation(groupNumber);
    secondarySetAverageGroupState(selectedPlayer, groupNumber);
  }
}

bool activateGroupAndMove(uint32_t playerNumber, uint32_t groupNumber)
{
  bool Selected = false;

  if (groupNumber < UINT8_MAX)
  {
    DROID* psCentreDroid = nullptr;
    for (DROID* psDroid : apsDroidLists[playerNumber])
    {
      /* Wipe out the ones in the wrong group */
      if (psDroid->selected && psDroid->group != groupNumber)
        DeSelectDroid(psDroid);
      /* Get the right ones */
      if (psDroid->group == groupNumber)
      {
        SelectDroid(psDroid);
        psCentreDroid = psDroid;
      }
    }

    /* There was at least one in the group */
    if (psCentreDroid)
    {
      //clear the Deliv Point if one
      for (FLAG_POSITION* psFlagPos = apsFlagPosLists[selectedPlayer]; psFlagPos; psFlagPos = psFlagPos->psNext)
        psFlagPos->selected = false;

      Selected = true;
      if (!driveModeActive())
      {
        if (getWarCamStatus())
        {
          camToggleStatus();			 // messy - fix this
          processWarCam(); //odd, but necessary
          camToggleStatus();				// messy - FIXME
        }
        else if (!getWarCamStatus())
          setViewPos(psCentreDroid->x >> TILE_SHIFT, psCentreDroid->y >> TILE_SHIFT, true);
      }
    }
  }

  if (Selected)
  {
    setSelectedGroup(groupNumber);
    groupConsoleInformOfCentering(groupNumber);
  }
  else
    setSelectedGroup(UINT8_MAX);

  return Selected;
}

bool activateGroup(uint32_t playerNumber, uint32_t groupNumber)
{
  bool Selected = false;

  if (groupNumber < UINT8_MAX)
    for (DROID* psDroid : apsDroidLists[playerNumber])
    {
      /* Wipe out the ones in the wrong group */
      if (psDroid->selected && psDroid->group != groupNumber)
        //				psDroid->selected = FALSE;
        DeSelectDroid(psDroid);
      /* Get the right ones */
      if (psDroid->group == groupNumber)
      {
        //				psDroid->selected = TRUE;
        SelectDroid(psDroid);
        Selected = true;
      }
    }

  if (Selected)
  {
    setSelectedGroup(groupNumber);
    //clear the Deliv Point if one
    for (FLAG_POSITION* psFlagPos = apsFlagPosLists[selectedPlayer]; psFlagPos; psFlagPos = psFlagPos->psNext)
      psFlagPos->selected = false;
    groupConsoleInformOfSelection(groupNumber);
  }
  else
    setSelectedGroup(UINT8_MAX);
  return Selected;
}

void groupConsoleInformOfSelection(uint32_t groupNumber)
{
  char groupInfo[255];
  sprintf(groupInfo, strresGetString(psStringRes, STR_GP_SELECTED), groupNumber, selNumSelected(selectedPlayer));
  addConsoleMessage(groupInfo, RIGHT_JUSTIFY);
}

void groupConsoleInformOfCreation(uint32_t groupNumber)
{
  char groupInfo[255];
  if (!getWarCamStatus())
  {
    sprintf(groupInfo, strresGetString(psStringRes, STR_GP_ASSIGNED), selNumSelected(selectedPlayer), groupNumber);
    addConsoleMessage(groupInfo, RIGHT_JUSTIFY);
  }
}

void groupConsoleInformOfCentering(uint32_t groupNumber)
{
  char groupInfo[255];
  if (!getWarCamStatus())
    sprintf(groupInfo, strresGetString(psStringRes, STR_GP_CENTERED), groupNumber, selNumSelected(selectedPlayer));
  else
    sprintf(groupInfo, strresGetString(psStringRes, STR_GP_ALLIGN), groupNumber, selNumSelected(selectedPlayer));
  addConsoleMessage(groupInfo, RIGHT_JUSTIFY);
}

uint32_t getSelectedGroup(void) { return (selectedGroup); }

void setSelectedGroup(uint32_t groupNumber)
{
  selectedGroup = groupNumber;
  selectedCommander = UINT8_MAX;
}

uint32_t getSelectedCommander(void) { return (selectedCommander); }

void setSelectedCommander(uint32_t commander)
{
  selectedGroup = UINT8_MAX;
  selectedCommander = commander;
}

/* calculate muzzle tip location in 3d world */
bool calcDroidMuzzleLocation(DROID* psDroid, iVector* muzzle)
{
  iVector barrel;

  iIMDShape* psShape = BODY_IMD(psDroid, psDroid->player);
  iIMDShape* psWeapon = WEAPON_IMD(psDroid, psDroid->player);

  if (psShape && psShape->nconnectors)
  {
    // This code has not been translated to the PSX Yet !!!!                                     (sorry)
    Transform::Push();

    Transform::Translate(psDroid->x, -(int32_t)psDroid->z, psDroid->y);
    //matrix = the center of droid
    Transform::RotateY(DEG(static_cast<int32_t>(psDroid->direction)));
    Transform::RotateX(DEG(psDroid->pitch));
    Transform::RotateZ(DEG(-static_cast<int32_t>(psDroid->roll)));
    Transform::Translate(psShape->connectors->x, -psShape->connectors->z, -psShape->connectors->y);//note y and z flipped

    //matrix = the gun and turret mount on the body
    Transform::RotateY(DEG(static_cast<int32_t>(psDroid->turretRotation)));//+ve anticlockwise
    Transform::RotateX(DEG(psDroid->turretPitch));//+ve up
    Transform::RotateZ(DEG(0));
    //matrix = the muzzle mount on turret
    if (psWeapon && psWeapon->nconnectors)
    {
      barrel.x = psWeapon->connectors->x;
      barrel.y = -psWeapon->connectors->y;
      barrel.z = -psWeapon->connectors->z;
    }
    else
    {
      barrel.x = 0;
      barrel.y = 0;
      barrel.z = 0;
    }

    pie_ROTATE_TRANSLATE(barrel.x, barrel.z, barrel.y, muzzle->x, muzzle->z, muzzle->y);
    muzzle->z = -muzzle->z;

    Transform::Pop();
  }

  else
  {
    muzzle->x = psDroid->x;
    muzzle->y = psDroid->y;
    muzzle->z = psDroid->z + 32;
  }
  return true;
}

/* IF YOU USE THIS FUNCTION - NOTE THAT selectedPlayer's TEMPLATES ARE NOT USED!!!!
   gets a template from its name - relies on the name being unique (or it will
   return the first one it finds!! */
DROID_TEMPLATE* getTemplateFromName(const char* pName)
{

  /*all droid and template names are now stored as the translated
  name regardless of RESOURCE_NAMES and STORE_RESOURCE_ID! - AB 26/06/98*/
  getDroidResourceName((char*)pName);

  for (uint32_t player = 0; player < MAX_PLAYERS; player++)
    //OK so we want selectedPlayer's CYBORG templates since they cannot be edited
    //and we don't want to duplicate them for the sake of it! (ha!)
    //don't use selectedPlayer's templates if not multiplayer
    //this was written for use in the scripts and we don't want the scripts to use 
    //selectedPlayer's templates because we cannot guarentee they will exist!

    for (DROID_TEMPLATE* psCurr = apsDroidTemplates[player]; psCurr != nullptr; psCurr = psCurr->psNext)
    {
      //if (!strcmp(psCurr->pName, pName))
      if (!strcmp(psCurr->aName, pName))
      {
        //if template is selectedPlayers' it must be a CYBORG or we ignore it
        if (!bMultiPlayer)
          //if (player == selectedPlayer && psCurr->droidType != DROID_CYBORG)
          if (player == selectedPlayer && !(psCurr->droidType == DROID_CYBORG || psCurr->droidType == DROID_CYBORG_SUPER || psCurr->droidType ==
            DROID_CYBORG_CONSTRUCT || psCurr->droidType == DROID_CYBORG_REPAIR))
            //ignore
            continue;
        return psCurr;
      }
    }
  return nullptr;
}

/*getTemplatefFromSinglePlayerID gets template for unique ID  searching one players list */
DROID_TEMPLATE* getTemplateFromSinglePlayerID(uint32_t multiPlayerID, uint32_t player)
{
  for (DROID_TEMPLATE* pDroidDesign = apsDroidTemplates[player]; pDroidDesign != nullptr; pDroidDesign = pDroidDesign->psNext)
    if (pDroidDesign->multiPlayerID == multiPlayerID)
      return pDroidDesign;
  return nullptr;
}

/*getTemplatefFromMultiPlayerID gets template for unique ID  searching all lists */
DROID_TEMPLATE* getTemplateFromMultiPlayerID(uint32_t multiPlayerID)
{
  for (uint32_t player = 0; player < MAX_PLAYERS; player++)
  {
    DROID_TEMPLATE* pDroidDesign = getTemplateFromSinglePlayerID(multiPlayerID, player);
    if (pDroidDesign != nullptr)
      return pDroidDesign;
  }
  return nullptr;
}

// finds a droid for the player and sets it to be the current selected droid
bool selectDroidByID(uint32_t id, uint32_t player)
{
  DROID* psCurr = nullptr;

  //look through the list of droids for the player and find the matching id
  for (DROID* psIter : apsDroidLists[player])
    if (psIter->id == id)
    {
      psCurr = psIter;
      break;
    }
  if (psCurr != nullptr)
  {
    clearSelection();
    //		psCurr->selected = TRUE;
    SelectDroid(psCurr);
    return true;
  }
  return false;
}

uint32_t getDroidLevel(DROID* psDroid)
{
  if (psDroid->droidType == DROID_COMMAND || psDroid->droidType == DROID_SENSOR)
    return cmdDroidGetLevel(psDroid);
  if (psDroid->numKills < 4)
    return (0);
  if (psDroid->numKills < 8)
    return (1);
  if (psDroid->numKills < 16)
    return (2);
  if (psDroid->numKills < 32)
    return (3);
  if (psDroid->numKills < 64)
    return (4);
  if (psDroid->numKills < 128)
    return (5);
  if (psDroid->numKills < 256)
    return (6);
  if (psDroid->numKills < 512)
    return (7);
  return (8);
}

char* getDroidNameForRank(uint32_t rank)
{
  switch (rank)
  {
    case 0:
      return strresGetString(psStringRes, STR_DL_LEVEL_ROOKIE);
    case 1:
      return strresGetString(psStringRes, STR_DL_LEVEL_GREEN);
    case 2:
      return strresGetString(psStringRes, STR_DL_LEVEL_TRAINED);
    case 3:
      return strresGetString(psStringRes, STR_DL_LEVEL_REGULAR);
    case 4:
      return strresGetString(psStringRes, STR_DL_LEVEL_VETERAN);
    case 5:
      return strresGetString(psStringRes, STR_DL_LEVEL_CRACK);
    case 6:
      return strresGetString(psStringRes, STR_DL_LEVEL_ELITE);
    case 7:
      return strresGetString(psStringRes, STR_DL_LEVEL_SPECIAL);
    case 8:
      return strresGetString(psStringRes, STR_DL_LEVEL_ACE);
  }
  return nullptr;
}

char* getDroidLevelName(DROID* psDroid)
{
  //#ifdef _WIN32
  return (getDroidNameForRank(getDroidLevel(psDroid)));
  /*
  switch (getDroidLevel(psDroid))
  {
  case 0:
    return strresGetString(psStringRes, STR_DL_LEVEL_ROOKIE);
  case 1:
    return strresGetString(psStringRes, STR_DL_LEVEL_GREEN);
  case 2:
    return strresGetString(psStringRes, STR_DL_LEVEL_TRAINED);
  case 3:
    return strresGetString(psStringRes, STR_DL_LEVEL_REGULAR);
  case 4:
    return strresGetString(psStringRes, STR_DL_LEVEL_VETERAN);
  case 5:
    return strresGetString(psStringRes, STR_DL_LEVEL_CRACK);
  case 6:
    return strresGetString(psStringRes, STR_DL_LEVEL_ELITE);
  case 7:
    return strresGetString(psStringRes, STR_DL_LEVEL_SPECIAL);
  case 8:
    return strresGetString(psStringRes, STR_DL_LEVEL_ACE);
  }
  */
  //#else
  //		return "Rank";
  //#endif
}

uint32_t getNumDroidsForLevel(uint32_t level)
{
  //UDWORD	lower,upper;
  uint32_t count;
  //UDWORD	numKills;

  /*	if(level)
    {
      lower = getBound(level-1);
      upper = getBound(level);
    }
    else
    {
      lower = upper = 0;
    }*/

  count = 0;
  for (DROID* psDroid : apsDroidLists[selectedPlayer])
    /*		numKills = psDroid->numKills;
        if(level ? (numKills > lower && numKills <=upper) : (numKills ==0) )*/
    if (getDroidLevel(psDroid) == level)
      count++;

  return (count);
}

uint32_t getBound(uint32_t level)
{
  if (level == 0)
    return (0);
  if (level < 8)
    return (1 << (level + 2));
  return (UINT32_MAX);

  switch (level)
  {
    case 0:
      return (0);
      break;
    case 1:
      return (4);
      break;
    case 2:
      return (8);
      break;
    case 3:
      return (16);
      break;
    case 4:
      return (32);
      break;
    case 5:
      return (64);
      break;
    case 6:
      return (128);
      break;
    case 7:
      return (512);
      break;
    default:
      return (UINT32_MAX);
      break;
  }
}

/* Calculate the system points used by a template - NOT USED AT PRESENT*/
uint32_t calcTemplateSystemPoints(DROID_TEMPLATE* psTemplate)
{
  //get the component system points
  uint32_t system = (&asBodyStats[psTemplate->asParts[COMP_BODY]])->systemPoints + (&asBrainStats[psTemplate->asParts[COMP_BRAIN]])->
    systemPoints +
    //(asPropulsionStats + psTemplate->asParts[COMP_PROPULSION])->buildPower + 
    (&asSensorStats[psTemplate->asParts[COMP_SENSOR]])->systemPoints + (&asECMStats[psTemplate->asParts[COMP_ECM]])->systemPoints +
    (&asRepairStats[psTemplate->asParts[COMP_REPAIRUNIT]])->systemPoints + (&asConstructStats[psTemplate->asParts[COMP_CONSTRUCT]])
    ->systemPoints;

  /* propulsion system points are a percentage of the bodys' system points */
  system += (((&asPropulsionStats[psTemplate->asParts[COMP_PROPULSION]])->systemPoints * (&asBodyStats[psTemplate->asParts[COMP_BODY]])->systemPoints)
    / 100);

  //add weapon system
  for (uint32_t i = 0; i < psTemplate->numWeaps; i++)
    system += (&asWeaponStats[psTemplate->asWeaps[i]])->systemPoints;

  //add program system
  /*for(i=0; i<psTemplate->numProgs; i++)
  {
    system += (asProgramStats + psTemplate->asProgs[i])->systemPoints;
  }*/

  return system;
}

/* Calculate the system points used by a droid - NOT USED AT PRESENT*/
uint32_t calcDroidSystemPoints(DROID* psDroid)
{
  //, i;

  //get the component system points
  uint32_t system = (&asBodyStats[psDroid->asBits[COMP_BODY].nStat])->systemPoints + (&asBrainStats[psDroid->asBits[COMP_BRAIN].
    nStat])->systemPoints + (&asSensorStats[psDroid->asBits[COMP_SENSOR].nStat])->systemPoints + (&asECMStats[psDroid->asBits[
    COMP_ECM].nStat])->systemPoints + (&asRepairStats[psDroid->asBits[COMP_REPAIRUNIT].nStat])->systemPoints + (&asConstructStats[psDroid->asBits[COMP_CONSTRUCT].nStat])->systemPoints;

  /* propulsion system points are a percentage of the bodys' system points */
  system += (((&asPropulsionStats[psDroid->asBits[COMP_PROPULSION].nStat])->systemPoints * (&asBodyStats[psDroid->asBits[COMP_BODY].nStat])->
    systemPoints) / 100);

  //add weapon system
  //for(i=0; i<psDroid->numWeaps; i++)
  if (psDroid->asWeaps[0].nStat > 0)
    //system += (asWeaponStats + psDroid->asWeaps[i].nStat)->systemPoints;
    system += (&asWeaponStats[psDroid->asWeaps[0].nStat])->systemPoints;

  //add program system
  /*for(i=0; i<psDroid->numProgs; i++)
  {
    system += psDroid->asProgs[i].psStats->systemPoints;
  }*/

  return system;
}

// Get the name of a droid from it's DROID structure.
//
char* droidGetName(DROID* psDroid)
{
  return (psDroid->aName);
}


//
// Set the name of a droid in it's DROID structure.
//
// - only possible on the PC where you can adjust the names, 
//
void droidSetName(DROID* psDroid, const char* pName)
{
  strncpy(psDroid->aName, pName, DROID_MAXNAME);
  psDroid->aName[DROID_MAXNAME - 1] = 0;
}

// ////////////////////////////////////////////////////////////////////////////
// returns true when no droid on x,y square.
bool noDroid(uint32_t x, uint32_t y)
{
  // check each droid list
  for (uint32_t i = 0; i < MAX_PLAYERS; i++)
    for (DROID* pD : apsDroidLists[i])
      if (static_cast<uint32_t>(pD->x >> TILE_SHIFT) == x)
        if (static_cast<uint32_t>(pD->y >> TILE_SHIFT) == y)
          return false;
  return true;
}

// ////////////////////////////////////////////////////////////////////////////
// returns true when one droid on x,y square.
bool oneDroid(uint32_t x, uint32_t y)
{
  bool bFound = false;
  // check each droid list
  for (uint32_t i = 0; i < MAX_PLAYERS; i++)
    for (DROID* pD : apsDroidLists[i])
      if (static_cast<uint32_t>(pD->x >> TILE_SHIFT) == x)
        if (static_cast<uint32_t>(pD->y >> TILE_SHIFT) == y)
        {
          if (bFound)
            return false;
          bFound = true;
          //first droid on this square so continue
        }
  return true;
}

// ////////////////////////////////////////////////////////////////////////////
// returns true if it's a sensible place to put that droid.
bool sensiblePlace(int32_t x, int32_t y)
{
  uint32_t count = 0;

  // not too near the edges.
  if ((x < TOO_NEAR_EDGE) || (x > static_cast<int32_t>(mapWidth - TOO_NEAR_EDGE)))
    return false;
  if ((y < TOO_NEAR_EDGE) || (y > static_cast<int32_t>(mapHeight - TOO_NEAR_EDGE)))
    return false;

  //check no features there
  if (TILE_HAS_FEATURE(mapTile(x, y)))
    return false;

  // not on a blocking tile.
  if (fpathBlockingTile(x, y))
    return false;

  // shouldn't next to more than one blocking tile, to avoid windy paths.
  if (fpathBlockingTile(x - 1, y - 1))
    count++;
  if (fpathBlockingTile(x, y - 1))
    count++;
  if (fpathBlockingTile(x + 1, y - 1))
    count++;
  if (fpathBlockingTile(x - 1, y))
    count++;
  if (fpathBlockingTile(x + 1, y))
    count++;
  if (fpathBlockingTile(x - 1, y + 1))
    count++;
  if (fpathBlockingTile(x, y + 1))
    count++;
  if (fpathBlockingTile(x + 1, y + 1))
    count++;

  if (count > 1)
    return false;

  return true;
}

bool normalPAT(uint32_t x, uint32_t y)
{
  if (sensiblePlace(x, y) && noDroid(x, y))
    return (true);
  return (false);
}

// Should stop things being placed in inaccessible areas?
bool zonedPAT(uint32_t x, uint32_t y)
{
  if (sensiblePlace(x, y) && noDroid(x, y) && gwZoneReachable(gwGetZone(x, y)))
    return (true);
  return (false);
}

bool halfPAT(uint32_t x, uint32_t y)
{
  if (sensiblePlace(x, y) && oneDroid(x, y))
    return (true);
  return (false);
}

bool pickATileGen(uint32_t* x, uint32_t* y, uint8_t numIterations, bool (*function)(uint32_t x, uint32_t y))
{
  int32_t endX, endY;

  ASSERT_TEXT(*x >= 0 && * x < mapWidth, "x coordinate is off-map for pickATileGen");
  ASSERT_TEXT(*y >= 0 && * y < mapHeight, "y coordinate is off-map for pickATileGen");

  /* Exit if they're fine! */
  if (sensiblePlace(*x, *y) && noDroid(*x, *y))
    return (true);

  /* Initial box dimensions and set iteration count to zero */
  int32_t startX = endX = *x;
  int32_t startY = endY = *y;
  uint32_t passes = 0;

  /* Keep going until we get a tile or we exceed distance */
  while (passes < numIterations)
  {
    /* Process whole box */
    for (int32_t i = startX; i <= endX; i++)
      for (int32_t j = startY; j <= endY; j++)
        /* Test only perimeter as internal tested previous iteration */
        if (i == startX || i == endX || j == startY || j == endY)
          /* Good enough? */
          if (function(i, j))
          {
            /* Set exit conditions and get out NOW */
            *x = i;
            *y = j;
            return (true);
          }
    /* Expand the box out in all directions - off map handled by tileAcceptable */
    startX--;
    startY--;
    endX++;
    endY++;
    passes++;
  }
  /* If we got this far, then we failed - passed in values will be unchanged */
  return (false);
}

/* Improved pickATile - Replaces truly scary existing one. */
/* AM 22 - 10 - 98 */
bool pickATile(uint32_t* x, uint32_t* y, uint8_t numIterations)
{
  int32_t endX, endY;

  ASSERT_TEXT(*x >= 0 && * x < mapWidth, "x coordinate is off-map for pickATile");
  ASSERT_TEXT(*y >= 0 && * y < mapHeight, "y coordinate is off-map for pickATile");

  /* Exit if they're fine! */
  if (sensiblePlace(*x, *y) && noDroid(*x, *y))
    return (true);

  /* Initial box dimensions and set iteration count to zero */
  int32_t startX = endX = *x;
  int32_t startY = endY = *y;
  uint32_t passes = 0;

  /* Keep going until we get a tile or we exceed distance */
  while (passes < numIterations)
  {
    /* Process whole box */
    for (int32_t i = startX; i <= endX; i++)
      for (int32_t j = startY; j <= endY; j++)
        /* Test only perimeter as internal tested previous iteration */
        if (i == startX || i == endX || j == startY || j == endY)
          /* Good enough? */
          if (sensiblePlace(i, j) && noDroid(i, j))
          {
            /* Set exit conditions and get out NOW */
            *x = i;
            *y = j;
            return (true);
          }
    /* Expand the box out in all directions - off map handled by tileAcceptable */
    startX--;
    startY--;
    endX++;
    endY++;
    passes++;
  }
  /* If we got this far, then we failed - passed in values will be unchanged */
  return (false);
}

// pickHalfATile just like improved pickATile but with Double Density Droid Placement
PICKTILE pickHalfATile(uint32_t* x, uint32_t* y, uint8_t numIterations)
{
  int32_t endX, endY;

  /*
    Why was this written - I wrote pickATileGen to take a function
    pointer for what qualified as a valid tile - could use that.
    I'm not going to change it in case I'm missing the point */
  if (pickATileGen(x, y, numIterations, zonedPAT))
    return FREE_TILE;

  /* Exit if they're fine! */
  if (sensiblePlace(*x, *y) && oneDroid(*x, *y))
    return (FREE_TILE);

  /* Initial box dimensions and set iteration count to zero */
  int32_t startX = endX = *x;
  int32_t startY = endY = *y;
  uint32_t passes = 0;

  /* Keep going until we get a tile or we exceed distance */
  while (passes < numIterations)
  {
    /* Process whole box */
    for (int32_t i = startX; i <= endX; i++)
      for (int32_t j = startY; j <= endY; j++)
        /* Test only perimeter as internal tested previous iteration */
        if (i == startX || i == endX || j == startY || j == endY)
          /* Good enough? */
          if (sensiblePlace(i, j) && oneDroid(i, j))
          {
            /* Set exit conditions and get out NOW */
            *x = i;
            *y = j;
            return HALF_FREE_TILE;
          }
    /* Expand the box out in all directions - off map handled by tileAcceptable */
    startX--;
    startY--;
    endX++;
    endY++;
    passes++;
  }
  /* If we got this far, then we failed - passed in values will be unchanged */
  return NO_FREE_TILE;
}

// ////////////////////////////////////////////////////////////////////////////
// returns an x/y tile coord to place a droid
/* works round the location in a clockwise direction  Returns FALSE if a valid
location isn't found*/
/*BOOL pickATile(UDWORD *pX0,UDWORD *pY0, uint8_t numIterations)
{
  BOOL		found = FALSE;
  UDWORD		startX, startY, incX, incY;
  SDWORD		x=0, y=0;

  startX = *pX0;
  startY = *pY0;


  for (incX = 1, incY = 1; incX < numIterations; incX++, incY++)
  {
    if (!found)
    {
      y = startY - incY;
      for(x = startX - incX; x < (SDWORD)(startX + incX); x++)
      {
        if (sensiblePlace(x,y) && noDroid(x,y) )
        {
          found = TRUE;
          break;
        }
      }
    }
    if (!found)
    {
      x = startX + incX;
      for(y = startY - incY; y < (SDWORD)(startY + incY); y++)
      {
        if (sensiblePlace(x,y) && noDroid(x,y) )
        {
          found = TRUE;
          break;
        }
      }
    }
    if (!found)
    {
      y = startY + incY;
      for(x = startX + incX; x > (SDWORD)(startX - incX); x--)
      {
        if (sensiblePlace(x,y) && noDroid(x,y) )
        {
          found = TRUE;
          break;
        }
      }
    }
    if (!found)
    {
      x = startX - incX;
      for(y = startY + incY; y > (SDWORD)(startY - incY); y--)
      {
        if (sensiblePlace(x,y) && noDroid(x,y) )
        {
          found = TRUE;
          break;
        }
      }
    }
    if (found)
    {
      break;
    }
  }
  if (!found)
  {
    *pX0 = startX;
    *pY0 = startY;
    return FALSE;
  }
  else
  {
    *pX0 = x;
    *pY0 = y;
    return TRUE;
  }
}
*/

/* Looks through the players list of droids to see if any of them are
building the specified structure - returns TRUE if finds one*/
bool checkDroidsBuilding(STRUCTURE* psStructure)
{
  STRUCTURE* psStruct = nullptr;

  for (DROID* psDroid : apsDroidLists[psStructure->player])
  {
    //check DORDER_BUILD, HELP_BUILD is handled the same
    orderStateObj(psDroid, DORDER_BUILD, (BASE_OBJECT**)&psStruct);
    if (psStruct == psStructure)
      return true;
  }
  return false;
}

/* Looks through the players list of droids to see if any of them are
demolishing the specified structure - returns TRUE if finds one*/
bool checkDroidsDemolishing(STRUCTURE* psStructure)
{
  STRUCTURE* psStruct = nullptr;

  for (DROID* psDroid : apsDroidLists[psStructure->player])
  {
    //check DORDER_DEMOLISH
    orderStateObj(psDroid, DORDER_DEMOLISH, (BASE_OBJECT**)&psStruct);
    if (psStruct == psStructure)
      return true;
  }
  return false;
}

/* checks the structure for type and capacity and **NOT orders the droid*** to build
a module if it can - returns TRUE if order is set */
bool buildModule(DROID* psDroid, STRUCTURE* psStruct, bool bCheckPower)
{
  uint32_t i = 0;

  //	  //		"buildModule: Invalid droid pointer"));
  
  UNUSEDPARAMETER(psDroid);
  UNUSEDPARAMETER(bCheckPower);

  bool order = false;
  switch (psStruct->pStructureType->type)
  {
    case REF_POWER_GEN:
      //check room for one more!
      if (((POWER_GEN*)psStruct->pFunctionality)->capacity < NUM_POWER_MODULES)
      {
        /*for (i = 0; (i < numStructureStats) && (asStructureStats[i].type !=
          REF_POWER_MODULE);i++)
        {
          //keep looking for the Power Module stat...
        }*/
        i = powerModuleStat;

        order = true;
      }
      break;
    case REF_FACTORY:
    case REF_VTOL_FACTORY:
      //check room for one more!
      if (((FACTORY*)psStruct->pFunctionality)->capacity < NUM_FACTORY_MODULES)
      {
        /*for (i = 0; (i < numStructureStats) && (asStructureStats[i].type !=
          REF_FACTORY_MODULE);i++)
        {
          //keep looking for the Factory Module stat...
        }*/
        i = factoryModuleStat;

        order = true;
      }
      break;
    case REF_RESEARCH:
      //check room for one more!
      if (((RESEARCH_FACILITY*)psStruct->pFunctionality)->capacity < NUM_RESEARCH_MODULES)
      {
        /*for (i = 0; (i < numStructureStats) && (asStructureStats[i].type !=
          REF_RESEARCH_MODULE);i++)
        {
          //keep looking for the Research Module stat...
        }*/
        i = researchModuleStat;

        order = true;
      }
      break;
    default:
      //no other structures can have modules attached
      break;
  }

  if (order)
    //check availability of Module
    if (!((i < numStructureStats) && (apStructTypeLists[psDroid->player][i] == AVAILABLE)))
      order = false;

  //Power is obtained gradually now, so allow order
  /*if(bCheckPower)
{
/* check enough power to build
if (!checkPower(selectedPlayer, asStructureStats[i].powerToBuild, TRUE))
{
  order = FALSE;
}
}*/

  return order;
}

/*Deals with building a module - checking if any droid is currently doing this
 - if so, helping to build the current one*/
void setUpBuildModule(DROID* psDroid)
{
  uint32_t tileX = psDroid->orderX >> TILE_SHIFT;
  uint32_t tileY = psDroid->orderY >> TILE_SHIFT;

  //check not another Truck started
  STRUCTURE* psStruct = getTileStructure(tileX, tileY);
  if (psStruct)
  {
    if (checkDroidsBuilding(psStruct))
    {
      //set up the help build scenario
      psDroid->order = DORDER_HELPBUILD;
      psDroid->psTarget = (BASE_OBJECT*)psStruct;
      if (droidStartBuild(psDroid))
      {
        psDroid->action = DACTION_BUILD;
        intBuildStarted(psDroid);
      }
      else
        psDroid->action = DACTION_NONE;
    }
    else
    {
      if (buildModule(psDroid, psStruct, false))
      {
        //no other droids building so just start it off
        if (droidStartBuild(psDroid))
        {
          psDroid->action = DACTION_BUILD;
          intBuildStarted(psDroid);
        }
        else
          psDroid->action = DACTION_NONE;
      }
      else
        psDroid->action = DACTION_NONE;
    }
  }
  else
  //we've got a problem if it didn't find a structure
    psDroid->action = DACTION_NONE;
}

// not written yet - needs merging with code in Dr Jones' Design.c
void BuildNameFromDroid(DROID* psDroid, char* ConstructedName)
{
  UNUSEDPARAMETER(psDroid);
  UNUSEDPARAMETER(ConstructedName);
}

// We just need 1 buffer for the current displayed droid (or template) name
#define MAXCONNAME WIDG_MAXSTR	//(32)
static char ConstructedName[MAXCONNAME + 1] = "Body Mk XXIV";	// dummy name

char* getDroidName(DROID* psDroid)
{
  DROID_TEMPLATE sTemplate;

  templateSetParts(psDroid, &sTemplate);

  return getTemplateName(&sTemplate);
}

/*return the name to display for the interface - we don't know if this is
a string ID or something the user types in*/
char* getTemplateName(DROID_TEMPLATE* psTemplate)
{
  //STRING *pNameID=psTemplate->pName;
  char* pNameID = psTemplate->aName;
  uint32_t id;
  char* pName = nullptr;
  static char Unknown[] = "Name Unknown";

  /*see if the name has a resource associated with it by trying to get
  the ID for the string*/
  if (strresGetIDNum(psStringRes, pNameID, &id))
  {
    //get the string from the id
    pName = strresGetString(psStringRes, id);
    if (pName)
      return pName;
  }
  //if haven't found a resource, return the name passed in
  if (!pName)
    return pNameID;

  return nullptr;
}

/* Just returns true if the droid's present body points aren't as high as the original*/
bool droidIsDamaged(DROID* psDroid)
{
  if (psDroid->body < psDroid->originalBody)
    return (true);
  return (false);
}

bool getDroidResourceName(char* pName)
{
  uint32_t id;

  //see if the name has a resource associated with it by trying to get the ID for the string
  if (!strresGetIDNum(psStringRes, pName, &id))
  {
    Fatal("Unable to find string resource for {}", pName);
    return false;
  }
  //get the string from the id
  strcpy(pName, strresGetString(psStringRes, id));

  return true;
}

/*checks to see if an electronic warfare weapon is attached to the droid*/
bool electronicDroid(DROID* psDroid)
{
  //if (psDroid->numWeaps && asWeaponStats[psDroid->asWeaps[0].nStat].
  if (psDroid->asWeaps[0].nStat > 0 && asWeaponStats[psDroid->asWeaps[0].nStat].weaponSubClass == WSC_ELECTRONIC)
    return true;

  if (psDroid->droidType == DROID_COMMAND && psDroid->psGroup)
    // if a commander has EW units attached it is electronic
    for (DROID* psCurr = psDroid->psGroup->psList; psCurr; psCurr = psCurr->psGrpNext)
      if (electronicDroid(psCurr))
        return true;

  return false;
}

/*checks to see if the droid is currently being repaired by another*/
bool droidUnderRepair(DROID* psDroid)
{
  //droid must be damaged
  if (droidIsDamaged(psDroid))
    //look thru the list of players droids to see if any are repairing this droid
    for (DROID* psCurr : apsDroidLists[psDroid->player])
      //if (psCurr->droidType == DROID_REPAIR && psCurr->action ==
      if ((psCurr->droidType == DROID_REPAIR || psCurr->droidType == DROID_CYBORG_REPAIR) && psCurr->action == DACTION_DROIDREPAIR && psCurr->
        psTarget == (BASE_OBJECT*)psDroid)
        return true;
  return false;
}

//count how many Command Droids exist in the world at any one moment
uint8_t checkCommandExist(uint8_t player)
{
  uint8_t quantity = 0;

  for (DROID* psDroid : apsDroidLists[player])
    if (psDroid->droidType == DROID_COMMAND)
      quantity++;
  return quantity;
}

//access functions for vtols
bool vtolDroid(const DROID* psDroid)
{
  return ((asPropulsionStats[psDroid->asBits[COMP_PROPULSION].nStat].propulsionType == LIFT) &&(psDroid->droidType != DROID_TRANSPORTER));
}

/*returns TRUE if a VTOL Weapon Droid which has completed all runs*/
bool vtolEmpty(DROID* psDroid)
{
  if (!vtolDroid(psDroid))
    return false;
  if (psDroid->droidType != DROID_WEAPON)
    return false;

  if (psDroid->sMove.iAttackRuns >= getNumAttackRuns(psDroid))
    return true;
  return false;
}

// true if a vtol is waiting to be rearmed by a particular rearm pad
bool vtolReadyToRearm(DROID* psDroid, STRUCTURE* psStruct)
{
  STRUCTURE* psRearmPad;

  if (!vtolDroid(psDroid) || psDroid->action != DACTION_WAITFORREARM)
    return false;

  // If a unit has been ordered to rearm make sure it goes to the correct base
  if (orderStateObj(psDroid, DORDER_REARM, (BASE_OBJECT**)&psRearmPad))
    if ((psRearmPad != psStruct) && !vtolOnRearmPad(psRearmPad, psDroid))
      // target rearm pad is clear - let it go there
      return false;

  if (vtolHappy(psDroid) && vtolOnRearmPad(psStruct, psDroid))
    // there is a vtol on the pad and this vtol is already rearmed
    // don't bother shifting the other vtol off
    return false;

  if ((psDroid->psActionTarget != nullptr) && (psDroid->psActionTarget->cluster != psStruct->cluster))
    // vtol is rearming at a different base
    return false;

  return true;
}

// true if a vtol droid currently returning to be rearmed
bool vtolRearming(DROID* psDroid)
{
  if (!vtolDroid(psDroid))
    return false;
  if (psDroid->droidType != DROID_WEAPON)
    return false;

  if (psDroid->action == DACTION_MOVETOREARM || psDroid->action == DACTION_WAITFORREARM || psDroid->action == DACTION_MOVETOREARMPOINT || psDroid->
    action == DACTION_WAITDURINGREARM)
    return true;

  return false;
}

// true if a droid is currently attacking
bool droidAttacking(DROID* psDroid)
{
  //what about cyborgs?
  //if (psDroid->droidType != DROID_WEAPON)
  if (!(psDroid->droidType == DROID_WEAPON || psDroid->droidType == DROID_CYBORG || psDroid->droidType == DROID_CYBORG_SUPER))
    return false;

  if (psDroid->action == DACTION_ATTACK || psDroid->action == DACTION_MOVETOATTACK || psDroid->action == DACTION_ROTATETOATTACK || psDroid->action ==
    DACTION_VTOLATTACK || psDroid->action == DACTION_MOVEFIRE)
    return true;

  return false;
}

// see if there are any other vtols attacking the same target
// but still rearming
bool allVtolsRearmed(DROID* psDroid)
{
  // ignore all non vtols
  if (!vtolDroid(psDroid))
    return true;

  bool stillRearming = false;
  for (DROID* psCurr : apsDroidLists[psDroid->player])
    if (vtolRearming(psCurr) && psCurr->order == psDroid->order && psCurr->psTarget == psDroid->psTarget)
    {
      stillRearming = true;
      break;
    }

  return !stillRearming;
}

/*returns a count of the base number of attack runs for the weapon attached to the droid*/
uint16_t getNumAttackRuns(DROID* psDroid)
{
  uint16_t numAttackRuns;

  ASSERT_TEXT(vtolDroid(psDroid), "numAttackRuns:not a VTOL Droid");

  /*if weapon attached to the droid is a salvo weapon, then number of shots that
  can be fired = vtolAttackRuns*numRounds */
  if (asWeaponStats[psDroid->asWeaps[0].nStat].reloadTime)
    numAttackRuns = static_cast<uint16_t>(asWeaponStats[psDroid->asWeaps[0].nStat].numRounds * asWeaponStats[psDroid->asWeaps[0].nStat].vtolAttackRuns);
  else
    numAttackRuns = asWeaponStats[psDroid->asWeaps[0].nStat].vtolAttackRuns;

  return numAttackRuns;
}

/*Checks a vtol for being fully armed and fully repaired to see if ready to
leave reArm pad */
bool vtolHappy(DROID* psDroid)
{
  ASSERT_TEXT(vtolDroid(psDroid), "vtolHappy: not a VTOL droid");
  ASSERT_TEXT(psDroid->droidType == DROID_WEAPON, "vtolHappy: not a weapon droid");

  //check full complement of ammo
  if (psDroid->sMove.iAttackRuns == 0)
    //check fully repaired
    if (psDroid->body == psDroid->originalBody)
      return true;
  return false;
}

/*checks if the droid is a VTOL droid and updates the attack runs as required*/
void updateVtolAttackRun(DROID* psDroid)
{
  if (vtolDroid(psDroid))
  {
    psDroid->sMove.iAttackRuns++;
    //quick check doesn't go over limit
    ASSERT_TEXT(psDroid->sMove.iAttackRuns < UINT16_MAX, "updateVtolAttackRun: too many attack runs");
  }
}

/*this mends the VTOL when it has been returned to home base whilst on an
offworld mission*/
void mendVtol(DROID* psDroid)
{
  ASSERT_TEXT(vtolEmpty(psDroid), "mendVtol: droid is not an empty weapon VTOL!");

  /* set rearm value to no runs made */
  psDroid->sMove.iAttackRuns = 0;
  //reset ammo and lastTimeFired
  psDroid->asWeaps[0].ammo = asWeaponStats[psDroid->asWeaps[0].nStat].numRounds;
  psDroid->asWeaps[0].lastFired = 0;
  /* set droid points to max */
  psDroid->body = psDroid->originalBody;
}

//assign rearmPad to the VTOL
void assignVTOLPad(DROID* psNewDroid, STRUCTURE* psReArmPad)
{
  ASSERT_TEXT(vtolDroid(psNewDroid), "assignVTOLPad: not a vtol droid");
  ASSERT_TEXT(psReArmPad->type == OBJ_STRUCTURE && psReArmPad->pStructureType->type == REF_REARM_PAD, "assignVTOLPad: not a ReArm Pad");

  psNewDroid->psBaseStruct = psReArmPad;
}

//don't use this function any more - the droid checks each frame for this to have died
//look through all droids to see if any are associated with the ReArming Pad
/*void releaseVTOLPad(STRUCTURE *psReArmPad)
{
    DROID       *psDroid;

    ASSERT_TEXT(psReArmPad->pStructureType->type == REF_REARM_PAD,
        "releaseVTOLPad: not a ReArm Pad"));

    //go thru the structure's player's list of droids looking for VTOLs
    for (psDroid = apsDroidLists[psReArmPad->player]; psDroid != NULL; psDroid = psDroid->psNext)
    {
        if (vtolDroid(psDroid))
        {
            //check this droid was assigned to the rearming pad
            if (psDroid->psBaseStruct == psReArmPad)
            {
                //need to find a new rearming pad - get the nearest to this one
                psDroid->psBaseStruct = NULL;
                psDroid->psBaseStruct = findNearestReArmPad(psDroid, psReArmPad, FALSE);
            }
        }
    }
}*/

/*compares the droid sensor type with the droid weapon type to see if the
FIRE_SUPPORT order can be assigned*/
bool droidSensorDroidWeapon(BASE_OBJECT* psObj, DROID* psDroid)
{
  SENSOR_STATS* psStats = nullptr;

  //first check if the object is a droid or a structure
  if ((psObj->type != OBJ_DROID) && (psObj->type != OBJ_STRUCTURE))
    return false;
  //check same player
  if (psObj->player != psDroid->player)
    return false;
  //check obj is a sensor droid/structure
  switch (psObj->type)
  {
    case OBJ_DROID:
      if (((DROID*)psObj)->droidType != DROID_SENSOR && ((DROID*)psObj)->droidType != DROID_COMMAND)
        return false;
      psStats = &asSensorStats[((DROID*)psObj)->asBits[COMP_SENSOR].nStat];
      break;
    case OBJ_STRUCTURE:
      psStats = ((STRUCTURE*)psObj)->pStructureType->pSensor;
      if ((psStats == nullptr) || (psStats->location != LOC_TURRET))
        return false;
      break;
  }

  //check droid is a weapon droid - or Cyborg!!
  //if (psDroid->droidType != DROID_WEAPON)
  if (!(psDroid->droidType == DROID_WEAPON || psDroid->droidType == DROID_CYBORG || psDroid->droidType == DROID_CYBORG_SUPER))
    return false;

  //finally check the right droid/sensor combination
  // check vtol droid with commander
  if ((vtolDroid(psDroid) || !proj_Direct(&asWeaponStats[psDroid->asWeaps[0].nStat])) && ((DROID*)psObj)->droidType == DROID_COMMAND)
    return true;

  //check vtol droid with vtol sensor
  //if (vtolDroid(psDroid) && psDroid->numWeaps > 0)
  if (vtolDroid(psDroid) && psDroid->asWeaps[0].nStat > 0)
  {
    if (psStats->type == VTOL_INTERCEPT_SENSOR || psStats->type == VTOL_CB_SENSOR || psStats->type == SUPER_SENSOR)
      return true;
    return false;
  }

  //check indirect weapon droid with standard/cb sensor
  /*Super Sensor works as any type*/
  if (!proj_Direct(&asWeaponStats[psDroid->asWeaps[0].nStat]))
  {
    if (psStats->type == STANDARD_SENSOR || psStats->type == INDIRECT_CB_SENSOR || psStats->type == SUPER_SENSOR)
      return true;
    return false;
  }
  return false;
}

// return whether a droid has a CB sensor on it
bool cbSensorDroid(DROID* psDroid)
{
  if (psDroid->droidType != DROID_SENSOR)
    return false;

  /*Super Sensor works as any type*/
  if (asSensorStats[psDroid->asBits[COMP_SENSOR].nStat].type == VTOL_CB_SENSOR || asSensorStats[psDroid->asBits[COMP_SENSOR].nStat].type ==
    INDIRECT_CB_SENSOR || asSensorStats[psDroid->asBits[COMP_SENSOR].nStat].type == SUPER_SENSOR)
    return true;

  return false;
}

//testing the new electronic warfare for multiPlayer - AB don't want to release with this in the game!!!!!!
//#define TEST_EW 1

// ////////////////////////////////////////////////////////////////////////////
// give a droid from one player to another - used in Electronic Warfare and multiplayer
//returns the droid created - for single player
DROID* giftSingleDroid(DROID* psD, uint32_t to)
{
  DROID_TEMPLATE sTemplate;
  uint16_t x, y, numKills, direction;
  DROID* psNewDroid;
  uint32_t body, armourK, armourH;

  //leave any group it belongs to  - this gets called in droidRemove()
  /*if(psD->psGroup)
  {
    grpLeave( psD->psGroup, psD);
    psD->psGroup = NULL;
  }*/
  // remove the droid from the cluster systerm - this gets called in droidRemove()
  //clustRemoveObject((BASE_OBJECT *)psD);

  if (psD->player == to)
    return psD;

#ifdef TEST_EW
  bMultiPlayer = true;
#endif

  if (bMultiPlayer)
  {
    //reset order
    orderDroid(psD, DORDER_STOP);

    if (droidRemove(psD, apsDroidLists)) 		// remove droid from one list
    {
      if (!isHumanPlayer(psD->player))
        droidSetName(psD, "Enemy Unit");

      //if successfully removed the droid from the players list add it to new player's list
      psD->selected = false;
      psD->player = static_cast<uint8_t>(to);					// move droid

      addDroid(psD, apsDroidLists);	// add to other list.

      //the new player may have different default sensor/ecm/repair components
      if ((&asSensorStats[psD->asBits[COMP_SENSOR].nStat])->location == LOC_DEFAULT)
        if (psD->asBits[COMP_SENSOR].nStat != aDefaultSensor[psD->player])
          psD->asBits[COMP_SENSOR].nStat = static_cast<uint8_t>(aDefaultSensor[psD->player]);
      if ((&asECMStats[psD->asBits[COMP_ECM].nStat])->location == LOC_DEFAULT)
        if (psD->asBits[COMP_ECM].nStat != aDefaultECM[psD->player])
          psD->asBits[COMP_ECM].nStat = static_cast<uint8_t>(aDefaultECM[psD->player]);
      if ((&asRepairStats[psD->asBits[COMP_REPAIRUNIT].nStat])->location == LOC_DEFAULT)
        if (psD->asBits[COMP_REPAIRUNIT].nStat != aDefaultRepair[psD->player])
          psD->asBits[COMP_REPAIRUNIT].nStat = static_cast<uint8_t>(aDefaultRepair[psD->player]);
    }
    //add back into cluster system
    clustNewDroid(psD);

    //add back into the grid system
    gridAddObject((BASE_OBJECT*)psD);

    //check through the 'to' players list of droids to see if any are targetting it
    for (DROID* psCurr : apsDroidLists[to])
    {
      if (psCurr->psTarget == (BASE_OBJECT*)psD || psCurr->psActionTarget == (BASE_OBJECT*)psD)
        orderDroid(psCurr, DORDER_STOP);
      //check through order list
      for (uint16_t i = 0; i < psCurr->listSize; i++)
        if (psCurr->asOrderList[i].psOrderTarget == (BASE_OBJECT*)psD)
        {
          // move the rest of the list down
          memmove(&psCurr->asOrderList[i], &psCurr->asOrderList[i] + 1, (psCurr->listSize - i) * sizeof(ORDER_LIST));
          //adjust list size
          psCurr->listSize -= 1;
          //initialise the empty last slot
          memset(psCurr->asOrderList + psCurr->listSize, 0, sizeof(ORDER_LIST));
        }
    }
    //check through the 'to' players list of structures to see if any are targetting it
    for (STRUCTURE* psStruct : apsStructLists[to])
      if (psStruct->psTarget == (BASE_OBJECT*)psD)
        psStruct->psTarget = nullptr;

    // skirmish callback!
    psScrCBDroidTaken = psD;
    eventFireCallbackTrigger(static_cast<TRIGGER_TYPE>(CALL_UNITTAKEOVER));
    psScrCBDroidTaken = nullptr;

#ifdef TEST_EW
    bMultiPlayer = false;
#endif
    return nullptr;
  }
  //got to destroy the droid and build another since there are too many complications re order/action!

  //create a template based on the droid
  templateSetParts(psD, &sTemplate);
  //copy the name across
  strcpy(sTemplate.aName, psD->aName);
  x = psD->x;
  y = psD->y;
  body = psD->body;
  armourK = psD->armour[WC_KINETIC];
  armourH = psD->armour[WC_HEAT];
  numKills = psD->numKills;
  direction = psD->direction;
  //only play the sound if unit being taken over is selectedPlayer's but not going to the selectedPlayer
  //if ((psD->player == selectedPlayer) &&
  //	(psD->player != to)) 
  if ((psD->player == selectedPlayer) &&(to != selectedPlayer))
  {
    scoreUpdateVar(WD_UNITS_LOST);
    audio_QueueTrackPos(ID_SOUND_NEXUS_UNIT_ABSORBED, x, y, psD->z);
  }
  //make the old droid vanish
  vanishDroid(psD);
  //create a new droid
  psNewDroid = buildDroid(&sTemplate, x, y, to, false);
  if (psNewDroid)
  {
    addDroid(psNewDroid, apsDroidLists);
    psNewDroid->body = body;
    psNewDroid->armour[WC_KINETIC] = armourK;
    psNewDroid->armour[WC_HEAT] = armourH;
    psNewDroid->numKills = numKills;
    psNewDroid->direction = direction;
    if (!(psNewDroid->droidType == DROID_PERSON ||
      //psNewDroid->droidType == DROID_CYBORG ||
      cyborgDroid(psNewDroid) || psNewDroid->droidType == DROID_TRANSPORTER))
      updateDroidOrientation(psNewDroid);
  }
  else
    Fatal("giftSingleUnit: unable to build a unit");
  return psNewDroid;
}

/*calculates the electronic resistance of a droid based on its experience level*/
int16_t droidResistance(DROID* psDroid)
{
  int16_t resistance = static_cast<int16_t>(psDroid->numKills * DROID_RESISTANCE_FACTOR);

  //ensure base minimum in MP before the upgrade effect
  if (bMultiPlayer)
    //ensure resistance is a base minimum
    if (resistance < DROID_RESISTANCE_FACTOR)
      resistance = DROID_RESISTANCE_FACTOR;

  //structure resistance upgrades are passed on to droids
  resistance = static_cast<int16_t>(resistance + resistance * (asStructureUpgrade[psDroid->player].resistance / 100));

  //ensure resistance is a base minimum
  if (resistance < DROID_RESISTANCE_FACTOR)
    resistance = DROID_RESISTANCE_FACTOR;

  return resistance;
}

/*this is called to check the weapon is 'allowed'. Check if VTOL, the weapon is
direct fire. Also check numVTOLattackRuns for the weapon is not zero - return
TRUE if valid weapon*/
bool checkValidWeaponForProp(DROID_TEMPLATE* psTemplate)
{
  bool bValid = true;
  //check propulsion stat for vtol
  PROPULSION_STATS* psPropStats = &asPropulsionStats[psTemplate->asParts[COMP_PROPULSION]];
    if (asPropulsionTypes[psPropStats->propulsionType].travel == AIR)
  {
    //check weapon stat for indirect
    //if (!(asWeaponStats + sCurrDesign.asWeaps[0])->direct)
    if (!proj_Direct(&asWeaponStats[psTemplate->asWeaps[0]]) || !asWeaponStats[psTemplate->asWeaps[0]].vtolAttackRuns)
      bValid = false;
  }
  else
  {
    if (asWeaponStats[psTemplate->asWeaps[0]].vtolAttackRuns)
      bValid = false;
  }

  //also checks that there is only a weapon attached and no other system component
  if (psTemplate->numWeaps == 0)
    bValid = false;
  if ((psTemplate->asParts[COMP_BRAIN] != 0) && (psTemplate->asParts[COMP_WEAPON] != 0))
    bValid = false;

  return bValid;
}

/*called when a Template is deleted in the Design screen*/
void deleteTemplateFromProduction(DROID_TEMPLATE* psTemplate, uint8_t player)
{
  //see if any factory is currently using the template
  for (uint32_t i = 0; i < 2; i++)
  {
    ObjectList<STRUCTURE>* psList = nullptr;
    switch (i)
    {
      case 0:
        psList = &apsStructLists[player];
        break;
      case 1:
        psList = &mission.apsStructLists[player];
        break;
    }
    for (STRUCTURE* psStruct : *psList)
      if (StructIsFactory(psStruct))
      {
        auto psFactory = (FACTORY*)psStruct->pFunctionality;

        //if template belongs to the production player - check thru the production list (if struct is busy)
        if (player == productionPlayer && psFactory->psSubject)
        {
          for (uint32_t inc = 0; inc < MAX_PROD_RUN; inc++)
            if (asProductionRun[psFactory->psAssemblyPoint->factoryType][psFactory->psAssemblyPoint->factoryInc][inc].psTemplate == psTemplate)
            {
              //if this is the template currently being worked on
              if (psTemplate == (DROID_TEMPLATE*)psFactory->psSubject)
              {
                //set the quantity to 1 and then use factoryProdAdjust to subtract it
                asProductionRun[psFactory->psAssemblyPoint->factoryType][psFactory->psAssemblyPoint->factoryInc][inc].quantity = 1;
                factoryProdAdjust(psStruct, psTemplate, false);
                //init the factory production
                psFactory->psSubject = nullptr;
                //check to see if anything left to produce
                DROID_TEMPLATE* psNextTemplate = factoryProdUpdate(psStruct, nullptr);
                //power is returned by factoryProdAdjust()
                if (psNextTemplate)
                  structSetManufacture(psStruct, psNextTemplate, psFactory->quantity);
                else
                  //nothing more to manufacture - reset the Subject and Tab on HCI Form
                  intManufactureFinished(psStruct);
                //power is returned by factoryProdAdjust()
              }
              else
              {
                //just need to initialise this production run
                asProductionRun[psFactory->psAssemblyPoint->factoryType][psFactory->psAssemblyPoint->factoryInc][inc].psTemplate = nullptr;
                asProductionRun[psFactory->psAssemblyPoint->factoryType][psFactory->psAssemblyPoint->factoryInc][inc].quantity = 0;
                asProductionRun[psFactory->psAssemblyPoint->factoryType][psFactory->psAssemblyPoint->factoryInc][inc].built = 0;
              }
            }
        }
        else
        {
          //not the production player, so check not being built in the factory for the template player
          if (psFactory->psSubject == (BASE_STATS*)psTemplate)
          {
            //clear the factories subject and quantity
            psFactory->psSubject = nullptr;
            psFactory->quantity = 0;
            //return any accrued power
            if (psFactory->powerAccrued)
              addPower(psStruct->player, psFactory->powerAccrued);
            //tell the interface
            intManufactureFinished(psStruct);
          }
        }
      }
  }
}

// Select a droid and do any necessary housekeeping.
//
void SelectDroid(DROID* psDroid)
{
  psDroid->selected = true;
  intRefreshScreen();
}

// De-select a droid and do any necessary housekeeping.
//
void DeSelectDroid(DROID* psDroid)
{
  psDroid->selected = false;
  intRefreshScreen();
}

/*calculate the power cost to repair a droid*/
uint16_t powerReqForDroidRepair(DROID* psDroid)
{
  //powerPercent;

  uint16_t powerReq = static_cast<uint16_t>(repairPowerPoint(psDroid) * (psDroid->originalBody - psDroid->body));

  //powerPercent = (UWORD)(100 - PERCENT(psDroid->body, psDroid->originalBody));
  //by including POWER_FACTOR don't have to worry about rounding errors
  //powerReq = (UWORD)((POWER_FACTOR * powerPercent * calcDroidPower(psDroid) * 
  //    REPAIR_POWER_FACTOR) / 100);

  return powerReq;
}

/*power cost for One repair point*/
uint16_t repairPowerPoint(DROID* psDroid)
{
  return static_cast<uint16_t>(((POWER_FACTOR * calcDroidPower(psDroid)) / psDroid->originalBody) * REPAIR_POWER_FACTOR);
}

bool droidAudioTrackStopped(AUDIO_SAMPLE* psSample)
{
  if (psSample->psObj != nullptr)
  {
    DROID* psDroid = static_cast<DROID*>(psSample->psObj);

    if (psDroid->type == OBJ_DROID && !psDroid->died)
    {
            psDroid->iAudioID = NO_SOUND;
    }
  }

  return true;
}

/*returns TRUE if droid type is one of the Cyborg types*/
bool cyborgDroid(DROID* psDroid)
{
  if (psDroid->droidType == DROID_CYBORG || psDroid->droidType == DROID_CYBORG_CONSTRUCT || psDroid->droidType == DROID_CYBORG_REPAIR || psDroid->
    droidType == DROID_CYBORG_SUPER)
    return true;

  return false;
}
