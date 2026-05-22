#pragma once

#include "pieTypes.h"

namespace CMO { class GpuModel; }

#define BSPIMD	// now defined for all versions (optional BSP handled on all formats)
#define iV_DDX

// Sized for the tallest supported resolution (see MAX_VIDEO_BUFFER_HEIGHT).
#define iV_SCANTABLE_MAX	4320

// texture animation defines
#define iV_IMD_ANIM_LOOP	0
#define iV_IMD_ANIM_RUN		1
#define iV_IMD_ANIM_FRAMES	8

struct iSurface
{
  int usr;
  uint32 flags;
  int xcentre;
  int ycentre;
  int xpshift;
  int ypshift;
  iClip clip;
  uint8* buffer;
  int32 scantable[iV_SCANTABLE_MAX];	// one entry per scanline
  int width;
  int height;
  int32 size;
};

struct iTexAnimFrame
{
  int npoints;
  iPoint frame[iV_IMD_ANIM_FRAMES];
};

struct iTexAnim
{
  int nFrames;
  int playbackRate;
  int textureWidth;
  int textureHeight;
};

struct iIMDShape
{
  uint32 flags;
  int32 m_texpage;
  int32 oradius, sradius, radius, visRadius, xmin, xmax, ymin, ymax, zmin, zmax;

  iVector ocen;
  uint16_t numFrames;
  uint16_t animInterval;
  int npoints;
  int nconnectors;

  iVector* points;
  iVector* connectors;

  int ntexanims;
  iTexAnim** texanims;

  iIMDShape* next;		// next pie in multilevel pies (NULL for non multilevel !)

  // Matching CMO mesh, populated at PIE load time by dataIMDBufferLoad if a
  // .cmo with the same relative path exists. When non-null, pie_Draw3DShape
  // renders this GpuModel via the native-DX12 CMO path instead of the
  // software/IMD pipeline. Owned by the CMO model cache; the iIMDShape just
  // borrows.
  CMO::GpuModel* pCmoModel = nullptr;
};

struct CLUTHEADER
{
  uint8_t Type[4];
  uint16_t Version;
  uint16_t ClutSize;
  uint16_t NumCluts;
  uint16_t Pad;
};

struct IMAGEHEADER
{
  uint8_t Type[4];
  uint16_t Version;
  uint16_t NumImages;
  uint16_t BitDepth;
  uint16_t NumTPages;
  uint8_t TPageFiles[16][16];
  uint8_t PalFile[16];
};

struct IMAGEDEF
{
  uint16_t TPageID;
  uint16_t PalID;
  uint16_t Tu, Tv;
  uint16_t Width;
  uint16_t Height;
  int16_t XOffset;
  int16_t YOffset;
};

struct IMAGEFILE
{
  IMAGEHEADER Header;
  iSprite* TexturePages;
  uint16_t NumCluts;
  uint16_t TPageIDs[16];
  uint16_t ClutIDs[48];
  IMAGEDEF* ImageDefs;
};
