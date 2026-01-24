#include "pch.h"
#include "Objects.h"
#include "ScriptObj.h"
#include "LegacyAudio.h"
#include "Cluster.h"
#include "Group.h"
#include "GTime.h"
#include "Message.h"
#include "MessageDef.h"
#include "ResearchDef.h"
#include "Script.h"
#include "ScriptTabs.h"
#include "Multiplay.h"
#include "Levels.h"
#include "Research.h"
#include "ScriptVals.h"
#include "Text.h"

// Get values from a base object
BOOL scrBaseObjGet(UDWORD index)
{
  //	INTERP_VAL		sVal;
  INTERP_TYPE type = {};
  BASE_OBJECT* psObj;
  SDWORD val = 0;
  DROID* psDroid;
  STRUCTURE* psStruct;
  FEATURE* psFeature;

  if (!stackPopParams(1, ST_BASEOBJECT, &psObj))
    return FALSE;

  // Check this is a valid pointer
  if (psObj == nullptr)
  {
    Fatal("scrBaseObjGet: was passed an invalid pointer");
    return FALSE;
  }
  // Check this is a valid pointer
  if (psObj->type != OBJ_DROID && psObj->type != OBJ_STRUCTURE && psObj->type != OBJ_FEATURE)
  {
    Fatal("scrBaseObjGet: invalid object");
    return FALSE;
  }

  // set the type and return value
  switch (index)
  {
    case OBJID_POSX:
      type = VAL_INT;
      val = static_cast<SDWORD>(psObj->x);
      break;
    case OBJID_POSY:
      type = VAL_INT;
      val = static_cast<SDWORD>(psObj->y);
      break;
    case OBJID_POSZ:
      type = VAL_INT;
      val = static_cast<SDWORD>(psObj->z);
      break;
    case OBJID_ID:
      type = VAL_INT;
      val = static_cast<SDWORD>(psObj->id);
      break;
    case OBJID_PLAYER:
      type = VAL_INT;
      val = static_cast<SDWORD>(psObj->player);
      break;
    case OBJID_TYPE:
      type = VAL_INT;
      val = static_cast<SDWORD>(psObj->type);
      break;
    case OBJID_ORDER:
      if (psObj->type != OBJ_DROID)
      {
        ASSERT_TEXT(FALSE,"scrBaseObjGet: order only valid for a droid");
        return FALSE;
      }
      type = VAL_INT;
      val = ((DROID*)psObj)->order;
      if (val == DORDER_GUARD && ((DROID*)psObj)->psTarget == nullptr)
        val = DORDER_NONE;
      break;
    case OBJID_ORDERX:
      if (psObj->type != OBJ_DROID)
      {
        ASSERT_TEXT(FALSE,"scrBaseObjGet: order only valid for a droid");
      }
      type = VAL_INT;
      val = static_cast<SDWORD>(((DROID*)psObj)->orderX);
      break;
    case OBJID_ORDERY:
      if (psObj->type != OBJ_DROID)
      {
        ASSERT_TEXT(FALSE,"scrBaseObjGet: order only valid for a droid");
        return FALSE;
      }
      type = VAL_INT;
      val = static_cast<SDWORD>(((DROID*)psObj)->orderY);
      break;
    case OBJID_DROIDTYPE:
      if (psObj->type != OBJ_DROID)
      {
        ASSERT_TEXT(FALSE,"scrBaseObjGet: droidType only valid for a droid");
        return FALSE;
      }
      type = VAL_INT;
      val = static_cast<SDWORD>(((DROID*)psObj)->droidType);
      break;
    case OBJID_CLUSTERID:
      if (psObj->type == OBJ_FEATURE)
      {
        ASSERT_TEXT(FALSE,"scrBaseObjGet: clusterID not valid for features");
        return FALSE;
      }
      type = VAL_INT;
      val = clustGetClusterID(psObj);
      break;
    case OBJID_HEALTH:
      switch (psObj->type)
      {
        case OBJ_DROID:
          psDroid = (DROID*)psObj;
          type = VAL_INT;
          val = psDroid->body * 100 / psDroid->originalBody;
          break;
        case OBJ_FEATURE:
          psFeature = (FEATURE*)psObj;
          type = VAL_INT;
          if (psFeature->psStats->damageable)
            val = psFeature->body * 100 / psFeature->psStats->body;
          else
            val = 100;
          break;
        case OBJ_STRUCTURE:
          psStruct = (STRUCTURE*)psObj;
          type = VAL_INT;
        //val = psStruct->body * 100 / psStruct->baseBodyPoints;
          val = psStruct->body * 100 / structureBody(psStruct);
          break;
      }
      break;
    case OBJID_BODY:
      if (psObj->type != OBJ_DROID)
      {
        ASSERT_TEXT(FALSE,"scrBaseObjGet: body only valid for a droid");
        return FALSE;
      }
      type = static_cast<INTERP_TYPE>(ST_BODY);
      val = ((DROID*)psObj)->asBits[COMP_BODY].nStat;
      break;
    case OBJID_PROPULSION:
      if (psObj->type != OBJ_DROID)
      {
        ASSERT_TEXT(FALSE,"scrBaseObjGet: propulsion only valid for a droid");
        return FALSE;
      }
      type = static_cast<INTERP_TYPE>(ST_PROPULSION);
      val = ((DROID*)psObj)->asBits[COMP_PROPULSION].nStat;
      break;
    case OBJID_WEAPON:
      if (psObj->type != OBJ_DROID)
      {
        ASSERT_TEXT(FALSE,"scrBaseObjGet: weapon only valid for a droid");
        return FALSE;
      }
      type = static_cast<INTERP_TYPE>(ST_WEAPON);
    //if (((DROID *)psObj)->numWeaps == 0)
      if (((DROID*)psObj)->asWeaps[0].nStat == 0)
        val = 0;
      else
        val = ((DROID*)psObj)->asWeaps[0].nStat;
      break;
    case OBJID_STRUCTSTAT:
      if (psObj->type != OBJ_STRUCTURE)
      {
        ASSERT_TEXT(FALSE,"scrBaseObjGet: stat only valid for a structure");
        return FALSE;
      }
      type = static_cast<INTERP_TYPE>(ST_STRUCTURESTAT);
      val = ((STRUCTURE*)psObj)->pStructureType - asStructureStats;
      break;
    default: Fatal("scrBaseObjGet: unknown variable index");
      return FALSE;
      break;
  }

  // Return the value
  if (!stackPushResult(type, val))
    return FALSE;

  return TRUE;
}

// Set values from a base object
BOOL scrBaseObjSet(UDWORD index)
{
  index = index;

  return TRUE;
}

// convert a base object to a droid if it is the right type
BOOL scrObjToDroid(void)
{
  BASE_OBJECT* psObj;

  if (!stackPopParams(1, ST_BASEOBJECT, &psObj))
    return FALSE;

  // return NULL if not a droid
  if (psObj->type != OBJ_DROID)
    psObj = nullptr;

  if (!stackPushResult(static_cast<INTERP_TYPE>(ST_DROID), (SDWORD)psObj))
    return FALSE;

  return TRUE;
}

// convert a base object to a structure if it is the right type
BOOL scrObjToStructure(void)
{
  BASE_OBJECT* psObj;

  if (!stackPopParams(1, ST_BASEOBJECT, &psObj))
    return FALSE;

  // return NULL if not a droid
  if (psObj->type != OBJ_STRUCTURE)
    psObj = nullptr;

  if (!stackPushResult(static_cast<INTERP_TYPE>(ST_STRUCTURE), (SDWORD)psObj))
    return FALSE;

  return TRUE;
}

// convert a base object to a feature if it is the right type
BOOL scrObjToFeature(void)
{
  BASE_OBJECT* psObj;

  if (!stackPopParams(1, ST_BASEOBJECT, &psObj))
    return FALSE;

  // return NULL if not a droid
  if (psObj->type != OBJ_FEATURE)
    psObj = nullptr;

  if (!stackPushResult(static_cast<INTERP_TYPE>(ST_FEATURE), (SDWORD)psObj))
    return FALSE;

  return TRUE;
}

// cache all the possible values for the last group to try
// to speed up access
static DROID_GROUP* psScrLastGroup;
static SDWORD lgX, lgY, lgMembers, lgHealth;
static UDWORD lgGameTime;

// Get values from a group
BOOL scrGroupObjGet(UDWORD index)
{
  INTERP_TYPE type;
  DROID_GROUP* psGroup;
  SDWORD val;

  if (!stackPopParams(1, ST_GROUP, &psGroup))
    return FALSE;

  // recalculate the values if necessary
  if (lgGameTime != gameTime || psScrLastGroup != psGroup)
  {
    lgGameTime = gameTime;
    psScrLastGroup = psGroup;
    lgMembers = 0;
    lgHealth = 0;
    lgX = lgY = 0;
    for (DROID* psCurr = psGroup->psList; psCurr; psCurr = psCurr->psGrpNext)
    {
      lgMembers += 1;
      lgX += static_cast<SDWORD>(psCurr->x);
      lgY += static_cast<SDWORD>(psCurr->y);
      lgHealth += static_cast<SDWORD>(100 * psCurr->body / psCurr->originalBody);
    }
    if (lgMembers > 0)
    {
      lgX = lgX / lgMembers;
      lgY = lgY / lgMembers;
      lgHealth = lgHealth / lgMembers;
    }
  }

  // set the type and return value
  switch (index)
  {
    case GROUPID_POSX:
      type = VAL_INT;
      val = lgX;
      break;
    case GROUPID_POSY:
      type = VAL_INT;
      val = lgY;
      break;
    case GROUPID_MEMBERS:
      type = VAL_INT;
      val = lgMembers;
      break;
    case GROUPID_HEALTH:
      type = VAL_INT;
      val = lgHealth;
      break;
    default: Fatal("scrGroupObjGet: unknown variable index");
  }

  // Return the value
  if (!stackPushResult(type, val))
    return FALSE;

  return TRUE;
}

// get the name from a stat pointer
char* scrGetStatName(INTERP_TYPE type, UDWORD data)
{
  char* pName = nullptr;

  switch ((SCR_USER_TYPES)type)
  {
    case ST_STRUCTURESTAT:
      if (data < numStructureStats)
        pName = asStructureStats[data].pName;
      break;
    case ST_FEATURESTAT:
      if (data < numFeatureStats)
        pName = asFeatureStats[data].pName;
      break;
    case ST_BODY:
      if (data < numBodyStats)
        pName = asBodyStats[data].pName;
      break;
    case ST_PROPULSION:
      if (data < numPropulsionStats)
        pName = asPropulsionStats[data].pName;
      break;
    case ST_ECM:
      if (data < numECMStats)
        pName = asECMStats[data].pName;
      break;
    case ST_SENSOR:
      if (data < numSensorStats)
        pName = asSensorStats[data].pName;
      break;
    case ST_CONSTRUCT:
      if (data < numConstructStats)
        pName = asConstructStats[data].pName;
      break;
    case ST_WEAPON:
      if (data < numWeaponStats)
        pName = asWeaponStats[data].pName;
      break;
    case ST_REPAIR:
      if (data < numRepairStats)
        pName = asRepairStats[data].pName;
      break;
    case ST_BRAIN:
      if (data < numBrainStats)
        pName = asBrainStats[data].pName;
      break;
    case ST_BASESTATS:
    case ST_COMPONENT:
      // should never have variables of this type
      break;
  }

  if (pName == nullptr)
    DBERROR(("scrGetStatName: cannot get name for a base stat"));

  return pName;
}

// default value save routine
BOOL scrValDefSave(INTERP_TYPE type, UDWORD data, uint8_t* pBuffer, UDWORD* pSize)
{
  VIEWDATA* psIntMessage;
  char* pName;
  RESEARCH* psResearch;
  SDWORD members;
  BASE_OBJECT* psObj;
  switch ((SCR_USER_TYPES)type)
  {
    case ST_INTMESSAGE:
      // save the name
      psIntMessage = (VIEWDATA*)data;
      if (psIntMessage != nullptr)
      {
        if (pBuffer)
          strcpy((char*)pBuffer, psIntMessage->pName);
        *pSize = strlen(psIntMessage->pName) + 1;
      }
      else
      {
        if (pBuffer)
          *pBuffer = 0;
        *pSize = 1;
      }
      break;
    case ST_BASEOBJECT:
    case ST_DROID:
    case ST_STRUCTURE:
    case ST_FEATURE:
      // just save the id
      if (pBuffer)
      {
        if (data == 0)
          *(UDWORD*)pBuffer = UDWORD_MAX;
        else
        {
          *(UDWORD*)pBuffer = ((BASE_OBJECT*)data)->id;
#ifdef _DEBUG
          psObj = getBaseObjFromId(((BASE_OBJECT*)data)->id);
          ASSERT_TEXT(psObj == (BASE_OBJECT *)data,"scrValDefSave failed to find object, continue");
#endif
        }
      }
      *pSize = sizeof(UDWORD);
      break;
    case ST_BASESTATS:
    case ST_COMPONENT:
    case ST_FEATURESTAT:
    case ST_STRUCTURESTAT:
    case ST_BODY:
    case ST_PROPULSION:
    case ST_ECM:
    case ST_SENSOR:
    case ST_CONSTRUCT:
    case ST_WEAPON:
    case ST_REPAIR:
    case ST_BRAIN:
      pName = scrGetStatName(type, data);
      if (pName != nullptr)
      {
        if (pBuffer)
          strcpy((char*)pBuffer, pName);
        *pSize = strlen(pName) + 1;
      }
      else
        return FALSE;
      break;
    case ST_TEMPLATE:
      if (pBuffer)
      {
        if (data == 0)
          *(UDWORD*)pBuffer = UDWORD_MAX;
        else
          *(UDWORD*)pBuffer = ((DROID_TEMPLATE*)data)->multiPlayerID;
      }
      *pSize = sizeof(UDWORD);
      break;
    case ST_TEXTSTRING:
      if (pBuffer)
      {
        if (data == 0)
          *(UDWORD*)pBuffer = UDWORD_MAX;
        else
          *(UDWORD*)pBuffer = strresGetIDfromString(psStringRes, (char*)data);
      }
      *pSize = sizeof(UDWORD);
      break;
    case ST_LEVEL:
      if (data != 0)
      {
        if (pBuffer)
          strcpy((char*)pBuffer, (char*)data);
        *pSize = strlen((char*)data) + 1;
      }
      else
      {
        if (pBuffer)
          *pBuffer = 0;
        *pSize = 1;
      }
      break;
    case ST_RESEARCH:
      psResearch = (RESEARCH*)data;
      if (psResearch != nullptr)
      {
        if (pBuffer)
          strcpy((char*)pBuffer, psResearch->pName);
        *pSize = strlen(psResearch->pName) + 1;
      }
      else
      {
        if (pBuffer)
          *pBuffer = 0;
        *pSize = 1;
      }
      break;
    case ST_GROUP:
      if (data != 0)
        members = grpNumMembers((DROID_GROUP*)data);
      else
        members = 0;
      if (pBuffer != nullptr)
      {
        uint8_t* pPos = pBuffer;
        DROID_GROUP* psGroup = (DROID_GROUP*)data;

        // store the run data
        *(SDWORD*)pPos = psGroup->sRunData.sPos.x;
        pPos += sizeof(SDWORD);
        *(SDWORD*)pPos = psGroup->sRunData.sPos.y;
        pPos += sizeof(SDWORD);
        *(SDWORD*)pPos = psGroup->sRunData.forceLevel;
        pPos += sizeof(SDWORD);
        *(SDWORD*)pPos = psGroup->sRunData.leadership;
        pPos += sizeof(SDWORD);
        *(SDWORD*)pPos = psGroup->sRunData.healthLevel;
        pPos += sizeof(SDWORD);

        // now store the droids
        for (DROID* psCDroid = ((DROID_GROUP*)data)->psList; psCDroid; psCDroid = psCDroid->psGrpNext)
        {
          checkValidId(psCDroid->id);
          *(UDWORD*)pPos = psCDroid->id;
          pPos += sizeof(UDWORD);
        }
      }
      *pSize = sizeof(UDWORD) * members + sizeof(SDWORD) * 5;
      break;
    case ST_SOUND:
      if (pBuffer)
        *(UDWORD*)pBuffer = sound_GetTrackHashName(static_cast<SDWORD>(data));
      *pSize = sizeof(UDWORD);
      break;
    case ST_STRUCTUREID:
    case ST_DROIDID: default: ASSERT_TEXT( type == ST_STRUCTUREID || type == ST_DROIDID, "scrValDefSave: unknown script variable type for save");
    // just save the variable contents directly
      if (pBuffer)
        *(UDWORD*)pBuffer = data;
      *pSize = sizeof(UDWORD);
      break;
  }
  return TRUE;
}

// default value load routine
BOOL scrValDefLoad(SDWORD version, INTERP_TYPE type, uint8_t* pBuffer, UDWORD size, UDWORD* pData)
{
  uint8_t* pPos;
  DROID* psCDroid;
  SDWORD index, members;
  UDWORD id;
  LEVEL_DATASET* psLevel;
  DROID_GROUP* psGroup;

  switch ((SCR_USER_TYPES)type)
  {
    case ST_INTMESSAGE:
      if (size == 1 && *pBuffer == 0)
        *pData = 0;
      else
      {
        *pData = (UDWORD)getViewData((const char*)pBuffer);
        if (*pData == 0)
          return FALSE;
      }
      break;
    case ST_BASEOBJECT:
    case ST_DROID:
    case ST_STRUCTURE:
    case ST_FEATURE:
      id = *(UDWORD*)pBuffer;
      if (id == UDWORD_MAX)
        *pData = 0;
      else
      {
        if (!scrvGetBaseObj(*(UDWORD*)pBuffer, (BASE_OBJECT**)pData))
          DBERROR(("scrValDefLoad: couldn't find object id %d", *(UDWORD*)pBuffer));
      }
      break;
    case ST_BASESTATS:
    case ST_COMPONENT:
      break;
    case ST_STRUCTURESTAT:
      index = getStructStatFromName((char*)pBuffer);
      if (index == -1)
      {
        DBERROR(("scrValDefLoad: couldn't find structure stat {}", (char*)pBuffer));
      }
      *pData = static_cast<UDWORD>(index);
      break;
    case ST_FEATURESTAT:
      index = getFeatureStatFromName((char*)pBuffer);
      if (index == -1)
      {
        DBERROR(("scrValDefLoad: couldn't find feature stat %s", (char*)pBuffer));
      }
      *pData = static_cast<UDWORD>(index);
      break;
    case ST_BODY:
      index = getCompFromResName(COMP_BODY, (char*)pBuffer);
      if (index == -1)
      {
        DBERROR(("scrValDefLoad: couldn't find body component %s", (char*)pBuffer));
      }
      *pData = static_cast<UDWORD>(index);
      break;
    case ST_PROPULSION:
      index = getCompFromResName(COMP_PROPULSION, (char*)pBuffer);
      if (index == -1)
      {
        DBERROR(("scrValDefLoad: couldn't find propulsion component %s", (char*)pBuffer));
      }
      *pData = static_cast<UDWORD>(index);
      break;
    case ST_ECM:
      index = getCompFromResName(COMP_ECM, (char*)pBuffer);
      if (index == -1)
      {
        DBERROR(("scrValDefLoad: couldn't find ECM component %s", (char*)pBuffer));
        index = 0;
      }
      *pData = static_cast<UDWORD>(index);
      break;
    case ST_SENSOR:
      index = getCompFromResName(COMP_SENSOR, (char*)pBuffer);
      if (index == -1)
      {
        DBERROR(("scrValDefLoad: couldn't find sensor component %s", (char*)pBuffer));
        index = 0;
      }
      *pData = static_cast<UDWORD>(index);
      break;
    case ST_CONSTRUCT:
      index = getCompFromResName(COMP_CONSTRUCT, (char*)pBuffer);
      if (index == -1)
      {
        DBERROR(("scrValDefLoad: couldn't find constructor component %s", (char*)pBuffer));
        index = 0;
      }
      *pData = static_cast<UDWORD>(index);
      break;
    case ST_WEAPON:
      index = getCompFromResName(COMP_WEAPON, (char*)pBuffer);
      if (index == -1)
      {
        DBERROR(("scrValDefLoad: couldn't find weapon %s", (char*)pBuffer));
        index = 0;
      }
      *pData = static_cast<UDWORD>(index);
      break;
    case ST_REPAIR:
      index = getCompFromResName(COMP_REPAIRUNIT, (char*)pBuffer);
      if (index == -1)
      {
        DBERROR(("scrValDefLoad: couldn't find repair component %s", (char*)pBuffer));
        index = 0;
      }
      *pData = static_cast<UDWORD>(index);
      break;
    case ST_BRAIN:
      index = getCompFromResName(COMP_BRAIN, (char*)pBuffer);
      if (index == -1)
      {
        DBERROR(("scrValDefLoad: couldn't find repair brain %s", (char*)pBuffer));
        index = 0;
      }
      *pData = static_cast<UDWORD>(index);
      break;
    case ST_TEMPLATE:
      id = *(UDWORD*)pBuffer;
      if (id == UDWORD_MAX)
        *(DROID_TEMPLATE**)pData = nullptr;
      else
      {
        *(DROID_TEMPLATE**)pData = IdToTemplate(id, ANYPLAYER);
        if (*pData == 0)
          DBERROR(("scrValDefLoad: couldn't find template id %d", *(UDWORD *)pBuffer));
      }
      break;
    case ST_TEXTSTRING:
      if (*(UDWORD*)pBuffer == UDWORD_MAX)
        *pData = 0;
      else
        *pData = (UDWORD)strresGetString(psStringRes, *(UDWORD*)pBuffer);
      break;
    case ST_LEVEL:
      if (size == 1 && *pBuffer == 0)
        *pData = 0;
      else
      {
        if (!levFindDataSet((char*)pBuffer, &psLevel))
          DBERROR(("scrValDefLoad: couldn't find level dataset %s", (char*)pBuffer));
        *(char**)pData = psLevel->pName;
      }
      break;
    case ST_RESEARCH:
      if (size == 1 && *pBuffer == 0)
        *pData = 0;
      else
      {
        *pData = (UDWORD)getResearch((char*)pBuffer, TRUE);
        if (*pData == 0)
          DBERROR(("scrValDefLoad: couldn't find research %s", (char*)pBuffer));
      }
      break;
    case ST_GROUP:
      if (*pData == 0)
      {
        if (!grpCreate((DROID_GROUP**)pData))
        {
          DBERROR(("scrValDefLoad: out of memory"));
          break;
        }
        grpJoin(*(DROID_GROUP**)pData, nullptr);
      }

      if (version == 1)
      {
        members = size / sizeof(UDWORD);
        pPos = pBuffer;
      }
      else if (version == 2)
      {
        members = (size - sizeof(SDWORD) * 4) / sizeof(UDWORD);
        pPos = pBuffer;

        // load the retreat data
        psGroup = *(DROID_GROUP**)pData;
        psGroup->sRunData.sPos.x = *(SDWORD*)pPos;
        pPos += sizeof(SDWORD);
        psGroup->sRunData.sPos.y = *(SDWORD*)pPos;
        pPos += sizeof(SDWORD);
        psGroup->sRunData.forceLevel = static_cast<uint8_t>(*(SDWORD*)pPos);
        pPos += sizeof(SDWORD);
        psGroup->sRunData.leadership = static_cast<uint8_t>(*(SDWORD*)pPos);
        pPos += sizeof(SDWORD);
      }
      else
      {
        members = (size - sizeof(SDWORD) * 5) / sizeof(UDWORD);
        pPos = pBuffer;

        // load the retreat data
        psGroup = *(DROID_GROUP**)pData;
        psGroup->sRunData.sPos.x = *(SDWORD*)pPos;
        pPos += sizeof(SDWORD);
        psGroup->sRunData.sPos.y = *(SDWORD*)pPos;
        pPos += sizeof(SDWORD);
        psGroup->sRunData.forceLevel = static_cast<uint8_t>(*(SDWORD*)pPos);
        pPos += sizeof(SDWORD);
        psGroup->sRunData.leadership = static_cast<uint8_t>(*(SDWORD*)pPos);
        pPos += sizeof(SDWORD);
        psGroup->sRunData.healthLevel = static_cast<uint8_t>(*(SDWORD*)pPos);
        pPos += sizeof(SDWORD);
      }

    // load the droids
      while (members > 0)
      {
        if (!scrvGetBaseObj(*(UDWORD*)pPos, (BASE_OBJECT**)&psCDroid))
          DBERROR(("scrValDefLoad: couldn't find object id %d", *(UDWORD*)pBuffer));
        else
          grpJoin(*(DROID_GROUP**)pData, psCDroid);

        pPos += sizeof(UDWORD);
        members -= 1;
      }
      break;
    case ST_SOUND:
      // find audio id
      index = audio_GetTrackIDFromHash(*(UDWORD*)pBuffer);
      if (index == SAMPLE_NOT_FOUND)
      {
        // find empty id
        index = audio_GetAvailableID();
        if (index == SAMPLE_NOT_ALLOCATED)
        {
          DBERROR(("Sound ID not available %s not found", (char*)pBuffer));
          break;
        }
        // set track vals
        audio_SetTrackValsHashName(*(UDWORD*)pBuffer, FALSE, index, 100, 1, 1800, 0);
      }
      *pData = static_cast<UDWORD>(index);
      break;
    case ST_STRUCTUREID:
    case ST_DROIDID: default:
      // just set the contents directly
      *pData = *(UDWORD*)pBuffer;
      break;
  }

  return TRUE;
}
