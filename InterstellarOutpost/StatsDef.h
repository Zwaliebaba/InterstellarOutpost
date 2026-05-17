#pragma once

/* Stats common to all stats structs */
struct BASE_STATS
{
  uint32_t ref;
  char* pName;
};

/*
if any types are added BEFORE 'COMP_BODY' - then Save/Load Game will have to be 
altered since it loops through the components from 1->MAX_COMP
*/
enum COMPONENT_TYPE
{
  COMP_UNKNOWN,
  //COMP_ARMOUR,
  COMP_BODY,
  COMP_BRAIN,
  //COMP_POWERPLANT,
  COMP_PROPULSION,
  COMP_REPAIRUNIT,
  COMP_ECM,
  COMP_SENSOR,
  COMP_CONSTRUCT,
  //COMP_PROGRAM,		//this needs to be removed when save games changes
  COMP_WEAPON,
  COMP_NUMCOMPONENTS
};

#define NULL_COMP	(-1)

//ALL components and structures and research topics have a tech level to which they belong
enum TECH_LEVEL
{
  TECH_LEVEL_ONE,
  TECH_LEVEL_TWO,
  TECH_LEVEL_THREE,
  TECH_LEVEL_ONE_TWO,
  TECH_LEVEL_TWO_THREE,
  TECH_LEVEL_ALL,
  MAX_TECH_LEVELS
};

/***********************************************************************************
 *
 * Stats structures type definitions
 */

/* Stats common to all components */
struct COMP_BASE_STATS : BASE_STATS
{
  TECH_LEVEL techLevel;
  uint32_t buildPower;
  uint32_t buildPoints;
  uint32_t weight;
  uint32_t hitPoints;
  uint32_t systemPoints;
  uint32_t body;
  bool design;
  struct iIMDShape* pIMD;
};

/* LOC used for holding locations for Sensors and ECM's*/
enum LOC
{
  LOC_DEFAULT,
  LOC_TURRET
};

/* SIZE used for specifying body size */
enum BODY_SIZE
{
  SIZE_LIGHT,
  SIZE_MEDIUM,
  SIZE_HEAVY,
  SIZE_SUPER_HEAVY
};

//only using KINETIC and HEAT for now
enum WEAPON_CLASS
{
  WC_KINETIC,		//bullets etc
  WC_HEAT,		//laser etc
  NUM_WEAPON_CLASS,
};

// weapon subclasses used to define which weapons are affected by weapon upgrade functions
enum WEAPON_SUBCLASS
{
  WSC_MGUN,
  WSC_CANNON,
  //WSC_ARTILLARY,
  WSC_MORTARS,
  WSC_MISSILE,
  WSC_ROCKET,
  WSC_ENERGY,
  WSC_GAUSS,
  WSC_FLAME,
  //WSC_CLOSECOMBAT,
  WSC_HOWITZERS,
  WSC_ELECTRONIC,
  WSC_AAGUN,
  WSC_SLOWMISSILE,
  WSC_SLOWROCKET,
  WSC_LAS_SAT,
  WSC_BOMB,
  WSC_COMMAND,
  WSC_EMP,
  NUM_WEAPON_SUBCLASS,
};

#define INVALID_SUBCLASS		(NUM_WEAPON_SUBCLASS + 1)

// used to define which projectile model to use for the weapon
enum MOVEMENT_MODEL
{
  MM_DIRECT,
  MM_INDIRECT,
  MM_HOMINGDIRECT,
  MM_HOMINGINDIRECT,
  MM_ERRATICDIRECT,
  MM_SWEEP,
  NUM_MOVEMENT_MODEL,
};

#define INVALID_MOVEMENT	(NUM_MOVEMENT_MODEL + 1)

//used to modify the damage to a propuslion type (or structure) based on weapon
enum WEAPON_EFFECT
{
  WE_ANTI_PERSONNEL,
  WE_ANTI_TANK,
  WE_BUNKER_BUSTER,
  WE_ARTILLERY_ROUND,
  WE_FLAMER,
  WE_ANTI_AIRCRAFT,
  WE_NUMEFFECTS,
};

#define INVALID_WEAPON_EFFECT (WE_NUMEFFECTS + 1)

#define    SHOOT_ON_GROUND  0x01
#define    SHOOT_IN_AIR     0x02

struct BODY_STATS : COMP_BASE_STATS
{
  // Actually could be a fractional value
  // store x 10
  uint8_t size;				// How big the body is - affects how hit
  //UDWORD		bodyPoints;			// How much damage the body can take before destruction
  uint32_t weaponSlots;		// The number of weapon slots on the body
  uint32_t armourValue[NUM_WEAPON_CLASS];	// A measure of how much protection the armour provides
  // cross-ref with the weapon types
  uint32_t powerOutput;		// A measure of how much energy the power plant outputs
  struct iIMDShape** ppIMDList;			//list of IMDs to use for propulsion unit - up to numPropulsionStats
  struct iIMDShape* pFlameIMD;     //pointer to which flame graphic to use - for VTOLs only at the moment
};

struct BRAIN_STATS : COMP_BASE_STATS
{
  uint32_t progCap;			// Program capacity
  struct WEAPON_STATS* psWeaponStat;	//weapon stats associated with this brain - for Command Droids
};

//defines the left and right sides for propulsion IMDs
enum PROP_SIDE
{
  LEFT_PROP,
  RIGHT_PROP,
  NUM_PROP_SIDES
};

enum PROPULSION_TYPE
{
  WHEELED,
  TRACKED,
  LEGGED,
  HOVER,
  SKI,
  LIFT,
  PROPELLOR,
  HALF_TRACKED,
  JUMP,
  NUM_PROP_TYPES,
};

#define INVALID_PROP_TYPE	(NUM_PROP_TYPES + 1)

struct PROPULSION_STATS : COMP_BASE_STATS
{
  uint32_t maxSpeed;			// Max speed for the droid
  uint8_t propulsionType;		// Type of propulsion used - index into PropulsionTable
};

enum SENSOR_TYPE
{
  STANDARD_SENSOR,
  INDIRECT_CB_SENSOR,
  VTOL_CB_SENSOR,
  VTOL_INTERCEPT_SENSOR,
  SUPER_SENSOR,           //works as all of the above together! - new for updates - added 11/06/99 AB
};

struct SENSOR_STATS : COMP_BASE_STATS
{
  uint32_t range;				// Sensor range
  uint32_t power;				// Sensor power (put against ecm power)
  uint32_t location;			// specifies whether the Sensor is default or for the Turret
  SENSOR_TYPE type;				// used for combat
  uint32_t time;				//time delay before associated weapon droids 'know' where the
  //attack is from
  struct iIMDShape* pMountGraphic;		// The turret mount to use
};

struct ECM_STATS : COMP_BASE_STATS
{
  uint32_t range;				// ECM range
  uint32_t power;				// ECM power (put against sensor power)
  uint32_t location;			// specifies whether the ECM is default or for the Turret
  struct iIMDShape* pMountGraphic;		// The turret mount to use
};

/* Adjustment to armour damage for non-penetrating hit */
#define ARMOUR_DAMAGE_FACTOR 50
/* Adjustment to armour damage for penetrating hit */
#define PEN_ARMOUR_DAMAGE_FACTOR 10

struct REPAIR_STATS : COMP_BASE_STATS
{
  uint32_t repairPoints;		// How much damage is restored to Body Points 
  // and armour each Repair Cycle
  bool repairArmour;		// whether armour can be repaired or not
  uint32_t location;			// specifies whether the Repair is default or for the Turret
  uint32_t time;				// time delay for repair cycle
  struct iIMDShape* pMountGraphic;		// The turret mount to use
};

enum FIREONMOVE
{
  FOM_NO,			//no capability - droid must stop
  FOM_PARTIAL,	//partial capability - droid has 50% chance to hit
  FOM_YES,		//full capability - droid fires normally on move
};

struct WEAPON_STATS : COMP_BASE_STATS
{
  uint32_t shortRange;			// Max distance to target for short range shot
  uint32_t longRange;			// Max distance to target for long range shot
  uint32_t minRange;			// Min distance to target for shot
  uint32_t shortHit;			// Chance to hit at short range
  uint32_t longHit;			// Chance to hit at long range
  uint32_t firePause;			// Time between each weapon fire
  uint32_t numExplosions;		// The number of explosions per shot
  uint8_t numRounds;			// The number of rounds per salvo
  uint32_t reloadTime;			// Time to reload the round of ammo (salvo fire)
  uint32_t damage;				// How much damage the weapon causes
  uint32_t radius;				// Basic blast radius of weapon
  uint32_t radiusHit;			// Chance to hit in the blast radius
  uint32_t radiusDamage;		// Damage done in the blast radius
  uint32_t incenTime;			// How long the round burns
  uint32_t incenDamage;		// Damage done each burn cycle
  uint32_t incenRadius;		// Burn radius of the round
  uint32_t flightSpeed;		// speed ammo travels at
  uint32_t indirectHeight;		// how high the ammo travels for indirect fire
  FIREONMOVE fireOnMove;			// indicates whether the droid has to stop before firing
  WEAPON_CLASS weaponClass;		// the class of weapon - see enum WEAPON_CLASS
  WEAPON_SUBCLASS weaponSubClass;		// the subclass to which the weapon belongs - see 
  MOVEMENT_MODEL movementModel;		// which projectile model to use for the bullet
  WEAPON_EFFECT weaponEffect;		// which type of warhead is associated with the weapon
  uint32_t recoilValue;		// used to compare with weight to see if recoils or not
  uint8_t rotate;				// amount the weapon(turret) can rotate 0 = none
  uint8_t maxElevation;		// max amount the turret can be elevated up			
  int8_t minElevation;		// min amount the turret can be elevated down
  uint8_t facePlayer;			// flag to make the (explosion) effect face the player when drawn
  uint8_t faceInFlight;		// flag to make the inflight effect face the player when drawn
  uint8_t effectSize;			// size of the effect 100 = normal, 50 = half etc
  bool lightWorld;			// flag to indicate whether the effect lights up the world
  uint8_t surfaceToAir;		// indicates how good in the air - SHOOT_ON_GROUND, SHOOT_IN_AIR or both
  uint8_t vtolAttackRuns;		// number of attack runs a VTOL droid can do with this weapon

  /* Graphics control stats */
  uint32_t directLife;			// How long a direct fire weapon is visible
  // Measured in 1/100 sec.
  uint32_t radiusLife;			// How long a blast radius is visible

  /* Graphics used for the weapon */
  struct iIMDShape* pMountGraphic;		// The turret mount to use
  struct iIMDShape* pMuzzleGraphic;	// The muzzle flash 
  struct iIMDShape* pInFlightGraphic;	// The ammo in flight
  struct iIMDShape* pTargetHitGraphic;	// The ammo hitting a target
  struct iIMDShape* pTargetMissGraphic;// The ammo missing a target
  struct iIMDShape* pWaterHitGraphic;	// The ammo hitting water
  struct iIMDShape* pTrailGraphic;		// The trail used for in flight

  /* Audio */
  int32_t iAudioFireID;
  int32_t iAudioImpactID;
};

struct CONSTRUCT_STATS : COMP_BASE_STATS
{
  uint32_t constructPoints;	/*The number of points contributed each cycle*/
  struct iIMDShape* pMountGraphic;		// The turret mount to use
};

/************************************************************************************
*	Additional stats tables
************************************************************************************/

enum TRAVEL_MEDIUM
{
  GROUND,
  AIR
};

struct PROPULSION_TYPES
{
  uint16_t powerRatioMult;		// Multiplier for the calculated power ratio of the droid
  uint32_t travel;				// Which medium the propulsion travels in
  int16_t startID;			//sound to play when this prop type starts
  int16_t idleID;				//sound to play when this prop type is idle
  int16_t moveOffID;			//sound to link moveID and idleID
  int16_t moveID;				//sound to play when this prop type is moving
  int16_t hissID;				//sound to link moveID and idleID
  int16_t shutDownID;			//sound to play when this prop type shuts down
};

struct TERRAIN_TABLE
{
  uint32_t speedFactor;		// factor to multiply the speed by depending on the 
  // method of propulsion and the terrain type - to be
  // divided by 100 before use
};

struct SPECIAL_ABILITY
{
  char* pName;				// Text name of the component
};

using WEAPON_MODIFIER = uint16_t;

/* weapon stats which can be upgraded by research*/
struct WEAPON_UPGRADE
{
  uint8_t firePause;
  uint16_t shortHit;
  uint16_t longHit;
  uint16_t damage;
  uint16_t radiusDamage;
  uint16_t incenDamage;
  uint16_t radiusHit;
};

/*sensor stats which can be upgraded by research*/
struct SENSOR_UPGRADE
{
  uint16_t power;
  uint16_t range;
};

/*ECM stats which can be upgraded by research*/
struct ECM_UPGRADE
{
  uint16_t power;
};

/*repair stats which can be upgraded by research*/
struct REPAIR_UPGRADE
{
  uint16_t repairPoints;
};

/*constructor stats which can be upgraded by research*/
struct CONSTRUCTOR_UPGRADE
{
  uint16_t constructPoints;
};

/*body stats which can be upgraded by research*/
struct BODY_UPGRADE
{
  uint16_t powerOutput;
  uint16_t body;
  uint16_t armourValue[NUM_WEAPON_CLASS];
};
