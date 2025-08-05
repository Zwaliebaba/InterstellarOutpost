#include "pch.h"
#include "StrRes.h"
#include "Debug.h"

#include "StrResLY.h"
#include "Treap.h"
#include "Types.h"

/* The string resource currently being loaded */
STR_RES* psCurrRes;

/* The id number of ID strings allocated by the system is ORed with this */
#define ID_ALLOC	0x80000000

/* Allocate a string block */
static BOOL strresAllocBlock(STR_BLOCK** ppsBlock, const UDWORD size)
{
  *ppsBlock = malloc(sizeof(STR_BLOCK));
  if (!*ppsBlock)
  {
    Fatal("strresAllocBlock: Out of memory - 1");
    return FALSE;
  }

  (*ppsBlock)->apStrings = malloc(sizeof(STRING *) * size);
  if (!(*ppsBlock)->apStrings)
  {
    Fatal("strresAllocBlock: Out of memory - 2");
    free(*ppsBlock);
    return FALSE;
  }
  memset((*ppsBlock)->apStrings, 0, sizeof(STRING*) * size);

#ifdef _DEBUG
  (*ppsBlock)->aUsage = malloc(sizeof(UDWORD) * size);
  memset((*ppsBlock)->aUsage, 0, sizeof(UDWORD) * size);
#endif

  return TRUE;
}

/* Initialize the string system */
BOOL strresCreate(STR_RES** ppsRes, const UDWORD init, const UDWORD ext)
{
  STR_RES* psRes = malloc(sizeof(STR_RES));
  if (!psRes)
  {
    Fatal("strresCreate: Out of memory");
    return FALSE;
  }
  psRes->init = init;
  psRes->ext = ext;
  psRes->nextID = 0;

  if (!TREAP_CREATE(&psRes->psIDTreap, treapStringCmp, init, ext))
  {
    Fatal("strresCreate: Out of memory");
    free(psRes);
    return FALSE;
  }

  if (!strresAllocBlock(&psRes->psStrings, init))
  {
    TREAP_DESTROY(psRes->psIDTreap);
    free(psRes);
    return FALSE;
  }
  psRes->psStrings->psNext = NULL;
  psRes->psStrings->idStart = 0;
  psRes->psStrings->idEnd = init - 1;

  *ppsRes = psRes;

  return TRUE;
}

/* Release the id strings, but not the strings themselves,
 * (they can be accessed only by id number).
 */
void strresReleaseIDStrings(const STR_RES* psRes)
{
  
  for (STR_ID* psID = TREAP_GETSMALLEST(psRes->psIDTreap); psID; psID = TREAP_GETSMALLEST(psRes->psIDTreap))
  {
    TREAP_DEL(psRes->psIDTreap, (UDWORD)psID->pIDStr);
    if (psID->id & ID_ALLOC)
    {
      free(psID->pIDStr);
      free(psID);
    }
  }
}

/* Shutdown the string system */
void strresDestroy(STR_RES* psRes)
{
  STR_BLOCK* psNext = NULL;

  
  // Free the string id's
  strresReleaseIDStrings(psRes);

  // Free the strings themselves
  for (STR_BLOCK* psBlock = psRes->psStrings; psBlock; psBlock = psNext)
  {
    for (UDWORD i = psBlock->idStart; i <= psBlock->idEnd; i++)
    {
#ifdef DEBUG_GROUP0
      if (psBlock->aUsage[i - psBlock->idStart] == 0 && i != 0 && i < psRes->nextID)
      {
        DBP0("strresDestroy: String id %d not used:\n" "               \"%s\"\n", i, psBlock->apStrings[i - psBlock->idStart]);
      }
#endif
      if (psBlock->apStrings[i - psBlock->idStart]) { free(psBlock->apStrings[i - psBlock->idStart]); }
#ifdef _DEBUG
      else if (i < psRes->nextID)
        DebugTrace("strresDestroy: No string loaded for id %d\n", i);
#endif
    }
    psNext = psBlock->psNext;
    free(psBlock->apStrings);
#ifdef _DEBUG
    free(psBlock->aUsage);
#endif
    free(psBlock);
  }

  // Release the treap and free the final memory
  TREAP_DESTROY(psRes->psIDTreap);
  free(psRes);
}

/* Load a list of string ID's from a memory buffer */
BOOL strresLoadFixedID(STR_RES* psRes, STR_ID* psID, const UDWORD numID)
{
  
  for (UDWORD i = 0; i < numID; i++)
  {
    ASSERT_TEXT(psID->id == psRes->nextID, "strresLoadFixedID: id out of sequence");

    // Store the ID string
    if (!TREAP_ADD(psRes->psIDTreap, (UDWORD)psID->pIDStr, psID))
    {
      Fatal("strresLoadFixedID: Out of memory");
      return FALSE;
    }

    psID += 1;
    psRes->nextID += 1;
  }

  return TRUE;
}

/* Return the ID number for an ID string */
BOOL strresGetIDNum(const STR_RES* psRes, STRING* pIDStr, UDWORD* pIDNum)
{
  
  STR_ID* psID = TREAP_FIND(psRes->psIDTreap, (UDWORD)pIDStr);
  if (!psID)
  {
    *pIDNum = 0;
    return FALSE;
  }

  if (psID->id & ID_ALLOC)
    *pIDNum = psID->id & ~ID_ALLOC;
  else
    *pIDNum = psID->id;
  return TRUE;
}

/* Return the ID stored ID string that matches the string passed in */
BOOL strresGetIDString(const STR_RES* psRes, STRING* pIDStr, STRING** ppStoredID)
{
  
  STR_ID* psID = TREAP_FIND(psRes->psIDTreap, (UDWORD)pIDStr);
  if (!psID)
  {
    *ppStoredID = NULL;
    return FALSE;
  }

  *ppStoredID = psID->pIDStr;

  return TRUE;
}

/* Store a string */
BOOL strresStoreString(STR_RES* psRes, STRING* pID, const STRING* pString)
{
  STR_BLOCK* psBlock;

  
  // Find the id for the string
  STR_ID* psID = TREAP_FIND(psRes->psIDTreap, (UDWORD)pID);
  if (!psID)
  {
    // No ID yet so generate a new one
    psID = malloc(sizeof(STR_ID));
    if (!psID)
    {
      Fatal("strresStoreString: Out of memory");
      return FALSE;
    }
    psID->pIDStr = malloc(sizeof(STRING) * (stringLen(pID) + 1));
    if (!psID->pIDStr)
    {
      Fatal("strresStoreString: Out of memory");
      free(psID);
      return FALSE;
    }
    stringCpy(psID->pIDStr, pID);
    psID->id = psRes->nextID | ID_ALLOC;
    psRes->nextID += 1;
    TREAP_ADD(psRes->psIDTreap, (UDWORD)psID->pIDStr, psID);
  }
  UDWORD id = psID->id & ~ID_ALLOC;

  // Find the block to store the string in
  for (psBlock = psRes->psStrings; psBlock->idEnd < id; psBlock = psBlock->psNext)
  {
    if (!psBlock->psNext)
    {
      // Need to allocate a new string block
      if (!strresAllocBlock(&psBlock->psNext, psRes->ext))
        return FALSE;
      psBlock->psNext->idStart = psBlock->idEnd + 1;
      psBlock->psNext->idEnd = psBlock->idEnd + psRes->ext;
      psBlock->psNext->psNext = NULL;
    }
  }

  // Put the new string in the string block
  if (psBlock->apStrings[psID->id - psBlock->idStart] != NULL)
  {
    Fatal("strresStoreString: Duplicate string for id: %s", psID->pIDStr);
    return FALSE;
  }

  // Allocate a copy of the string
  STRING* pNew = malloc(sizeof(STRING) * (stringLen(pString) + 1));
  if (!pNew)
  {
    Fatal("strresStoreString: Out of memory");
    return FALSE;
  }
  stringCpy(pNew, pString);
  psBlock->apStrings[psID->id - psBlock->idStart] = pNew;

  return TRUE;
}

/* Get the string from an ID number */
STRING* strresGetString(const STR_RES* psRes, const UDWORD id)
{
  STR_BLOCK* psBlock;

  
  // find the block the string is in
  for (psBlock = psRes->psStrings; psBlock && psBlock->idEnd < id; psBlock = psBlock->psNext);

  if (!psBlock)
  {
    Fatal("strresGetString: String not found");
    // Return the default string
    return psRes->psStrings->apStrings[0];
  }

  ASSERT_TEXT(psBlock->apStrings[id - psBlock->idStart] != NULL, "strresGetString: String not found");

#ifdef _DEBUG
  psBlock->aUsage[id - psBlock->idStart] += 1;
#endif

  if (psBlock->apStrings[id - psBlock->idStart] == NULL)
  {
    // Return the default string
    return psRes->psStrings->apStrings[0];
  }

  return psBlock->apStrings[id - psBlock->idStart];
}

/* Load a string resource file */
BOOL strresLoad(STR_RES* psRes, UBYTE* pData, const UDWORD size)
{
  psCurrRes = psRes;
  strresSetInputBuffer(pData, size);
  if (strres_parse() != 0)
    return FALSE;

  return TRUE;
}

/* Return the the length of a STRING */
UDWORD stringLen(const STRING* pStr)
{
  UDWORD count = 0;

  while (*pStr++)
    count += 1;

  return count;
}

/* Copy a STRING */
void stringCpy(STRING* pDest, const STRING* pSrc)
{
  do { *pDest++ = *pSrc; }
  while (*pSrc++);
}

/* Get the ID number for a string*/
UDWORD strresGetIDfromString(const STR_RES* psRes, const STRING* pString)
{
  STR_BLOCK* psNext = NULL;

  
  // Search through all the blocks to find the string
  for (STR_BLOCK* psBlock = psRes->psStrings; psBlock; psBlock = psNext)
  {
    for (UDWORD i = psBlock->idStart; i <= psBlock->idEnd; i++)
    {
      if (psBlock->apStrings[i - psBlock->idStart])
      {
        if (!strcmp(psBlock->apStrings[i - psBlock->idStart], pString))
          return i;
      }
    }
    psNext = psBlock->psNext;
  }
  return 0;
}
