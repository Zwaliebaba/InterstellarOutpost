#include "pch.h"
#include "TextDraw.h"
#include "rendmode.h"
#include "pieMode.h"
#include "bug.h"
#include "tex.h"
#include "ivispatch.h"

#ifdef _WIN32
iError _iVERROR;
#endif

//*************************************************************************
// pass in true to reset the palette too.
void iV_Reset(int bPalReset)
{
  _TEX_INDEX = 0;
  iV_ClearFonts();		// Initialize the IVIS font module.
}

void iV_ShutDown(void)

{
  iV_DEBUG0("1\n");

#ifdef iV_DEBUG
	iV_HeapLog();
#endif

  iV_DEBUG0("4\n");
#ifdef _WIN32
  pie_ShutDown();
#endif
  iV_DEBUG0("5\n");

#ifdef _WIN32
  iV_VideoMemoryUnlock();
#endif

  iV_DEBUG0("6\n");

  pie_TexShutDown();

  iV_DEBUG0("7\n");

  //	_iv_heap_tidy();

  iV_DEBUG0("8\n");

  iV_DEBUG0("9\n");

  iV_DEBUG0("iVi[ShutDown] = successful\n");
}

//*************************************************************************

void iV_Stop(char* string, ...)

{
  va_list argptr;

  iV_ShutDown();
  va_start(argptr, string);
  vprintf(string, argptr);
  va_end(argptr);
  exit(0);
}

//*************************************************************************

void iV_Abort(char* string, ...)

{
  va_list argptr;

  va_start(argptr, string);
  vprintf(string, argptr);
  va_end(argptr);
}

//*************************************************************************

#ifndef FINALBUILD
void iV_Error(const long errorn, char* msge, ...)
{
#ifndef PIEPSX
  va_list argptr;

  va_start(argptr, msge);
  vsprintf(&_iVERROR.msge[0], msge, argptr);
  va_end(argptr);
  _iVERROR.n = errorn;
#else

	// ON playstation the output the messages as a printf
	DebugTrace("iV_ERROR:%s\n",msge));
#endif
}
#endif
