#pragma once

#include "ivisdef.h"
#include "pieTypes.h"

struct ATPART
{
  UBYTE status;
  UBYTE type;
  UDWORD size;
  PIEVECTORF position;
  PIEVECTORF velocity;
  iIMDShape* imd;
};

enum WT_CLASS
{
  WT_RAINING,
  WT_SNOWING,
  WT_NONE
};

extern void atmosInitSystem(void);
extern void atmosUpdateSystem(void);
extern void renderParticle(ATPART* psPart);
extern void atmosDrawParticles(void);
extern void atmosSetWeatherType(WT_CLASS type);
extern WT_CLASS atmosGetWeatherType(void);

struct MISTAREA
{
  UBYTE type;
  UBYTE val;
  UBYTE base;
  SBYTE vec;
};

extern MISTAREA* pMistValues;

