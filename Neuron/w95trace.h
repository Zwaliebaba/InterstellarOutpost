#pragma once

#ifdef _DEBUG

// redefine all the MFC macros to point to us

#undef  TRACE
#define TRACE   DebugTrace

#undef  TRACE0
#define TRACE0   DebugTrace

#undef  TRACE1
#define TRACE1   DebugTrace

#undef  TRACE2
#define TRACE2   DebugTrace

#undef  TRACE3
#define TRACE3   DebugTrace

// redefine OutputDebugStringA so that it works with 
// API calls
#undef OutputDebugString
#define OutputDebugString   DebugTrace

#endif
