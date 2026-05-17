#pragma once

// DEPRECATED: PTRLIST is a hand-rolled linked list of void* scheduled for
// removal (see modern.md Phase C). New code must use std::vector<T*> instead.
// Do not add new callers - the malloc/free element storage below will be
// retired together with this container.

struct LISTNODE
{
  void* psElement;
  int32_t sdwKey;
  struct LISTNODE* psNext;
};

struct PTRLIST
{
  LISTNODE* psNode;
  LISTNODE* psCurNode;
  uint32_t udwTableSize;
  uint32_t udwElements;
  uint32_t udwExtElements;
  uint32_t udwElementSize;
  uint32_t sdwCurIndex;
  bool bDontGetNext;
};

/* functions
 */

bool ptrList_Create(PTRLIST** pptrList, uint32_t udwInitElements, uint32_t udwExtElements, uint32_t udwElementSize);
void ptrList_Destroy(PTRLIST* ptrList);
void ptrList_Clear(PTRLIST* ptrList);

void* ptrList_GetElement(PTRLIST* ptrList);
void ptrList_FreeElement(PTRLIST* ptrList, void* psElement);
void ptrList_InsertElement(PTRLIST* ptrList, void* psElement, int32_t sdwKey);
bool ptrList_RemoveElement(PTRLIST* ptrList, void* psElement, int32_t sdwKey);

void* ptrList_GetFirst(PTRLIST* ptrList);
void* ptrList_GetNext(PTRLIST* ptrList);
