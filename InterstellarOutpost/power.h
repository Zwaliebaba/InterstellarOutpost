#pragma once

#include "Base.h"
#include "DroidDef.h"
#include "StructureDef.h"

#define OILDRUM_POWER		100			// free power on collection of oildrum.

#define	POWER_PER_CYCLE		5

#define REPAIR_POWER_FACTOR 1/5          //% used to determine the power cost of repairing a droid
//definately DON'T WANT the brackets round 1/2 - it will equate to zero!
#define POWER_FACTOR        100          //used to multiply all repair calculations by to avaoid rounding errors

//NEW PLAYER_POWER
struct PLAYER_POWER
{
  //UDWORD		initialPower;	    HAVEN'T FOUND A USE FOR IT YET! AB 26/8/98	
  /* what the initial power level is - set 
									    in script not sure if will need it, but 
									    keeping for now*/
  uint32_t currentPower;		    /* the current amount of power avaialble 
									    to the player*/
  uint32_t extractedPower;		    /* the power extracted but not converted */
  BASE_OBJECT* psLastPowered;	/*the last object that received power 
									    before it ran out*/
};

/*allocate the space for the playerPower*/
bool allocPlayerPower(void);

/*clear the playerPower */
void clearPlayerPower(void);

/*initialise the PlayerPower list */
//extern initPlayerPower(void);

/*reset the power levels when a power_gen or resource_extractor is destroyed */
bool resetPlayerPower(uint32_t player, STRUCTURE* psStruct);

/*Free the space used for playerPower */
void releasePlayerPower(void);

/*check the available power*/
bool checkPower(uint32_t player, uint32_t quantity, bool playAudio);

/*subtract the power required */
bool usePower(uint32_t player, uint32_t quantity);

//return the power when a structure/droid is deliberately destroyed
void addPower(uint32_t player, uint32_t quantity);

/* Each Resource Extractor yields EXTRACT_POINTS per second until there are none
   left in the resource. */
//extern void updateExtractedPower(STRUCTURE	*psBuilding);
uint32_t updateExtractedPower(STRUCTURE* psBuilding);

/* Update current power based on what was extracted during the last cycle and 
   what Power Generators exist */
void updatePlayerPower(uint32_t player);

// used in multiplayer to force power levels.
void setPower(uint32_t player, uint32_t avail);

/*resets the power levels for all players when power is turned back on*/
void powerCalc(bool on);

/*sets the initial value for the power*/
void setPlayerPower(uint32_t power, uint32_t player);

/*Temp function to give all players some power when a new game has been loaded*/
void newGameInitPower(void);

//informs the power array that a Object has been destroyed
void powerDestroyObject(BASE_OBJECT* psObject);

//extern void spreadPower(uint8_t player);
/*accrue the power in the facilities that require it*/
bool accruePower(BASE_OBJECT* psObject);
//returns the relevant list based on OffWorld or OnWorld for the accruePower function
//extern STRUCTURE* powerUpdateStructList(uint8_t player);

/*inform the players power struct that the last Object to receive power has changed*/
void updateLastPowered(BASE_OBJECT* psObject, uint8_t player);

/*	Returns the next res. Ext. in the list from the one passed in. returns 1st one
	in list if passed in is NULL and NULL if there's none?
*/
STRUCTURE* getRExtractor(STRUCTURE* psStruct);

/*checks if the object to be powered next - returns TRUE if power*/
bool getLastPowered(BASE_OBJECT* psStructure);

/*defines which structure types draw power - returns TRUE if use power*/
bool structUsesPower(STRUCTURE* psStruct);
/*defines which droid types draw power - returns TRUE if use power*/
bool droidUsesPower(DROID* psDroid);

//won't bother with this on PSX unless starts being used too much!
//this is a check cos there is a problem with the power but not sure where!!
void powerCheck(bool bBeforePowerUsed, uint8_t player);

extern std::unique_ptr<PLAYER_POWER> asPower[MAX_PLAYERS];

//flag used to check for power calculations to be done or not
extern bool powerCalculated;
