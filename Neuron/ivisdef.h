#pragma once

#include "pieTypes.h"

#define BSPIMD	// now defined for all versions (optional BSP handled on all formats)
#define iV_DDX

#define iV_SCANTABLE_MAX	1024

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
  int32 scantable[iV_SCANTABLE_MAX];	// currently uses 4k per structure (!)
  int width;
  int height;
  int32 size;
};

using iTexAnimFrame = struct
{
  int npoints;
  iPoint frame[iV_IMD_ANIM_FRAMES];
};

using iTexAnim = struct
{
  int nFrames;
  int playbackRate;
  int textureWidth;
  int textureHeight;
};

#ifdef BSPIMD
using BSPPOLYID = uint16;			// lets hope this can work as a byte ... that will limit it to 255 polygons in 1 imd
#endif
#include "bspimd.h" //structure defintions only

#ifdef PIEPSX
typedef UBYTE VERTEXID;	// lets try it as a byte on the psx ... MAX_POINTS is already set to 256 so all should be ok
#else
using VERTEXID = int;	// Size of the entry for vertex id in the imd polygon structure (32bits on pc 16bits on PSX)
#endif

#ifndef PIEPSX	// for normal WIN32 use ...
using iIMDPoly = struct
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
#else		// playstation poly structure ... slimline version of memory saving
typedef struct {
	uint32 flags;
	UWORD npnts;
	iVector normal;
	VERTEXID *pindex;
	iVertex *vrt;
#ifdef BSPIMD
	BSPPOLYID BSP_NextPoly;	// the polygon number for the next in the BSP list ... or BSPPOLYID_TERMINATE for no more
#endif
} iIMDPoly;
#endif

// PlayStation special effect structure ... loaded as a PIE (type 9) and cast to iIMDShape 
using iIMDShapeEffect = struct iIMDShapeEffect
{
  uint32 flags;			// This 'flags' can be used to check if the file is a 3d PIE file or a special effect
  // the bit that is set is 	iV_IMD_XEFFECT (see	imd.h)
  void*
  ImageFile;	// ( cast this to (IMAGEFILE*) when using it). - // When loaded as a binary this contains the hashed value of the text starting frame
  UWORD firstframe;				//	When loaded as binary this contains the file number of the data file to be loaded (see  iV_ProcessBPIE)

  UWORD numframes;
  UWORD xsize;
  UWORD ysize;
};

#define TRACER_SINGLE 0	// iIMDShapeProjectile types.
#define TRACER_DOUBLE 1

// PlayStation special effect structure ... loaded as a PIE (type 10) and cast to iIMDShape 
using iIMDShapeProjectile = struct iIMDShapeProjectile
{
  uint32 flags;			// This 'flags' can be used to check if the file is a 3d PIE file or a special effect
  // the bit that is set is 	iV_IMD_XEFFECT_PROJECTILE (see	imd.h)

  uint8 Type;
  uint8 Radius;
  uint8 Seperation;
  uint8 Pad0;
  uint8 LRed, LGreen, LBlue, Pad1;
  uint8 TRed, TGreen, TBlue, Pad2;
};

// PC version
using iIMDShape = struct iIMDShape
{
  uint32 flags;
  int32 texpage;
  int32 oradius, sradius, radius, visRadius, xmin, xmax, ymin, ymax, zmin, zmax;

  iVector ocen;
  UWORD numFrames;
  UWORD animInterval;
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
};

using CLUTHEADER = struct
{
  UBYTE Type[4];
  UWORD Version;
  UWORD ClutSize;
  UWORD NumCluts;
  UWORD Pad;
};

using IMAGEHEADER = struct
{
  UBYTE Type[4];
  UWORD Version;
  UWORD NumImages;
  UWORD BitDepth;
  UWORD NumTPages;
  UBYTE TPageFiles[16][16];
  UBYTE PalFile[16];
};

#ifndef PIEPSX
using IMAGEDEF = struct
{
  //	UDWORD HashValue
  UWORD TPageID;
  UWORD PalID;
  UWORD Tu, Tv;
  UWORD Width;
  UWORD Height;
  SWORD XOffset;
  SWORD YOffset;
};
#else
typedef struct {
	UDWORD HashValue;
	UWORD TPageID;
	UWORD PalID;
	UWORD PalIndex;
	UBYTE Tu,Tv;
	UBYTE Width,Height;
	SBYTE XOffset;
	SBYTE YOffset;
//	SWORD XOffset;
//	SWORD YOffset;
} IMAGEDEF;
#endif

struct IMAGEFILE
{
  IMAGEHEADER Header;
  iSprite* TexturePages;
  UWORD NumCluts;
  UWORD TPageIDs[16];
  UWORD ClutIDs[48];
  IMAGEDEF* ImageDefs;
};
