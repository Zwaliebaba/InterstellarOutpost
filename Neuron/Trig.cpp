/*
 * Trig.cpp - Trigonometric functions
 *
 * Uses std::sin/std::cos directly instead of lookup tables.
 * Angle input is in degrees (0-360).
 */
#include "pch.h"
#include "Trig.h"
#include "Fractions.h"

namespace {
  constexpr float kPi = 3.14159265358979323846f;
  constexpr float kDegToRad = kPi / 180.0f;
  constexpr float kRadToDeg = 180.0f / kPi;
}

/* Sine of angle in degrees */
FRACT trigSin(SDWORD angle)
{
  // Normalize angle to 0-359
  angle = angle % TRIG_DEGREES;
  if (angle < 0) angle += TRIG_DEGREES;
  
  return std::sin(static_cast<float>(angle) * kDegToRad);
}

/* Cosine of angle in degrees */
FRACT trigCos(SDWORD angle)
{
  // Normalize angle to 0-359
  angle = angle % TRIG_DEGREES;
  if (angle < 0) angle += TRIG_DEGREES;
  
  return std::cos(static_cast<float>(angle) * kDegToRad);
}

/* Inverse cosine - returns angle in degrees */
FRACT trigInvCos(FRACT val)
{
  // Clamp to valid range [-1, 1]
  if (val < -1.0f) val = -1.0f;
  if (val > 1.0f) val = 1.0f;
  
  return std::acos(val) * kRadToDeg;
}
