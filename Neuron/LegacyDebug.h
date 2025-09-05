#pragma once

#ifdef _DEBUG

#define DBPRINTF(x)	 DebugTrace x
#define DBMB(x)			 DebugTrace x
#define DBERROR(x)   Fatal x

#else

#define DBPRINTF(x)	 __noop x
#define DBMB(x)			 __noop x
#define DBERROR(x)   __noop x

#endif

#if defined(_DEBUG) && defined(DEBUG_GROUP0)
#define DBP0(x)							DBPRINTF(x)
#define DBMB0(x)						DBMB(x)
#else
#define DBP0(x)             __noop(x)
#define DBMB0(x)            __noop(x)
#endif

#if defined(_DEBUG) && defined(DEBUG_GROUP1)
#define DBP1(x)							DBPRINTF(x)
#define DBMB1(x)						DBMB(x)
#else
#define DBP1(x)             __noop(x)
#define DBMB1(x)            __noop(x)
#endif

#if defined(_DEBUG) && defined(DEBUG_GROUP2)
#define DBP2(x)							DBPRINTF(x)
#define DBMB2(x)						DBMB(x)
#else
#define DBP2(x)             __noop(x)
#define DBMB2(x)            __noop(x)
#endif

#if defined(_DEBUG) && defined(DEBUG_GROUP3)
#define DBP3(x)							DBPRINTF(x)
#define DBMB3(x)						DBMB(x)
#else
#define DBP3(x)             __noop(x)
#define DBMB3(x)            __noop(x)
#endif

#if defined(_DEBUG) && defined(DEBUG_GROUP4)
#define DBP4(x)							DBPRINTF(x)
#define DBMB4(x)						DBMB(x)
#else
#define DBP4(x)             __noop(x)
#define DBMB4(x)            __noop(x)
#endif

#if defined(_DEBUG) && defined(DEBUG_GROUP5)
#define DBP5(x)							DBPRINTF(x)
#define DBMB5(x)						DBMB(x)
#else
#define DBP5(x)             __noop(x)
#define DBMB5(x)            __noop(x)
#endif

#if defined(_DEBUG) && defined(DEBUG_GROUP6)
#define DBP6(x)							DBPRINTF(x)
#define DBMB6(x)						DBMB(x)
#else
#define DBP6(x)             __noop(x)
#define DBMB6(x)            __noop(x)
#endif

#if defined(_DEBUG) && defined(DEBUG_GROUP7)
#define DBP7(x)							DBPRINTF(x)
#define DBMB7(x)						DBMB(x)
#else
#define DBP7(x)             __noop(x)
#define DBMB7(x)            __noop(x)
#endif

#if defined(_DEBUG) && defined(DEBUG_GROUP8)
#define DBP8(x)							DBPRINTF(x)
#define DBMB8(x)						DBMB(x)
#else
#define DBP8(x)             __noop(x)
#define DBMB8(x)            __noop(x)
#endif

#if defined(_DEBUG) && defined(DEBUG_GROUP9)
#define DBP9(x)							DBPRINTF(x)
#define DBMB9(x)						DBMB(x)
#else
#define DBP9(x)             __noop(x)
#define DBMB9(x)            __noop(x)
#endif

