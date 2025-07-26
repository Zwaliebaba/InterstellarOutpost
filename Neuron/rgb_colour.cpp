#include "pch.h"

#include "rgb_colour.h"

RGBAColour g_colourBlack(0, 0, 0);
RGBAColour g_colourWhite(255, 255, 255);

// Removed, seems to perform better to declare it empty in the header/class definition
//// *** Constructor
//RGBAColour::RGBAColour()
//{
//}

// *** Constructor
RGBAColour::RGBAColour(unsigned char _r, unsigned char _g, unsigned char _b, unsigned char _a) { Set(_r, _g, _b, _a); }

RGBAColour::RGBAColour(int _col) { Set(_col); }

// *** Set
void RGBAColour::Set(unsigned char _r, unsigned char _g, unsigned char _b, unsigned char _a)
{
  r = _r;
  g = _g;
  b = _b;
  a = _a;
}

void RGBAColour::Set(int _col)
{
  r = (_col & 0xff000000) >> 24; // endianity
  g = (_col & 0x00ff0000) >> 16;
  b = (_col & 0x0000ff00) >> 8;
  a = (_col & 0x000000ff) >> 0;
}

// *** Operator +
RGBAColour RGBAColour::operator +(const RGBAColour& _b) const { return RGBAColour((r + _b.r), (g + _b.g), (b + _b.b), (a + _b.a)); }

// *** Operator -
RGBAColour RGBAColour::operator -(const RGBAColour& _b) const { return RGBAColour((r - _b.r), (g - _b.g), (b - _b.b), (a - _b.a)); }

// *** Operator *
RGBAColour RGBAColour::operator *(const float _b) const
{
  return RGBAColour(static_cast<unsigned char>((float)r * _b), static_cast<unsigned char>((float)g * _b),
                    static_cast<unsigned char>((float)b * _b), static_cast<unsigned char>((float)a * _b));
}

// *** Operator /
RGBAColour RGBAColour::operator /(const float _b) const
{
  float multiplier = 1.0 / _b;
  return RGBAColour(static_cast<unsigned char>((float)r * multiplier), static_cast<unsigned char>((float)g * multiplier),
                    static_cast<unsigned char>((float)b * multiplier), static_cast<unsigned char>((float)a * multiplier));
}

// *** Operator *=
const RGBAColour& RGBAColour::operator *=(const float _b)
{
  r = static_cast<unsigned char>((float)r * _b);
  g = static_cast<unsigned char>((float)g * _b);
  b = static_cast<unsigned char>((float)b * _b);
  a = static_cast<unsigned char>((float)a * _b);
  return *this;
}

// *** Operator /=
const RGBAColour& RGBAColour::operator /=(const float _b)
{
  float multiplier = 1.0 / _b;
  r = static_cast<unsigned char>((float)r * multiplier);
  g = static_cast<unsigned char>((float)g * multiplier);
  b = static_cast<unsigned char>((float)b * multiplier);
  a = static_cast<unsigned char>((float)a * multiplier);
  return *this;
}

// *** Operator |=
const RGBAColour& RGBAColour::operator |=(const RGBAColour& _b)
{
  r |= _b.r;
  g |= _b.g;
  b |= _b.b;
  a |= _b.a;
  return *this;
}

// *** Operator +=
const RGBAColour& RGBAColour::operator +=(const RGBAColour& _b)
{
  r += _b.r;
  g += _b.g;
  b += _b.b;
  a += _b.a;
  return *this;
}

// *** Operator -=
const RGBAColour& RGBAColour::operator -=(const RGBAColour& _b)
{
  r -= _b.r;
  g -= _b.g;
  b -= _b.b;
  a -= _b.a;
  return *this;
}

// *** Operator ==
bool RGBAColour::operator ==(const RGBAColour& _b) const { return (r == _b.r && g == _b.g && b == _b.b && a == _b.a); }

// *** Operator !=
bool RGBAColour::operator !=(const RGBAColour& _b) const { return (r != _b.r || g != _b.g || b != _b.b || a != _b.a); }

// *** GetData
const unsigned char* RGBAColour::GetData() const { return (unsigned char*)(this); }

// *** AddWithClamp
void RGBAColour::AddWithClamp(const RGBAColour& _b)
{
  float alpha = static_cast<float>(_b.a) / 255.0;

  int newR = static_cast<int>(r) + static_cast<int>(_b.r * alpha);
  int newG = static_cast<int>(g) + static_cast<int>(_b.g * alpha);
  int newB = static_cast<int>(b) + static_cast<int>(_b.b * alpha);

  newR = max(newR, 0);
  newG = max(newG, 0);
  newB = max(newB, 0);

  newR = min(newR, 255);
  newG = min(newG, 255);
  newB = min(newB, 255);

  r = newR;
  g = newG;
  b = newB;
}

// *** MultiplyWithClamp
void RGBAColour::MultiplyWithClamp(float _scale)
{
  if (static_cast<float>(r) * _scale < 255.0f)
    r = static_cast<unsigned char>((float)r * _scale);
  else
    r = 255;

  if (static_cast<float>(g) * _scale < 255.0f)
    g = static_cast<unsigned char>((float)g * _scale);
  else
    g = 255;

  if (static_cast<float>(b) * _scale < 255.0f)
    b = static_cast<unsigned char>((float)b * _scale);
  else
    b = 255;

  if (static_cast<float>(a) * _scale < 255.0f)
    a = static_cast<unsigned char>((float)a * _scale);
  else
    a = 255;
}
