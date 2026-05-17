#include "pch.h"
#include "ScriptCB.h"
#include "group.h"
#include "HCI.h"
#include "Objects.h"
#include "Projectile.h"
#include "research.h"
#include "Script.h"
#include "ScriptTabs.h"
#include "transporter.h"

// unit taken over..
DROID* psScrCBDroidTaken;

// The pointer to the droid that was just built for a CALL_NEWDROID
DROID* psScrCBNewDroid;
STRUCTURE* psScrCBNewDroidFact;	// id of factory that built it.

// the attacker and target for a CALL_ATTACKED
BASE_OBJECT* psScrCBAttacker,* psScrCBTarget;

// alliance details
uint32_t CBallFrom, CBallTo;

bool scrCBDroidTaken(void)
{
  DROID** ppsDroid;
  bool triggered = false;

  if (!stackPopParams(1, VAL_REF | ST_DROID, &ppsDroid))
    return false;

  if (psScrCBDroidTaken == nullptr)
  {
    triggered = false;
    *ppsDroid = nullptr;
  }
  else
  {
    triggered = true;
    *ppsDroid = psScrCBDroidTaken;
  }

  psScrCBDroidTaken = nullptr;

  if (!stackPushResult(VAL_BOOL, triggered))
    return false;

  return true;
}

// Deal with a CALL_NEWDROID
bool scrCBNewDroid(void)
{
  int32_t player;
  DROID** ppsDroid;
  STRUCTURE** ppsStructure;
  bool triggered = false;

  if (!stackPopParams(3, VAL_INT, &player, VAL_REF | ST_DROID, &ppsDroid, VAL_REF | ST_STRUCTURE, &ppsStructure))
    return false;

  if (psScrCBNewDroid == nullptr)
  {
    // eh? got called without setting the new droid
    Fatal("scrCBNewUnit: no unit has been set");
    triggered = false;
    *ppsDroid = nullptr;
    *ppsStructure = nullptr;
  }
  else if (psScrCBNewDroid->player == static_cast<uint32_t>(player))
  {
    triggered = true;
    *ppsDroid = psScrCBNewDroid;
    *ppsStructure = psScrCBNewDroidFact;
  }

  if (!stackPushResult(VAL_BOOL, triggered))
    return false;

  return true;
}

// Deal with a CALL_STRUCT_ATTACKED
bool scrCBStructAttacked(void)
{
  int32_t player;
  STRUCTURE** ppsTarget;
  BASE_OBJECT** ppsAttacker;//, **ppsTarget;
  bool triggered = false;

  if (!stackPopParams(3, VAL_INT, &player, VAL_REF | ST_STRUCTURE, &ppsTarget, VAL_REF | ST_BASEOBJECT, &ppsAttacker))
    return false;

  if (psLastStructHit == nullptr)
  {
    Fatal("scrCBStructAttacked: no target has been set");
    triggered = false;
    *ppsAttacker = nullptr;
    *ppsTarget = nullptr;
  }
  else if (psLastStructHit->player == static_cast<uint32_t>(player))
  {
    triggered = true;
    *ppsAttacker = g_pProjLastAttacker;
    *ppsTarget = psLastStructHit;
  }
  else
  {
    triggered = false;
    *ppsAttacker = nullptr;
    *ppsTarget = nullptr;
  }

  if (!stackPushResult(VAL_BOOL, triggered))
    return false;

  return true;
}

// Deal with a CALL_DROID_ATTACKED
bool scrCBDroidAttacked(void)
{
  int32_t player;
  DROID** ppsTarget;
  BASE_OBJECT** ppsAttacker;//, **ppsTarget;
  bool triggered = false;

  if (!stackPopParams(3, VAL_INT, &player, VAL_REF | ST_DROID, &ppsTarget, VAL_REF | ST_BASEOBJECT, &ppsAttacker))
    return false;

  if (psLastDroidHit == nullptr)
  {
    Fatal("scrCBUnitAttacked: no target has been set");
    triggered = false;
    *ppsAttacker = nullptr;
    *ppsTarget = nullptr;
  }
  else if (psLastDroidHit->player == static_cast<uint32_t>(player))
  {
    triggered = true;
    *ppsAttacker = g_pProjLastAttacker;
    *ppsTarget = psLastDroidHit;
  }
  else
  {
    triggered = false;
    *ppsAttacker = nullptr;
    *ppsTarget = nullptr;
  }

  if (!stackPushResult(VAL_BOOL, triggered))
    return false;

  return true;
}

// Deal with a CALL_ATTACKED
bool scrCBAttacked(void)
{
  int32_t player;
  BASE_OBJECT** ppsTarget;
  BASE_OBJECT** ppsAttacker;//, **ppsTarget;
  bool triggered = false;

  if (!stackPopParams(3, VAL_INT, &player, VAL_REF | ST_BASEOBJECT, &ppsTarget, VAL_REF | ST_BASEOBJECT, &ppsAttacker))
    return false;

  if (psScrCBTarget == nullptr)
  {
    Fatal("scrCBAttacked: no target has been set");
    triggered = false;
    *ppsAttacker = nullptr;
    *ppsTarget = nullptr;
  }
  else if (psScrCBTarget->player == static_cast<uint32_t>(player))
  {
    triggered = true;
    *ppsAttacker = g_pProjLastAttacker;
    *ppsTarget = psScrCBTarget;
  }
  else
  {
    triggered = false;
    *ppsAttacker = nullptr;
    *ppsTarget = nullptr;
  }

  if (!stackPushResult(VAL_BOOL, triggered))
    return false;

  return true;
}

// The button id

// deal with CALL_BUTTON_PRESSED
bool scrCBButtonPressed(void)
{
  uint32_t button;
  bool triggered = false;

  if (!stackPopParams(1, VAL_INT, &button))
    return false;

  if (button == intLastWidget)
    triggered = true;

  if (!stackPushResult(VAL_BOOL, triggered))
    return false;

  return true;
}

// the Droid that was selected for a CALL_DROID_SELECTED
DROID* psCBSelectedDroid;

// deal with CALL_DROID_SELECTED
bool scrCBDroidSelected(void)
{
  DROID** ppsDroid;

  if (!stackPopParams(1, VAL_REF | ST_DROID, &ppsDroid))
    return false;

  
  *ppsDroid = psCBSelectedDroid;

  if (!stackPushResult(VAL_BOOL, true))
    return false;

  return true;
}

// the object that was last killed for a CALL_OBJ_DESTROYED
BASE_OBJECT* psCBObjDestroyed;

// deal with a CALL_OBJ_DESTROYED
bool scrCBObjDestroyed(void)
{
  int32_t player;
  BASE_OBJECT** ppsObj;
  bool retval;

  if (!stackPopParams(2, VAL_INT, &player, VAL_REF | ST_BASEOBJECT, &ppsObj))
    return false;

  if ((psCBObjDestroyed != nullptr) && (psCBObjDestroyed->player == static_cast<uint32_t>(player)) && (psCBObjDestroyed->type != OBJ_FEATURE))
  {
    retval = true;
    *ppsObj = psCBObjDestroyed;
  }
  else
  {
    retval = false;
    *ppsObj = nullptr;
  }

  if (!stackPushResult(VAL_BOOL, retval))
    return false;

  return true;
}

// deal with a CALL_STRUCT_DESTROYED
bool scrCBStructDestroyed(void)
{
  int32_t player;
  BASE_OBJECT** ppsObj;
  bool retval;

  if (!stackPopParams(2, VAL_INT, &player, VAL_REF | ST_STRUCTURE, &ppsObj))
    return false;

  if ((psCBObjDestroyed != nullptr) && (psCBObjDestroyed->player == static_cast<uint32_t>(player)) && (psCBObjDestroyed->type == OBJ_STRUCTURE))
  {
    retval = true;
    *ppsObj = psCBObjDestroyed;
  }
  else
  {
    retval = false;
    *ppsObj = nullptr;
  }

  if (!stackPushResult(VAL_BOOL, retval))
    return false;

  return true;
}

// deal with a CALL_DROID_DESTROYED
bool scrCBDroidDestroyed(void)
{
  int32_t player;
  BASE_OBJECT** ppsObj;
  bool retval;

  if (!stackPopParams(2, VAL_INT, &player, VAL_REF | ST_DROID, &ppsObj))
    return false;

  if ((psCBObjDestroyed != nullptr) && (psCBObjDestroyed->player == static_cast<uint32_t>(player)) && (psCBObjDestroyed->type == OBJ_DROID))
  {
    retval = true;
    *ppsObj = psCBObjDestroyed;
  }
  else
  {
    retval = false;
    *ppsObj = nullptr;
  }

  if (!stackPushResult(VAL_BOOL, retval))
    return false;

  return true;
}

// deal with a CALL_FEATURE_DESTROYED
bool scrCBFeatureDestroyed(void)
{
  BASE_OBJECT** ppsObj;
  bool retval;

  if (!stackPopParams(1, VAL_REF | ST_FEATURE, &ppsObj))
    return false;

  if (psCBObjDestroyed != nullptr)
  {
    retval = true;
    *ppsObj = psCBObjDestroyed;
  }
  else
  {
    retval = false;
    *ppsObj = nullptr;
  }

  if (!stackPushResult(VAL_BOOL, retval))
    return false;

  return true;
}

// the last object to be seen for a CALL_OBJ_SEEN
BASE_OBJECT* psScrCBObjSeen;
// the object that saw psScrCBObjSeen for a CALL_OBJ_SEEN
BASE_OBJECT* psScrCBObjViewer;

// deal with all the object seen functions
bool scrCBObjectSeen(int32_t callback)
{
  BASE_OBJECT** ppsObj;
  BASE_OBJECT** ppsViewer;
  int32_t player;
  bool retval;

  if (!stackPopParams(3, VAL_INT, &player, VAL_REF | ST_BASEOBJECT, &ppsObj, VAL_REF | ST_BASEOBJECT, &ppsViewer))
    return false;

  if (psScrCBObjSeen == nullptr)
  {
    ASSERT_TEXT(false,"scrCBObjectSeen: no object set");
    return false;
  }

  *ppsObj = nullptr;
  if (((psScrCBObjViewer != nullptr) && (psScrCBObjViewer->player != player)) || !psScrCBObjSeen->visible[player])
    retval = false;
  else if ((callback == CALL_DROID_SEEN) && (psScrCBObjSeen->type != OBJ_DROID))
    retval = false;
  else if ((callback == CALL_STRUCT_SEEN) && (psScrCBObjSeen->type != OBJ_STRUCTURE))
    retval = false;
  else if ((callback == CALL_FEATURE_SEEN) && (psScrCBObjSeen->type != OBJ_FEATURE))
    retval = false;
  else
  {
    retval = true;
    *ppsObj = psScrCBObjSeen;
    *ppsViewer = psScrCBObjViewer;
  }

  if (!stackPushResult(VAL_BOOL, retval))
    return false;

  return true;
}

// deal with a CALL_OBJ_SEEN
bool scrCBObjSeen(void) { return scrCBObjectSeen(CALL_OBJ_SEEN); }

// deal with a CALL_DROID_SEEN
bool scrCBDroidSeen(void) { return scrCBObjectSeen(CALL_DROID_SEEN); }

// deal with a CALL_STRUCT_SEEN
bool scrCBStructSeen(void) { return scrCBObjectSeen(CALL_STRUCT_SEEN); }

// deal with a CALL_FEATURE_SEEN
bool scrCBFeatureSeen(void) { return scrCBObjectSeen(CALL_FEATURE_SEEN); }

bool scrCBTransporterOffMap(void)
{
  int32_t player;
  bool retval;

  if (!stackPopParams(1, VAL_INT, &player))
    return false;

  DROID* psTransporter = transporterGetScriptCurrent();

  if ((psTransporter != nullptr) && (psTransporter->player == static_cast<uint32_t>(player)))
    retval = true;
  else
    retval = false;

  if (!stackPushResult(VAL_BOOL, retval))
    return false;

  return true;
}

bool scrCBTransporterLanded(void)
{
  int32_t player;
  DROID_GROUP* psGroup;
  DROID* psNext;
  bool retval;

  if (!stackPopParams(2, ST_GROUP, &psGroup, VAL_INT, &player))
    return false;

  DROID* psTransporter = transporterGetScriptCurrent();

  if ((psTransporter == nullptr) || (psTransporter->player != static_cast<uint32_t>(player)))
    retval = false;
  else
  {
    /* if not selectedPlayer unload droids */
    if (static_cast<uint32_t>(player) != selectedPlayer)
      /* transfer droids from transporter group to current group */
      for (DROID* psDroid = psTransporter->psGroup->psList; psDroid; psDroid = psNext)
      {
        psNext = psDroid->psGrpNext;
        if (psDroid != psTransporter)
        {
          grpLeave(psTransporter->psGroup, psDroid);
          grpJoin(psGroup, psDroid);
        }
      }

    retval = true;
  }

  if (!stackPushResult(VAL_BOOL, retval))
    return false;

  return true;
}

// tell the scripts when a cluster is no longer valid
int32_t scrCBEmptyClusterID;

bool scrCBClusterEmpty(void)
{
  int32_t* pClusterID;

  if (!stackPopParams(1, VAL_REF | VAL_INT, &pClusterID))
    return false;

  *pClusterID = scrCBEmptyClusterID;

  if (!stackPushResult(VAL_BOOL, true))
    return false;

  return true;
}

// note when a vtol has finished returning to base - used to vanish
// vtols when they are attacking from off map
DROID* psScrCBVtolOffMap;

bool scrCBVtolOffMap(void)
{
  int32_t player;
  DROID** ppsVtol;

  if (!stackPopParams(2, VAL_INT, &player, VAL_REF | ST_DROID, &ppsVtol))
    return false;

  if (psScrCBVtolOffMap == nullptr)
  {
    Fatal("scrCBVtolAtBase: NULL vtol pointer");
    return false;
  }

  bool retval = false;
  if (psScrCBVtolOffMap->player == player)
  {
    retval = true;
    *ppsVtol = psScrCBVtolOffMap;
  }
  psScrCBVtolOffMap = nullptr;

  if (!stackPushResult(VAL_BOOL, retval))
    return false;

  return true;
}

/*called when selectedPlayer completes some research*/
bool scrCBResCompleted(void)
{
  RESEARCH** ppsResearch;

  if (!stackPopParams(1, VAL_REF | ST_RESEARCH, &ppsResearch))
    return false;

  if (psCBLastResearch == nullptr)
  {
    Fatal("scrCBResCompleted: no research has been set");
  }

  bool retVal = true;
  *ppsResearch = psCBLastResearch;

  if (!stackPushResult(VAL_BOOL, retVal))
    return false;

  return true;
}

/* when a humna player leaves a game*/
bool scrCBPlayerLeft(void)
{
  int32_t player;
  if (!stackPopParams(1, VAL_INT, &player))
    return false;

  if (!stackPushResult(VAL_BOOL, true))
    return false;

  return true;
}

// alliance has been offered.
bool scrCBAllianceOffer(void)
{
  int32_t* from,* to;

  if (!stackPopParams(2, VAL_REF | VAL_INT, &from, VAL_REF | VAL_INT, &to))
    return false;

  *from = CBallFrom;
  *to = CBallTo;

  if (!stackPushResult(VAL_BOOL, true))
    return false;

  return true;
}
