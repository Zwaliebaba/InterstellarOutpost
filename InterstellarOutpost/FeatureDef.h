#pragma once

#include "BaseObj.h"
#include "StatsDef.h"
#include "ivisdef.h"

typedef enum FEATURE_TYPE
{
  FEAT_BUILD_WRECK,
  FEAT_HOVER,
  FEAT_TANK,
  FEAT_GEN_ARTE,
  FEAT_OIL_RESOURCE,
  FEAT_BOULDER,
  FEAT_VEHICLE,
  FEAT_BUILDING,
  FEAT_DROID,
  FEAT_LOS_OBJ,
  FEAT_OIL_DRUM,
  FEAT_TREE,
  FEAT_SKYSCRAPER,
} FEATURE_TYPE;

/* Stats for a feature */
typedef struct FEATURE_STATS
{
  STATS_BASE;

  FEATURE_TYPE subType;		/* The type of feature */

  iIMDShape* psImd;				// Graphic for the feature
  UWORD baseWidth;			/*The width of the base in tiles*/
  UWORD baseBreadth;		/*The breadth of the base in tiles*/

  //done in script files now
  /* component type activated if a FEAT_GEN_ARTE */
  //UDWORD			compType;			// type of component activated
  //UDWORD			compIndex;			// index of component

  BOOL tileDraw;			/* Flag to indicated whether the tile needs to be drawn
										   TRUE = draw tile */
  BOOL allowLOS;			/* Flag to indicate whether the feature allows the LOS
										   TRUE = can see through the feature */
  BOOL visibleAtStart;		/* Flag to indicate whether the feature is visible at
										   the start of the mission */
  BOOL damageable;			// Whether the feature can be blown up
  UDWORD body;				// Number of body points
  UDWORD armour;				// Feature armour
} FEATURE_STATS;

typedef struct FEATURE
{
  /* The common structure elements for all objects */
  BASE_ELEMENTS(struct FEATURE);
  FEATURE_STATS* psStats;
  UDWORD startTime;		/*time the feature was created - valid for 
									  wrecked droids and structures */
  UDWORD body;			/* current body points */
  UWORD gfxScaling;			// how much to scale the graphic by - for variation - spice of life 'n all that
#ifdef _WIN32
  UDWORD timeLastHit;
  BOOL bTargetted;
#endif
} FEATURE;
