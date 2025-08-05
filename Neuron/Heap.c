#include "pch.h"

/* Store the call position */
static STRING* pCFile;
static SDWORD cPos;

/* Store the location in C code at which a call to the heap was made */
void heapSetCallPos(STRING* pFileName, const SDWORD lineNumber)
{
  cPos = lineNumber;
  pCFile = pFileName;
}

/* Create the free list for a heap */
static void heapCreateFreeList(OBJ_HEAP* psHeap)
{
  UDWORD size = psHeap->objSize;
  UDWORD i;
  FREE_OBJECT* psCurr = NULL;

  // Set up the main memory block
  psHeap->psFree = (FREE_OBJECT*)(psHeap->pMemory);
  UBYTE* pBase = psHeap->pMemory;
  for (i = psHeap->initAlloc; i > 0; i--)
  {
    psCurr = (FREE_OBJECT*)(pBase);
    psCurr->psNext = (FREE_OBJECT*)(pBase + size);
    pBase += size;
  }

  for (HEAP_EXTENSION* psExt = psHeap->psExt; psExt; psExt = psExt->psNext)
  {
    // Link this list to the end of the free list
    psCurr->psNext = (FREE_OBJECT*)(psExt->pMemory);

    // Now create the free object list
    pBase = psExt->pMemory;
    for (i = psHeap->extAlloc; i > 0; i--)
    {
      psCurr = (FREE_OBJECT*)(pBase);
      psCurr->psNext = (FREE_OBJECT*)(pBase + size);
      pBase += size;
    }
  }

  // Terminate the free list
  psCurr->psNext = NULL;
}

/* Function to create a heap
 * Takes the size of the objects to be managed by the heap,
 * the initial number of objects to allocate and the number of
 * objects to allocate when the heap is extended.
 * Returns an initialised OBJ_HEAP structure.
 */
BOOL heapCreate(OBJ_HEAP** ppsHeap, UDWORD size, const UDWORD init, const UDWORD ext)
{
  /*	UDWORD		i;
    FREE_OBJECT	*psCurr;
    UBYTE		*pBase;*/

  ASSERT_TEXT(size >= sizeof(FREE_OBJECT), "heapCreate: object is too small to be stored in free list");

  /* Allocate the heap object and its memory */
  *ppsHeap = (OBJ_HEAP*)malloc(sizeof(OBJ_HEAP));
  if (*ppsHeap == NULL)
  {
    Fatal("heapCreate: Out of memory");
  }
  (*ppsHeap)->pMemory = (UBYTE*)malloc(size * init);

  if ((*ppsHeap)->pMemory == NULL)
  {
    Fatal("heapCreate: Out of memory");
    return FALSE;
  }

  /* Initialize the object */
  (*ppsHeap)->objSize = size;
  (*ppsHeap)->initAlloc = init;
  (*ppsHeap)->extAlloc = ext;
  (*ppsHeap)->psExt = NULL;

  // Now create the free object list
  heapCreateFreeList(*ppsHeap);

  return TRUE;
}

/* Allocate an object from a heap
 * Returns a pointer to the object if successful
 */
BOOL heapAlloc(OBJ_HEAP* psHeap, void** ppObject)
{
  if (psHeap->psFree == NULL)
  {
    FREE_OBJECT* psCurr = NULL;
    if (psHeap->extAlloc == 0)
    {
      // heap doesn't expand
      return FALSE;
    }
    HEAP_EXTENSION* psNew = (HEAP_EXTENSION*)malloc(sizeof(HEAP_EXTENSION));
    if (psNew == NULL)
    {
      /* Out of memory */
      return FALSE;
    }
    psNew->pMemory = (UBYTE*)malloc(psHeap->objSize * psHeap->extAlloc);
    if (psNew->pMemory == NULL)
    {
      /* Out of memory */
      free(psNew);
      return FALSE;
    }

    /* Add the extension to the list */
    psNew->psNext = psHeap->psExt;
    psHeap->psExt = psNew;

    /* Now create the free object list */
    psHeap->psFree = (FREE_OBJECT*)(psNew->pMemory);
    UBYTE* pBase = psNew->pMemory;
    for (UDWORD i = 0; i < psHeap->extAlloc; i++)
    {
      psCurr = (FREE_OBJECT*)(pBase + i * psHeap->objSize);
      psCurr->psNext = (FREE_OBJECT*)((UBYTE*)psCurr + psHeap->objSize);
    }
    psCurr->psNext = NULL;
  }

  /* Return the object and update the free list */
  *ppObject = psHeap->psFree;
  psHeap->psFree = psHeap->psFree->psNext;

  return TRUE;
}

/* Return an object to the heap */
BOOL heapFree(OBJ_HEAP* psHeap, void* pObject)
{
  FREE_OBJECT* psFree = (FREE_OBJECT*)pObject;
  psFree->psNext = psHeap->psFree;
  psHeap->psFree = psFree;

  return TRUE;
}

/* Reset the heap, i.e. free all the objects in the heap */
void heapReset(OBJ_HEAP* psHeap)
{
  // Now create the free object list
  heapCreateFreeList(psHeap);
}

/* Destroy a heap and release all the memory associated with it */
void heapDestroy(OBJ_HEAP* psHeap)
{
  HEAP_EXTENSION* psNext;
  
  /* Deallocate all the heap's memory */
  for (HEAP_EXTENSION* psExt = psHeap->psExt; psExt != NULL; psExt = psNext)
  {
    psNext = psExt->psNext;
    free(psExt->pMemory);
    free(psExt);
  }
  free(psHeap->pMemory);
  free(psHeap);
}
