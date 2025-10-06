#include "pch.h"
#include "Mem.h"
#include "Block.h"
#include "LegacyDebug.h"
#include "MemInt.h"
#include "Treap.h"
#include "TreapInt.h"

/* Whether allocated memory is initialised to a value and whether the memory
 * is trashed before it is freed.
 * This is done automatically by Visual C's memory routines.
 */
#define MEMORY_SET		TRUE

/* Number of bytes after which memory amounts are displayed in Kb */
#define SHOW_KB_LIMIT	(0x400)

/* What functions to use for the real malloc and free */
#ifdef _WIN32
#define RMALLOC		malloc
#define RFREE		free
#else
#define RMALLOC		malloc3
#define RFREE		free3
#endif

/* The root of the memory treap */
static MEM_NODE* psMemRoot = nullptr;

/* The current block heap to use instead of MALLOC */
static BLOCK_HEAP* psCurrBlockHeap;
void memMemoryDump(MEM_NODE* Node);

/* Initialize the memory system */
BOOL memInitialize(void)
{
  if (psMemRoot != nullptr)
    DBPRINTF(("memInitialize: *** WARNING *** : memory still allocated??\n"));
  psMemRoot = nullptr;

  psCurrBlockHeap = nullptr;

  return TRUE;
}

/* Release the memory treap */
static void memTreapDestroy(TREAP_NODE* psRoot)
{
  if (psRoot)
  {
    // Destroy the sub trees
    memTreapDestroy(psRoot->psLeft);
    memTreapDestroy(psRoot->psRight);

    // Free the root
    RFREE(psRoot);
  }
}

/* Shutdown the memory system */
void memShutDown(void)
{
  // Free up the allocated memory
  memTreapDestroy((TREAP_NODE*)psMemRoot);
}

/* Set a block heap to use for all memory allocation rather than standard malloc/free */
void memSetBlockHeap(BLOCK_HEAP* psHeap) { psCurrBlockHeap = psHeap; }

/* Get the current block heap */
BLOCK_HEAP* memGetBlockHeap(void) { return psCurrBlockHeap; }

/* compare two memory blocks
 * NOTE: key1 is always the block passed into the treap code
 *       and therefore not necessarily to be trusted
 */
SDWORD memBlockCmp(UDWORD key1, UDWORD key2)
{
  UDWORD start1, start2, end1, end2;

  // Calculate the edges of the memory blocks
  start1 = (UDWORD)(static_cast<uint8_t*>(((MEM_NODE*)key1)->pObj) + sizeof(MEM_NODE) + SAFETY_ZONE_SIZE);
  start2 = (UDWORD)(static_cast<uint8_t*>(((MEM_NODE*)key2)->pObj) + sizeof(MEM_NODE) + SAFETY_ZONE_SIZE);
  end1 = start1 + ((MEM_NODE*)key1)->size;
  end2 = start2 + ((MEM_NODE*)key2)->size;

  // see if one block is inside another
  if ((start1 >= start2 && end1 <= end2))// ||		// block 1 inside block 2
    //		(start2 >= start1 && end2 <= end1))			// block 2 inside block 1
    return 0;
  if (start1 < start2)
    // less than
    return -1;

  // greater than
  return 1;
}
