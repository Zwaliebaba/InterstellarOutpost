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

struct BSPTREENODE;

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

#ifdef BSPIMD
using BSPPOLYID = uint16;			// lets hope this can work as a byte ... that will limit it to 255 polygons in 1 imd
#endif

using VERTEXID = int;	// Size of the entry for vertex id in the imd polygon structure (32bits on pc 16bits on PSX)

struct iIMDPoly
{
  uint32 flags;
  int32 zcentre;
  int npnts;
  iVector normal;
  VERTEXID* pindex;
  iVertex* vrt;
  iTexAnim* pTexAnim;		// warning.... this is not used on the playstation version !
#ifdef BSPIMD
  BSPPOLYID BSP_NextPoly;	// the polygon number for the next in the BSP list ... or BSPPOLYID_TERMINATE for no more
#endif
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
  int npolys;					// After BSP this number is not updated - it stays the number of pre-bsp polys
  int nconnectors;			// After BSP this number is not updated - it stays the number of pre-bsp polys

  iVector* points;
  iIMDPoly*
  polys;		// After BSP this is not changed - it stays the original chunk of polys - not all are now used,and others not in this array are, see BSPNode for a tree of all the post BSP polys
  iVector*
  connectors;		// After BSP this is not changed - it stays the original chunk of polys - not all are now used,and others not in this array are, see BSPNode for a tree of all the post BSP polys

  int ntexanims;
  iTexAnim** texanims;

  iIMDShape* next;		// next pie in multilevel pies (NULL for non multilevel !)

#ifdef BSPIMD
  BSPTREENODE* BSPNode;	// Start of the BSP tree;
#endif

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
