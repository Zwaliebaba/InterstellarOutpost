#include "pch.h"
#include "ScriptVals.h"
#include "BaseObj.h"
#include "Group.h"
#include "Script.h"
#include "objmem.h"
#include "text.h"

// Keep all the loaded script contexts
typedef struct _scrv_store
{
  SCRV_TYPE type;
  STRING* pIDString;
  SCRIPT_CONTEXT* psContext;

  struct _scrv_store* psNext;
} SCRV_STORE;

// The list of script contexts
static SCRV_STORE* psContextStore = NULL;

// keep a note of all base object pointers
#define MAX_BASEPOINTER		200
static INTERP_VAL* asBasePointers[MAX_BASEPOINTER];

// Initialize the script value module
BOOL scrvInitialize(void)
{
  psContextStore = NULL;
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

  psContextStore = NULL;
  memset(asBasePointers, 0, sizeof(asBasePointers));
}

// Add a new context to the list
BOOL scrvAddContext(const STRING* pID, SCRIPT_CONTEXT* psContext, const SCRV_TYPE type)
{
  SCRV_STORE* psNew = malloc(sizeof(SCRV_STORE));
  if (!psNew)
  {
    Fatal("scrvAddContext: Out of memory");
    return FALSE;
  }
  psNew->pIDString = malloc(strlen(pID) + 1);
  if (!psNew->pIDString)
  {
    Fatal("scrvAddContext: Out of memory");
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
  {
    if (asBasePointers[i] == NULL)
    {
      asBasePointers[i] = psVal;
      return TRUE;
    }
  }

  return FALSE;
}

// remove a base pointer from the list
void scrvReleaseBasePointer(const INTERP_VAL* psVal)
{
  for (SDWORD i = 0; i < MAX_BASEPOINTER; i++)
  {
    if (asBasePointers[i] == psVal)
    {
      asBasePointers[i] = NULL;
      return;
    }
  }
}

// Check all the base pointers to see if they have died
void scrvUpdateBasePointers(void)
{
  for (SDWORD i = 0; i < MAX_BASEPOINTER; i++)
  {
    if (asBasePointers[i] != NULL)
    {
      INTERP_VAL* psVal = asBasePointers[i];
      BASE_OBJECT* psObj = psVal->v.oval;

      if (psObj && psObj->died && psObj->died != NOT_CURRENT_LIST)
        psVal->v.oval = NULL;
    }
  }
}

// create a group structure for a ST_GROUP variable
BOOL scrvNewGroup(INTERP_VAL* psVal)
{
  DROID_GROUP* psGroup;

  if (!grpCreate(&psGroup))
    return FALSE;

  // increment the refcount so the group doesn't get automatically freed when empty
  grpJoin(psGroup, NULL);

  psVal->v.oval = psGroup;

  return TRUE;
}

// release a ST_GROUP variable
void scrvReleaseGroup(const INTERP_VAL* psVal)
{
  DROID_GROUP* psGroup = psVal->v.oval;
  grpReset(psGroup);

  ASSERT_TEXT(psGroup->refCount == 1, "scrvReleaseGroup: ref count is wrong");

  // do a final grpLeave to free the group
  grpLeave(psGroup, NULL);
}

// Get a context from the list
BOOL scrvGetContext(STRING* pID, SCRIPT_CONTEXT** ppsContext)
{
  for (SCRV_STORE* psCurr = psContextStore; psCurr; psCurr = psCurr->psNext)
  {
    if (strcmp(psCurr->pIDString, pID) == 0)
    {
      *ppsContext = psCurr->psContext;
      return TRUE;
    }
  }

  Fatal("scrvGetContext: couldn't find context for id: %s", pID);
  return FALSE;
}

// Find a base object from it's id
BOOL scrvGetBaseObj(UDWORD id, BASE_OBJECT** ppsObj)
{
  //UDWORD			i;
  //UDWORD			player;

  BASE_OBJECT* psObj = getBaseObjFromId(id);
  *ppsObj = psObj;

  if (psObj == NULL)
    return FALSE;
  return TRUE;
}

// Find a string from it's (string)id
BOOL scrvGetString(STRING* pStringID, STRING** ppString)
{
  UDWORD id;

  //get the ID for the string
  if (!strresGetIDNum(psStringRes, pStringID, &id))
  {
    Fatal("Cannot find the string id %s ", pStringID);
    return FALSE;
  }
  //get the string from the id
  *ppString = strresGetString(psStringRes, id);

  return TRUE;
}
