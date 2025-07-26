#include "pch.h"

#include <float.h>
#include <math.h>

#include "vector3.h"
#include "math_utils.h"
#include "random_number.h"
#include "vector2.h"

const Vector3 g_upVector(0.0, 1.0, 0.0f);
const Vector3 g_zeroVector(0.0, 0.0, 0.0f);

float FromRand(const RandomFloat& frandWrapper)
{
#ifdef TRACK_SYNC_RAND
  return DebugSyncFrand(frandWrapper.file, frandWrapper.line, 0.0, frandWrapper.v);
#else
	return _syncfrand(frandWrapper.v);
#endif
}

float FromRand(const SymmetricRandomFloat& sfrandWrapper)
{
#ifdef TRACK_SYNC_RAND
  float val = sfrandWrapper.v;
  return DebugSyncFrand(sfrandWrapper.file, sfrandWrapper.line, -val / 2.0, val / 2.0f);
#else
	return _syncsfrand(sfrandWrapper.v);
#endif
}

// ******************
//  Public Functions
// ******************

void Vector3::RotateAroundX(float _angle) { FastRotateAround(Vector3(1, 0, 0), _angle); }

void Vector3::RotateAroundY(float _angle) { FastRotateAround(g_upVector, _angle); }

void Vector3::RotateAroundZ(float _angle) { FastRotateAround(Vector3(0, 0, 1), _angle); }

// *** FastRotateAround
// ASSUMES that _norm is normalised
void Vector3::FastRotateAround(const Vector3& _norm, float _angle)
{
  float dot = (*this) * _norm;
  Vector3 a = _norm * dot;
  Vector3 n1 = *this - a;
  Vector3 n2 = _norm ^ n1;
  float s = sin(_angle);
  float c = cos(_angle);

  *this = a + c * n1 + s * n2;
}

void Vector3::RotateAround(const Vector3& _axis)
{
  float angle = _axis.MagSquared();
  if (angle < 1e-8)
    return;
  angle = sqrt(angle);
  Vector3 norm(_axis / angle);
  FastRotateAround(norm, angle);
}

// *** Operator ==
bool Vector3::operator ==(const Vector3& b) const { return Compare(b); }

// *** Operator !=
bool Vector3::operator !=(const Vector3& b) const { return !Compare(b); }
