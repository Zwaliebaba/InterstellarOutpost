/*
 * Trig.cpp - Trigonometric functions
 *
 * Uses std::sin/std::cos directly with radians internally.
 * Angle input is in degrees (0-360) for legacy compatibility.
 * 
 * For new code, prefer using std::sin/std::cos directly with radians,
 * or use Transform::DegreesToRadians() / Transform::AngleToRadians().
 */
#include "pch.h"
#include "Trig.h"
#include "Fractions.h"
#include <cmath>

namespace {
  constexpr float kDegToRad = 3.14159265358979323846f / 180.0f;
  constexpr float kRadToDeg = 180.0f / 3.14159265358979323846f;
}

/* Initialize - no longer needs lookup tables */
bool trigInitialize(void)
{
  return true;
}

/* Shutdown - nothing to free */
void trigShutDown(void)
{
}

/* Sine of angle in degrees - calls std::sin with radians internally */
FRACT trigSin(int32_t angle)
{
  float radians = static_cast<float>(angle) * kDegToRad;
  return std::sin(radians);
}

/* Cosine of angle in degrees - calls std::cos with radians internally */
FRACT trigCos(int32_t angle)
{
  float radians = static_cast<float>(angle) * kDegToRad;
  return std::cos(radians);
}

/* Inverse cosine - returns angle in degrees */
FRACT trigInvCos(FRACT val)
{
  // Clamp to valid range [-1, 1]
  if (val < -1.0f) val = -1.0f;
  if (val > 1.0f) val = 1.0f;
  
  return std::acos(val) * kRadToDeg;
}

/* Inverse sine - returns angle in degrees */
FRACT trigInvSin(FRACT val)
{
  // Clamp to valid range [-1, 1]
  if (val < -1.0f) val = -1.0f;
  if (val > 1.0f) val = 1.0f;
  
  return std::asin(val) * kRadToDeg;
}
