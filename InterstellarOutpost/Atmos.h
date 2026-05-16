#pragma once

#include "ivisdef.h"
#include "pieTypes.h"

struct ATPART
{
  uint8_t status;
  uint8_t type;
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
extern void renderParticle(const ATPART* psPart);
extern void atmosDrawParticles(void);
extern void atmosSetWeatherType(WT_CLASS type);
extern WT_CLASS atmosGetWeatherType(void);

struct MISTAREA
{
  uint8_t type;
  uint8_t val;
  uint8_t base;
  int8_t vec;
};

extern MISTAREA* pMistValues;

