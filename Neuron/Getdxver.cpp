/**************************************************************************

    GetDXVer.cpp

    Demonstrates how applications can detect what version of DirectX
    is installed.

 **************************************************************************/
/**************************************************************************

    (C) Copyright 1995-1997 Microsoft Corp.  All rights reserved.

    You have a royalty-free right to use, modify, reproduce and
    distribute the Sample Files (and/or any modified version) in
    any way you find useful, provided that you agree that
    Microsoft has no warranty obligations or liability for any
    Sample Application Files which are modified.

 **************************************************************************/

#include <d3drm.h>
#include <ddraw.h>
#include <dinput.h>
#include <windows.h>
#include <windowsx.h>

/****************************************************************************
   *
   *      GetDXVersion
   *
   *  This function returns two arguments:
   *	dwDXVersion:
   *	    0	    No DirectX installed
   *	    0x100   DirectX version 1 installed
   *	    0x200   DirectX 2 installed
   *	    0x300   DirectX 3 installed
   *	    0x500   At least DirectX 5 installed.
   *      0x600   At least DirectX 6 installed.
   *	dwDXPlatform:
   *	    0	                            Unknown (This is a failure case. Should never happen)
   *	    VER_PLATFORM_WIN32_WINDOWS	    Windows 9X platform
   *	    VER_PLATFORM_WIN32_NT	    Windows NT platform
   *
   * Please note that this code is intended as a general guideline. Your app will
   * probably be able to simply query for functionality (via COM's QueryInterface)
   * for one or two components.
   * Please also note:
   *      "if (dxVer != 0x500) return FALSE;" is BAD.
   *      "if (dxVer < 0x500) return FALSE;" is MUCH BETTER.
   * to ensure your app will run on future releases of DirectX.
   *
   ****************************************************************************/

void GetDXVersion(LPDWORD pdwDXVersion, LPDWORD pdwDXPlatform)
{
  /*
   * Not NT... must be Win9x
   */
  *pdwDXPlatform = VER_PLATFORM_WIN32_WINDOWS;
  *pdwDXVersion = 0x600;
}
