#ifndef __SYSTEMIV_HASH
#define __SYSTEMIV_HASH

#include "sha1.h"
#include "vector3.h"

inline void Hash(hash_context& c, uint32_t i)
{
  uint8_t syncBuffer[4] = {static_cast<uint8_t>(i & 0xFF), static_cast<uint8_t>((i >> 8) & 0xFF), static_cast<uint8_t>((i >> 16) & 0xFF), static_cast<uint8_t>((i >> 24) & 0xFF)};

  hash_process(&c, syncBuffer, 4);
}

inline void Hash(hash_context& c, int i) { Hash(c, static_cast<unsigned>(i)); }

inline void Hash(hash_context& c, float f)
{
  union
  {
    float floatPart;
    unsigned intPart;
  } value;

  value.floatPart = f;
  Hash(c, value.intPart);
}

inline void Hash(hash_context& c, double d)
{
  union
  {
    double doublePart;
    unsigned long long intPart;
  } value;

  value.doublePart = d;
  const unsigned long long i = value.intPart;

  uint8_t syncBuffer[8] = {
    static_cast<uint8_t>(i & 0xFF),
    static_cast<uint8_t>((i >> 8) & 0xFF),
    static_cast<uint8_t>((i >> 16) & 0xFF),
    static_cast<uint8_t>((i >> 24) & 0xFF),
    static_cast<uint8_t>((i >> 32) & 0xFF),
    static_cast<uint8_t>((i >> 40) & 0xFF),
    static_cast<uint8_t>((i >> 48) & 0xFF),
    static_cast<uint8_t>((i >> 56) & 0xFF),
  };

  hash_process(&c, syncBuffer, 8);
}

inline void Hash(hash_context& c, const Vector3& v)
{
  Hash(c, v.x);
  Hash(c, v.y);
  Hash(c, v.z);
}

#ifdef USE_FIXED
inline
void Hash( hash_context &c, const Fixed &f )
{
       Hash(c, f.DoubleValue() );
}
#endif

#endif
