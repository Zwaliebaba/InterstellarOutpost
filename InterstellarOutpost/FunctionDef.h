#pragma once

#include "StatsDef.h"

enum FUNCTION_TYPES
{
  PRODUCTION_TYPE,
  PRODUCTION_UPGRADE_TYPE,
  RESEARCH_TYPE,
  RESEARCH_UPGRADE_TYPE,
  POWER_GEN_TYPE,
  RESOURCE_TYPE,
  REPAIR_DROID_TYPE,
  WEAPON_UPGRADE_TYPE,
  WALL_TYPE,
  STRUCTURE_UPGRADE_TYPE,
  WALLDEFENCE_UPGRADE_TYPE,
  POWER_UPGRADE_TYPE,
  REPAIR_UPGRADE_TYPE,
  DROIDREPAIR_UPGRADE_TYPE,
  DROIDECM_UPGRADE_TYPE,
  DROIDBODY_UPGRADE_TYPE,
  DROIDSENSOR_UPGRADE_TYPE,
  DROIDCONST_UPGRADE_TYPE,
  REARM_TYPE,
  REARM_UPGRADE_TYPE,

  /* The number of function types */
  NUMFUNCTIONS,
};

/*Common struct for all functions*/
struct FUNCTION
{
  uint32_t ref;
  char* pName;
  uint8_t type;
};

/*To repair droids that enter the repair facility*/
struct REPAIR_DROID_FUNCTION : FUNCTION
{
  uint32_t repairPoints;	/*The number of repair points used to reduce 
									  damage to the droid. These repair points can 
									  restore even destroyed droid components*/
};

/*To generate and supply power to other structures*/
struct POWER_GEN_FUNCTION : FUNCTION
{
  uint32_t powerOutput;		/*How much power is generated per power cycle*/
  uint32_t powerMultiplier;	/*Multiplies the output - upgradeable*/
  uint32_t criticalMassChance;	/*The % chance of an explosion when the power 
									  generator has taken damage*/
  uint32_t criticalMassRadius;	/*The primary blast radius*/
  uint32_t criticalMassDamage;	/*The base amount of damage applied to targets 
									  within the primary blast area*/
  uint32_t radiationDecayTime;	/*How long the radiation lasts n time cycles*/
};

/*function used by walls to define which corner to use*/
struct WALL_FUNCTION : FUNCTION
{
  char* pStructName;		//storage space for the name so can work out
  //which stat when structs are loaded in
  struct STRUCTURE_STATS* pCornerStat;		//pointer to which stat to use as a corner wall
};

/*function used by Resource Extractor to indicate how much resource is available*/
struct RESOURCE_FUNCTION : FUNCTION
{
  uint32_t maxPower;			/*The max amount output from the resource*/
};

/*To increase a production facilities output*/
struct PRODUCTION_UPGRADE_FUNCTION : FUNCTION
{
  uint8_t outputModifier;		/*The amount added to a facility's Output*/

  uint8_t factory;			/*flag to indicate upgrades standard factories*/
  uint8_t cyborgFactory;		/*flag to indicate upgrades cyborg factories*/
  uint8_t vtolFactory;		/*flag to indicate upgrades vtol factories*/
};

/*To manufacture droids designed previously*/
struct PRODUCTION_FUNCTION : FUNCTION
{
  uint16_t capacity;			/*The max size of body the factory can produce*/
  uint16_t productionOutput;	/*Droid Build Points Produced Per Build Cycle*/
};

/*To research topics available*/
struct RESEARCH_FUNCTION : FUNCTION
{
  uint32_t researchPoints;	/*The number of research points added per 
									  research cycle*/
};

/*To rearm VTOLs*/
struct REARM_FUNCTION : FUNCTION
{
  uint32_t reArmPoints;	/*The number of reArm points added per cycle*/
};

struct UPGRADE_FUNCTION : FUNCTION
{
  uint16_t upgradePoints;
};

using RESEARCH_UPGRADE_FUNCTION = UPGRADE_FUNCTION;
using REPAIR_UPGRADE_FUNCTION = UPGRADE_FUNCTION;
using POWER_UPGRADE_FUNCTION = UPGRADE_FUNCTION;
using REARM_UPGRADE_FUNCTION = UPGRADE_FUNCTION;

/*Upgrade the weapon ROF and accuracy for the weapons of a particular class*/
struct WEAPON_UPGRADE_FUNCTION : FUNCTION
{
  // GNU C complains about this...
  //	enum WEAPON_CLASS	subClass;		/*which weapons are affected */
  // So need to do it this way...
  WEAPON_CLASS subClass;			/*which weapons are affected */
  uint8_t firePause;			/*The % to decrease the fire pause */
  uint16_t shortHit;			/*The % to increase the  short range accuracy */
  uint16_t longHit;			/*The % to increase the long range accuracy */
  uint16_t damage;				/*The % to increase the damage*/
  uint16_t radiusDamage;		/*The % to increase the radius damage*/
  uint16_t incenDamage;		/*The % to increase the incendiary damage*/
  uint16_t radiusHit;			/*The % to increase the chance to hit in blast radius*/
};

/*Upgrade the structure stats for all non wall and defence structures*/
struct STRUCTURE_UPGRADE_FUNCTION : FUNCTION
{
  uint16_t armour;			/*The % to increase the armour value*/
  uint16_t body;			/*The % to increase the body points*/
  uint16_t resistance;		/*The % to increase the resistance*/
};

/*Upgrade the structure stats for all wall and defence structures*/
struct WALLDEFENCE_UPGRADE_FUNCTION : FUNCTION
{
  uint16_t armour;			/*The % to increase the armour value*/
  uint16_t body;			/*The % to increase the body points*/
};

using DROIDREPAIR_UPGRADE_FUNCTION = UPGRADE_FUNCTION;
using DROIDECM_UPGRADE_FUNCTION = UPGRADE_FUNCTION;
using DROIDCONSTR_UPGRADE_FUNCTION = UPGRADE_FUNCTION;

struct DROIDBODY_UPGRADE_FUNCTION : UPGRADE_FUNCTION
{
  uint16_t body;		//The % to increase the whole vehicle body points by*/
  uint16_t armourValue[NUM_WEAPON_CLASS];
  uint8_t cyborg;		//flag to specify the upgrade is valid for cyborgs
  uint8_t droid;		/*flag to specify the upgrade is valid 
										  for droids (non cyborgs!)*/
};

struct DROIDSENSOR_UPGRADE_FUNCTION : UPGRADE_FUNCTION
{
  uint16_t range;		// % to increase range by
};
