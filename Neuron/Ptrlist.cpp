#include "pch.h"
#include "ptrlist.h"

extern void* g_ElementToBeRemoved;

#ifdef WIN32	// ffs 
static CRITICAL_SECTION critSecAudio;
#endif

static void ptrList_Init(PTRLIST* ptrList);

BOOL ptrList_Create(PTRLIST** ppsList, UDWORD udwInitElements, UDWORD udwExtElements, UDWORD udwElementSize)
{
  /* create ptr list struct */
  (*ppsList) = static_cast<PTRLIST*>(MALLOC(sizeof(PTRLIST)));

  /* allocate heaps */
  if (!HEAP_CREATE(&(*ppsList)->psNodeHeap, sizeof(LISTNODE), udwInitElements, udwExtElements))
    return FALSE;

  if (!HEAP_CREATE(&(*ppsList)->psElementHeap, udwElementSize, udwInitElements, udwExtElements))
    return FALSE;

  /* init members */
  (*ppsList)->udwElements = udwInitElements;
  (*ppsList)->udwExtElements = udwExtElements;
  (*ppsList)->udwElementSize = udwElementSize;

  ptrList_Init(*ppsList);
#ifdef WIN32	//ffs
  InitializeCriticalSection(&critSecAudio);
#endif
  return TRUE;
}

void ptrList_Destroy(PTRLIST* ptrList)
{
  ASSERT((PTRVALID(ptrList, sizeof(PTRLIST)), "ptrList_Destroy: list pointer invalid\n"));

  ptrList_Clear(ptrList);

  /* destroy heaps */
  HEAP_DESTROY(ptrList->psNodeHeap);
  HEAP_DESTROY(ptrList->psElementHeap);

  /* free struct */
  FREE(ptrList);
#ifdef WIN32		// ffs
  DeleteCriticalSection(&critSecAudio);
#endif
}

static void ptrList_Init(PTRLIST* ptrList)
{
  ptrList->sdwCurIndex = 0;
  ptrList->psCurNode = nullptr;
  ptrList->psNode = nullptr;
  ptrList->bDontGetNext = FALSE;
}

/*
 * ptrList_Clear
 *
 * Returns all nodes from hash table to free node list
 */

void ptrList_Clear(PTRLIST* ptrList)
{
  LISTNODE* psNode,* psNodeTmp;

  ASSERT((PTRVALID(ptrList, sizeof(PTRLIST)), "ptrList_Destroy: table pointer invalid\n"));

  /* free nodes */
  psNode = ptrList->psNode;

  while (psNode != nullptr)
  {
    /* return node element to heap */
    ASSERT((PTRVALID(psNode->psElement, ptrList->udwElementSize), "ptrList_Destroy: element pointer invalid\n"));
    HEAP_FREE(ptrList->psElementHeap, psNode->psElement);

    /* return node to heap */
    ASSERT((PTRVALID(psNode, sizeof(LISTNODE)), "ptrList_Destroy: node pointer invalid\n"));
    psNodeTmp = psNode->psNext;
    HEAP_FREE(ptrList->psNodeHeap, psNode);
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

  HEAP_ALLOC(ptrList->psElementHeap, &psElement);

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
  ASSERT((PTRVALID(ptrList, sizeof(PTRLIST)), "ptrList_FreeElement: table pointer invalid\n"));

  if (HEAP_FREE(ptrList->psElementHeap, psElement) == FALSE)
    DBPRINTF(("ptrList_FreeElement: couldn't free element\n"));
}

void ptrList_InsertElement(PTRLIST* ptrList, void* psElement, SDWORD sdwKey)
{
  LISTNODE* psNode,* psCurNode,* psPrevNode;

  /* get node from heap */
  HEAP_ALLOC(ptrList->psNodeHeap, (void**)&psNode);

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

BOOL ptrList_RemoveElement(PTRLIST* ptrList, void* psElement, SDWORD sdwKey)
{
  LISTNODE* psCurNode,* psPrevNode;
  BOOL bOK;

  ASSERT((PTRVALID(ptrList, sizeof(PTRLIST)), "ptrList_RemoveElement: table pointer invalid\n"));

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
    bOK = FALSE;
  else
  {
    ASSERT((psCurNode->psElement == psElement,"ptrList_RemoveElement: removing wrong element!\n"));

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
        ptrList->bDontGetNext = TRUE;
      }
      else
        ptrList->psCurNode = psPrevNode;
    }

    /* return element to heap */
    ASSERT((psCurNode->psElement == psElement, "ptrList_RemoveElement: removing wrong element!\n"));
    HEAP_FREE(ptrList->psElementHeap, psCurNode->psElement);

    /* return node to heap */
    HEAP_FREE(ptrList->psNodeHeap, psCurNode);

    bOK = TRUE;
  }
  LeaveCriticalSection(&critSecAudio);
  return bOK;
}

void* ptrList_GetNext(PTRLIST* ptrList)
{
  void* pElement = nullptr;
#ifdef WIN32	// ffs 
  EnterCriticalSection(&critSecAudio);
#endif
  if (ptrList == nullptr)
    pElement = nullptr;

  if (ptrList->psCurNode == nullptr)
    pElement = nullptr;
  else
  {
    if (ptrList->bDontGetNext == TRUE)
      ptrList->bDontGetNext = FALSE;
    else
      ptrList->psCurNode = ptrList->psCurNode->psNext;

    if (ptrList->psCurNode == nullptr)
      pElement = nullptr;
    else
      pElement = ptrList->psCurNode->psElement;
  }
#ifdef WIN32	// ffs 
  LeaveCriticalSection(&critSecAudio);
#endif
  return pElement;
}

void* ptrList_GetFirst(PTRLIST* ptrList)
{
  void* pElement = nullptr;
#ifdef WIN32	// ffs 
  EnterCriticalSection(&critSecAudio);
#endif
  ptrList->bDontGetNext = FALSE;
  ptrList->psCurNode = ptrList->psNode;

  if (ptrList->psCurNode == nullptr)
    pElement = nullptr;
  else
    pElement = ptrList->psCurNode->psElement;
#ifdef WIN32	// ffs 
  LeaveCriticalSection(&critSecAudio);
#endif
  return pElement;
}
