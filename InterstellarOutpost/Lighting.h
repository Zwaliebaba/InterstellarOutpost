/* Lighting.h - Alex */
#include "DroidDef.h"
#include "pieTypes.h"

#define FOG_FLAGS		7
#define FOG_BACKGROUND	1
#define FOG_DISTANCE	2
#define FOG_GROUND		4
#define FOG_ENABLED		8

extern UDWORD fogStatus;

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
  UDWORD range;
  UDWORD colour;
};

void processLight(LIGHT* psLight);
//extern void	initLighting( void );
void initLighting(UDWORD x1, UDWORD y1, UDWORD x2, UDWORD y2);
void lightValueForTile(UDWORD tileX, UDWORD tileY);
void calcTileIllum(UDWORD tileX, UDWORD tileY);
void doBuildingLights(void);
extern iVector theSun;
UDWORD lightDoFogAndIllumination(uint8_t brightness, SDWORD dx, SDWORD dz, UDWORD* pSpecular);
void calcDroidIllumination(DROID* psDroid);
//darkens down the tiles that are outside the scroll limits
void setScrollLimitLighting(void);

#ifdef ALEXM
void	findSunVector( void );
void	showSunOnTile(UDWORD x, UDWORD y);
#endif
