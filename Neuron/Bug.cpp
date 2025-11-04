#include "pch.h"
#include "bug.h"
#include "ivi.h"




void _debug_create_log(void)

{
  FILE* fp;

  fp = fopen(iV_DEBUG_FILE, "w");
  if (fp)
    fclose(fp);
}

void iV_Debug(char* string, ...)

{
#ifndef PIEPSX
  va_list argptr;
  FILE* fp;

  fp = fopen(iV_DEBUG_FILE, "a");
  if (fp)
  {
    va_start(argptr, string);
    vfprintf(fp, string, argptr);
    va_end(argptr);
    fclose(fp);
  }
#else
#ifndef NO_IV_DEBUG_PRINTF
	DBPRINTF(("iv_debug : %s\n",string));
#endif
#endif
}
