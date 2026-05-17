// DEPRECATED: this whole translation unit is scheduled for removal.
// PTRLIST is replaced by std::vector<T*> per modern.md Phase C; the malloc/free
// element storage here is retained only until the last caller is migrated.
#include "pch.h"
#include "ptrlist.h"
#include <new>

extern void* g_ElementToBeRemoved;

static CRITICAL_SECTION critSecAudio;

static void ptrList_Init(PTRLIST* ptrList);

bool ptrList_Create(PTRLIST** ppsList, uint32_t udwInitElements, uint32_t udwExtElements, uint32_t udwElementSize)
{
  /* create ptr list struct */
  (*ppsList) = static_cast<PTRLIST*>(malloc(sizeof(PTRLIST)));

  /* init members */
  (*ppsList)->udwElements = udwInitElements;
  (*ppsList)->udwExtElements = udwExtElements;
  (*ppsList)->udwElementSize = udwElementSize;

  ptrList_Init(*ppsList);
  InitializeCriticalSection(&critSecAudio);
  return true;
}

void ptrList_Destroy(PTRLIST* ptrList)
{
  
  ptrList_Clear(ptrList);

  /* free struct */
  free(ptrList);
  DeleteCriticalSection(&critSecAudio);
}

static void ptrList_Init(PTRLIST* ptrList)
{
  ptrList->sdwCurIndex = 0;
  ptrList->psCurNode = nullptr;
  ptrList->psNode = nullptr;
  ptrList->bDontGetNext = false;
}

/*
 * ptrList_Clear
 *
 * Returns all nodes from hash table to free node list
 */

void ptrList_Clear(PTRLIST* ptrList)
{
  LISTNODE* psNode,* psNodeTmp;

  
  /* free nodes */
  psNode = ptrList->psNode;

  while (psNode != nullptr)
  {
    /* return node element to heap */
    free(psNode->psElement);

    /* return node to heap */
    psNodeTmp = psNode->psNext;
    delete psNode;
    psNode = psNodeTmp;
  }

  ptrList_Init(ptrList);
}

/*
 * ptrList_GetElement
 *
 * Gets free node from heap and returns element pointer
 */

void* ptrList_GetElement(PTRLIST* ptrList)
{
  void* psElement;

  psElement = malloc(ptrList->udwElementSize);

  return psElement;
}

/*
 * ptrList_FreeElement 
 *
 * Free element that was allocated using ptrList_GetElement without
 * inserting in list: will fail if element not allocated from ptrList
 */

void ptrList_FreeElement(PTRLIST* ptrList, void* psElement)
{
  
  free(psElement);
}

void ptrList_InsertElement(PTRLIST* ptrList, void* psElement, int32_t sdwKey)
{
  LISTNODE* psNode,* psCurNode,* psPrevNode;

  /* get node from heap */
  psNode = new(std::nothrow) LISTNODE();

  /* set node elements */
  psNode->sdwKey = sdwKey;
  psNode->psElement = psElement;
  psNode->psNext = nullptr;

  psPrevNode = nullptr;
  psCurNode = ptrList->psNode;
  EnterCriticalSection(&critSecAudio);

  /* find correct position to insert node */
  while (psCurNode != nullptr)
  {
    if (psCurNode->sdwKey < sdwKey)
      break;

    psPrevNode = psCurNode;
    psCurNode = psCurNode->psNext;
  }

  /* insert node */
  if (psPrevNode == nullptr)
  {
    ptrList->psNode = psNode;

    if (psCurNode != nullptr)
      psNode->psNext = psCurNode;
  }
  else
  {
    psPrevNode->psNext = psNode;
    psNode->psNext = psCurNode;
  }
  LeaveCriticalSection(&critSecAudio);
}

bool ptrList_RemoveElement(PTRLIST* ptrList, void* psElement, int32_t sdwKey)
{
  LISTNODE* psCurNode,* psPrevNode;
  bool bOK;

  
  psPrevNode = nullptr;
  psCurNode = ptrList->psNode;
  EnterCriticalSection(&critSecAudio);

  /* find correct position to insert node */
  while (psCurNode != nullptr && !(psCurNode->sdwKey == sdwKey && psCurNode->psElement == psElement))
  {
    psPrevNode = psCurNode;
    psCurNode = psCurNode->psNext;
  }

  /* remove node from hash table and return to heap */
  if (psCurNode == nullptr)
    bOK = false;
  else
  {
    ASSERT_TEXT(psCurNode->psElement == psElement,"ptrList_RemoveElement: removing wrong element!\n");

    /* remove from list */
    if (psPrevNode == nullptr)
      ptrList->psNode = psCurNode->psNext;
    else
      psPrevNode->psNext = psCurNode->psNext;

    /* check whether table current node pointer is this node */
    if (ptrList->psCurNode == psCurNode)
    {
      /* point it to the previous node if valid */
      if (psPrevNode == nullptr)
      {
        /* set next node and set flag */
        ptrList->psCurNode = psCurNode->psNext;
        ptrList->bDontGetNext = true;
      }
      else
        ptrList->psCurNode = psPrevNode;
    }

    /* return element to heap */
    ASSERT_TEXT(psCurNode->psElement == psElement, "ptrList_RemoveElement: removing wrong element!\n");
    free(psCurNode->psElement);

    /* return node to heap */
    delete psCurNode;

    bOK = true;
  }
  LeaveCriticalSection(&critSecAudio);
  return bOK;
}

void* ptrList_GetNext(PTRLIST* ptrList)
{
  void* pElement = nullptr;
  EnterCriticalSection(&critSecAudio);
  if (ptrList == nullptr)
    pElement = nullptr;

  if (ptrList->psCurNode == nullptr)
    pElement = nullptr;
  else
  {
    if (ptrList->bDontGetNext == true)
      ptrList->bDontGetNext = false;
    else
      ptrList->psCurNode = ptrList->psCurNode->psNext;

    if (ptrList->psCurNode == nullptr)
      pElement = nullptr;
    else
      pElement = ptrList->psCurNode->psElement;
  }
  LeaveCriticalSection(&critSecAudio);
  return pElement;
}

void* ptrList_GetFirst(PTRLIST* ptrList)
{
  void* pElement = nullptr;
  EnterCriticalSection(&critSecAudio);
  ptrList->bDontGetNext = false;
  ptrList->psCurNode = ptrList->psNode;

  if (ptrList->psCurNode == nullptr)
    pElement = nullptr;
  else
    pElement = ptrList->psCurNode->psElement;
  LeaveCriticalSection(&critSecAudio);
  return pElement;
}
