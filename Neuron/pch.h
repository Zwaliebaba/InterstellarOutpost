#ifndef INCLUDED_UNIVERSAL_INCLUDE_H
#define INCLUDED_UNIVERSAL_INCLUDE_H

#define _SILENCE_ALL_CXX17_DEPRECATION_WARNINGS
#define _CRT_SECURE_NO_WARNINGS
#define _WINSOCK_DEPRECATED_NO_WARNINGS

#include "Neuron.h"

#define TARGET_MSVC
#define USE_DIRECT3D

#define DARWINIA_VERSION "dev"			// Development
#define DARWINIA_EXE_VERSION 6,0,0,0				// Gold Master
#define STR_DARWINIA_EXE_VERSION "6, 0, 0, 0\0"	// Gold Master

#define APP_NAME        "Multiwinia"
#define APP_NAME_W      L"Multiwinia"

#define APP_VERSION     DARWINIA_VERSION

#ifdef TARGET_MSVC
#define APP_SYSTEM "PC"
#endif
#ifdef TARGET_OS_MACOSX
#ifdef __ppc__
#define APP_SYSTEM "Mac (PPC)"
#else
#define APP_SYSTEM "Mac (Intel)"
#endif
#endif
#ifdef TARGET_OS_LINUX
#define APP_SYSTEM "Linux"
#endif


// === PICK ONE OF THESE TARGETS ===
// === NOTE: These targets ALL refer to Multiwinia

#define    TARGET_DEBUG				1
//#define    TARGET_PC_HARDWARECOMPAT	1
//#define   TARGET_MULTIWINIA_DEMOONLY	1
//#define   TARGET_BETATEST_GROUP_ALL	1
//#define   TARGET_BETATEST_GROUP_A		1
//#define   TARGET_BETATEST_GROUP_B		1
//#define   TARGET_BETATEST_GROUP_C		1
//#define   TARGET_PC_PREVIEW			1
//#define   TARGET_PC_FULLGAME          1
//#define	TARGET_ASSAULT_STRESSTEST	1

#if TARGET_DEBUG + \
	TARGET_PC_HARDWARECOMPAT + \
	TARGET_MULTIWINIA_DEMOONLY + \
	TARGET_BETATEST_GROUP_ALL + \
	TARGET_BETATEST_GROUP_A + \
	TARGET_BETATEST_GROUP_B + \
	TARGET_BETATEST_GROUP_C + \
	TARGET_PC_PREVIEW + \
    TARGET_PC_FULLGAME + \
	TARGET_ASSAULT_STRESSTEST \
	!= 1
#error One and only one target should be defined.
#endif

// === PICK ONE OF THESE TARGETS ===


#define    DEBUG_RENDER_ENABLED
#define    FLOAT_NUMERICS

#define    USE_CRASHREPORTING

//#define    USE_SOUND_DSPEFFECTS
//#define    USE_SOUND_HW3D
//#define    USE_SOUND_MEMORY

//#define    USE_LOADERS

#ifdef TARGET_PC_FULLGAME
#define     DARWINIA_GAMETYPE "multiwinia"
#define     DUMP_DEBUG_LOG
//#define     LOCATION_EDITOR
#define     LAN_PLAY_ENABLED
#define     WAN_PLAY_ENABLED			
#define		NETWORK_STATS_ENABLED
#define     INCLUDEGAMEMODE_DOMINATION
#define     INCLUDEGAMEMODE_KOTH
#define     INCLUDEGAMEMODE_CTS
#define     INCLUDEGAMEMODE_ROCKET
#define     INCLUDEGAMEMODE_ASSAULT
#define     INCLUDEGAMEMODE_BLITZ
//#define	    INCLUDEGAMEMODE_TANKBATTLE
#define     INCLUDE_CRATES_BASIC
#define     INCLUDE_CRATES_ADVANCED
#define     INCLUDE_TUTORIAL
#define		AUTHENTICATION_LEVEL	1

  //#define     CHRISTMAS_DEMO

#define     BLOCK_OLD_DARWINIA_OBJECTS
#endif


#ifdef TARGET_PC_PREVIEW
#define     DARWINIA_GAMETYPE "pc-preview"
//#define     LAN_PLAY_ENABLED
//#define     WAN_PLAY_ENABLED
#define     MULTIPLAYER_DISABLED
#define     INCLUDEGAMEMODE_KOTH
#define     INCLUDEGAMEMODE_CTS
#define     INCLUDE_CRATES_BASIC
#define     INCLUDE_TUTORIAL
#define     PERMITTED_MAPS {MAPID_MP_KOTH_2P_1, MAPID_MP_KOTH_4P_1, MAPID_MP_CTS_2P_1, 0}
#endif

#ifdef TARGET_DEBUG
#define DARWINIA_GAMETYPE "debug"
//#define LOCATION_EDITOR
//#define SOUND_EDITOR
#define CHEATMENU_ENABLED
//#define GESTURE_EDITOR
#define NETWORK_STATS_ENABLED
//#define AVI_GENERATOR
//#define TRACK_MEMORY_LEAKS
//#define DUMP_DEBUG_LOG

#define TRACK_SYNC_RAND

#define    LAN_PLAY_ENABLED
#define    WAN_PLAY_ENABLED	
#define    WAN_PLAY_IF_NOT_ENABLED_NO_MESSAGE
#define    INCLUDEGAMEMODE_DOMINATION
#define    INCLUDEGAMEMODE_KOTH
#define    INCLUDEGAMEMODE_CTS
#define    INCLUDEGAMEMODE_ROCKET
#define    INCLUDEGAMEMODE_ASSAULT
#define    INCLUDEGAMEMODE_BLITZ
#define	   INCLUDEGAMEMODE_TANKBATTLE
#define    INCLUDEGAMEMODE_PROLOGUE
#define    INCLUDEGAMEMODE_CAMPAIGN
#define    INCLUDE_CRATES_BASIC
#define    INCLUDE_CRATES_ADVANCED
#define    INCLUDE_TUTORIAL
#define	   AUTHENTICATION_LEVEL	1	
#define	   INCLUDE_CRATE_HELP_WINDOW

#define    BLOCK_OLD_DARWINIA_OBJECTS

//#define	   TESTBED_ENABLED
//#define		SPECTATOR_ONLY
//#define    RENDER_CURSOR_3D
  //#define DUMP_DEBUG_LOG
#endif

#define DARWINIA_VERSION_STRING DARWINIA_PLATFORM "-" DARWINIA_GAMETYPE "-" DARWINIA_VERSION

#include <stdio.h>
#include <math.h>

#define TEXTURE_EXTENSION "bmp"
double iv_trunc_low_nibble(double x);

// Macros to disambiguate overloaded functions in the C++ version of <math.h>
double iv_atof(const char* str);
#ifdef __cplusplus
#define iv_sin(x)	 iv_trunc_low_nibble(sin(double(x)))
#define iv_cos(x)	 iv_trunc_low_nibble(cos(double(x)))
#define iv_tan(x)	 iv_trunc_low_nibble(tan(double(x)))
#define iv_sqrt(x)	 iv_trunc_low_nibble(sqrt(double(x)))
#define iv_pow(x, y) iv_trunc_low_nibble(pow(double(x), double(y)))
#define iv_exp(x)	 iv_trunc_low_nibble(exp(double(x)))
#define iv_log(x)	 iv_trunc_low_nibble(log(double(x)))
#define iv_asin(x)	 iv_trunc_low_nibble(asin(double(x)))
#define iv_acos(x)	 iv_trunc_low_nibble(acos(double(x)))
#define iv_atan(x)	 iv_trunc_low_nibble(atan(double(x)))
#endif

inline double iv_abs(double x) { if (x >= 0.0) return x;	else return -x; }

#if defined(TARGET_MSVC)
#pragma warning( disable : 4244 4305 4800 4018 4996 )

// Defines that will enable you to double click on a #pragma message
// in the Visual Studio output window.
#define MESSAGE_LINENUMBERTOSTRING(linenumber)	#linenumber
#define MESSAGE_LINENUMBER(linenumber)			MESSAGE_LINENUMBERTOSTRING(linenumber)
#define MESSAGE(x) message (__FILE__ "(" MESSAGE_LINENUMBER(__LINE__) "): "x) 

#include <crtdbg.h>
#define snprintf _snprintf

// Visual studio 2005 insists that we use the underscored versions
#include <string.h>
#define stricmp _stricmp
#define strupr _strupr
#define strnicmp _strnicmp
#define strlwr _strlwr

#include <stdlib.h>
#define itoa _itoa

#define DARWINIA_PLATFORM "win32"

// Use STL min() and max(), to avoid problems with macro expansion
#define NOMINMAX
#include <algorithm>
using std::min;
using std::max;

#define HAVE_DSOUND
#endif

#ifdef TARGET_MINGW
#define WIN32_LEAN_AND_MEAN
#include "windows.h"
#define HAVE_INET_NTOA
#define HAVE_DSOUND
#endif

#include "DirectXHelper.h"
#include "safegl.h"

#ifdef TESTBED_ENABLED
#define GRACE_TIME 20.0f
#else
#define GRACE_TIME 3.0f
#endif

#define SAFE_FREE(x)         {free(x);x=NULL;}
#define SAFE_DELETE(x)       {delete x;x=NULL;}
#define SAFE_DELETE_ARRAY(x) {delete[] x;x=NULL;}
#define SAFE_RELEASE(x)      {if(x){(x)->Release();x=NULL;}}

#define GL_DEBUG()			do{ while(int glError = glGetError()){	printf("glError: %d LINE: %d\n", glError, __LINE__); } while(0)

#endif
