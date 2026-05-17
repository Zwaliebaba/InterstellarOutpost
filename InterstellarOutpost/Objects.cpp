#include "pch.h"
#include "Objects.h"

/* Initialize the object system */
BOOL objInitialize(void)
{
  if (!objmemInitialize())
    return FALSE;

  return TRUE;
}

/* Shutdown the object system */
BOOL objShutdown(void)
{
  objmemShutdown();

  return TRUE;
}

/* reverseObjectList() is now a template defined in Objects.h */
