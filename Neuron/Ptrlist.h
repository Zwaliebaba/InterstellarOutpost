#pragma once

// DEPRECATED: PTRLIST is a hand-rolled linked list of void* scheduled for
// removal (see modern.md Phase C). New code must use std::vector<T*> instead.
// Do not add new callers - the malloc/free element storage below will be
// retired together with this container.

struct LISTNODE
{
  void* psElement;
  SDWORD sdwKey;
  struct LISTNODE* psNext;
};

struct PTRLIST
{
  LISTNODE* psNode;
  LISTNODE* psCurNode;
  UDWORD udwTableSize;
  UDWORD udwElements;
  UDWORD udwExtElements;
  UDWORD udwElementSize;
  UDWORD sdwCurIndex;
  bool bDontGetNext;
};

/* functions
 */

bool ptrList_Create(PTRLIST** pptrList, UDWORD udwInitElements, UDWORD udwExtElements, UDWORD udwElementSize);
void ptrList_Destroy(PTRLIST* ptrList);
void ptrList_Clear(PTRLIST* ptrList);

void* ptrList_GetElement(PTRLIST* ptrList);
void ptrList_FreeElement(PTRLIST* ptrList, void* psElement);
void ptrList_InsertElement(PTRLIST* ptrList, void* psElement, SDWORD sdwKey);
bool ptrList_RemoveElement(PTRLIST* ptrList, void* psElement, SDWORD sdwKey);

void* ptrList_GetFirst(PTRLIST* ptrList);
void* ptrList_GetNext(PTRLIST* ptrList);
