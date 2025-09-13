#include "pch.h"
#include "Trig.h"
#include "LegacyDebug.h"
#include "Fractions.h"
#include "Mem.h"

#define PI 3.141592654

/* Number of steps between -1 and 1 for the inverse tables */
#define TRIG_ACCURACY	4096
#define TRIG_ACCMASK	0x0fff

/* Number of entries in sqrt table */
#define SQRT_ACCURACY	4096
#define SQRT_ACCBITS	12

/* The trig functions */
#ifdef _WIN32
#define SINFUNC		(FRACT)sin
#define COSFUNC		(FRACT)cos
#define ASINFUNC	(FRACT)asin
#define ACOSFUNC	(FRACT)acos
#else
// for PSX
#define SINFUNC		_mathstub
#define COSFUNC		_mathstub
#define ASINFUNC	_mathstub
#define ACOSFUNC	_mathstub

FRACT ArcCos(FRACT Input);

#endif

#ifdef _WIN32
static FRACT* aSin;
static FRACT* aCos;
static FRACT* aInvCos;
/* Square root table - not needed on PSX cos there is a fast hardware sqrt */
static FRACT* aSqrt;
static FRACT* aInvSin;
#endif

/* Initialize the Trig tables */
BOOL trigInitialize(void)
{
#ifdef _WIN32
  FRACT val, inc;
  UDWORD count;

  // Allocate the tables
  aSin = static_cast<FRACT*>(MALLOC(sizeof(FRACT) * TRIG_DEGREES));
  if (!aSin)
    return FALSE;
  aCos = static_cast<FRACT*>(MALLOC(sizeof(FRACT) * TRIG_DEGREES));
  if (!aCos)
    return FALSE;
  aInvSin = static_cast<FRACT*>(MALLOC(sizeof(FRACT) * TRIG_ACCURACY));
  if (!aInvSin)
    return FALSE;

  aInvCos = static_cast<FRACT*>(MALLOC(sizeof(FRACT) * TRIG_ACCURACY));
  if (!aInvCos)
    return FALSE;

  //#ifdef _WIN32
  aSqrt = static_cast<FRACT*>(MALLOC(sizeof(FRACT) * SQRT_ACCURACY));
  if (!aSqrt)
    return FALSE;

  // Initialize the tables
  // inc = 2*PI/TRIG_DEGREES
  inc = FRACTmul(FRACTCONST(2,1), FRACTCONST(PI,TRIG_DEGREES));
  val = FRACTCONST(0, 1);
  for (count = 0; count < TRIG_DEGREES; count++)
  {
    aSin[count] = SINFUNC(val);
    aCos[count] = COSFUNC(val);
    val += inc;
  }
  inc = FRACTCONST(2, TRIG_ACCURACY-1);
  val = FRACTCONST(-1, 1);
  for (count = 0; count < TRIG_ACCURACY; count++)
  {
    aInvSin[count] = FRACTmul(ASINFUNC(val), FRACTCONST(TRIG_DEGREES/2, PI));
    aInvCos[count] = FRACTmul(ACOSFUNC(val), FRACTCONST(TRIG_DEGREES/2, PI));
    val += inc;
  }

  //#ifdef _WIN32
  // Build the sqrt table
  for (count = 0; count < SQRT_ACCURACY; count++)
  {
    val = static_cast<FRACT>(count) / static_cast<FRACT>((SQRT_ACCURACY / 2));
    aSqrt[count] = sqrt(val);
  }
  //#endif

#else

#endif
  return TRUE;
}

/* Shutdown the trig tables */
void trigShutDown(void)
{
#ifdef _WIN32
  FREE(aSin);
  FREE(aCos);
  FREE(aInvSin);
  FREE(aInvCos);
  FREE(aSqrt);
#endif
}

/* Access the trig tables */
FRACT trigSin(SDWORD angle)
{
  if (angle < 0)
  {
    angle = (-angle) % TRIG_DEGREES;
    angle = TRIG_DEGREES - angle;
  }
  else
    angle = angle % TRIG_DEGREES;
  return aSin[angle % TRIG_DEGREES];
}

FRACT trigCos(SDWORD angle)
{
  if (angle < 0)
  {
    angle = (-angle) % TRIG_DEGREES;
    angle = TRIG_DEGREES - angle;
  }
  else
    angle = angle % TRIG_DEGREES;
  return aCos[angle % TRIG_DEGREES];
}

FRACT trigInvSin(FRACT val)
{
  SDWORD index;

  index = MAKEINT(FRACTmul(val, MAKEFRACT((TRIG_ACCURACY-1)/2))) + (TRIG_ACCURACY - 1) / 2;

  return aInvSin[index & TRIG_ACCMASK];
}

FRACT trigInvCos(FRACT val)
{
  SDWORD index;

  index = MAKEINT(FRACTmul(val, MAKEFRACT((TRIG_ACCURACY-1)/2))) + (TRIG_ACCURACY - 1) / 2;

  return aInvCos[index & TRIG_ACCMASK];
}
