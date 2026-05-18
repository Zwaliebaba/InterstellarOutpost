#include "pch.h"
#include "Event.h"
#include "Interp.h"
#include "Script.h"
#include "Stack.h"
#include <new>

// event tracing printf's
#define DEBUG_GROUP0

// array to store release functions
static VAL_CREATE_FUNC* asCreateFuncs;
static VAL_RELEASE_FUNC* asReleaseFuncs;
static int32_t numFuncs;

// The list of currently active triggers
ACTIVE_TRIGGER* psTrigList;

// The list of callback triggers
ACTIVE_TRIGGER* psCallbackList;

// The new triggers added this loop
static ACTIVE_TRIGGER* psAddedTriggers;

// The trigger which is currently firing
static ACTIVE_TRIGGER* psFiringTrigger;
static bool triggerChanged;
static uint32_t updateTime;

// The currently allocated contexts
SCRIPT_CONTEXT* psContList;

// The current event trace level
static int32_t eventTraceLevel = 3;

// print info on trigger
#ifdef _DEBUG
#define DB_TRIGINF(psTrigger, level)\
	if (eventTraceLevel >= (level)) \
		eventPrintTriggerInfo(psTrigger)
#else
#define DB_TRIGINF(psTrigger, level)
#endif

// event tracing printf
#ifdef _DEBUG
#define DB_TRACE(x, level) \
	if (eventTraceLevel >= (level)) \
		DebugTrace x
#else
#define DB_TRACE(x,level)
#endif

// Initialize a trigger
static bool eventInitTrigger(ACTIVE_TRIGGER** ppsTrigger, SCRIPT_CONTEXT* psContext, uint32_t event, int32_t trigger, uint32_t currTime);

// Add a trigger to the list in order
static void eventAddTrigger(ACTIVE_TRIGGER* psTrigger);

// Free up a trigger
static void eventFreeTrigger(ACTIVE_TRIGGER* psTrigger);

//resets the event timer - updateTime
void eventTimeReset(uint32_t initTime) { updateTime = initTime; }

/* Initialize the event system */
bool eventInitialize(EVENT_INIT* psInit)
{
  psTrigList = nullptr;
  psCallbackList = nullptr;
  psContList = nullptr;
  eventTraceLevel = 0;
  asCreateFuncs = nullptr;
  asReleaseFuncs = nullptr;
  numFuncs = 0;
  return true;
}

// reset the event system
void eventReset(void)
{
  ACTIVE_TRIGGER* psCurr;
#ifdef _DEBUG
  int32_t count = 0;
#endif

  // Free any active triggers and their context's
  while (psTrigList)
  {
    psCurr = psTrigList;
    psTrigList = psTrigList->psNext;
#ifdef _DEBUG
    if (!psCurr->psContext->release)
      count += 1;
#endif
    eventRemoveContext(psCurr->psContext);
    delete psCurr;
  }
  // Free any active callback triggers and their context's
  while (psCallbackList)
  {
    psCurr = psCallbackList;
    psCallbackList = psCallbackList->psNext;
#ifdef _DEBUG
    if (!psCurr->psContext->release)
      count += 1;
#endif
    eventRemoveContext(psCurr->psContext);
    delete psCurr;
  }

  // Now free any context's that are left
  while (psContList)
  {
#ifdef _DEBUG
    if (!psContList->release)
      count += 1;
#endif
    eventRemoveContext(psContList);
  }

#ifdef _DEBUG
  if (count > 0)
    DebugTrace("eventReset: {} contexts still allocated at shutdown\n", count);
#endif
}

// Shutdown the event system
void eventShutDown(void)
{
  eventReset();

  if (asCreateFuncs)
    free(asCreateFuncs);
  if (asReleaseFuncs)
    free(asReleaseFuncs);
}

// get the trigger id string
const char* eventGetTriggerID(SCRIPT_CODE* psCode, int32_t trigger)
{
  static char aIDNum[255];
  TRIGGER_TYPE type;

  if ((trigger >= 0) && (trigger < psCode->numTriggers))
    type = static_cast<TRIGGER_TYPE>(psCode->psTriggerData[trigger].type);
  else
    return "INACTIVE";

  auto pTrigType = "UNKNOWN";
  switch (type)
  {
    case TR_INIT:
      pTrigType = "INIT";
      break;
    case TR_CODE:
      pTrigType = "CODE";
      break;
    case TR_WAIT:
      pTrigType = "WAIT";
      break;
    case TR_EVERY:
      pTrigType = "EVERY";
      break;
    case TR_PAUSE:
      pTrigType = "PAUSE";
      break;
    default:
      if (asScrCallbackTab)
        pTrigType = asScrCallbackTab[type - TR_CALLBACKSTART].pIdent;
      break;
  }

  if (psCode->psDebug == nullptr || type != TR_CODE)
    sprintf(aIDNum, "%d (%s)", trigger, pTrigType);
  else
  {
    auto pID = "NOT FOUND";
    for (int32_t i = 0; i < psCode->debugEntries; i++)
      if (psCode->psDebug[i].offset == psCode->pTriggerTab[trigger])
      {
        pID = psCode->psDebug[i].pLabel;
        break;
      }
    sprintf(aIDNum, "%s (%s)", pID, pTrigType);
  }

  return aIDNum;
}

// get the event id string
const char* eventGetEventID(SCRIPT_CODE* psCode, int32_t event)
{
  static char aIDNum[255];

  if ((psCode->psDebug == nullptr) || (event < 0) || (event > psCode->numEvents))
  {
    sprintf(aIDNum, "%d", event);
    return aIDNum;
  }

  auto pID = "NOT FOUND";
  for (int32_t i = 0; i < psCode->debugEntries; i++)
    if (psCode->psDebug[i].offset == psCode->pEventTab[event])
    {
      pID = psCode->psDebug[i].pLabel;
      break;
    }

  return pID;
}

// Print out all the info available about a trigger
void eventPrintTriggerInfo(ACTIVE_TRIGGER* psTrigger)
{
  SCRIPT_CODE* psCode = psTrigger->psContext->psCode;

  // find the debug info for the trigger
  const char* pTrigLab = eventGetTriggerID(psCode, psTrigger->trigger);
  // find the debug info for the event
  const char* pEventLab = eventGetEventID(psCode, psTrigger->event);

  DebugTrace("trigger {} at {} -> {}", pTrigLab, psTrigger->testTime, pEventLab);
  if (psTrigger->offset != 0)
    DebugTrace(" {}", psTrigger->offset);
}

// Initialize the create/release function array - specify the maximum value type
bool eventInitValueFuncs(int32_t maxType)
{
  ASSERT_TEXT(asReleaseFuncs == NULL, "eventInitValueFuncs: array already initialised");

  asCreateFuncs = static_cast<VAL_CREATE_FUNC*>(malloc(sizeof(VAL_CREATE_FUNC) * maxType));
  if (!asCreateFuncs)
  {
    Fatal("eventInitValueFuncs: Out of memory");
    return false;
  }
  asReleaseFuncs = static_cast<VAL_RELEASE_FUNC*>(malloc(sizeof(VAL_RELEASE_FUNC) * maxType));
  if (!asReleaseFuncs)
  {
    Fatal("eventInitValueFuncs: Out of memory");
    return false;
  }

  memset(asCreateFuncs, 0, sizeof(VAL_CREATE_FUNC) * maxType);
  memset(asReleaseFuncs, 0, sizeof(VAL_RELEASE_FUNC) * maxType);
  numFuncs = maxType;

  return true;
}

// Add a new value create function
bool eventAddValueCreate(INTERP_TYPE type, VAL_CREATE_FUNC create)
{
  if (type >= numFuncs)
  {
    Fatal("eventAddValueCreate: type out of range");
    return false;
  }

  asCreateFuncs[type] = create;

  return true;
}

// Add a new value release function
bool eventAddValueRelease(INTERP_TYPE type, VAL_RELEASE_FUNC release)
{
  if (type >= numFuncs)
  {
    Fatal("eventAddValueRelease: type out of range");
    return false;
  }

  asReleaseFuncs[type] = release;

  return true;
}

// Create a new context for a script
bool eventNewContext(SCRIPT_CODE* psCode, CONTEXT_RELEASE release, SCRIPT_CONTEXT** ppsContext)
{
  SCRIPT_CONTEXT* psContext;
  int32_t type, i;
  VAL_CHUNK* psNewChunk,* psNextChunk;

  // Get a new context
  psContext = new(std::nothrow) SCRIPT_CONTEXT();
  if (!psContext)
    return false;

  // Initialize the context
  psContext->psCode = psCode;
  psContext->triggerCount = 0;
  psContext->release = static_cast<CONTEXT_RELEASE>(release == CR_RELEASE ? true : false);
  psContext->psGlobals = nullptr;
  psContext->id = -1;		// only used by the save game
  int32_t val = psCode->numGlobals + psCode->arraySize - 1;
  int32_t arrayNum = psCode->numArrays - 1;
  int32_t arraySize = 1;
  if (psCode->numArrays > 0)
    for (i = 0; i < psCode->psArrayInfo[arrayNum].dimensions; i++)
      arraySize *= psCode->psArrayInfo[arrayNum].elements[i];
  while (val >= 0)
  {
    psNewChunk = new(std::nothrow) VAL_CHUNK();
    if (!psNewChunk)
    {
      for (psNewChunk = psContext->psGlobals; psNewChunk; psNewChunk = psNextChunk)
      {
        psNextChunk = psNewChunk->psNext;
        delete psNewChunk;
      }
      delete psContext;
      return false;
    }

    // Set the value types
    int32_t storeIndex = val % CONTEXT_VALS;
    while (storeIndex >= 0)
    {
      if (val >= psCode->numGlobals)
        type = psCode->psArrayInfo[arrayNum].type;
      else
        type = psCode->pGlobals[val];
      psNewChunk->asVals[storeIndex].type = static_cast<INTERP_TYPE>(type);
      psNewChunk->asVals[storeIndex].v.ival = 0;
      if (asCreateFuncs != nullptr && type < numFuncs && asCreateFuncs[type])
        if (!asCreateFuncs[type](psNewChunk->asVals + storeIndex))
        {
          delete psNewChunk;
          for (psNewChunk = psContext->psGlobals; psNewChunk; psNewChunk = psNextChunk)
          {
            psNextChunk = psNewChunk->psNext;
            delete psNewChunk;
          }
          delete psContext;
          return false;
        }
      storeIndex -= 1;
      val -= 1;
      arraySize -= 1;
      if (arraySize <= 0)
      {
        // finished this array
        arrayNum -= 1;
        if (arrayNum >= 0)
        {
          // calculate the next array size
          arraySize = 1;
          for (i = 0; i < psCode->psArrayInfo[arrayNum].dimensions; i++)
            arraySize *= psCode->psArrayInfo[arrayNum].elements[i];
        }
      }
    }
    psNewChunk->psNext = psContext->psGlobals;
    psContext->psGlobals = psNewChunk;
  }
  psContext->psNext = psContList;
  psContList = psContext;

  *ppsContext = psContext;

  return true;
}

// Copy a context, including variable values
bool eventCopyContext(SCRIPT_CONTEXT* psContext, SCRIPT_CONTEXT** ppsNew)
{
  SCRIPT_CONTEXT* psNew;

  
  // Get a new context
  if (!eventNewContext(psContext->psCode, psContext->release, &psNew))
    return false;

  // Now copy the values over
  VAL_CHUNK* psChunk = psNew->psGlobals;
  VAL_CHUNK* psOChunk = psContext->psGlobals;
  while (psChunk)
  {
    for (int32_t val = 0; val < CONTEXT_VALS; val++)
      psChunk->asVals[val].v.ival = psOChunk->asVals[val].v.ival;
    psChunk = psChunk->psNext;
    psOChunk = psOChunk->psNext;
  }

  *ppsNew = psNew;

  return true;
}

// Add a new object to the trigger system
// Time is the application time at which all the triggers are to be started
bool eventRunContext(SCRIPT_CONTEXT* psContext, uint32_t time)
{
  ACTIVE_TRIGGER* psTrigger;

  
  // Now setup all the triggers
  psContext->triggerCount = 0;
  SCRIPT_CODE* psCode = psContext->psCode;
  for (int32_t event = 0; event < psCode->numEvents; event++)
    if (psCode->pEventLinks[event] >= 0)
    {
      // See if this is an init event
      TRIGGER_DATA* psData = psCode->psTriggerData + psCode->pEventLinks[event];
      if (psData->type == TR_INIT)
      {
        if (!interpRunScript(psContext, IRT_EVENT, event, 0))
          return false;
      }
      else
      {
        if (!eventInitTrigger(&psTrigger, psContext, event, psCode->pEventLinks[event], time))
          return false;
        eventAddTrigger(psTrigger);
        DB_TRACE(("added "), 2);
        DB_TRIGINF(psTrigger, 2);
        DB_TRACE(("\n"), 2);
      }
    }

  return true;
}

// Remove an object from the event system
void eventRemoveContext(SCRIPT_CONTEXT* psContext)
{
  ACTIVE_TRIGGER* psCurr,* psPrev = nullptr,* psNext;
  VAL_CHUNK* psCChunk,* psNChunk;
  SCRIPT_CONTEXT* psCCont,* psPCont = nullptr;

  // Get rid of all it's triggers
  while (psTrigList && psTrigList->psContext == psContext)
  {
    psNext = psTrigList->psNext;
    eventFreeTrigger(psTrigList);
    psTrigList = psNext;
  }
  for (psCurr = psTrigList; psCurr; psCurr = psNext)
  {
    psNext = psCurr->psNext;
    if (psCurr->psContext == psContext)
    {
      eventFreeTrigger(psCurr);
      psPrev->psNext = psNext;
    }
    else
      psPrev = psCurr;
  }
  // Get rid of all it's callback triggers
  while (psCallbackList && psCallbackList->psContext == psContext)
  {
    psNext = psCallbackList->psNext;
    eventFreeTrigger(psCallbackList);
    psCallbackList = psNext;
  }
  for (psCurr = psCallbackList; psCurr; psCurr = psNext)
  {
    psNext = psCurr->psNext;
    if (psCurr->psContext == psContext)
    {
      eventFreeTrigger(psCurr);
      psPrev->psNext = psNext;
    }
    else
      psPrev = psCurr;
  }

  // Call the release function for all the values
  if (asReleaseFuncs != nullptr)
  {
    psCChunk = psContext->psGlobals;
    int32_t chunkStart = 0;
    for (int32_t i = 0; i < psContext->psCode->numGlobals; i++)
    {
      if (i - chunkStart >= CONTEXT_VALS)
      {
        chunkStart += CONTEXT_VALS;
        psCChunk = psCChunk->psNext;
        ASSERT_TEXT(psCChunk != NULL, "eventRemoveContext: not enough value chunks");
      }
      INTERP_VAL* psVal = psCChunk->asVals + (i - chunkStart);
      if (psVal->type < numFuncs && asReleaseFuncs[psVal->type] != nullptr)
        asReleaseFuncs[psVal->type](psVal);
    }
  }

  // Free it's variables
  for (psCChunk = psContext->psGlobals; psCChunk; psCChunk = psNChunk)
  {
    psNChunk = psCChunk->psNext;
    delete psCChunk;
  }

  // Remove it from the context list
  if (psContext == psContList)
  {
    psCCont = psContList;
    psContList = psContList->psNext;
    delete psCCont;
  }
  else
  {
    for (psCCont = psContList; psCCont && psCCont != psContext; psCCont = psCCont->psNext)
      psPCont = psCCont;
    if (psCCont)
    {
      psPCont->psNext = psCCont->psNext;
      delete psContext;
    }
    else
      Fatal("eventRemoveContext: context not found");
  }
}

// Get the value pointer for a variable index
bool eventGetContextVal(SCRIPT_CONTEXT* psContext, uint32_t index, INTERP_VAL** ppsVal)
{
  // Find the chunk for the variable
  VAL_CHUNK* psChunk = psContext->psGlobals;
  while (psChunk && index >= CONTEXT_VALS)
  {
    index -= CONTEXT_VALS;
    psChunk = psChunk->psNext;
  }
  if (!psChunk)
  {
    Fatal("eventGetContextVal: Variable not found");
    return false;
  }

  *ppsVal = psChunk->asVals + index;

  return true;
}

// Set a global variable value for a context
bool eventSetContextVar(SCRIPT_CONTEXT* psContext, uint32_t index, INTERP_TYPE type, uint32_t data)
{
  INTERP_VAL* psVal;

  if (!eventGetContextVal(psContext, index, &psVal))
    return false;

  if (psVal->type != type)
  {
    Fatal("eventSetContextVar: Variable type mismatch");
    return false;
  }

  // Store the data
  psVal->v.ival = static_cast<int32_t>(data);

  return true;
}

// Add a trigger to the list in order
static void eventAddTrigger(ACTIVE_TRIGGER* psTrigger)
{
  ACTIVE_TRIGGER* psCurr,* psPrev = nullptr;
  uint32_t testTime = psTrigger->testTime;

  if (psTrigger->type >= TR_CALLBACKSTART)
  {
    // Add this to the callback trigger list
    if (psCallbackList == nullptr)
    {
      psTrigger->psNext = nullptr;
      psCallbackList = psTrigger;
    }
    else if (psTrigger->type <= psCallbackList->type)
    {
      psTrigger->psNext = psCallbackList;
      psCallbackList = psTrigger;
    }
    else
    {
      for (psCurr = psCallbackList; psCurr && psCurr->type < psTrigger->type; psCurr = psCurr->psNext)
        psPrev = psCurr;
      psTrigger->psNext = psPrev->psNext;
      psPrev->psNext = psTrigger;
    }
  }
  else if (psTrigList == nullptr)
  {
    psTrigger->psNext = nullptr;
    psTrigList = psTrigger;
  }
  else if (testTime <= psTrigList->testTime)
  {
    psTrigger->psNext = psTrigList;
    psTrigList = psTrigger;
  }
  else
  {
    for (psCurr = psTrigList; psCurr && psCurr->testTime < testTime; psCurr = psCurr->psNext)
      psPrev = psCurr;
    psTrigger->psNext = psPrev->psNext;
    psPrev->psNext = psTrigger;
  }
}

// Initialize a trigger
static bool eventInitTrigger(ACTIVE_TRIGGER** ppsTrigger, SCRIPT_CONTEXT* psContext, uint32_t event, int32_t trigger, uint32_t currTime)
{
  ACTIVE_TRIGGER* psNewTrig;

  ASSERT_TEXT(event < psContext->psCode->numEvents, "eventAddTrigger: Event out of range");
  ASSERT_TEXT(trigger < psContext->psCode->numTriggers, "eventAddTrigger: Trigger out of range");
  if (trigger == -1)
    return false;

  // Get a trigger object
  psNewTrig = new(std::nothrow) ACTIVE_TRIGGER();
  if (!psNewTrig)
    return false;

  // Initialize the trigger
  psNewTrig->psContext = psContext;
  psContext->triggerCount += 1;
  TRIGGER_DATA* psTrigData = psContext->psCode->psTriggerData + trigger;
  uint32_t testTime = currTime + psTrigData->time;
  psNewTrig->testTime = testTime;
  psNewTrig->trigger = static_cast<int16_t>(trigger);
  psNewTrig->type = static_cast<int16_t>(psTrigData->type);
  psNewTrig->event = static_cast<uint16_t>(event);
  psNewTrig->offset = 0;

  *ppsTrigger = psNewTrig;

  return true;
}

// Load a trigger into the system from a save game
bool eventLoadTrigger(uint32_t time, SCRIPT_CONTEXT* psContext, int32_t type, int32_t trigger, uint32_t event, uint32_t offset)
{
  ACTIVE_TRIGGER* psNewTrig;

  ASSERT_TEXT(event < psContext->psCode->numEvents, "eventLoadTrigger: Event out of range");
  ASSERT_TEXT(trigger < psContext->psCode->numTriggers, "eventLoadTrigger: Trigger out of range");

  // Get a trigger object
  psNewTrig = new(std::nothrow) ACTIVE_TRIGGER();
  if (!psNewTrig)
  {
    Fatal("eventLoadTrigger: out of memory");
    return false;
  }

  // Initialize the trigger
  psNewTrig->psContext = psContext;
  psContext->triggerCount += 1;
  TRIGGER_DATA* psTrigData = psContext->psCode->psTriggerData + trigger;
  psNewTrig->testTime = time;
  psNewTrig->trigger = static_cast<int16_t>(trigger);
  psNewTrig->type = static_cast<int16_t>(type);
  psNewTrig->event = static_cast<uint16_t>(event);
  psNewTrig->offset = static_cast<uint16_t>(offset);

  eventAddTrigger(psNewTrig);

  return true;
}

// add a TR_PAUSE trigger to the event system.
bool eventAddPauseTrigger(SCRIPT_CONTEXT* psContext, uint32_t event, uint32_t offset, uint32_t time)
{
  ACTIVE_TRIGGER* psNewTrig;
  int32_t trigger;

  ASSERT_TEXT(event < psContext->psCode->numEvents, "eventAddTrigger: Event out of range");

  // Get a trigger object
  psNewTrig = new(std::nothrow) ACTIVE_TRIGGER();
  if (!psNewTrig)
    return false;

  // figure out what type of trigger will go into the system when the pause
  // finishes
  switch (psFiringTrigger->type)
  {
    case TR_WAIT:
      // fired by a wait trigger, no trigger to replace it
      trigger = -1;
      break;
    case TR_PAUSE:
      // fired by a pause trigger, use the trigger stored with it
      trigger = psFiringTrigger->trigger;
      break;
    default:
      // just store the trigger that fired
      trigger = psFiringTrigger->trigger;
      break;
  }

  // Initialize the trigger
  psNewTrig->psContext = psContext;
  psContext->triggerCount += 1;
  psNewTrig->testTime = updateTime + time;
  psNewTrig->trigger = static_cast<int16_t>(trigger);
  psNewTrig->type = TR_PAUSE;
  psNewTrig->event = static_cast<uint16_t>(event);
  psNewTrig->offset = static_cast<uint16_t>(offset);

  // store the new trigger
  psNewTrig->psNext = psAddedTriggers;
  psAddedTriggers = psNewTrig;

  // tell the event system the trigger has been changed
  triggerChanged = true;

  return true;
}

// Free up a trigger
static void eventFreeTrigger(ACTIVE_TRIGGER* psTrigger)
{
  if (psTrigger->psContext->release && psTrigger->psContext->triggerCount <= 1)
    // Free the context as well
    eventRemoveContext(psTrigger->psContext);
  delete psTrigger;
}

// Activate a callback trigger
void eventFireCallbackTrigger(TRIGGER_TYPE callback)
{
  ACTIVE_TRIGGER* psCurr,* psNext;
  TRIGGER_DATA* psTrigDat;
  int32_t fired;

  if (interpProcessorActive())
  {
    Fatal("eventFireCallbackTrigger: script interpreter is already running");
    return;
  }

  //this can be called from eventProcessTriggers and so will wipe out all the current added ones
  //psAddedTriggers = NULL;
  ACTIVE_TRIGGER* psPrev = nullptr;
  for (psCurr = psCallbackList; psCurr && psCurr->type <= callback; psCurr = psNext)
  {
    psNext = psCurr->psNext;
    if (psCurr->type == callback)
    {
      // see if the callback should be fired
      fired = false;
      if (psCurr->type != TR_PAUSE)
      {
        ASSERT_TEXT(psCurr->trigger >= 0 && psCurr->trigger < psCurr->psContext->psCode->numTriggers, "eventFireCallbackTrigger: invalid trigger number"
               );
        psTrigDat = psCurr->psContext->psCode->psTriggerData + psCurr->trigger;
      }
      else
        psTrigDat = nullptr;
      if (psTrigDat && psTrigDat->code)
      {
        if (!interpRunScript(psCurr->psContext, IRT_TRIGGER, psCurr->trigger, 0))
        {
          Fatal("eventFireCallbackTrigger: trigger %s: code failed", eventGetTriggerID(psCurr->psContext->psCode, psCurr->trigger));
          psPrev = psCurr;
          continue;
        }
        if (!stackPopParams(1, VAL_BOOL, &fired))
        {
          Fatal("eventFireCallbackTrigger: trigger %s: code failed", eventGetTriggerID(psCurr->psContext->psCode, psCurr->trigger));
          psPrev = psCurr;
          continue;
        }
      }
      else
        fired = true;

      // run the event
      if (fired)
      {
        DB_TRIGINF(psCurr, 1);
        DB_TRACE((" fired\n"), 1);

        // remove the trigger from the list
        if (psPrev == nullptr)
          psCallbackList = psCallbackList->psNext;
        else
          psPrev->psNext = psNext;

        triggerChanged = false;
        psFiringTrigger = psCurr;
        if (!interpRunScript(psCurr->psContext, IRT_EVENT, psCurr->event, psCurr->offset)) // this could set triggerChanged
          Fatal("eventFireCallbackTrigger: event %s: code failed", eventGetEventID(psCurr->psContext->psCode, psCurr->event));
        if (triggerChanged)
        // don't need to add the trigger again - just free it
          eventFreeTrigger(psCurr);
        else
        {
          // make sure the trigger goes back into the system
          psFiringTrigger->psNext = psAddedTriggers;
          psAddedTriggers = psFiringTrigger;
        }
      }
      else
        psPrev = psCurr;
    }
    else
      psPrev = psCurr;
  }

  // Now add all the new triggers
  for (psCurr = psAddedTriggers; psCurr; psCurr = psNext)
  {
    psNext = psCurr->psNext;
    eventAddTrigger(psCurr);
  }
  //clear out after added them all
  psAddedTriggers = nullptr;
}

// Run a trigger
static bool eventFireTrigger(ACTIVE_TRIGGER* psTrigger)
{
  INTERP_VAL sResult;

  bool fired = false;

  // If this is a code trigger see if it fires
  if (psTrigger->type == TR_CODE)
  {
    // Run the trigger
    if (!interpRunScript(psTrigger->psContext, IRT_TRIGGER, psTrigger->trigger, 0))
    {
      Fatal("eventFireTrigger: trigger {}: code failed", eventGetTriggerID(psTrigger->psContext->psCode, psTrigger->trigger));
      return false;
    }
    // Get the result
    sResult.type = VAL_BOOL;
    if (!stackPopType(&sResult))
      return false;
    fired = sResult.v.bval;
  }
  else
    fired = true;

  // If it fired run the event
  if (fired)
  {
    DB_TRIGINF(psTrigger, 1);
    DB_TRACE((" fired\n"), 1);
    if (!interpRunScript(psTrigger->psContext, IRT_EVENT, psTrigger->event, psTrigger->offset))
    {
      Fatal("eventFireTrigger: event %s: code failed", eventGetEventID(psTrigger->psContext->psCode, psTrigger->event));
    }
  }
#ifdef _DEBUG
  else
  {
    DB_TRIGINF(psTrigger, 3);
    DB_TRACE(("\n"), 3);
  }
#endif

  return true;
}

// Process all the currently active triggers
void eventProcessTriggers(uint32_t currTime)
{
  ACTIVE_TRIGGER* psCurr,* psNext,* psNew;

  // Process all the current triggers
  psAddedTriggers = nullptr;
  updateTime = currTime;
  while (psTrigList && psTrigList->testTime <= currTime)
  {
    psCurr = psTrigList;
    psTrigList = psTrigList->psNext;

    // Store the trigger so that I can tell if the event changes
    // the trigger assigned to it
    psFiringTrigger = psCurr;
    triggerChanged = false;

    // Run the trigger
    if (eventFireTrigger(psCurr))	// This might set triggerChanged
    {
      if (triggerChanged || psCurr->type == TR_WAIT)
        // remove the trigger
        eventFreeTrigger(psCurr);
      else if (psCurr->type == TR_PAUSE)
      {
        // restarted a paused event - replace the old trigger
        if (psCurr->trigger != -1)
          if (eventInitTrigger(&psNew, psCurr->psContext, psCurr->event, psCurr->trigger, updateTime))
          {
            psNew->psNext = psAddedTriggers;
            psAddedTriggers = psNew;
          }

        // remove the TR_PAUSE trigger
        eventFreeTrigger(psCurr);
      }
      else
      {
        // Add the trigger again
        TRIGGER_DATA* psData = psCurr->psContext->psCode->psTriggerData + psCurr->trigger;
        psCurr->testTime = currTime + psData->time;
        psCurr->psNext = psAddedTriggers;
        psAddedTriggers = psCurr;
      }
    }
  }

  // Now add all the new triggers
  for (psCurr = psAddedTriggers; psCurr; psCurr = psNext)
  {
    psNext = psCurr->psNext;
    eventAddTrigger(psCurr);
  }
  //clear out after added them all
  psAddedTriggers = nullptr;
}

// remove a trigger from a list
void eventRemoveTriggerFromList(ACTIVE_TRIGGER** ppsList, SCRIPT_CONTEXT* psContext, int32_t event, int32_t* pTrigger)
{
  ACTIVE_TRIGGER* psCurr,* psPrev = nullptr;

  if (((*ppsList) != nullptr) && (*ppsList)->event == event && (*ppsList)->psContext == psContext)
  {
    if ((*ppsList)->type == TR_PAUSE)
    {
      // pause trigger, don't remove it,
      // just note the type for when the pause finishes
      (*ppsList)->trigger = static_cast<int16_t>(*pTrigger);
      *pTrigger = -1;
    }
    else
    {
      psCurr = *ppsList;
      *ppsList = (*ppsList)->psNext;
      delete psCurr;
    }
  }
  else
  {
    for (psCurr = *ppsList; psCurr; psCurr = psCurr->psNext)
    {
      if (psCurr->event == event && psCurr->psContext == psContext)
        break;
      psPrev = psCurr;
    }
    if (psCurr && psCurr->type == TR_PAUSE)
    {
      // pause trigger, don't remove it,
      // just note the type for when the pause finishes
      psCurr->trigger = static_cast<int16_t>(*pTrigger);
      *pTrigger = -1;
    }
    else if (psCurr)
    {
      psPrev->psNext = psCurr->psNext;
      delete psCurr;
    }
  }
}

// Change the trigger assigned to an event - to be called from script functions
bool eventSetTrigger(void)
{
  ACTIVE_TRIGGER* psTrigger;
  uint32_t event;
  int32_t trigger;

  if (!stackPopParams(2, VAL_EVENT, &event, VAL_TRIGGER, &trigger))
    return false;

  DB_TRACE(("eventSetTrigger %s %s\n", eventGetEventID(psFiringTrigger->psContext->psCode, event), eventGetTriggerID(psFiringTrigger->psContext->
             psCode, trigger)), 2);

  // See if this is the event that is running
  SCRIPT_CONTEXT* psContext = psFiringTrigger->psContext;
  if (psFiringTrigger->event == event)
    triggerChanged = true;
  else
  {
    // Remove any old trigger from the list
    eventRemoveTriggerFromList(&psTrigList, psContext, event, &trigger);
    eventRemoveTriggerFromList(&psCallbackList, psContext, event, &trigger);
    eventRemoveTriggerFromList(&psAddedTriggers, psContext, event, &trigger);
    /*		if (psTrigList &&
          psTrigList->event == event &&
          psTrigList->psContext == psContext)
        {
          if (psTrigList->type == TR_PAUSE)
          {
            // pause trigger, don't remove it,
            // just note the type for when the pause finishes
            psTrigList->trigger = (SWORD)trigger;
            trigger = -1;
          }
          else
          {
            psCurr = psTrigList;
            psTrigList = psTrigList->psNext;
            HEAP_FREE(psTrigHeap, psCurr);
          }
        }
        else
        {
          for(psCurr=psTrigList; psCurr; psCurr=psCurr->psNext)
          {
            if (psCurr->event == event &&
              psTrigList->psContext == psContext)
            {
              break;
            }
            psPrev = psCurr;
          }
          if (psCurr && psCurr->type == TR_PAUSE)
          {
            // pause trigger, don't remove it,
            // just note the type for when the pause finishes
            psCurr->trigger = (SWORD)trigger;
            trigger = -1;
          }
          else if (psCurr)
          {
            psPrev->psNext = psCurr->psNext;
            HEAP_FREE(psTrigHeap, psCurr);
          }
        }
        // Remove any old callback trigger from the list
        if (psCallbackList && psCallbackList->event == event &&
          psCallbackList->psContext == psContext)
        {
          psCurr = psCallbackList;
          psCallbackList = psCallbackList->psNext;
          HEAP_FREE(psTrigHeap, psCurr);
        }
        else
        {
          for(psCurr=psCallbackList; psCurr; psCurr=psCurr->psNext)
          {
            if (psCurr->psContext == psContext &&
              psCurr->event == event)
            {
              break;
            }
            psPrev = psCurr;
          }
          if (psCurr)
          {
            psPrev->psNext = psCurr->psNext;
            HEAP_FREE(psTrigHeap, psCurr);
          }
        }*/
  }

  // Create a new trigger if necessary
  if (trigger >= 0)
  {
    if (!eventInitTrigger(&psTrigger, psFiringTrigger->psContext, event, trigger, updateTime))
      return false;
    psTrigger->psNext = psAddedTriggers;
    psAddedTriggers = psTrigger;
  }

  return true;
}

// set the event tracing level - to be called from script functions
bool eventSetTraceLevel(void)
{
  int32_t level;

  if (!stackPopParams(1, VAL_INT, &level))
    return false;

  if (level < 0)
    level = 0;
  if (level > 3)
    level = 3;

  eventTraceLevel = level;

  return true;
}
