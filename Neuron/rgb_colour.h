#ifndef INCLUDED_RGB_COLOUR_H
#define INCLUDED_RGB_COLOUR_H

#include "debug_utils.h"

class RGBAColour
{
  public:
    unsigned char r, g, b, a; // formatted for most widely supported GL_RGBA

    RGBAColour() {};
    RGBAColour(unsigned char r, unsigned char g, unsigned char b, unsigned char a = 255);
    RGBAColour(int _col);

    void Set(unsigned char r, unsigned char g, unsigned char b, unsigned char a = 255);
    void Set(int _col_rgba); // r in highest bits, a in lowest bits

    RGBAColour operator +(const RGBAColour& b) const;
    RGBAColour operator -(const RGBAColour& b) const;
    RGBAColour operator *(float b) const;
    RGBAColour operator /(float b) const;

    const RGBAColour& operator =(const RGBAColour& _b)
    {
      // only this one is inlined, because only this inline has visible effect on fps (1%)
      // clean code:
      //r = _b.r;
      //g = _b.g;
      //b = _b.b;
      //a = _b.a;
      // faster code:
      //  but not completely safe (c++ aliasing rules)
      DEBUG_ASSERT(sizeof(int)==4);
      *(int*)this = *(int*)&_b;
      return *this;
    }

    const RGBAColour& operator *=(float b);
    const RGBAColour& operator /=(float b);
    const RGBAColour& operator +=(const RGBAColour& b);
    const RGBAColour& operator -=(const RGBAColour& b);
    const RGBAColour& operator |=(const RGBAColour& b);

    bool operator ==(const RGBAColour& b) const;
    bool operator !=(const RGBAColour& b) const;

    const unsigned char* GetData() const; // r,g,b,a on intel, a,b,g,r on ppc

    void AddWithClamp(const RGBAColour& b);
    void MultiplyWithClamp(float _scale);
};

// Operator * between float and RGBAColour
inline RGBAColour operator *(float _scale, const RGBAColour& _v) { return _v * _scale; }

extern RGBAColour g_colourBlack;
extern RGBAColour g_colourWhite;

#endif
