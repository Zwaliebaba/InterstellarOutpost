/*
 * mem.h
 *
 * Interface to the malloc/free replacements
 */

#ifndef _mem_h
#define _mem_h

#include "LegacyDebug.h"

/* DEBUG_MALLOC == TRUE uses debugging malloc and free
   DEBUG_MALLOC == FALSE uses normal malloc and free */
#ifdef _DEBUG

#define DEBUG_MALLOC	TRUE

/* in fast debugging mode turn off heap and pointer valid checking - GJ */
#ifdef DEBUG_FAST
#define DEBUG_HEAP		FALSE
#define	NO_PTRVALID
#else
#define DEBUG_HEAP		TRUE
#endif

#else

#define DEBUG_MALLOC	FALSE
#define DEBUG_HEAP		FALSE

#endif

/* Function Prototypes */

/* Initialize the memory system */
extern BOOL memInitialize(void);
/* Shutdown the memory system */
extern void memShutDown(void);

/* Set a block heap to use for all memory allocation rather than standard malloc/free */
struct BLOCK_HEAP;
extern void memSetBlockHeap(struct BLOCK_HEAP* psHeap);
/* Get the current block heap */
extern struct BLOCK_HEAP* memGetBlockHeap(void);

#define MALLOC(size)		malloc(size)
#define FREE(ptr)			free(ptr)

#endif
