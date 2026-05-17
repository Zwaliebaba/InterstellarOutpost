#pragma once

#include "Base.h"
#include "StatsDef.h"

enum FEATURE_TYPE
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
  FEAT_SKYSCRAPER
};

/* Stats for a feature */
struct FEATURE_STATS : BASE_STATS
{
  FEATURE_TYPE subType;		/* The type of feature */

  iIMDShape* psImd;				// Graphic for the feature
  uint16_t baseWidth;			/*The width of the base in tiles*/
  uint16_t baseBreadth;		/*The breadth of the base in tiles*/

  bool tileDraw;			/* Flag to indicated whether the tile needs to be drawn
										   TRUE = draw tile */
  bool allowLOS;			/* Flag to indicate whether the feature allows the LOS
										   TRUE = can see through the feature */
  bool visibleAtStart;		/* Flag to indicate whether the feature is visible at
										   the start of the mission */
  bool damageable;			// Whether the feature can be blown up
  uint32_t body;				// Number of body points
  uint32_t armour;				// Feature armour
};

struct FEATURE : public BASE_OBJECT
{
  FEATURE_STATS* psStats;
  uint32_t startTime;		/*time the feature was created - valid for 
									  wrecked droids and structures */
  uint32_t body;			/* current body points */
  uint16_t gfxScaling;			// how much to scale the graphic by - for variation - spice of life 'n all that
  uint32_t timeLastHit;
  bool bTargetted;
};
