#include "pch.h"
#include "StrRes.h"
#include "LegacyDebug.h"
#include "Mem.h"
#include "StrResLY.h"
#include "Treap.h"
#include <cstdint>

/* The string resource currently being loaded */
STR_RES* psCurrRes;

/* The id number of ID strings allocated by the system is ORed with this */
#define ID_ALLOC	0x80000000

/* Allocate a string block */
static BOOL strresAllocBlock(STR_BLOCK** ppsBlock, UDWORD size)
{
  *ppsBlock = static_cast<STR_BLOCK*>(MALLOC(sizeof(STR_BLOCK)));
  if (!*ppsBlock)
  {
    Fatal("strresAllocBlock: Out of memory - 1");
  }

  (*ppsBlock)->apStrings = static_cast<char**>(MALLOC(sizeof(char *) * size));
  if (!(*ppsBlock)->apStrings)
  {
    Fatal("strresAllocBlock: Out of memory - 2");
  }
  memset((*ppsBlock)->apStrings, 0, sizeof(char*) * size);

#ifdef _DEBUG
  (*ppsBlock)->aUsage = static_cast<UDWORD*>(MALLOC(sizeof(UDWORD) * size));
  memset((*ppsBlock)->aUsage, 0, sizeof(UDWORD) * size);
#endif

  return TRUE;
}

/* Initialize the string system */
BOOL strresCreate(STR_RES** ppsRes, UDWORD init, UDWORD ext)
{
  STR_RES* psRes = static_cast<STR_RES*>(MALLOC(sizeof(STR_RES)));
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
    FREE(psRes);
    return FALSE;
  }

  if (!strresAllocBlock(&psRes->psStrings, init))
  {
    TREAP_DESTROY(psRes->psIDTreap);
    FREE(psRes);
    return FALSE;
  }
  psRes->psStrings->psNext = nullptr;
  psRes->psStrings->idStart = 0;
  psRes->psStrings->idEnd = init - 1;

  *ppsRes = psRes;

  return TRUE;
}

/* Release the id strings, but not the strings themselves,
 * (they can be accessed only by id number).
 */
void strresReleaseIDStrings(STR_RES* psRes)
{
  for (STR_ID* psID = static_cast<STR_ID*>(TREAP_GETSMALLEST(psRes->psIDTreap)); psID; psID = static_cast<STR_ID*>(TREAP_GETSMALLEST(psRes->psIDTreap)))
  {
    TREAP_DEL(psRes->psIDTreap, reinterpret_cast<uintptr_t>(psID->pIDStr));
    if (psID->id & ID_ALLOC)
    {
      FREE(psID->pIDStr);
      FREE(psID);
    }
  }
}

/* Shutdown the string system */
void strresDestroy(STR_RES* psRes)
{
  STR_BLOCK* psNext = nullptr;

  // Free the string id's
  strresReleaseIDStrings(psRes);

  // Free the strings themselves
  for (STR_BLOCK* psBlock = psRes->psStrings; psBlock; psBlock = psNext)
  {
    for (UDWORD i = psBlock->idStart; i <= psBlock->idEnd; i++)
    {
#ifdef DEBUG_GROUP0
			if (psBlock->aUsage[i - psBlock->idStart] == 0
				&& i != 0 && i < psRes->nextID)
			{
				DBP0(("strresDestroy: String id %d not used:\n"
						  "               \"%s\"\n",
					i, psBlock->apStrings[i - psBlock->idStart]));
			}
#endif
      if (psBlock->apStrings[i - psBlock->idStart])
        FREE(psBlock->apStrings[i - psBlock->idStart]);
#ifdef _DEBUG
      else if (i < psRes->nextID)
        DebugTrace("strresDestroy: No string loaded for id {}\n", i);
#endif
    }
    psNext = psBlock->psNext;
    FREE(psBlock->apStrings);
#ifdef _DEBUG
    FREE(psBlock->aUsage);
#endif
    FREE(psBlock);
  }

  // Release the treap and free the final memory
  TREAP_DESTROY(psRes->psIDTreap);
  FREE(psRes);
}

/* Load a list of string ID's from a memory buffer */
BOOL strresLoadFixedID(STR_RES* psRes, STR_ID* psID, UDWORD numID)
{
  for (UDWORD i = 0; i < numID; i++)
  {
    ASSERT_TEXT(psID->id == psRes->nextID, "strresLoadFixedID: id out of sequence");

    // Store the ID string
    if (!TREAP_ADD(psRes->psIDTreap, reinterpret_cast<uintptr_t>(psID->pIDStr), psID))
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
BOOL strresGetIDNum(STR_RES* psRes, const char* pIDStr, UDWORD* pIDNum)
{
  STR_ID* psID = static_cast<STR_ID*>(TREAP_FIND(psRes->psIDTreap, reinterpret_cast<uintptr_t>(pIDStr)));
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
BOOL strresGetIDString(STR_RES* psRes, char* pIDStr, char** ppStoredID)
{
  STR_ID* psID = static_cast<STR_ID*>(TREAP_FIND(psRes->psIDTreap, reinterpret_cast<uintptr_t>(pIDStr)));
  if (!psID)
  {
    *ppStoredID = nullptr;
    return FALSE;
  }

  *ppStoredID = psID->pIDStr;

  return TRUE;
}

/* Store a string */
BOOL strresStoreString(STR_RES* psRes, char* pID, char* pString)
{
  STR_BLOCK* psBlock;

  // Find the id for the string
  STR_ID* psID = static_cast<STR_ID*>(TREAP_FIND(psRes->psIDTreap, reinterpret_cast<uintptr_t>(pID)));
  if (!psID)
  {
    // No ID yet so generate a new one
    psID = static_cast<STR_ID*>(MALLOC(sizeof(STR_ID)));
    if (!psID)
    {
      Fatal("strresStoreString: Out of memory");
      return FALSE;
    }
    psID->pIDStr = static_cast<char*>(MALLOC(sizeof(char) * (stringLen(pID) + 1)));
    if (!psID->pIDStr)
    {
      Fatal("strresStoreString: Out of memory");
      FREE(psID);
      return FALSE;
    }
    stringCpy(psID->pIDStr, pID);
    psID->id = psRes->nextID | ID_ALLOC;
    psRes->nextID += 1;
    TREAP_ADD(psRes->psIDTreap, reinterpret_cast<uintptr_t>(psID->pIDStr), psID);
  }
  UDWORD id = psID->id & ~ID_ALLOC;

  // Find the block to store the string in
  for (psBlock = psRes->psStrings; psBlock->idEnd < id; psBlock = psBlock->psNext)
    if (!psBlock->psNext)
    {
      // Need to allocate a new string block
      if (!strresAllocBlock(&psBlock->psNext, psRes->ext))
        return FALSE;
      psBlock->psNext->idStart = psBlock->idEnd + 1;
      psBlock->psNext->idEnd = psBlock->idEnd + psRes->ext;
      psBlock->psNext->psNext = nullptr;
    }

  // Put the new string in the string block
  if (psBlock->apStrings[id - psBlock->idStart] != nullptr)
  {
    Fatal("strresStoreString: Duplicate string for id: {}", psID->pIDStr);
    return FALSE;
  }

  // Allocate a copy of the string
  char* pNew = static_cast<char*>(MALLOC(sizeof(char) * (stringLen(pString) + 1)));
  if (!pNew)
  {
    Fatal("strresStoreString: Out of memory");
    return FALSE;
  }
  stringCpy(pNew, pString);
  psBlock->apStrings[id - psBlock->idStart] = pNew;

  return TRUE;
}

/* Get the string from an ID number */
char* strresGetString(STR_RES* psRes, UDWORD id)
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

  if (psBlock->apStrings[id - psBlock->idStart] == nullptr)
    // Return the default string
    return psRes->psStrings->apStrings[0];

  return psBlock->apStrings[id - psBlock->idStart];
}

/* Load a string resource file */
BOOL strresLoad(STR_RES* psRes, const char* pData, UDWORD size)
{
  psCurrRes = psRes;
  strresSetInputBuffer(pData, size);
  if (strres_parse() != 0)
    return FALSE;

  return TRUE;
}

/* Return the the length of a STRING */
UDWORD stringLen(const char* pStr)
{
  UDWORD count = 0;

  while (*pStr++)
    count += 1;

  return count;
}

/* Copy a STRING */
void stringCpy(char* pDest, const char* pSrc)
{
  do { *pDest++ = *pSrc; }
  while (*pSrc++);
}

/* Get the ID number for a string*/
UDWORD strresGetIDfromString(const STR_RES* psRes, const char* pString)
{
  STR_BLOCK* psNext;

  // Search through all the blocks to find the string
  for (STR_BLOCK* psBlock = psRes->psStrings; psBlock; psBlock = psNext)
  {
    for (UDWORD i = psBlock->idStart; i <= psBlock->idEnd; i++)
      if (psBlock->apStrings[i - psBlock->idStart])
        if (!strcmp(psBlock->apStrings[i - psBlock->idStart], pString))
          return i;
    psNext = psBlock->psNext;
  }
  return 0;
}
