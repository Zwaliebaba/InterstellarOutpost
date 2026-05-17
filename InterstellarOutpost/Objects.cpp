#include "pch.h"
#include "Objects.h"

/* Initialize the object system */
bool objInitialize(void)
{
  if (!objmemInitialize())
    return false;

  return true;
}

/* Shutdown the object system */
bool objShutdown(void)
{
  objmemShutdown();

  return true;
}

/* reverseObjectList() is now a template defined in Objects.h */
