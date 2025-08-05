#pragma once

#include <stdarg.h>

#if defined(_DEBUG)
#include <crtdbg.h>
#endif

inline void DebugTraceV(_In_z_ _Printf_format_string_ const char* _format, va_list _argList)
{
#ifdef _DEBUG
  char buff[1024];
  (void)vsprintf_s(buff, sizeof(buff), _format, _argList);
  OutputDebugString(buff);
#else
  UNREFERENCED_PARAMETER(_format);
#endif
}

inline void DebugTrace(_In_z_ _Printf_format_string_ const char* _format, ...)
{
#ifdef _DEBUG
  va_list args;
  va_start(args, _format);

  DebugTraceV(_format, args);
#else
  UNREFERENCED_PARAMETER(_format);
#endif
}

inline _Noreturn void Fatal([[maybe_unused]] _In_z_ _Printf_format_string_ const char* _format, ...)
{
  __debugbreak();
  while (1);
}

#define ASSERT(expression)                   (void)((!!(expression)) || (Fatal(_CRT_WIDE("Assert Failure")), 0))
#define ASSERT_TEXT(expression, ...)         (void)((!!(expression)) || (Fatal(__VA_ARGS__), 0))

#ifdef _DEBUG
#define DEBUG_ASSERT(expression)             ASSERT(expression)
#define DEBUG_ASSERT_TEXT(expression, ...)   ASSERT_TEXT(expression, __VA_ARGS__)
#define DEBUG_WARNING(expression, ...)       (void)((!(expression)) || (DebugTrace(__VA_ARGS__), 0))

#else
#define DEBUG_ASSERT(expression)             (__noop(expression))
#define DEBUG_ASSERT_TEXT(expression, ...)   (__noop(expression, __VA_ARGS__))
#define DEBUG_WARNING(expression, ...)       (__noop(expression, __VA_ARGS__))

#endif

#include "types.h"

extern void dbg_printf(const char* pFormat, ...);
extern void dbg_SetOutputFile(const char* pFilename);
extern void dbg_NoOutputFile(void);
extern void dbg_SetOutputString(void);
extern void dbg_NoOutputString(void);
extern void dbg_MessageBox(const char* pFormat, ...);
extern void dbg_ErrorPosition(const char* pFile, UDWORD Line);
extern void dbg_ErrorBox(const char* pFormat, ...);
extern void dbg_AssertPosition(const char* pFile, UDWORD Line);
extern void dbg_Assert(bool Expression, const char* pFormat, ...);

/*****************************************************************************************
 *
 * Definitions for message box callback functions
 *
 */

typedef enum _db_mbretval
{
  DBR_USE_WINDOWS_MB,		// display the windows MB after the callback
  DBR_YES,				// yes button pressed
  DBR_NO,					// no button pressed
  DBR_OK,					// ok button pressed
  DBR_CANCEL,				// cancel button pressed
} DB_MBRETVAL;

// message box callback function
typedef DB_MBRETVAL (*DB_MBCALLBACK)(SBYTE* pBuffer);

// Set the message box callback
extern void dbg_SetMessageBoxCallback(DB_MBCALLBACK callback);

// set the error box callback
extern void dbg_SetErrorBoxCallback(DB_MBCALLBACK callback);

// Set the assert box callback
extern void dbg_SetAssertCallback(DB_MBCALLBACK callback);

/****************************************************************************************
 *
 * Conditional debugging macro's that can be selectively turned on or off on a file
 * by file basis.
 *
 */

//#define DEBUG_GROUP0
//#define DEBUG_GROUP1
//#define DEBUG_GROUP2
//#define DEBUG_GROUP3
//#define DEBUG_GROUP4
//#define DEBUG_GROUP5
//#define DEBUG_GROUP6
//#define DEBUG_GROUP7
//#define DEBUG_GROUP8
//#define DEBUG_GROUP9

#ifdef DEBUG_GROUP0
#define DBP0(_text, ...)              DebugTrace(_text, ##__VA_ARGS__)
#else
#define DBP0(_text, ...)              __noop(_text, ##__VA_ARGS__)
#endif

#ifdef DEBUG_GROUP1
#define DBP1(_text, ...)              DebugTrace(_text, ##__VA_ARGS__)
#else
#define DBP1(_text, ...)              __noop(_text, ##__VA_ARGS__)
#endif

#ifdef DEBUG_GROUP2
#define DBP2(_text, ...)              DebugTrace(_text, ##__VA_ARGS__)
#else
#define DBP2(_text, ...)              __noop(_text, ##__VA_ARGS__)
#endif

#ifdef DEBUG_GROUP3
#define DBP3(_text, ...)              DebugTrace(_text, ##__VA_ARGS__)
#else
#define DBP3(_text, ...)              __noop(_text, ##__VA_ARGS__)
#endif

#ifdef DEBUG_GROUP4
#define DBP4(_text, ...)              DebugTrace(_text, ##__VA_ARGS__)
#else
#define DBP4(_text, ...)              __noop(_text, ##__VA_ARGS__)
#endif

#ifdef DEBUG_GROUP5
#define DBP5(_text, ...)              DebugTrace(_text, ##__VA_ARGS__)
#else
#define DBP5(_text, ...)              __noop(_text, ##__VA_ARGS__)
#endif

#ifdef DEBUG_GROUP6
#define DBP6(_text, ...)              DebugTrace(_text, ##__VA_ARGS__)
#else
#define DBP6(_text, ...)              __noop(_text, ##__VA_ARGS__)
#endif

#ifdef DEBUG_GROUP7
#define DBP7(_text, ...)              DebugTrace(_text, ##__VA_ARGS__)
#else
#define DBP7(_text, ...)              __noop(_text, ##__VA_ARGS__)
#endif

#ifdef DEBUG_GROUP8
#define DBP8(_text, ...)              DebugTrace(_text, ##__VA_ARGS__)
#else
#define DBP8(_text, ...)              __noop(_text, ##__VA_ARGS__)
#endif

#ifdef DEBUG_GROUP9
#define DBP9(_text, ...)              DebugTrace(_text, ##__VA_ARGS__)
#else
#define DBP9(_text, ...)              __noop(_text, ##__VA_ARGS__)
#endif
