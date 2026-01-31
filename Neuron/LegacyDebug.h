#pragma once

#if defined(_DEBUG) && defined(DEBUG_GROUP0)
#define DBP0(x)             DebugTrace(x)
#else
#define DBP0(x)             __noop(x)
#endif

#if defined(_DEBUG) && defined(DEBUG_GROUP1)
#define DBP1(x)             DebugTrace(x)
#else
#define DBP1(x)             __noop(x)
#endif

#if defined(_DEBUG) && defined(DEBUG_GROUP2)
#define DBP2(x)             DebugTrace(x)
#else
#define DBP2(x)             __noop(x)
#endif

#if defined(_DEBUG) && defined(DEBUG_GROUP3)
#define DBP3(x)							DebugTrace(x)
#else
#define DBP3(x)             __noop(x)
#endif

#if defined(_DEBUG) && defined(DEBUG_GROUP4)
#define DBP4(x)							DebugTrace(x)
#else
#define DBP4(x)             __noop(x)
#endif

#if defined(_DEBUG) && defined(DEBUG_GROUP5)
#define DBP5(x)							DebugTrace(x)
#else
#define DBP5(x)             __noop(x)
#endif

#if defined(_DEBUG) && defined(DEBUG_GROUP6)
#define DBP6(x)							DebugTrace(x)
#else
#define DBP6(x)             __noop(x)
#endif

#if defined(_DEBUG) && defined(DEBUG_GROUP7)
#define DBP7(x)							DebugTrace(x)
#else
#define DBP7(x)             __noop(x)
#endif

#if defined(_DEBUG) && defined(DEBUG_GROUP8)
#define DBP8(x)							DebugTrace(x)
#else
#define DBP8(x)             __noop(x)
#endif

#if defined(_DEBUG) && defined(DEBUG_GROUP9)
#define DBP9(x)							DebugTrace(x)
#else
#define DBP9(x)             __noop(x)
#endif

