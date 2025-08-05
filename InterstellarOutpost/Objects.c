#include "pch.h"
/*
 * Objects.c
 *
 * The object system.
 *
 */

#include "Objects.h"
#include "ObjMem.h"

/* Initialise the object system */
BOOL objInitialise(void)
{
  if (!objmemInitialise())
    return FALSE;

  return TRUE;
}

/* Shutdown the object system */
BOOL objShutdown(void)
{
  objmemShutdown();

  return TRUE;
}

/*goes thru' the list passed in reversing the order so the first entry becomes 
the last and the last entry becomes the first!*/
void reverseObjectList(BASE_OBJECT** ppsList)
{
  BASE_OBJECT* psNext;

  //initialise the pointers
  BASE_OBJECT* psObjList = *ppsList;
  BASE_OBJECT* psPrev = psNext = NULL;
  BASE_OBJECT* psCurrent = psObjList;

  while (psCurrent != NULL)
  {
    psNext = psCurrent->psNext;
    psCurrent->psNext = psPrev;
    psPrev = psCurrent;
    psCurrent = psNext;
  }
  //set the list passed in to point to the new top
  *ppsList = psPrev;
}
