#include "pch.h"
#include "pieMode.h"
#include "tex.h"
#include "TextDraw.h"

void iV_Reset()
{
  _TEX_INDEX = 0;
  iV_ClearFonts();		// Initialize the IVIS font module.
}

void iV_ShutDown(void)

{
  pie_ShutDown();
  pie_TexShutDown();
}

