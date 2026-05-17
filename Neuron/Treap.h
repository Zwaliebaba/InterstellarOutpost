/*
 * Treap.h
 *
 * A balanced binary tree implementation
 *
 * Overhead for using the treap is -
 *		Overhead for the heap used by the treap :
 *                  24 bytes + 4 bytes per extension
 *      12 bytes for the root
 *      20 bytes per node
 */
#ifndef _treap_h
#define _treap_h

#include "LegacyDebug.h"
#include "types.h"
#include <cstdint>

/* Turn on and off the treap debugging */
#ifdef _DEBUG
#define DEBUG_TREAP true
#else
#define DEBUG_TREAP false
#endif

/* Function type for the object compare
 * return -1 for less
 *         1 for more
 *         0 for equal
 */
using TREAP_CMP = SDWORD(*)(uintptr_t key1, uintptr_t key2);

/* The basic elements in the treap node.
 * These are done as macros so that the memory system
 * can use parts of the treap system.
 */
#define TREAP_NODE_BASE \
	uintptr_t			key;				/* The key to sort the node on */ \
	UDWORD				priority;			/* Treap priority */ \
	void				*pObj;				/* The object stored in the treap */ \
	struct TREAP_NODE	*psLeft, *psRight	/* The sub trees */

/* The debug info */
#define TREAP_NODE_DEBUG \
	const char* pFile;	/* file the node was created in */ \
	SDWORD				line	/* line the node was created at */

struct TREAP_NODE
{
  TREAP_NODE_BASE;
};

/* Treap data structure */
struct TREAP
{
  TREAP_CMP cmp;		// comparison function
  TREAP_NODE* psRoot;	// root of the tree

};

/****************************************************************************************/
/*                           Function Protoypes                                         */
/*                                                                                      */
/*      These should not be called directly - use the macros below                      */

/* Store the location in C code at which a call to the heap was made */
void treapSetCallPos(const char* pFileName, SDWORD lineNumber);

/* Function type for object equality */
//typedef BOOL (*TREAP_EQUAL)(void *pObj1, void *pObj2);

/* Function to create a treap
 * Pass in key comparison function
 * Initial number of nodes to allocate
 * Number of additional nodes to allocate when extending
 */
bool treapCreate(TREAP** ppsTreap, TREAP_CMP cmp, UDWORD init, UDWORD ext);

/* Add an object to a treap
 */
bool treapAdd(TREAP* psTreap, uintptr_t key, void* pObj);

/* Remove an object from the treap */
bool treapDel(TREAP* psTreap, uintptr_t key);

/* Find an object in a treap */
void* treapFind(TREAP* psTreap, uintptr_t key);

/* Release all the nodes in the treap */
void treapReset(TREAP* psTreap);

/* Destroy a treap and release all the memory associated with it */
void treapDestroy(TREAP* psTreap);

/* Display the treap structure using DBPRINTF */
void treapDisplay(TREAP* psTreap);

/* Return the object with the smallest key in the treap
 * This is useful if the objects in the treap need to be
 * deallocated.  i.e. getSmallest, delete from treap, free memory
 */
void* treapGetSmallest(TREAP* psTreap);

/****************************************************************************************/
/*                            Comparison Functions                                      */

/* A useful comparison function - keys are string pointers */
SDWORD treapStringCmp(uintptr_t key1, uintptr_t key2);

/****************************************************************************************/
/*                            Macro definitions                                         */


// release versions of the TREAP calls
#define TREAP_CREATE(ppsTreap, cmp, init, ext) \
	 treapCreate(ppsTreap, cmp, init, ext)

#define TREAP_ADD(psTreap, key, pObject) \
	 treapAdd(psTreap, key, pObject)

#define TREAP_DEL(psTreap, key) \
	treapDel(psTreap, key)

#define TREAP_FIND(psTreap, key) \
	treapFind(psTreap, key)

#define TREAP_RESET(psTreap) \
	treapReset(psTreap)

#define TREAP_DESTROY(psTreap) \
	treapDestroy(psTreap)

#define TREAP_DISPLAY(psTreap)

#define TREAP_GETSMALLEST(psTreap) \
	treapGetSmallest(psTreap)


#endif
