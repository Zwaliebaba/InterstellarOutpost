#include "pch.h"
#include "EvntSave.h"
#include "Script.h"

// the event save file header
struct EVENT_SAVE_HDR
{
  char aFileType[4];
  uint32_t version;
};

// save the context information for the script system
static bool eventSaveContext(uint8_t* pBuffer, uint32_t* pSize)
{
  uint32_t valSize;
  //not hashed	STRING				*pScriptID;
  uint32_t hashedName;
  uint16_t* pValSize = nullptr;

  uint32_t size = 0;
  int32_t numContext = 0;
  uint8_t* pPos = pBuffer;

  // reserve space to store how many contexts are saved
  if (pBuffer != nullptr)
    pPos += sizeof(int16_t);
  size += sizeof(int16_t);

  // go through the context list
  for (SCRIPT_CONTEXT* psCCont = psContList; psCCont != nullptr; psCCont = psCCont->psNext)
  {
    numContext += 1;

    // save the context info
    //nothashed if (!resGetIDfromData("SCRIPT", psCCont->psCode, &hashedName))
    if (!resGetHashfromData("SCRIPT", psCCont->psCode, &hashedName))
    {
      Fatal("eventSaveContext: couldn't find script resource id");
      return false;
    }
    int32_t numVars = psCCont->psCode->numGlobals + psCCont->psCode->arraySize;

    if (pBuffer != nullptr)
    {
      //not hashed			strcpy((STRING *)pPos, pScriptID);
      //not hashed			pPos += strlen(pScriptID) + 1;
      *((uint32_t*)pPos) = hashedName;
      pPos += sizeof(uint32_t);

      *((int16_t*)pPos) = static_cast<int16_t>(numVars);
      pPos += sizeof(int16_t);

      *pPos = static_cast<uint8_t>(psCCont->release);
      pPos += sizeof(uint8_t);
    }

    //not hashed		size += strlen(pScriptID) + 1 + sizeof(SWORD) + sizeof(uint8_t);
    size += sizeof(uint32_t) + sizeof(int16_t) + sizeof(uint8_t);

    // save the context variables
    for (VAL_CHUNK* psCVals = psCCont->psGlobals; psCVals != nullptr; psCVals = psCVals->psNext)
      for (int32_t i = 0; i < CONTEXT_VALS; i += 1)
      {
        INTERP_VAL* psVal = psCVals->asVals + i;

        // store the variable type
        if (pBuffer != nullptr)
        {
          ASSERT_TEXT(psVal->type < INT16_MAX, "eventSaveContext: variable type number too big");
          *((int16_t*)pPos) = static_cast<int16_t>(psVal->type);
          pPos += sizeof(int16_t);
        }
        size += sizeof(int16_t);

        // store the variable value
        if (psVal->type < VAL_USERTYPESTART)
        {
          // internal type - just store the DWORD value
          if (pBuffer != nullptr)
          {
            *((uint32_t*)pPos) = static_cast<uint32_t>(psVal->v.ival);
            pPos += sizeof(uint32_t);
          }

          size += sizeof(uint32_t);
        }
        else
        {
          // user defined type
          SCR_VAL_SAVE saveFunc = asScrTypeTab[psVal->type - VAL_USERTYPESTART].saveFunc;

          ASSERT_TEXT(saveFunc != NULL, "eventSaveContext: no save function for type %d\n", (int)psVal->type);

          // reserve some space to store how many bytes the value uses
          if (pBuffer != nullptr)
          {
            pValSize = (uint16_t*)pPos;
            pPos += sizeof(uint16_t);
          }
          size += sizeof(uint16_t);

          if (!saveFunc(psVal->type, static_cast<uint32_t>(psVal->v.ival), pPos, &valSize))
          {
            Fatal("eventSaveContext: couldn't get variable value size");
            return false;
          }

          if (pBuffer != nullptr)
          {
            *pValSize = static_cast<uint16_t>(valSize);
            pPos += valSize;
          }
          size += valSize;
        }

        numVars -= 1;
        if (numVars <= 0)
        {
          // done all the variables
          ASSERT_TEXT(psCVals->psNext == NULL, "eventSaveContext: number of context variables does not match the script code");
          break;
        }
      }
    ASSERT_TEXT(numVars == 0, "eventSaveContext: number of context variables does not match the script code");
  }

  // actually store how many contexts have been saved
  if (pBuffer != nullptr)
    *((int16_t*)pBuffer) = static_cast<int16_t>(numContext);
  *pSize = size;

  return true;
}

// load the context information for the script system
static bool eventLoadContext(int32_t version, uint8_t* pBuffer, uint32_t* pSize)
{
  SCRIPT_CONTEXT* psCCont;
  INTERP_VAL* psVal;

  uint32_t size = 0;
  uint8_t* pPos = pBuffer;

  // get the number of contexts in the save file
  int32_t numContext = *((int16_t*)pPos);
  pPos += sizeof(int16_t);
  size += sizeof(int16_t);

  // go through the contexts
  for (int32_t context = 0; context < numContext; context += 1)
  {
    // get the script code
    auto pScriptID = (char*)pPos;
    auto psCode = static_cast<SCRIPT_CODE*>(resGetData("SCRIPT", pScriptID));
    pPos += strlen(pScriptID) + 1;

    // check the number of variables
    int32_t numVars = psCode->numGlobals + psCode->arraySize;
    if (numVars != *((int16_t*)pPos))
    {
      Fatal("eventLoadContext: number of context variables does not match the script code");
      return false;
    }
    pPos += sizeof(int16_t);

    int16_t release = *pPos;
    pPos += sizeof(uint8_t);

    // create the context
    if (!eventNewContext(psCode, static_cast<CONTEXT_RELEASE>(release), &psCCont))
      return false;

    // bit of a hack this - note the id of the context to link it to the triggers
    psContList->id = static_cast<int16_t>(context);

    size += strlen(pScriptID) + 1 + sizeof(int16_t) + sizeof(uint8_t);

    // set the context variables
    for (int32_t i = 0; i < numVars; i += 1)
    {
      // get the variable type
      auto type = static_cast<INTERP_TYPE>(*((int16_t*)pPos));
      pPos += sizeof(int16_t);
      size += sizeof(int16_t);

      // get the variable value
      if (type < VAL_USERTYPESTART)
      {
        // internal type - just get the DWORD value
        uint32_t data = *((uint32_t*)pPos);
        pPos += sizeof(uint32_t);
        size += sizeof(uint32_t);

        // set the value in the context
        if (!eventSetContextVar(psCCont, i, type, data))
        {
          Fatal("eventLoadContext: couldn't set variable value");
          return false;
        }
      }
      else
      {
        // user defined type
        SCR_VAL_LOAD loadFunc = asScrTypeTab[type - VAL_USERTYPESTART].loadFunc;

        ASSERT_TEXT(loadFunc != NULL, "eventLoadContext: no load function for type %d\n", (int)type);

        uint32_t valSize = *((uint16_t*)pPos);
        pPos += sizeof(uint16_t);
        size += sizeof(uint16_t);

        // get the value pointer so that the loadFunc can write directly
        // into the variables data space.
        if (!eventGetContextVal(psCCont, i, &psVal))
        {
          Fatal("eventLoadContext: couldn't find variable in context");
          return false;
        }

        if (!loadFunc(version, type, pPos, valSize, (uint32_t*)&(psVal->v.ival)))
        {
          Fatal("eventLoadContext: couldn't get variable value");
          return false;
        }

        pPos += valSize;
        size += valSize;
      }
    }
  }

  *pSize = size;

  return true;
}

// load the context information for the script system
static bool eventLoadContextHashed(int32_t version, uint8_t* pBuffer, uint32_t* pSize)
{
  SCRIPT_CONTEXT* psCCont;
  INTERP_VAL* psVal;

  uint32_t size = 0;
  uint8_t* pPos = pBuffer;

  // get the number of contexts in the save file
  int32_t numContext = *((int16_t*)pPos);
  pPos += sizeof(int16_t);
  size += sizeof(int16_t);

  // go through the contexts
  for (int32_t context = 0; context < numContext; context += 1)
  {
    // get the script code
    uint32_t hashedName = *((uint32_t*)pPos);
    pPos += sizeof(uint32_t);
    auto psCode = static_cast<SCRIPT_CODE*>(resGetDataFromHash("SCRIPT", hashedName));

    // check the number of variables
    int32_t numVars = psCode->numGlobals + psCode->arraySize;
    if (numVars != *((int16_t*)pPos))
    {
      Fatal("eventLoadContext: number of context variables does not match the script code");
      return false;
    }
    pPos += sizeof(int16_t);

    int16_t release = *pPos;
    pPos += sizeof(uint8_t);

    // create the context
    if (!eventNewContext(psCode, static_cast<CONTEXT_RELEASE>(release), &psCCont))
      return false;

    // bit of a hack this - note the id of the context to link it to the triggers
    psContList->id = static_cast<int16_t>(context);

    size += sizeof(uint32_t) + sizeof(int16_t) + sizeof(uint8_t);

    // set the context variables
    for (int32_t i = 0; i < numVars; i += 1)
    {
      // get the variable type
      auto type = static_cast<INTERP_TYPE>(*((int16_t*)pPos));
      pPos += sizeof(int16_t);
      size += sizeof(int16_t);

      // get the variable value
      if (type < VAL_USERTYPESTART)
      {
        // internal type - just get the DWORD value
        uint32_t data = *((uint32_t*)pPos);
        pPos += sizeof(uint32_t);
        size += sizeof(uint32_t);

        // set the value in the context
        if (!eventSetContextVar(psCCont, i, type, data))
        {
          Fatal("eventLoadContext: couldn't set variable value");
          return false;
        }
      }
      else
      {
        // user defined type
        SCR_VAL_LOAD loadFunc = asScrTypeTab[type - VAL_USERTYPESTART].loadFunc;

        ASSERT_TEXT(loadFunc != NULL, "eventLoadContext: no load function for type %d\n", (int)type);

        uint32_t valSize = *((uint16_t*)pPos);
        pPos += sizeof(uint16_t);
        size += sizeof(uint16_t);

        // get the value pointer so that the loadFunc can write directly
        // into the variables data space.
        if (!eventGetContextVal(psCCont, i, &psVal))
        {
          Fatal("eventLoadContext: couldn't find variable in context");
          return false;
        }

        if (!loadFunc(version, type, pPos, valSize, (uint32_t*)&(psVal->v.ival)))
        {
          Fatal("eventLoadContext: couldn't get variable value");
          return false;
        }

        pPos += valSize;
        size += valSize;
      }
    }
  }

  *pSize = size;

  return true;
}

// return the index of a context
bool eventGetContextIndex(SCRIPT_CONTEXT* psContext, int32_t* pIndex)
{
  int32_t index = 0;
  for (SCRIPT_CONTEXT* psCurr = psContList; psCurr != nullptr; psCurr = psCurr->psNext)
  {
    if (psCurr == psContext)
    {
      *pIndex = index;
      return true;
    }
    index += 1;
  }

  return false;
}

// find a context from it's id number
bool eventFindContext(int32_t id, SCRIPT_CONTEXT** ppsContext)
{
  for (SCRIPT_CONTEXT* psCurr = psContList; psCurr != nullptr; psCurr = psCurr->psNext)
    if (psCurr->id == id)
    {
      *ppsContext = psCurr;
      return true;
    }

  return false;
}

// save a list of triggers
bool eventSaveTriggerList(ACTIVE_TRIGGER* psList, uint8_t* pBuffer, uint32_t* pSize)
{
  int32_t context;

  uint32_t size = 0;
  uint8_t* pPos = pBuffer;

  // reserve some space for the number of triggers
  if (pBuffer != nullptr)
    pPos += sizeof(int32_t);
  size += sizeof(int32_t);

  int32_t numTriggers = 0;
  for (ACTIVE_TRIGGER* psCurr = psList; psCurr != nullptr; psCurr = psCurr->psNext)
  {
    numTriggers += 1;

    if (pBuffer != nullptr)
    {
      *((uint32_t*)pPos) = psCurr->testTime;
      pPos += sizeof(uint32_t);
      if (!eventGetContextIndex(psCurr->psContext, &context))
      {
        Fatal("eventSaveTriggerList: couldn't find context");
        return false;
      }
      *((int16_t*)pPos) = static_cast<int16_t>(context);
      pPos += sizeof(int16_t);
      *((int16_t*)pPos) = psCurr->type;
      pPos += sizeof(int16_t);
      *((int16_t*)pPos) = psCurr->trigger;
      pPos += sizeof(int16_t);
      *((uint16_t*)pPos) = psCurr->event;
      pPos += sizeof(uint16_t);
      *((uint16_t*)pPos) = psCurr->offset;
      pPos += sizeof(uint16_t);
    }
    size += sizeof(uint32_t) + sizeof(int16_t) * 3 + sizeof(uint16_t) * 2;
  }
  if (pBuffer != nullptr)
    *((int32_t*)pBuffer) = numTriggers;

  *pSize = size;

  return true;
}

// load a list of triggers
bool eventLoadTriggerList(int32_t version, uint8_t* pBuffer, uint32_t* pSize)
{
  SCRIPT_CONTEXT* psContext;

  version = version;

  uint32_t size = 0;
  uint8_t* pPos = pBuffer;

  // get the number of triggers
  int32_t numTriggers = *((int32_t*)pPos);
  pPos += sizeof(int32_t);
  size += sizeof(int32_t);

  for (int32_t i = 0; i < numTriggers; i += 1)
  {
    uint32_t time = *((uint32_t*)pPos);
    pPos += sizeof(uint32_t);

    int32_t context = *((int16_t*)pPos);
    pPos += sizeof(int16_t);
    if (!eventFindContext(context, &psContext))
    {
      Fatal("eventLoadTriggerList: couldn't find context");
      return false;
    }

    int32_t type = *((int16_t*)pPos);
    pPos += sizeof(int16_t);

    int32_t trigger = *((int16_t*)pPos);
    pPos += sizeof(int16_t);

    uint32_t event = *((uint16_t*)pPos);
    pPos += sizeof(uint16_t);

    uint32_t offset = *((uint16_t*)pPos);
    pPos += sizeof(uint16_t);

    size += sizeof(uint32_t) + sizeof(int16_t) * 3 + sizeof(uint16_t) * 2;

    if (!eventLoadTrigger(time, psContext, type, trigger, event, offset))
      return false;
  }

  *pSize = size;

  return true;
}

// Save the state of the event system
bool eventSaveState(int32_t version, uint8_t** ppBuffer, uint32_t* pFileSize)
{
  uint32_t size;

  uint32_t totalSize = sizeof(EVENT_SAVE_HDR);

  // find the size of the context save
  if (!eventSaveContext(nullptr, &size))
    return false;
  totalSize += size;

  // find the size of the trigger save
  if (!eventSaveTriggerList(psTrigList, nullptr, &size))
    return false;
  totalSize += size;

  // find the size of the callback trigger save
  if (!eventSaveTriggerList(psCallbackList, nullptr, &size))
    return false;
  totalSize += size;

  // Allocate the buffer to save to
  auto pBuffer = static_cast<uint8_t*>(malloc(totalSize));
  if (pBuffer == nullptr)
  {
    Fatal("eventSaveState: out of memory");
    return false;
  }
  uint8_t* pPos = pBuffer;

  // set the header
  auto psHdr = (EVENT_SAVE_HDR*)pPos;
  psHdr->aFileType[0] = 'e';
  psHdr->aFileType[1] = 'v';
  psHdr->aFileType[2] = 'n';
  psHdr->aFileType[3] = 't';
  psHdr->version = version;

  pPos += sizeof(EVENT_SAVE_HDR);

  // save the contexts
  if (!eventSaveContext(pPos, &size))
    return false;
  pPos += size;

  // save the triggers
  if (!eventSaveTriggerList(psTrigList, pPos, &size))
    return false;
  pPos += size;

  // save the callback triggers
  if (!eventSaveTriggerList(psCallbackList, pPos, &size))
    return false;
  pPos += size;

  *ppBuffer = pBuffer;
  *pFileSize = totalSize;

  return true;
}

// Load the state of the event system
bool eventLoadState(uint8_t* pBuffer, uint32_t fileSize, bool bHashed)
{
  uint32_t size;

  uint8_t* pPos = pBuffer;
  uint32_t totalSize = 0;

  // Get the header
  auto psHdr = (EVENT_SAVE_HDR*)pPos;
  if (strncmp(psHdr->aFileType, "evnt", 4) != 0)
  {
    Fatal("eventLoadState: invalid file header");
    return false;
  }
  /*	if ((psHdr->version != 1) &&
      (psHdr->version != 2))
    {
      DBERROR(("eventLoadState: invalid file version"));
      return FALSE;
    }*/
  uint32_t version = psHdr->version;
  pPos += sizeof(EVENT_SAVE_HDR);
  totalSize += sizeof(EVENT_SAVE_HDR);

  // load the event contexts
  if (bHashed)
  {
    if (!eventLoadContextHashed(version, pPos, &size))
      return false;
  }
  else
  {
    if (!eventLoadContext(version, pPos, &size))
      return false;
  }

  pPos += size;
  totalSize += size;

  // load the normal triggers
  if (!eventLoadTriggerList(version, pPos, &size))
    return false;
  pPos += size;
  totalSize += size;

  // load the callback triggers
  if (!eventLoadTriggerList(version, pPos, &size))
    return false;
  pPos += size;
  totalSize += size;

  if (totalSize != fileSize)
  {
    Fatal("eventLoadState: corrupt save file");
    return false;
  }

  return true;
}
