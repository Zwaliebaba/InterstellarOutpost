#pragma once

#include "Base.h"
#include "Deliverance.h"
#include "MoveDef.h"
#include "StatsDef.h"
#include "Weapons.h"
#include "animobj.h"

/* The number of components in the asParts / asBits arrays */
#define DROID_MAXCOMP		(COMP_NUMCOMPONENTS - 1)//(COMP_NUMCOMPONENTS - 2)

/* The maximum number of droid weapons and programs */
#define DROID_MAXWEAPS		1//3
//#define DROID_MAXPROGS		3
#define	DROID_DAMAGE_SCALING	400
// This should really be logarithmic
#define	CALC_DROID_SMOKE_INTERVAL(x) ((((100-x)+10)/10) * DROID_DAMAGE_SCALING)

//defines how many times to perform the iteration on looking for a blank location
constexpr uint8_t LOOK_FOR_EMPTY_TILE = 20;

//used to get a location next to a droid - withinh one tile
constexpr uint8_t LOOK_NEXT_TO_DROID = 8;

/* The different types of droid */
// NOTE, if you add to, or change this list then you'll need
// to update the DroidSelectionWeights lookup table in Display.c
enum DROID_TYPE 
{
  DROID_WEAPON,		// Weapon droid
  DROID_SENSOR,		// Sensor droid
  DROID_ECM,			// ECM droid
  DROID_CONSTRUCT,	// Constructor droid
  DROID_PERSON,		// person
  DROID_CYBORG,		// cyborg-type thang
  DROID_TRANSPORTER,	// guess what this is!
  DROID_COMMAND,		// Command droid
  DROID_REPAIR,		// Repair droid
  DROID_DEFAULT,		// Default droid
  DROID_CYBORG_CONSTRUCT, //cyborg constructor droid - new for update 28/5/99
  DROID_CYBORG_REPAIR,    //cyborg repair droid - new for update 28/5/99
  DROID_CYBORG_SUPER,		//cyborg repair droid - new for update 7/6/99
  DROID_ANY,			// Any droid, Only used as a parameter for intGotoNextDroidType(droidtype).
};

#define MAX_STATS (255)

struct COMPONENT
{
  uint8_t nStat;				// Allowing a maximum of 255 stats per file
};

// maximum number of queued orders
#define ORDER_LIST_MAX		10

struct ORDER_LIST
{
  int32_t order;
  void* psOrderTarget; //this needs to cope with objects and stats
  uint16_t x, y, x2, y2;      //line build requires two sets of coords
};

// maximum number of characters in a droid name
#define DROID_MAXNAME	MAX_NAME_SIZE

struct DROID_TEMPLATE : BASE_STATS
{
  // this contains the full editable ascii name of the template
  char aName[DROID_MAXNAME];

  uint8_t NameVersion;			// Version number used in name (e.g. Viper Mk "I" would be stored as 1 - Viper Mk "X" as 10)  - copied to droid structure

  /* The droid components.  This array is indexed by COMPONENT_TYPE
   * so the ECM would be accessed using asParts[COMP_ECM].
   * COMP_BRAIN is an index into the asCommandDroids array NOT asBrainStats
   */
  int32_t asParts[DROID_MAXCOMP];

  uint32_t buildPoints;				// total build points required to manufacture the droid
  uint32_t powerPoints;				// total power points required to build/maintain the droid 
  uint32_t storeCount;					// used to load in weaps and progs

  // The weapon systems 
  uint32_t numWeaps;					// Number of weapons
  uint32_t asWeaps[DROID_MAXWEAPS];	/* weapon indices */

  DROID_TYPE droidType;					// The type of droid
  uint32_t multiPlayerID;				// multiplayer unique descriptor(cant use id's for templates)
  DROID_TEMPLATE* psNext;			/* Pointer to next template*/
};

struct DROID : public BASE_OBJECT
{
  //Ascii name of the droid - This is generated from the droid template and can not be changed by the game player after creation.
  char aName[DROID_MAXNAME];

  DROID_TYPE droidType;			// The type of droid

  /* Holds the specifics for the component parts - allows damage
   * per part to be calculated. Indexed by COMPONENT_TYPE.
   * Weapons and Programs need to be dealt with separately.
   * COMP_BRAIN is an index into the asCommandDroids array NOT asBrainStats
   */
  COMPONENT asBits[DROID_MAXCOMP];

  /* The other droid data.  These are all derived from the components
   * but stored here for easy access
   */
  uint32_t weight;
  uint32_t baseSpeed;		//the base speed dependant on propulsion type
  uint32_t sensorRange;
  uint32_t sensorPower;
  uint32_t ECMMod;
  uint32_t originalBody;		//the original body points
  uint32_t body;				// the current body points
  uint32_t armour[NUM_WEAPON_CLASS];
  uint16_t numKills;
  uint16_t turretRotation;
  uint16_t turretPitch;	//*
  uint8_t
  NameVersion;			// Version number used for generating on-the-fly names (e.g. Viper Mk "I" would be stored as 1 - Viper Mk "X" as 10)  - copied from droid template
  uint8_t currRayAng;

  int16_t resistance;             //used in Electronic Warfare

  WEAPON asWeaps[DROID_MAXWEAPS];

  // The group the droid belongs to
  struct DROID_GROUP* psGroup;
  DROID* psGrpNext;

  struct STRUCTURE* psBaseStruct;      //a structure that this droid might be associated with
  //for vtols its the rearming pad

  // queued orders
  int32_t listSize;
  ORDER_LIST asOrderList[ORDER_LIST_MAX];

  /* Order data */
  int32_t order;
  uint16_t orderX, orderY;
  uint16_t orderX2, orderY2;
  uint32_t lastHitWeapon;
  uint32_t timeLastHit;
  bool bTargetted;

  BASE_OBJECT* psTarget;
  struct BASE_STATS* psTarStats;

  // secondary order data
  uint32_t secondaryOrder;

  uint32_t lastSync;			// multiplayer synchronisation value.

  /* Action data */
  int32_t action;
  uint32_t actionX, actionY;
  BASE_OBJECT* psActionTarget;	// Action target object
  uint32_t actionStarted;		// Game time action started
  uint32_t actionPoints;		// number of points done by action since start
  uint16_t powerAccrued;       // renamed the above variable since this is what its used for now!

  uint8_t illumination;
  uint8_t updateFlags;

  /* Movement control data */
  MOVE_CONTROL sMove;
  ANIM_OBJECT* psCurAnim;

  int32_t iAudioID;
};
