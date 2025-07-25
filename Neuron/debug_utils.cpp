#include "pch.h"
#include "debug_utils.h"

// Requires 17 bytes (with NUL)
char* HashDouble(double value, char* buffer)
{
  union
  {
    double doublePart;
    unsigned long long intPart;
  } v;

  v.doublePart = value;
  unsigned long long i = v.intPart;

  for (int j = 0; j < 16; ++j)
  {
    unsigned int val = i & 0xF;
    if (val <= 9)
      buffer[j] = '0' + val;
    else
      buffer[j] = 'a' + (val - 10);
    i >>= 4;
  }
  buffer[16] = '\0';

  return buffer;
};

// Requires 53 bytes (with NUL)
char* HashVector3(const Vector3& value, char* buffer)
{
  char* s = buffer;

  *s++ = '(';
  HashDouble(value.x, s);
  s += 16;
  *s++ = ',';
  HashDouble(value.y, s);
  s += 16;
  *s++ = ',';
  HashDouble(value.z, s);
  s += 16;
  *s++ = ')';
  *s++ = '\0';

  return buffer;
}
