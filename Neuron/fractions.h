/*
 * fractions.h
 * 
 * Floating-point math utilities and type definitions.
 * All FRACT operations are now standard float arithmetic.
 */
#pragma once

#include <cmath>

#ifdef _DEBUG

SDWORD PercentFunc(const char* File, UDWORD Line, SDWORD a, SDWORD b);
SDWORD PerNumFunc(const char* File, UDWORD Line, SDWORD range, SDWORD a, SDWORD b);

#define PERCENT(a,b) PercentFunc(__FILE__,__LINE__,a,b)
#define PERNUM(range,a,b) PerNumFunc(__FILE__,__LINE__,range,a,b)

#else

#define PERCENT(a,b) (((a)*100)/(b))
#define PERNUM(range,a,b) (((a)*range)/(b))

#endif

// Floating-point types
using FRACT = float;
using FRACT_D = float;

// Rounding
#define ROUND(x) ((x)>=0 ? static_cast<SDWORD>((x) + 0.5f) : static_cast<SDWORD>((x) - 0.5f))

// Type conversion (these are simple casts now)
#define MAKEFRACT(x) static_cast<float>(x)
#define MAKEINT(x) static_cast<SDWORD>(x)
#define MAKEFRACT_D(x) static_cast<float>(x)
#define MAKEINT_D(x) static_cast<SDWORD>(x)

// Arithmetic operations (standard float operations)
#define FRACTmul(x,y) ((x)*(y))
#define FRACTdiv(x,y) ((x)/(y))
#define FRACTmul_1(x,y) ((x)*(y))
#define FRACTdiv_1(x,y) ((x)/(y))
#define FRACTmul_D(x,y) ((x)*(y))
#define FRACTdiv_D(x,y) ((x)/(y))

// Constants
#define FRACTCONST(a,b) (static_cast<float>(a) / static_cast<float>(b))
#define FRACTabs(a) std::fabs(a)

// Square root
#define fSQRT(x) std::sqrt(static_cast<float>(x))
#define fSQRT_D(x) std::sqrt(static_cast<float>(x))
#define iSQRT(x) std::sqrt(static_cast<float>(x))
#define fastRoot(x,y) std::sqrt((x)*(x) + (y)*(y))

