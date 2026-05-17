/* bucket3D.h */

#ifndef _bucket3d_h
#define _bucket3d_h

enum RENDER_TYPE
{
  RENDER_DROID,
  RENDER_STRUCTURE,
  RENDER_FEATURE,
  RENDER_PROXMSG,
  RENDER_PROJECTILE,
  RENDER_PROJECTILE_TRANSPARENT,
  RENDER_SHADOW,
  RENDER_ANIMATION,
  RENDER_EXPLOSION,
  RENDER_EFFECT,
  RENDER_GRAVITON,
  RENDER_SMOKE,
  RENDER_TILE,
  RENDER_WATERTILE,
  RENDER_MIST,
  RENDER_DELIVPOINT,
  RENDER_PARTICLE
};

struct TILE_BUCKET
{
  uint32_t i;
  uint32_t j;
  int32_t depth;
};

//function prototypes

/* reset object list */
bool bucketSetupList(void);

/* add an object to the current render list */
bool bucketAddTypeToList(RENDER_TYPE objectType, void* object);

/* render Objects in list */
bool bucketRenderCurrentList(void);
extern int32_t worldMax, worldMin;

#endif
