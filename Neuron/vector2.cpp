#include "pch.h"

#include "vector2.h"
#include "vector3.h"

#include <float.h>
#include <math.h>

// *******************
//  Private Functions
// *******************

// *** Compare
bool Vector2::Compare(const Vector2& b) const { return ((fabsf(x - b.x) < FLT_EPSILON) && (fabsf(y - b.y) < FLT_EPSILON)); }

// ******************
//  Public Functions
// ******************

// Constructor
Vector2::Vector2()
  : x(0.0f),
    y(0.0f) {}

// Constructor
Vector2::Vector2(const Vector3& v)
  : x(v.x),
    y(v.z) {}

// Constructor
Vector2::Vector2(float _x, float _y)
  : x(_x),
    y(_y) {}

void Vector2::Zero() { x = y = 0.0; }

void Vector2::Set(float _x, float _y)
{
  x = _x;
  y = _y;
}

// Cross Product
float Vector2::operator ^(const Vector2& b) const { return x * b.y - y * b.x; }

// Dot Product
float Vector2::operator *(const Vector2& b) const { return (x * b.x + y * b.y); }

// Negate
Vector2 Vector2::operator -() const { return Vector2(-x, -y); }

Vector2 Vector2::operator +(const Vector2& b) const { return Vector2(x + b.x, y + b.y); }

Vector2 Vector2::operator -(const Vector2& b) const { return Vector2(x - b.x, y - b.y); }

Vector2 Vector2::operator *(const float b) const { return Vector2(x * b, y * b); }

Vector2 Vector2::operator /(const float b) const
{
  float multiplier = 1.0 / b;
  return Vector2(x * multiplier, y * multiplier);
}

void Vector2::operator =(const Vector2& b)
{
  x = b.x;
  y = b.y;
}

// Assign from a Vector3 - throws away Y value of Vector3
void Vector2::operator =(const Vector3& b)
{
  x = b.x;
  y = b.z;
}

// Scale
void Vector2::operator *=(const float b)
{
  x *= b;
  y *= b;
}

// Scale
void Vector2::operator /=(const float b)
{
  float multiplier = 1.0 / b;
  x *= multiplier;
  y *= multiplier;
}

void Vector2::operator +=(const Vector2& b)
{
  x += b.x;
  y += b.y;
}

void Vector2::operator -=(const Vector2& b)
{
  x -= b.x;
  y -= b.y;
}

const Vector2& Vector2::Normalise()
{
  float lenSqrd = x * x + y * y;
  if (lenSqrd > 0.0f)
  {
    float invLen = 1.0 / sqrt(lenSqrd);
    x *= invLen;
    y *= invLen;
  }
  else
  {
    x = 0.0;
    y = 1.0;
  }

  return *this;
}

void Vector2::SetLength(float _len)
{
  float scaler = _len / Mag();
  x *= scaler;
  y *= scaler;
}

float Vector2::Mag() const { return sqrt(x * x + y * y); }

float Vector2::MagSquared() const { return x * x + y * y; }

bool Vector2::operator ==(const Vector2& b) const { return Compare(b); }

bool Vector2::operator !=(const Vector2& b) const { return !Compare(b); }

float* Vector2::GetData() { return &x; }
