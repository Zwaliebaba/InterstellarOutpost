#include "pch.h"
#include "ScriptVals.h"
#include "base.h"
#include "Group.h"
#include "Objects.h"
#include "Script.h"
#include "ScriptTabs.h"
#include "text.h"

// Keep all the loaded script contexts
using SCRV_STORE = struct _scrv_store
{
  SCRV_TYPE type;
  char* pIDString;
  SCRIPT_CONTEXT* psContext;

  struct _scrv_store* psNext;
};

// The list of script contexts
static SCRV_STORE* psContextStore = nullptr;

// keep a note of all base object pointers
#define MAX_BASEPOINTER		200
static INTERP_VAL* asBasePointers[MAX_BASEPOINTER];

// Initialize the script value module
BOOL scrvInitialize(void)
{
  psContextStore = nullptr;
  memset(asBasePointers, 0, sizeof(asBasePointers));

  return TRUE;
}

// Shut down the script value module
void scrvShutDown(void)
{
  while (psContextStore)
  {
    SCRV_STORE* psCurr = psContextStore;
    psContextStore = psContextStore->psNext;

    FREE(psCurr->pIDString);
    FREE(psCurr);
  }
}

// reset the script value module
void scrvReset(void)
{
  while (psContextStore)
  {
    SCRV_STORE* psCurr = psContextStore;
    psContextStore = psContextStore->psNext;

    FREE(psCurr->pIDString);
    FREE(psCurr);
  }

  psContextStore = nullptr;
  memset(asBasePointers, 0, sizeof(asBasePointers));
}

// Add a new context to the list
BOOL scrvAddContext(char* pID, SCRIPT_CONTEXT* psContext, SCRV_TYPE type)
{
  auto psNew = static_cast<SCRV_STORE*>(MALLOC(sizeof(SCRV_STORE)));
  if (!psNew)
  {
    DBERROR(("scrvAddContext: Out of memory"));
    return FALSE;
  }
  psNew->pIDString = static_cast<char*>(MALLOC(strlen(pID) + 1));
  if (!psNew->pIDString)
  {
    DBERROR(("scrvAddContext: Out of memory"));
    return FALSE;
  }
  strcpy(psNew->pIDString, pID);
  psNew->type = type;
  psNew->psContext = psContext;

  psNew->psNext = psContextStore;
  psContextStore = psNew;

  return TRUE;
}

// Add a new base pointer variable
BOOL scrvAddBasePointer(INTERP_VAL* psVal)
{
  for (SDWORD i = 0; i < MAX_BASEPOINTER; i++)
    if (asBasePointers[i] == nullptr)
    {
      asBasePointers[i] = psVal;
      return TRUE;
    }

  return FALSE;
}

// remove a base pointer from the list
void scrvReleaseBasePointer(INTERP_VAL* psVal)
{
  for (SDWORD i = 0; i < MAX_BASEPOINTER; i++)
    if (asBasePointers[i] == psVal)
    {
      asBasePointers[i] = nullptr;
      return;
    }
}

// Check all the base pointers to see if they have died
void scrvUpdateBasePointers(void)
{
  for (SDWORD i = 0; i < MAX_BASEPOINTER; i++)
    if (asBasePointers[i] != nullptr)
    {
      INTERP_VAL* psVal = asBasePointers[i];
      auto psObj = static_cast<BASE_OBJECT*>(psVal->v.oval);

      if (psObj && psObj->died && psObj->died != NOT_CURRENT_LIST)
        psVal->v.oval = nullptr;
    }
}

// create a group structure for a ST_GROUP variable
BOOL scrvNewGroup(INTERP_VAL* psVal)
{
  DROID_GROUP* psGroup;

  if (!grpCreate(&psGroup))
    return FALSE;

  // increment the refcount so the group doesn't get automatically freed when empty
  grpJoin(psGroup, nullptr);

  psVal->v.oval = psGroup;

  return TRUE;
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
BOOL scrvGetContext(char* pID, SCRIPT_CONTEXT** ppsContext)
{
  for (SCRV_STORE* psCurr = psContextStore; psCurr; psCurr = psCurr->psNext)
    if (strcmp(psCurr->pIDString, pID) == 0)
    {
      *ppsContext = psCurr->psContext;
      return TRUE;
    }

  DBERROR(("scrvGetContext: couldn't find context for id: %s", pID));
  return FALSE;
}

// Find a base object from it's id
BOOL scrvGetBaseObj(UDWORD id, BASE_OBJECT** ppsObj)
{
  BASE_OBJECT* psObj = getBaseObjFromId(id);
  *ppsObj = psObj;

  if (psObj == nullptr)
    return FALSE;
  return TRUE;
}

// Find a string from it's (string)id
BOOL scrvGetString(char* pStringID, char** ppString)
{
  UDWORD id;

  //get the ID for the string
  if (!strresGetIDNum(psStringRes, pStringID, &id))
  {
    DBERROR(("Cannot find the string id %s ", pStringID));
    return FALSE;
  }
  //get the string from the id
  *ppString = strresGetString(psStringRes, id);

  return TRUE;
}
