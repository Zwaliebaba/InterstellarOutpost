#pragma once

#include "ivisdef.h"
#include "pieTypes.h"

#include <DirectXMath.h>

struct ATPART
{
  uint8_t status;
  uint8_t type;
  uint32_t size;
  DirectX::XMFLOAT3 position;
  DirectX::XMFLOAT3 velocity;
  iIMDShape* imd;
};

enum WT_CLASS
{
  WT_RAINING,
  WT_SNOWING,
  WT_NONE
};

void atmosInitSystem(void);
void atmosUpdateSystem(void);
void renderParticle(const ATPART* psPart);
void atmosDrawParticles(void);
void atmosSetWeatherType(WT_CLASS type);
WT_CLASS atmosGetWeatherType(void);

struct MISTAREA
{
  uint8_t type;
  uint8_t val;
  uint8_t base;
  int8_t vec;
};

extern MISTAREA* pMistValues;

