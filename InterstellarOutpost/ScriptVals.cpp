#include "pch.h"
#include "ScriptVals.h"
#include "base.h"
#include "Group.h"
#include "Objects.h"
#include "Script.h"
#include "ScriptTabs.h"
#include "text.h"

// Keep all the loaded script contexts
struct SCRV_STORE
{
  SCRV_TYPE type;
  char* pIDString;
  SCRIPT_CONTEXT* psContext;

  struct SCRV_STORE* psNext;
};

// The list of script contexts
static SCRV_STORE* psContextStore = nullptr;

// keep a note of all base object pointers
#define MAX_BASEPOINTER		200
static INTERP_VAL* asBasePointers[MAX_BASEPOINTER];

// Initialize the script value module
bool scrvInitialize(void)
{
  psContextStore = nullptr;
  std::fill(std::begin(asBasePointers), std::end(asBasePointers), nullptr);

  return true;
}

// Shut down the script value module
void scrvShutDown(void)
{
  while (psContextStore)
  {
    SCRV_STORE* psCurr = psContextStore;
    psContextStore = psContextStore->psNext;

    free(psCurr->pIDString);
    free(psCurr);
  }
}

// reset the script value module
void scrvReset(void)
{
  while (psContextStore)
  {
    SCRV_STORE* psCurr = psContextStore;
    psContextStore = psContextStore->psNext;

    free(psCurr->pIDString);
    free(psCurr);
  }

  psContextStore = nullptr;
  std::fill(std::begin(asBasePointers), std::end(asBasePointers), nullptr);
}

// Add a new context to the list
bool scrvAddContext(char* pID, SCRIPT_CONTEXT* psContext, SCRV_TYPE type)
{
  auto psNew = static_cast<SCRV_STORE*>(malloc(sizeof(SCRV_STORE)));
  if (!psNew)
  {
    Fatal("scrvAddContext: Out of memory");
    return false;
  }
  psNew->pIDString = static_cast<char*>(malloc(strlen(pID) + 1));
  if (!psNew->pIDString)
  {
    Fatal("scrvAddContext: Out of memory");
    return false;
  }
  strcpy(psNew->pIDString, pID);
  psNew->type = type;
  psNew->psContext = psContext;

  psNew->psNext = psContextStore;
  psContextStore = psNew;

  return true;
}

// Add a new base pointer variable
bool scrvAddBasePointer(INTERP_VAL* psVal)
{
  for (int32_t i = 0; i < MAX_BASEPOINTER; i++)
    if (asBasePointers[i] == nullptr)
    {
      asBasePointers[i] = psVal;
      return true;
    }

  return false;
}

// remove a base pointer from the list
void scrvReleaseBasePointer(INTERP_VAL* psVal)
{
  for (int32_t i = 0; i < MAX_BASEPOINTER; i++)
    if (asBasePointers[i] == psVal)
    {
      asBasePointers[i] = nullptr;
      return;
    }
}

// Check all the base pointers to see if they have died
void scrvUpdateBasePointers(void)
{
  for (int32_t i = 0; i < MAX_BASEPOINTER; i++)
    if (asBasePointers[i] != nullptr)
    {
      INTERP_VAL* psVal = asBasePointers[i];
      auto psObj = static_cast<BASE_OBJECT*>(psVal->v.oval);

      if (psObj && psObj->died && psObj->died != NOT_CURRENT_LIST)
        psVal->v.oval = nullptr;
    }
}

// create a group structure for a ST_GROUP variable
bool scrvNewGroup(INTERP_VAL* psVal)
{
  DROID_GROUP* psGroup;

  if (!grpCreate(&psGroup))
    return false;

  // increment the refcount so the group doesn't get automatically freed when empty
  grpJoin(psGroup, nullptr);

  psVal->v.oval = psGroup;

  return true;
}

// release a ST_GROUP variable
void scrvReleaseGroup(INTERP_VAL* psVal)
{
  auto psGroup = static_cast<DROID_GROUP*>(psVal->v.oval);
  grpReset(psGroup);

  ASSERT_TEXT(psGroup->refCount == 1, "scrvReleaseGroup: ref count is wrong");

  // do a final grpLeave to free the group
  grpLeave(psGroup, nullptr);
}

// Get a context from the list
bool scrvGetContext(char* pID, SCRIPT_CONTEXT** ppsContext)
{
  for (SCRV_STORE* psCurr = psContextStore; psCurr; psCurr = psCurr->psNext)
    if (strcmp(psCurr->pIDString, pID) == 0)
    {
      *ppsContext = psCurr->psContext;
      return true;
    }

  Fatal("scrvGetContext: couldn't find context for id: {}", pID);
  return false;
}

// Find a base object from it's id
bool scrvGetBaseObj(uint32_t id, BASE_OBJECT** ppsObj)
{
  BASE_OBJECT* psObj = getBaseObjFromId(id);
  *ppsObj = psObj;

  if (psObj == nullptr)
    return false;
  return true;
}

// Find a string from it's (string)id
bool scrvGetString(char* pStringID, char** ppString)
{
  uint32_t id;

  //get the ID for the string
  if (!strresGetIDNum(psStringRes, pStringID, &id))
  {
    Fatal("Cannot find the string id {} ", pStringID);
    return false;
  }
  //get the string from the id
  *ppString = strresGetString(psStringRes, id);

  return true;
}
