// The one owner of the Windows macro family (AGENTS.md §4). Anything that needs <windows.h> includes this header
// instead, and nothing else in the tree defines any of these macros: two owners of one macro is C4005, fatal under /WX.
#pragma once

#define NOMINMAX
#define WIN32_LEAN_AND_MEAN
#define NOMCX
#define NOSERVICE
#define NOHELP

#include <windows.h>
