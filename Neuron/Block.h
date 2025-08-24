#pragma once

#include "Mem.h"
#include "MemInt.h"

/**********************************************************************************/
/*                    type definitions                                            */

using BLOCK_HEAP_MEM = struct _block_heap_mem
{
  SDWORD size;		// size of block
  UBYTE* pFree;		// pointer to the start of the free memory section
  UBYTE* pMem;		// pointer to the base of the memory block
  UBYTE* pLastAllocated;	// The start of the last allocated block (so that it can be freed by blkSpecialFree

  struct _block_heap_mem* psNext;
};

using BLOCK_HEAP = struct _block_heap
{
  SDWORD init, ext;		// initial and extension block sizes
  BLOCK_HEAP_MEM* psBlocks;
  struct _block_heap* psNext;
};

/**********************************************************************************/
/*                    function prototypes                                         */

// initialise the block system
extern BOOL blkInitialise(void);

// shutdown the block system
extern void blkShutDown(void);

// Create a new block heap
extern BOOL blkCreate(BLOCK_HEAP** ppsHeap, SDWORD init, SDWORD ext);

// Release a block heap
extern void blkDestroy(BLOCK_HEAP* psHeap);

// Allocate some memory from a block heap
extern void* blkAlloc(BLOCK_HEAP* psHeap, SDWORD size);

// return a chunk of memory to the block
// this only does anything whith DEBUG_BLOCK defined
extern void blkFree(BLOCK_HEAP* psHeap, void* pMemToFree);

// Reset a block heap
extern void blkReset(BLOCK_HEAP* psHeap);

// Find which block a pointer is from if any
extern BLOCK_HEAP* blkFind(void* pPtr);

// check if a pointer is valid in a block
extern BOOL blkPointerValid(BLOCK_HEAP* psHeap, void* pData, SDWORD size);

// check if a pointer is valid in any currently allocated block
extern BOOL blkPointerValidAll(void* pData, SDWORD size);

// Note the call position for a blkAlloc or blkFree
extern void blkCallPos(const char* pFileName, SDWORD line);

void blkPrintDetails(BLOCK_HEAP* psHeap);
void blkReport(void);
BOOL blkSpecialFree(BLOCK_HEAP* psHeap, void* Ptr);
void blockSuspendUsage(void);
void blockUnsuspendUsage(void);

/**********************************************************************************/
/*                    macro definitions                                           */

#ifdef DEBUG_BLOCK

#define BLOCK_CREATE(ppsHeap, init, ext) \
	(blkCallPos(__FILE__, __LINE__), \
	 blkCreate((ppsHeap), (init), (ext)))

#define BLOCK_DESTROY(psHeap) \
	blkCallPos(__FILE__, __LINE__); \
	blkDestroy(psHeap)

#define BLOCK_ALLOC(psHeap, size) \
	(blkCallPos(__FILE__, __LINE__), \
	 blkAlloc(psHeap, size))

#define BLOCK_FREE(psHeap, pMemToFree) \
	blkCallPos(__FILE__, __LINE__); \
	blkFree(psHeap, pMemToFree)

#define BLOCK_RESET(psHeap) \
	blkCallPos(__FILE__, __LINE__); \
	blkReset(psHeap)

#define BLOCK_PTRVALID(psHeap, pData, size) \
	blkPointerValid(psHeap, pData, size)

#else

#define BLOCK_CREATE(ppsHeap, init, ext) \
	blkCreate((ppsHeap), (init), (ext))

#define BLOCK_DESTROY(psHeap) \
	blkDestroy(psHeap)

#define BLOCK_ALLOC(psHeap, size) \
	 blkAlloc(psHeap, size)

#define BLOCK_FREE(psHeap, pMemToFree) \
	blkFree(psHeap, pMemToFree)

#define BLOCK_RESET(psHeap) \
	blkReset(psHeap)

#define BLOCK_PTRVALID(psHeap, pData, size) \
	(TRUE)

#endif
