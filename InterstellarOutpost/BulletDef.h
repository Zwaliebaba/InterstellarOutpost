#pragma once

#include "Base.h"
#include "StatsDef.h"

using PROJ_STATE = enum PROJ_STATE
{
  PROJ_INFLIGHT,
  PROJ_IMPACT,
  PROJ_POSTIMPACT
};

struct PROJ_OBJECT;

using PROJECTILE_FUNC = void(*)(struct PROJ_OBJECT* psObj);

using PROJECTILE = struct PROJECTILE
{
  struct PROJECTILE* psNext;
};

using PROJ_OBJECT = struct PROJ_OBJECT
{
  /* Use only simple object elements */
  SIMPLE_ELEMENTS(struct PROJ_OBJECT);

  uint8_t state;			/* current projectile state */
  uint8_t airTarget;		/* whether the projectile was fired at an airborn target */

  uint8_t player;			/* needed because damage and radDamage vary 
									from base stat per player because of upgrades*/
  uint8_t bVisible;		// whether the selected player should see the projectile

  WEAPON_STATS* psWStats;		/* firing weapon stats */

  BASE_OBJECT* psSource;		/* what fired the projectile */
  BASE_OBJECT* psDest;		/* projectile target */

  UDWORD startX, startY;	/* Where projectile started */
  UDWORD tarX, tarY;		/* The target coordinates */
  SDWORD vXY, vZ;		/* axis velocities */
  UDWORD srcHeight;		/* Height of origin */
  SDWORD altChange;		/* Change in altitude */
  UDWORD born;
  UDWORD targetRadius;	// needed to backtrack the projectiles.. Apologies to psx..:-(

  PROJECTILE_FUNC pInFlightFunc;
};

