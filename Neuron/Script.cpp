#include "pch.h"
#include "Script.h"

#include "Stack.h"

// Flags for storing function indexes
#define FUNC_SETBIT		0x80000000		// set for a set function, clear otherwise
#define FUNC_LISTMASK	0x70000000
#define FUNC_INDEXMASK	0x0fffffff
#define FUNC_INSTINCT	0x00000000		// instinct function
#define FUNC_CALLBACK	0x40000000		// callback function
#define FUNC_OBJVAR		0x10000000		// object variable
#define FUNC_EXTERNAL	0x20000000		// external variable

// Initialize the script library
BOOL scriptInitialize(EVENT_INIT* psInit)
{
  if (!stackInitialize())
    return FALSE;
  if (!interpInitialize())
    return FALSE;
  if (!eventInitialize(psInit))
    return FALSE;

  return TRUE;
}

// Shutdown the script library
void scriptShutDown(void)
{
  eventShutDown();
  stackShutDown();
}

#define DBG1() ({DBPRINTF(("DbgSize=%d MemUsed=%d\n",DbgSize,pPos - pData));     })

/* Free a SCRIPT_CODE structure */
void scriptFreeCode(SCRIPT_CODE* psCode)
{
  UDWORD i;

  free(psCode->pCode);
  if (psCode->pTriggerTab)
    free(psCode->pTriggerTab);
  if (psCode->psTriggerData)
    free(psCode->psTriggerData);
  free(psCode->pEventTab);
  free(psCode->pEventLinks);
  if (psCode->pGlobals != nullptr)
    free(psCode->pGlobals);
  if (psCode->psArrayInfo != nullptr)
    free(psCode->psArrayInfo);
  if (psCode->psDebug)
  {
    for (i = 0; i < psCode->debugEntries; i++)
      if (psCode->psDebug[i].pLabel)
        free(psCode->psDebug[i].pLabel);
    free(psCode->psDebug);
  }
  if (psCode->psVarDebug)
  {
    for (i = 0; i < psCode->numGlobals; i++)
      if (psCode->psVarDebug[i].pIdent)
        free(psCode->psVarDebug[i].pIdent);
    free(psCode->psVarDebug);
  }
  if (psCode->psArrayDebug)
  {
    for (i = 0; i < psCode->numArrays; i++)
      if (psCode->psArrayDebug[i].pIdent)
        free(psCode->psArrayDebug[i].pIdent);
    free(psCode->psArrayDebug);
  }
  free(psCode);
}

/* Lookup a script variable */
BOOL scriptGetVarIndex(SCRIPT_CODE* psCode, char* pID, UDWORD* pIndex)
{
  UDWORD index;

  if (!psCode->psVarDebug)
    return FALSE;

  for (index = 0; index < psCode->numGlobals; index++)
    if (strcmp(psCode->psVarDebug[index].pIdent, pID) == 0)
    {
      *pIndex = index;
      return TRUE;
    }

  return FALSE;
}
