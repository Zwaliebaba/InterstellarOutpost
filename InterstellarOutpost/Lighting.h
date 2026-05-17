/* Lighting.h - Alex */
#include "DroidDef.h"
#include "pieTypes.h"

#define FOG_FLAGS		7
#define FOG_BACKGROUND	1
#define FOG_DISTANCE	2
#define FOG_GROUND		4
#define FOG_ENABLED		8

extern uint32_t fogStatus;

using LIGHT_COLOUR = enum _lightcols
{
  LIGHT_RED,
  LIGHT_GREEN,
  LIGHT_BLUE,
  LIGHT_YELLOW,
  LIGHT_WHITE
};

struct LIGHT
{
  iVector position;
  uint8_t type;
  uint32_t range;
  uint32_t colour;
};

void processLight(LIGHT* psLight);
//extern void	initLighting( void );
void initLighting(uint32_t x1, uint32_t y1, uint32_t x2, uint32_t y2);
void lightValueForTile(uint32_t tileX, uint32_t tileY);
void calcTileIllum(uint32_t tileX, uint32_t tileY);
void doBuildingLights(void);
extern iVector theSun;
uint32_t lightDoFogAndIllumination(uint8_t brightness, int32_t dx, int32_t dz, uint32_t* pSpecular);
void calcDroidIllumination(DROID* psDroid);
//darkens down the tiles that are outside the scroll limits
void setScrollLimitLighting(void);

#ifdef ALEXM
void	findSunVector( void );
void	showSunOnTile(uint32_t x, uint32_t y);
#endif
