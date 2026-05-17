#pragma once

#include "Base.h"
#include "DroidDef.h"
#include "StatsDef.h"
#include "Weapons.h"
#include "animobj.h"

#define NUM_FACTORY_MODULES	2
#define NUM_RESEARCH_MODULES 4
#define NUM_POWER_MODULES 4

#define	REF_ANY	255	// Used to indicate any kind of building when calling intGotoNextStructureType()

/* Defines for indexing an appropriate IMD object given a buildings purpose. */
enum
{
  REF_HQ,
  REF_FACTORY,
  REF_FACTORY_MODULE,//draw as factory 2	
  REF_POWER_GEN,
  REF_POWER_MODULE,
  REF_RESOURCE_EXTRACTOR,
  REF_DEFENSE,
  REF_WALL,
  REF_WALLCORNER,				//corner wall - no gun
  REF_BLASTDOOR,
  REF_RESEARCH,
  REF_RESEARCH_MODULE,
  REF_REPAIR_FACILITY,
  REF_COMMAND_CONTROL,		//control centre for command droids
  REF_BRIDGE,
  REF_DEMOLISH,			//the demolish structure type - should only be one stat with this type
  REF_CYBORG_FACTORY,
  REF_VTOL_FACTORY,
  REF_LAB,
  REF_REARM_PAD,
  REF_MISSILE_SILO,
  REF_SAT_UPLINK,         //added for updates - AB 8/6/99

  NUM_DIFF_BUILDINGS,		//need to keep a count of how many types for IMD loading
};

enum POSITION_TYPE
{
  POS_DELIVERY,		//Delivery Points NOT wayPoints
  POS_PROXDATA,	//proximity messages that are data generated
  POS_PROXOBJ,	//proximity messages that are in game generated
  POS_TEMPDELIVERY //SAVE ONLY delivery point for factory currently assigned to commander
};

struct OBJECT_POSITION
{
  POSITION_TYPE type;
  uint32_t frameNumber;
  uint32_t screenX;
  uint32_t screenY;
  uint32_t screenR;
  uint32_t player;
  bool selected;
};

struct FLAG_POSITION : OBJECT_POSITION
{
  iVector coords;							//the world coords of the Position
  //Position is to be highlighted
  uint8_t factoryInc;						//indicates whether the first, second etc factory
  uint8_t factoryType;					//indicates whether standard, cyborg or vtol factory
  FLAG_POSITION* psNext;
};

//only allowed one weapon per structure (more memory for Tim) 
#define STRUCT_MAXWEAPS		1

enum STRUCT_STRENGTH
{
  STRENGTH_SOFT,
  STRENGTH_MEDIUM,
  STRENGTH_HARD,
  STRENGTH_BUNKER,
  NUM_STRUCT_STRENGTH,
};

#define INVALID_STRENGTH	(NUM_STRUCT_STRENGTH + 1)

using STRUCTSTRENGTH_MODIFIER = uint16_t;

//this structure is used to hold the permenant stats for each type of building
struct STRUCTURE_STATS : BASE_STATS
{
  uint32_t type;				/* the type of structure */
  TECH_LEVEL techLevel;			/* technology level of the structure */
  STRUCT_STRENGTH strength;		/* strength against the weapon effects */
  uint32_t terrainType;		/*The type of terrain the structure has to be built next to - may be none*/
  uint32_t baseWidth;			/*The width of the base in tiles*/
  uint32_t baseBreadth;		/*The breadth of the base in tiles*/
  uint32_t foundationType;		/*The type of foundation for the structure*/
  uint32_t buildPoints;		/*The number of build points required to build the structure*/
  uint32_t height;				/*The height above/below the terrain - negative values denote below the terrain*/
  uint32_t armourValue;		/*The armour value for the structure - can be  upgraded */
  uint32_t bodyPoints;			/*The structure's body points - A structure goes off-line when 50% of its body points are lost*/
  uint32_t repairSystem;		/*The repair system points are added to the body points until fully restored . After added to the Armour Points*/
  uint32_t powerToBuild;		/*How much power the structure requires to build*/
  uint32_t resistance;			/*The number used if a structure can resist an enemy takeover - 0 = cannot be attacked electrically*/
  uint32_t sizeModifier;		/*The larger the target, the easier to hit*/
  struct iIMDShape* pIMD;		/*The IMD to draw for this structure */
  struct iIMDShape* pBaseIMD;	/*The base IMD to draw for this structure */
  struct ECM_STATS* pECM;		/*Which ECM is standard for the structure - if any*/
  struct SENSOR_STATS* pSensor;	/*Which Sensor is standard for the structure - if any*/
  struct WEAPON_STATS* psWeapStat;    //can only have one weapon now

  uint32_t numFuncs;			/*Number of functions for default*/
  int32_t defaultFunc;		/*The default function*/
  struct FUNCTION** asFuncList;		// List of pointers to allowable functions - unalterable
};

enum STRUCT_STATES
{
  SS_BEING_BUILT,
  SS_BUILT,
  SS_BEING_DEMOLISHED,
};

//this is sizeof(FACTORY) the largest at present 11-2-99 - increased AB 22-04-99
// NOTE: pointer size is 8 bytes on 64-bit builds, so structs with pointers are larger than on 32-bit.
// MAX_FUNCTIONALITY_SIZE must be >= sizeof(the largest functionality struct).
#define	MAX_FUNCTIONALITY_SIZE	128

using FUNCTIONALITY = std::array<uint8_t, MAX_FUNCTIONALITY_SIZE>;

struct RESEARCH_FACILITY
{
  BASE_STATS* psSubject;		/* the subject the structure is working on*/
  uint32_t capacity;				/* Number of upgrade modules added*/
  uint32_t timeStarted;			/* The time the building started on the subject*/
  uint32_t researchPoints;			/* Research Points produced per research cycle*/
  uint32_t timeToResearch;			/* Time taken to research the topic*/
  BASE_STATS* psBestTopic;	/* The topic with the most research points that was last performed*/
  uint32_t powerAccrued;			/* used to keep track of power before researching a topic*/
  uint32_t timeStartHold;		    /* The time the research facility was put on hold*/
};

struct FACTORY
{
  uint8_t capacity;			/* The max size of body the factory can produce*/
  uint8_t quantity;			/* The number of droids to produce || for selectedPlayer, how many loops to perform*/
  uint8_t loopsPerformed;		/* how many times the loop has been performed*/
  uint8_t productionOutput;	/* Droid Build Points Produced Per  Build Cycle*/
  uint32_t powerAccrued;		/* used to keep track of power before building a droid*/
  BASE_STATS* psSubject;			/* the subject the structure is working on */
  uint32_t timeStarted;		/* The time the building started on the subject*/
  uint32_t timeToBuild;		/* Time taken to build one droid */
  uint32_t timeStartHold;		/* The time the factory was put on hold*/
  FLAG_POSITION* psAssemblyPoint;	/* Place for the new droids to assemble at */
  struct FORMATION* psFormation;		// formation for the droids that are produced
  DROID* psCommander;	    // command droid to produce droids for (if any)
  uint32_t secondaryOrder;     // secondary order state for all units coming out of the factory
};

struct RES_EXTRACTOR
{
  uint32_t power;				/*The max amount of power that can be extracted*/
  uint32_t timeLastUpdated;	/*time the Res Extr last got points*/
  bool active;				/*indicates when the extractor is on ie digging up oil*/
  struct STRUCTURE* psPowerGen;		/*owning power generator*/
};

struct POWER_GEN
{
  uint32_t power;				/*The max power that can be used - NOT USED 21/04/98*/
  uint32_t multiplier;			/*Factor to multiply output by - percentage*/
  uint32_t capacity;			/* Number of upgrade modules added*/

  //struct STRUCTURE	*apResExtractors[NUM_POWER_MODULES + 1];/*pointers to the res ext
  struct STRUCTURE* apResExtractors[NUM_POWER_MODULES];/*pointers to the res ext
																associated with this gen*/
};

static_assert(sizeof(POWER_GEN)        <= MAX_FUNCTIONALITY_SIZE, "POWER_GEN exceeds MAX_FUNCTIONALITY_SIZE");
static_assert(sizeof(FACTORY)          <= MAX_FUNCTIONALITY_SIZE, "FACTORY exceeds MAX_FUNCTIONALITY_SIZE");
static_assert(sizeof(RESEARCH_FACILITY)<= MAX_FUNCTIONALITY_SIZE, "RESEARCH_FACILITY exceeds MAX_FUNCTIONALITY_SIZE");

struct REPAIR_FACILITY
{
  uint32_t power;				/* Power used in repairing */
  uint32_t timeStarted;		/* Time repair started on current object */
  BASE_OBJECT* psObj;				/* Object being repaired */
  uint32_t powerAccrued;		/* used to keep track of power before 
											   repairing a droid */
  FLAG_POSITION* psDeliveryPoint;	/* Place for the repaired droids to assemble
                                               at */
  uint32_t currentPtsAdded;    /* stores the amount of body points added to the unit
                                               that is being worked on */

  // The group the droids to be repaired by this facility belong to
  struct DROID_GROUP* psGroup;
  DROID* psGrpNext;
};

struct REARM_PAD
{
  uint32_t reArmPoints;		/* rearm points per cycle				 */
  uint32_t timeStarted;		/* Time reArm started on current object	 */
  BASE_OBJECT* psObj;				/* Object being rearmed		             */
  uint32_t currentPtsAdded;    /* stores the amount of body points added to the unit
                                               that is being worked on */
};

static_assert(sizeof(REPAIR_FACILITY) <= MAX_FUNCTIONALITY_SIZE, "REPAIR_FACILITY exceeds MAX_FUNCTIONALITY_SIZE");
static_assert(sizeof(REARM_PAD)       <= MAX_FUNCTIONALITY_SIZE, "REARM_PAD exceeds MAX_FUNCTIONALITY_SIZE");

//this structure is used whenever an instance of a building is required in game
struct STRUCTURE : public BASE_OBJECT
{
  //	UDWORD		ref;
  STRUCTURE_STATS* pStructureType;		/* pointer to the structure stats for this 
											   type of building */
  uint8_t status;						/* defines whether the structure is being 
											   built, doing nothing or performing a function*/
  //SDWORD		currentBuildPts;			/* the build points currently assigned to this 
  int16_t currentBuildPts;			/* the build points currently assigned to this 
											   structure */
  int16_t currentPowerAccrued;        /* the power accrued for building this structure*/
  uint16_t body;						/* current body points */
  //UDWORD		body;						/* current body points */
  //UDWORD		baseBodyPoints;				/* undamaged body points */
  uint16_t armour;						/* current armour points */
  //UDWORD		armour;						/* current armour points */
  //SDWORD		resistance;					/* current resistance points 
  int16_t resistance;					/* current resistance points 
											   0 = cannot be attacked electrically*/
  uint32_t lastResistance;				/* time the resistance was last increased*/
  //UDWORD		repair;						/* current repair points */

  // repair doesn't seem to be used anywhere ... I'll take it out for the mo. and remove it from the new savegame stuff
  // talk to me if you are having problems with this
  //	UWORD		repair;						/* current repair points */

  /* The other structure data.  These are all derived from the functions
   * but stored here for easy access - will need to add more for variable stuff!
   */
  //the sensor stats need to be stored since the actual sensor stat can change with research
  uint16_t sensorRange;
  uint16_t sensorPower;
  /*UDWORD		turretRotation;				// weapon, ECM and sensor direction and pitch
  UDWORD		turretRotRate;				// weapon, ECM and sensor direction and pitch
  UDWORD		turretPitch;				// weapon, ECM and sensor direction and pitch*/
  uint16_t turretRotation;				// weapon, ECM and sensor direction and pitch
  //UWORD		turretRotRate;				// weapon, ECM and sensor direction and pitch - THIS IS A CONSTANT
  uint16_t turretPitch;				// weapon, ECM and sensor direction and pitch

  uint32_t timeLastHit;				//the time the structure was last attacked
  uint32_t lastHitWeapon;
  uint16_t radarX;
  uint16_t radarY;
  //the ecm power needs to be stored since the actual ecm stat can change with research
  uint16_t ecmPower;
  //FRACT		heightScale;	

  FUNCTIONALITY* pFunctionality;		/* pointer to structure that contains fields
											   necessary for functionality */
  /* The weapons on the structure */
  //UWORD		numWeaps;
  uint8_t targetted;
  WEAPON asWeaps[STRUCT_MAXWEAPS];
  BASE_OBJECT* psTarget;

  /* anim data */
  ANIM_OBJECT* psCurAnim;
};

#define LOTS_OF	255						/*highest number the limit can be set to */

struct STRUCTURE_LIMITS
{
  uint8_t limit;				/* the number allowed to be built */
  uint8_t currentQuantity;	/* the number of the type currently 
												   built per player*/
  uint8_t globalLimit;		// multiplayer only. sets the max value selectable (limits changed by player)
};

//the three different types of factory (currently) - FACTORY, CYBORG_FACTORY, VTOL_FACTORY
// added repair facilities as they need an assebly point as well
#define NUM_FACTORY_TYPES	3
#define FACTORY_FLAG		0
#define CYBORG_FLAG			1
#define VTOL_FLAG			2
#define REPAIR_FLAG			3
//seperate the numfactory from numflag
#define NUM_FLAG_TYPES      4

//this is used for module graphics - factory and vtol factory
#define NUM_FACMOD_TYPES	2

struct PRODUCTION_RUN
{
  uint8_t quantity;			//number to build
  uint8_t built;				//number built on current run
  struct DROID_TEMPLATE* psTemplate;		//template to build
};

/* structure stats which can be upgraded by research*/
struct STRUCTURE_UPGRADE
{
  uint16_t armour;
  uint16_t body;
  uint16_t resistance;
};

/* wall/Defence structure stats which can be upgraded by research*/
struct WALLDEFENCE_UPGRADE
{
  uint16_t armour;
  uint16_t body;
};

struct UPGRADE
{
  uint16_t modifier;		//% to increase the stat by
};

using RESEARCH_UPGRADE = UPGRADE;
using PRODUCTION_UPGRADE = UPGRADE;
using REPAIR_FACILITY_UPGRADE = UPGRADE;
using POWER_UPGRADE = UPGRADE;
using REARM_UPGRADE = UPGRADE;
