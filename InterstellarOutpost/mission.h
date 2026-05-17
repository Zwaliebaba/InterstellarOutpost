/*
 * Mission.h
 *
 * Mission defines for the game
 *
 */
#ifndef _mission_h
#define _mission_h

#include "group.h"
#include "map.h"
#include "missiondef.h"
#include "power.h"

/*the number of areas that can be defined to prevent buildings being placed - 
used for Transporter Landing Zones 0-7 are for players, 8 = LIMBO_LANDING*/
#define		MAX_NOGO_AREAS			9
#define     LIMBO_LANDING           8

// Set by scrFlyInTransporter. True if were currenly tracking the transporter.
extern bool bTrackingTransporter;

extern MISSION mission;
extern bool offWorldKeepLists;
extern ObjectList<DROID> apsLimboDroids[MAX_PLAYERS];
// return positions for vtols
extern POINT asVTOLReturnPos[MAX_PLAYERS];

void initMission(void);
bool missionShutDown(void);
void missionDestroyObjects(void);
//this is called everytime the game is quit
void releaseMission(void);

/*on the PC - sets the countdown played flag*/
void setMissionCountDown(void);

bool startMission(uint32_t missionType, char* pGame);
void endMission(void);
// initialise the mission stuff for a save game
bool startMissionSave(int32_t missionType);

//sets up the game to start a new mission
//extern BOOL setUpMission(MISSION_TYPE type);
bool setUpMission(uint32_t type);
//this causes the new mission data to be loaded up
void launchMission(void);

/* The update routine for all Structures left back at base during a Mission*/
void missionStructureUpdate(STRUCTURE* psBuilding);
/* The update routine for all droids left back at home base
Only interested in Transporters at present*/
void missionDroidUpdate(DROID* psDroid);

bool missionIsOffworld(void);

bool missionCanReEnforce(void);

bool missionForReInforcements(void);
//returns TRUE if the mission is a Limbo Expand mission
bool missionLimboExpand(void);

//this is called mid Limbo mission via the script
void resetLimboMission(void);

void swapMissionPointers(void);

// mission results.
#define		IDTIMER_FORM			11000
#define		IDTIMER_DISPLAY			11001
#define		IDMISSIONRES_FORM		11002
#define     IDMISSIONRES_QUIT		11007

//timer display for transporter timer
#define		IDTRANTIMER_DISPLAY		11010

//position defines
#define		TIMER_Y					22

// status of the mission result screens.
extern bool MissionResUp;
extern bool ClosingMissionRes;

void intRemoveMissionResultNoAnim(void);
void intProcessMissionResult(uint32_t id);
void intRunMissionResult(void);

void unloadTransporter(DROID* psTransporter, uint32_t x, uint32_t y, bool goingHome);
/*sets the appropriate pause states for when the interface is up but the 
game needs to be paused*/
void setMissionPauseState(void);
/*resets the pause states */
void resetMissionPauseState(void);
//returns the x coord for where the Transporter can land
uint16_t getLandingX(int32_t iPlayer);
//returns the y coord for where the Transporter can land
uint16_t getLandingY(int32_t iPlayer);
/*checks that the timer has been set and that a Transporter exists before 
adding the timer button*/
void addTransporterTimerInterface(void);
void intRemoveTransporterTimer(void);
/*update routine for mission details */
void missionTimerUpdate(void);
/*checks the time has been set and then adds the timer if not already on 
the display*/
void addMissionTimerInterface(void);
void intRemoveMissionTimer(void);

//access functions for bPlayCountDown flag
void setPlayCountDown(uint8_t set);
bool getPlayCountDown(void);

/*	checks the x,y passed in are not within the boundary of the Landing Zone
	x and y in tile coords */
bool withinLandingZone(uint32_t x, uint32_t y);
//sets the coords for the Transporter to land
void setLandingZone(uint8_t x1, uint8_t y1, uint8_t x2, uint8_t y2);
LANDING_ZONE* getLandingZone(int32_t i);

/*Initializes all the nogo areas to 0*/
void initNoGoAreas(void);
//sets the coords for a no go area
void setNoGoArea(uint8_t x1, uint8_t y1, uint8_t x2, uint8_t y2, uint8_t area);
/* fly in transporters at start of level */
void missionFlyTransportersIn(int32_t iPlayer, bool bTrackTransporter);
/* move transporter offworld */
void missionMoveTransporterOffWorld(DROID* psTransporter);

void missionSetReinforcementTime(uint32_t iTime);
uint32_t missionGetReinforcementTime(void);

/*builds a droid back at the home base whilst on a mission - stored in a list made
available to the transporter interface*/
DROID* buildMissionDroid(DROID_TEMPLATE* psTempl, uint32_t x, uint32_t y, uint32_t player);

//This is just a very big number - bigger than a map width/height could ever be!
#define		INVALID_XY				(512 * 127)

void missionSetTransporterEntry(int32_t iPlayer, int32_t iEntryTileX, int32_t iEntryTileY);
void missionSetTransporterExit(int32_t iPlayer, int32_t iExitTileX, int32_t iExitTileY);
void missionGetTransporterEntry(int32_t iPlayer, uint16_t* iX, uint16_t* iY);
void missionGetTransporterExit(int32_t iPlayer, uint16_t* iX, uint16_t* iY);

//access functions for droidsToSafety flag
void setDroidsToSafetyFlag(bool set);
bool getDroidsToSafetyFlag(void);
//checks to see if the player has any droids (except Transporters left)
bool missionDroidsRemaining(uint32_t player);
/*called when a Transporter gets to the edge of the world and the droids are 
being flown to safety. The droids inside the Transporter are placed into the 
mission list for later use*/
void moveDroidsToSafety(DROID* psTransporter);

//called when ESC is pressed
void clearMissionWidgets(void);
//resets if return to game after an ESC
void resetMissionWidgets(void);

uint32_t getCampaignNumber(void);
void setCampaignNumber(uint32_t number);
bool intAddMissionResult(bool result, bool bPlaySuccess);
// reset the vtol landing pos
void resetVTOLLandingPos(void);

//this is called via a script function to place the Limbo droids once the mission has started
void placeLimboDroids(void);

//bCheating = TRUE == start of cheat, bCheating = FALSE == end of cheat
void setMissionCheatTime(bool bCheating);


#define		MISSIONRES_X			20	// pos & size of box.
#define		MISSIONRES_Y			380
#define		MISSIONRES_W			600
#define		MISSIONRES_H			80


#define		MISSIONRES_TITLE_X		20
#define		MISSIONRES_TITLE_Y		20
#define		MISSIONRES_TITLE_W		600
#define		MISSIONRES_TITLE_H		40

#endif
