#pragma once

#define PI 3.141592654

using int8 = signed char;
using int16 = signed short;
using int32 = int;
using uint8 = unsigned char;
using uint16 = unsigned short;
using uint32 = unsigned int;

struct iClip
{
  int left, top, right, bottom;
};
using iBitmap = uint8;

using iBool = int;

struct iPoint
{
  int32 x, y;
};

struct iSprite
{
  int width, height;
  iBitmap* bmp;
};

struct iRGB8
{
  uint8 r, g, b, p;
};

struct iRGB16
{
  uint16 r, g, b, p;
};

struct iRGB32
{
  uint32 r, g, b, p;
};

struct iPoint8
{
  int8 x, y;
};

struct iPoint16
{
  int16 x, y;
};

struct iPoint32
{
  int32 x, y;
};

struct iVector
{
  int32 x, y, z;
};

struct iVectorf
{
  double x, y, z;
};

struct iVertex
{
  int32 x, y, z, u, v;
  uint8 g;
};

struct PIEVECTORF
{
  FRACT x, y, z;
};

struct iView
{
  iVector p, r;
};
