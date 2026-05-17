#include "pch.h"
#include "animobj.h"
#include "gtime.h"
#include "hashtabl.h"

/* allocation sizes for anim object table */

#define	ANIM_OBJ_INIT		100
#define	ANIM_OBJ_EXT		20


/* max number of slots in hash table - prime numbers are best because hash
 * function used here is modulous of object pointer with table size -
 * prime number nearest 500 is 499.
 * Table of nearest primes in Binstock+Rex, "Practical Algorithms" p 91.
 */
#define	ANIM_HASH_TABLE_SIZE	499

/* Allocation sizes for the anim heap */
#define ANIM_INIT				10
#define ANIM_EXT				5

/* global variables */

static HASHTABLE* g_pAnimObjTable;
static ANIMOBJDIEDTESTFUNC g_pDiedFunc;

/* local functions */

static UINT animObj_HashFunction(int iKey1, int iKey2);
static void animObj_HashFreeElementFunc(void* psElement);

/*
 * Anim functions
 */

bool animObj_Init(ANIMOBJDIEDTESTFUNC pDiedFunc)
{
  int32_t iSize = sizeof(ANIM_OBJECT);

  /* allocate hashtable */
  hashTable_Create(&g_pAnimObjTable, ANIM_HASH_TABLE_SIZE, ANIM_OBJ_INIT, ANIM_OBJ_EXT, iSize);

  /* set local hash table functions */
  hashTable_SetHashFunction(g_pAnimObjTable, animObj_HashFunction);
  hashTable_SetFreeElementFunction(g_pAnimObjTable, animObj_HashFreeElementFunc);

  /* set global died test function */
  g_pDiedFunc = pDiedFunc;

  return true;
}

bool animObj_Shutdown(void)
{
  /* destroy hash table */
  hashTable_Destroy(g_pAnimObjTable);

  return true;
}

void animObj_SetDoneFunc(ANIM_OBJECT* psObj, ANIMOBJDONEFUNC pDoneFunc) { psObj->pDoneFunc = pDoneFunc; }

/*
 * animObj_HashFunction
 *
 * Takes object pointer and id and returns hashed index
 */

static UINT animObj_HashFunction(int iKey1, int iKey2) { return (iKey1 + iKey2) % ANIM_HASH_TABLE_SIZE; }

static void animObj_HashFreeElementFunc(void* psElement)
{
  }

void animObj_Update(void)
{
  ANIM_OBJECT* psObj = static_cast<ANIM_OBJECT*>(hashTable_GetFirst(g_pAnimObjTable));

  while (psObj != nullptr)
  {
    bool bRemove = false;

    /* test whether parent object has died */
    if (g_pDiedFunc != nullptr)
      bRemove = (g_pDiedFunc)(psObj->psParent);

    /* remove any expired (non-looping) animations */
    if ((bRemove == false) && (psObj->uwCycles != 0))
    {
      int32_t dwTime = gameTime - psObj->udwStartTime - psObj->udwStartDelay;

      if (dwTime > (psObj->psAnim->uwAnimTime * psObj->uwCycles))
      {
        /* fire callback if set */
        if (psObj->pDoneFunc != nullptr)
          (psObj->pDoneFunc)(psObj);

        bRemove = true;
      }
    }

    /* remove object if flagged */
    if (bRemove == true)
      if (hashTable_RemoveElement(g_pAnimObjTable, psObj, (int)psObj->psParent, psObj->psAnim->uwID) == false)
        Fatal("animObj_Update: couldn't remove anim obj\n");

    psObj = static_cast<ANIM_OBJECT*>(hashTable_GetNext(g_pAnimObjTable));
  }
}

/*
 * anim_Add
 *
 * uwCycles=0 for infinite looping
 */

ANIM_OBJECT* animObj_Add(void* pParentObj, int iAnimID, uint32_t udwStartDelay, uint16_t uwCycles)
{
  BASEANIM* psAnim = anim_GetAnim(static_cast<uint16_t>(iAnimID));
  uint16_t uwObj;

  ASSERT_TEXT(psAnim != NULL, "anim_AddAnimObject: anim id %i not found\n", iAnimID );

  /* get object from table */
  ANIM_OBJECT* psObj = static_cast<ANIM_OBJECT*>(hashTable_GetElement(g_pAnimObjTable));

  if (psObj == nullptr)
  {
    Fatal("animObj_Add: No room in hash table\n");
    return (nullptr);
  }

  /* init object */
  psObj->uwID = static_cast<uint16_t>(iAnimID);
  psObj->psAnim = (ANIM3D*)psAnim;
  psObj->udwStartTime = gameTime;
  psObj->udwStartDelay = udwStartDelay;
  psObj->uwCycles = uwCycles;
  psObj->bVisible = true;
  psObj->psParent = pParentObj;
  psObj->pDoneFunc = nullptr;

  /* allocate component objects */
  if (psAnim->animType == ANIM_3D_TRANS)
    uwObj = psAnim->uwObj;
  else
    uwObj = psAnim->uwStates;

  if (uwObj > ANIM_MAX_COMPONENTS)
    Fatal("animObj_Add: number of components too small\n");

  /* set parent pointer and shape pointer */
  for (uint16_t i = 0; i < uwObj; i++)
  {
    psObj->apComponents[i].psParent = pParentObj;
    psObj->apComponents[i].psShape = psObj->psAnim->apFrame[i];
  }

  /* insert object in table by parent */
  hashTable_InsertElement(g_pAnimObjTable, psObj, (int)pParentObj, iAnimID);

  return psObj;
}

/*
 * animObj_GetFrame3D
 *
 * returns NULL if animation not started yet
 */

uint16_t animObj_GetFrame3D(ANIM_OBJECT* psObj, uint16_t uwObj, VECTOR3D* psVecPos, VECTOR3D* psVecRot, VECTOR3D* psVecScale)
{
  /* get local anim pointer */
  ANIM3D* psAnim = psObj->psAnim;

  return anim_GetFrame3D(psAnim, uwObj, gameTime, psObj->udwStartTime, psObj->udwStartDelay, psVecPos, psVecRot, psVecScale);
}

ANIM_OBJECT* animObj_Find(void* pParentObj, int iAnimID)
{
  return static_cast<ANIM_OBJECT*>(hashTable_FindElement(g_pAnimObjTable, (int)pParentObj, iAnimID));
}

bool animObj_Remove(ANIM_OBJECT** ppsObj, int iAnimID)
{
  bool bRemOK = hashTable_RemoveElement(g_pAnimObjTable, *ppsObj, (int)(*ppsObj)->psParent, iAnimID);
  //init the animation
  *ppsObj = nullptr;

  return bRemOK;
}
