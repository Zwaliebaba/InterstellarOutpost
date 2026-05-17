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
bool scrBaseObjGet(uint32_t index)
{
  //	INTERP_VAL		sVal;
  INTERP_TYPE type = {};
  BASE_OBJECT* psObj;
  int32_t val = 0;
  DROID* psDroid;
  STRUCTURE* psStruct;
  FEATURE* psFeature;

  if (!stackPopParams(1, ST_BASEOBJECT, &psObj))
    return false;

  // Check this is a valid pointer
  if (psObj == nullptr)
  {
    Fatal("scrBaseObjGet: was passed an invalid pointer");
    return false;
  }
  // Check this is a valid pointer
  if (psObj->type != OBJ_DROID && psObj->type != OBJ_STRUCTURE && psObj->type != OBJ_FEATURE)
  {
    Fatal("scrBaseObjGet: invalid object");
    return false;
  }

  // set the type and return value
  switch (index)
  {
    case OBJID_POSX:
      type = VAL_INT;
      val = static_cast<int32_t>(psObj->x);
      break;
    case OBJID_POSY:
      type = VAL_INT;
      val = static_cast<int32_t>(psObj->y);
      break;
    case OBJID_POSZ:
      type = VAL_INT;
      val = static_cast<int32_t>(psObj->z);
      break;
    case OBJID_ID:
      type = VAL_INT;
      val = static_cast<int32_t>(psObj->id);
      break;
    case OBJID_PLAYER:
      type = VAL_INT;
      val = static_cast<int32_t>(psObj->player);
      break;
    case OBJID_TYPE:
      type = VAL_INT;
      val = static_cast<int32_t>(psObj->type);
      break;
    case OBJID_ORDER:
      if (psObj->type != OBJ_DROID)
      {
        ASSERT_TEXT(false,"scrBaseObjGet: order only valid for a droid");
        return false;
      }
      type = VAL_INT;
      val = ((DROID*)psObj)->order;
      if (val == DORDER_GUARD && ((DROID*)psObj)->psTarget == nullptr)
        val = DORDER_NONE;
      break;
    case OBJID_ORDERX:
      if (psObj->type != OBJ_DROID)
      {
        ASSERT_TEXT(false,"scrBaseObjGet: order only valid for a droid");
      }
      type = VAL_INT;
      val = static_cast<int32_t>(((DROID*)psObj)->orderX);
      break;
    case OBJID_ORDERY:
      if (psObj->type != OBJ_DROID)
      {
        ASSERT_TEXT(false,"scrBaseObjGet: order only valid for a droid");
        return false;
      }
      type = VAL_INT;
      val = static_cast<int32_t>(((DROID*)psObj)->orderY);
      break;
    case OBJID_DROIDTYPE:
      if (psObj->type != OBJ_DROID)
      {
        ASSERT_TEXT(false,"scrBaseObjGet: droidType only valid for a droid");
        return false;
      }
      type = VAL_INT;
      val = static_cast<int32_t>(((DROID*)psObj)->droidType);
      break;
    case OBJID_CLUSTERID:
      if (psObj->type == OBJ_FEATURE)
      {
        ASSERT_TEXT(false,"scrBaseObjGet: clusterID not valid for features");
        return false;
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
        ASSERT_TEXT(false,"scrBaseObjGet: body only valid for a droid");
        return false;
      }
      type = static_cast<INTERP_TYPE>(ST_BODY);
      val = ((DROID*)psObj)->asBits[COMP_BODY].nStat;
      break;
    case OBJID_PROPULSION:
      if (psObj->type != OBJ_DROID)
      {
        ASSERT_TEXT(false,"scrBaseObjGet: propulsion only valid for a droid");
        return false;
      }
      type = static_cast<INTERP_TYPE>(ST_PROPULSION);
      val = ((DROID*)psObj)->asBits[COMP_PROPULSION].nStat;
      break;
    case OBJID_WEAPON:
      if (psObj->type != OBJ_DROID)
      {
        ASSERT_TEXT(false,"scrBaseObjGet: weapon only valid for a droid");
        return false;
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
        ASSERT_TEXT(false,"scrBaseObjGet: stat only valid for a structure");
        return false;
      }
      type = static_cast<INTERP_TYPE>(ST_STRUCTURESTAT);
      val = ((STRUCTURE*)psObj)->pStructureType - asStructureStats;
      break;
    default: Fatal("scrBaseObjGet: unknown variable index");
      return false;
      break;
  }

  // Return the value
  if (!stackPushResult(type, val))
    return false;

  return true;
}

// Set values from a base object
bool scrBaseObjSet(uint32_t index)
{
  index = index;

  return true;
}

// convert a base object to a droid if it is the right type
bool scrObjToDroid(void)
{
  BASE_OBJECT* psObj;

  if (!stackPopParams(1, ST_BASEOBJECT, &psObj))
    return false;

  // return NULL if not a droid
  if (psObj->type != OBJ_DROID)
    psObj = nullptr;

  if (!stackPushResult(static_cast<INTERP_TYPE>(ST_DROID), (int32_t)psObj))
    return false;

  return true;
}

// convert a base object to a structure if it is the right type
bool scrObjToStructure(void)
{
  BASE_OBJECT* psObj;

  if (!stackPopParams(1, ST_BASEOBJECT, &psObj))
    return false;

  // return NULL if not a droid
  if (psObj->type != OBJ_STRUCTURE)
    psObj = nullptr;

  if (!stackPushResult(static_cast<INTERP_TYPE>(ST_STRUCTURE), (int32_t)psObj))
    return false;

  return true;
}

// convert a base object to a feature if it is the right type
bool scrObjToFeature(void)
{
  BASE_OBJECT* psObj;

  if (!stackPopParams(1, ST_BASEOBJECT, &psObj))
    return false;

  // return NULL if not a droid
  if (psObj->type != OBJ_FEATURE)
    psObj = nullptr;

  if (!stackPushResult(static_cast<INTERP_TYPE>(ST_FEATURE), (int32_t)psObj))
    return false;

  return true;
}

// cache all the possible values for the last group to try
// to speed up access
static DROID_GROUP* psScrLastGroup;
static int32_t lgX, lgY, lgMembers, lgHealth;
static uint32_t lgGameTime;

// Get values from a group
bool scrGroupObjGet(uint32_t index)
{
  INTERP_TYPE type;
  DROID_GROUP* psGroup;
  int32_t val;

  if (!stackPopParams(1, ST_GROUP, &psGroup))
    return false;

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
      lgX += static_cast<int32_t>(psCurr->x);
      lgY += static_cast<int32_t>(psCurr->y);
      lgHealth += static_cast<int32_t>(100 * psCurr->body / psCurr->originalBody);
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
    return false;

  return true;
}

// get the name from a stat pointer
char* scrGetStatName(INTERP_TYPE type, uint32_t data)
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
    Fatal("scrGetStatName: cannot get name for a base stat");

  return pName;
}

// default value save routine
bool scrValDefSave(INTERP_TYPE type, uint32_t data, uint8_t* pBuffer, uint32_t* pSize)
{
  VIEWDATA* psIntMessage;
  char* pName;
  RESEARCH* psResearch;
  int32_t members;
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
          *(uint32_t*)pBuffer = UINT32_MAX;
        else
        {
          *(uint32_t*)pBuffer = ((BASE_OBJECT*)data)->id;
#ifdef _DEBUG
          psObj = getBaseObjFromId(((BASE_OBJECT*)data)->id);
          ASSERT_TEXT(psObj == (BASE_OBJECT *)data,"scrValDefSave failed to find object, continue");
#endif
        }
      }
      *pSize = sizeof(uint32_t);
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
        return false;
      break;
    case ST_TEMPLATE:
      if (pBuffer)
      {
        if (data == 0)
          *(uint32_t*)pBuffer = UINT32_MAX;
        else
          *(uint32_t*)pBuffer = ((DROID_TEMPLATE*)data)->multiPlayerID;
      }
      *pSize = sizeof(uint32_t);
      break;
    case ST_TEXTSTRING:
      if (pBuffer)
      {
        if (data == 0)
          *(uint32_t*)pBuffer = UINT32_MAX;
        else
          *(uint32_t*)pBuffer = strresGetIDfromString(psStringRes, (char*)data);
      }
      *pSize = sizeof(uint32_t);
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
        *(int32_t*)pPos = psGroup->sRunData.sPos.x;
        pPos += sizeof(int32_t);
        *(int32_t*)pPos = psGroup->sRunData.sPos.y;
        pPos += sizeof(int32_t);
        *(int32_t*)pPos = psGroup->sRunData.forceLevel;
        pPos += sizeof(int32_t);
        *(int32_t*)pPos = psGroup->sRunData.leadership;
        pPos += sizeof(int32_t);
        *(int32_t*)pPos = psGroup->sRunData.healthLevel;
        pPos += sizeof(int32_t);

        // now store the droids
        for (DROID* psCDroid = ((DROID_GROUP*)data)->psList; psCDroid; psCDroid = psCDroid->psGrpNext)
        {
          checkValidId(psCDroid->id);
          *(uint32_t*)pPos = psCDroid->id;
          pPos += sizeof(uint32_t);
        }
      }
      *pSize = sizeof(uint32_t) * members + sizeof(int32_t) * 5;
      break;
    case ST_SOUND:
      if (pBuffer)
        *(uint32_t*)pBuffer = sound_GetTrackHashName(static_cast<int32_t>(data));
      *pSize = sizeof(uint32_t);
      break;
    case ST_STRUCTUREID:
    case ST_DROIDID: default: ASSERT_TEXT( type == ST_STRUCTUREID || type == ST_DROIDID, "scrValDefSave: unknown script variable type for save");
    // just save the variable contents directly
      if (pBuffer)
        *(uint32_t*)pBuffer = data;
      *pSize = sizeof(uint32_t);
      break;
  }
  return true;
}

// default value load routine
bool scrValDefLoad(int32_t version, INTERP_TYPE type, uint8_t* pBuffer, uint32_t size, uint32_t* pData)
{
  uint8_t* pPos;
  DROID* psCDroid;
  int32_t index, members;
  uint32_t id;
  LEVEL_DATASET* psLevel;
  DROID_GROUP* psGroup;

  switch ((SCR_USER_TYPES)type)
  {
    case ST_INTMESSAGE:
      if (size == 1 && *pBuffer == 0)
        *pData = 0;
      else
      {
        *pData = (uint32_t)getViewData((const char*)pBuffer);
        if (*pData == 0)
          return false;
      }
      break;
    case ST_BASEOBJECT:
    case ST_DROID:
    case ST_STRUCTURE:
    case ST_FEATURE:
      id = *(uint32_t*)pBuffer;
      if (id == UINT32_MAX)
        *pData = 0;
      else
      {
        if (!scrvGetBaseObj(*(uint32_t*)pBuffer, (BASE_OBJECT**)pData))
          Fatal("scrValDefLoad: couldn't find object id {}", *(uint32_t*)pBuffer);
      }
      break;
    case ST_BASESTATS:
    case ST_COMPONENT:
      break;
    case ST_STRUCTURESTAT:
      index = getStructStatFromName((char*)pBuffer);
      if (index == -1)
      {
        Fatal("scrValDefLoad: couldn't find structure stat {}", (char*)pBuffer);
      }
      *pData = static_cast<uint32_t>(index);
      break;
    case ST_FEATURESTAT:
      index = getFeatureStatFromName((char*)pBuffer);
      if (index == -1)
      {
        Fatal("scrValDefLoad: couldn't find feature stat {}", (char*)pBuffer);
      }
      *pData = static_cast<uint32_t>(index);
      break;
    case ST_BODY:
      index = getCompFromResName(COMP_BODY, (char*)pBuffer);
      if (index == -1)
      {
        Fatal("scrValDefLoad: couldn't find body component {}", (char*)pBuffer);
      }
      *pData = static_cast<uint32_t>(index);
      break;
    case ST_PROPULSION:
      index = getCompFromResName(COMP_PROPULSION, (char*)pBuffer);
      if (index == -1)
      {
        Fatal("scrValDefLoad: couldn't find propulsion component {}", (char*)pBuffer);
      }
      *pData = static_cast<uint32_t>(index);
      break;
    case ST_ECM:
      index = getCompFromResName(COMP_ECM, (char*)pBuffer);
      if (index == -1)
      {
        Fatal("scrValDefLoad: couldn't find ECM component {}", (char*)pBuffer);
        index = 0;
      }
      *pData = static_cast<uint32_t>(index);
      break;
    case ST_SENSOR:
      index = getCompFromResName(COMP_SENSOR, (char*)pBuffer);
      if (index == -1)
      {
        Fatal("scrValDefLoad: couldn't find sensor component {}", (char*)pBuffer);
        index = 0;
      }
      *pData = static_cast<uint32_t>(index);
      break;
    case ST_CONSTRUCT:
      index = getCompFromResName(COMP_CONSTRUCT, (char*)pBuffer);
      if (index == -1)
      {
        Fatal("scrValDefLoad: couldn't find constructor component {}", (char*)pBuffer);
        index = 0;
      }
      *pData = static_cast<uint32_t>(index);
      break;
    case ST_WEAPON:
      index = getCompFromResName(COMP_WEAPON, (char*)pBuffer);
      if (index == -1)
      {
        Fatal("scrValDefLoad: couldn't find weapon {}", (char*)pBuffer);
        index = 0;
      }
      *pData = static_cast<uint32_t>(index);
      break;
    case ST_REPAIR:
      index = getCompFromResName(COMP_REPAIRUNIT, (char*)pBuffer);
      if (index == -1)
      {
        Fatal("scrValDefLoad: couldn't find repair component {}", (char*)pBuffer);
        index = 0;
      }
      *pData = static_cast<uint32_t>(index);
      break;
    case ST_BRAIN:
      index = getCompFromResName(COMP_BRAIN, (char*)pBuffer);
      if (index == -1)
      {
        Fatal("scrValDefLoad: couldn't find repair brain {}", (char*)pBuffer);
        index = 0;
      }
      *pData = static_cast<uint32_t>(index);
      break;
    case ST_TEMPLATE:
      id = *(uint32_t*)pBuffer;
      if (id == UINT32_MAX)
        *(DROID_TEMPLATE**)pData = nullptr;
      else
      {
        *(DROID_TEMPLATE**)pData = IdToTemplate(id, ANYPLAYER);
        if (*pData == 0)
          Fatal("scrValDefLoad: couldn't find template id {}", *(uint32_t *)pBuffer);
      }
      break;
    case ST_TEXTSTRING:
      if (*(uint32_t*)pBuffer == UINT32_MAX)
        *pData = 0;
      else
        *pData = (uint32_t)strresGetString(psStringRes, *(uint32_t*)pBuffer);
      break;
    case ST_LEVEL:
      if (size == 1 && *pBuffer == 0)
        *pData = 0;
      else
      {
        if (!levFindDataSet((char*)pBuffer, &psLevel))
          Fatal("scrValDefLoad: couldn't find level dataset {}", (char*)pBuffer);
        *(char**)pData = psLevel->pName;
      }
      break;
    case ST_RESEARCH:
      if (size == 1 && *pBuffer == 0)
        *pData = 0;
      else
      {
        *pData = (uint32_t)getResearch((char*)pBuffer, true);
        if (*pData == 0)
          Fatal("scrValDefLoad: couldn't find research {}", (char*)pBuffer);
      }
      break;
    case ST_GROUP:
      if (*pData == 0)
      {
        if (!grpCreate((DROID_GROUP**)pData))
        {
          Fatal("scrValDefLoad: out of memory");
          break;
        }
        grpJoin(*(DROID_GROUP**)pData, nullptr);
      }

      if (version == 1)
      {
        members = size / sizeof(uint32_t);
        pPos = pBuffer;
      }
      else if (version == 2)
      {
        members = (size - sizeof(int32_t) * 4) / sizeof(uint32_t);
        pPos = pBuffer;

        // load the retreat data
        psGroup = *(DROID_GROUP**)pData;
        psGroup->sRunData.sPos.x = *(int32_t*)pPos;
        pPos += sizeof(int32_t);
        psGroup->sRunData.sPos.y = *(int32_t*)pPos;
        pPos += sizeof(int32_t);
        psGroup->sRunData.forceLevel = static_cast<uint8_t>(*(int32_t*)pPos);
        pPos += sizeof(int32_t);
        psGroup->sRunData.leadership = static_cast<uint8_t>(*(int32_t*)pPos);
        pPos += sizeof(int32_t);
      }
      else
      {
        members = (size - sizeof(int32_t) * 5) / sizeof(uint32_t);
        pPos = pBuffer;

        // load the retreat data
        psGroup = *(DROID_GROUP**)pData;
        psGroup->sRunData.sPos.x = *(int32_t*)pPos;
        pPos += sizeof(int32_t);
        psGroup->sRunData.sPos.y = *(int32_t*)pPos;
        pPos += sizeof(int32_t);
        psGroup->sRunData.forceLevel = static_cast<uint8_t>(*(int32_t*)pPos);
        pPos += sizeof(int32_t);
        psGroup->sRunData.leadership = static_cast<uint8_t>(*(int32_t*)pPos);
        pPos += sizeof(int32_t);
        psGroup->sRunData.healthLevel = static_cast<uint8_t>(*(int32_t*)pPos);
        pPos += sizeof(int32_t);
      }

    // load the droids
      while (members > 0)
      {
        if (!scrvGetBaseObj(*(uint32_t*)pPos, (BASE_OBJECT**)&psCDroid))
          Fatal("scrValDefLoad: couldn't find object id {}", *(uint32_t*)pBuffer);
        else
          grpJoin(*(DROID_GROUP**)pData, psCDroid);

        pPos += sizeof(uint32_t);
        members -= 1;
      }
      break;
    case ST_SOUND:
      // find audio id
      index = audio_GetTrackIDFromHash(*(uint32_t*)pBuffer);
      if (index == SAMPLE_NOT_FOUND)
      {
        // find empty id
        index = audio_GetAvailableID();
        if (index == SAMPLE_NOT_ALLOCATED)
        {
          Fatal("Sound ID not available {} not found", (char*)pBuffer);
          break;
        }
        // set track vals
        audio_SetTrackValsHashName(*(uint32_t*)pBuffer, false, index, 100, 1, 1800, 0);
      }
      *pData = static_cast<uint32_t>(index);
      break;
    case ST_STRUCTUREID:
    case ST_DROIDID: default:
      // just set the contents directly
      *pData = *(uint32_t*)pBuffer;
      break;
  }

  return true;
}
