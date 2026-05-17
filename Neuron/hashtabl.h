#pragma once

/* flags key not used in hash function */
#define	UNUSED_KEY	-747

/* macros
 */

using HASHFUNC = uint32_t(*)(int iKey1, int iKey2);
using HASHFREEFUNC = void(*)(void* psElement);

/* structs
 */

struct HASHNODE
{
  int iKey1;
  int iKey2;
  void* psElement;
  struct HASHNODE* psNext;
};

struct HASHTABLE
{
  HASHNODE** ppsNode;
  HASHNODE* psNextNode;
  HASHFUNC pHashFunc;
  HASHFREEFUNC pFreeFunc;
  uint32_t udwTableSize;
  uint32_t udwElements;
  uint32_t udwExtElements;
  uint32_t udwElementSize;
  uint32_t sdwCurIndex;
};

/* functions
 */

bool hashTable_Create(HASHTABLE** ppsTable, uint32_t udwTableSize, uint32_t udwInitElements, uint32_t udwExtElements, uint32_t udwElementSize);
void hashTable_Destroy(HASHTABLE* psTable);
void hashTable_Clear(HASHTABLE* psTable);

void* hashTable_GetElement(HASHTABLE* psTable);
void hashTable_InsertElement(HASHTABLE* psTable, void* psElement, int iKey1, int iKey2);
bool hashTable_RemoveElement(HASHTABLE* psTable, void* psElement, int iKey1, int iKey2);
void* hashTable_FindElement(HASHTABLE* psTable, int iKey1, int iKey2);

void* hashTable_GetFirst(HASHTABLE* psTable);
void* hashTable_GetNext(HASHTABLE* psTable);

void hashTable_SetHashFunction(HASHTABLE* psTable, HASHFUNC pHashFunc);
void hashTable_SetFreeElementFunction(HASHTABLE* psTable, HASHFREEFUNC pFreeFunc);
