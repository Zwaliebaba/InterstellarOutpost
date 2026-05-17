/*
 * ScriptFuncs.h
 *
 * All the C functions callable from the script code
 *
 */
#ifndef _scriptfuncs_h
#define _scriptfuncs_h
#include "base.h"

// not used in scripts, but used in code.
#include <vector>
bool objectInRange(const std::vector<BASE_OBJECT*>& objList, int32_t x, int32_t y, int32_t range);

// Check for any player object being within a certain range of a position
bool scrObjectInRange(void);

// Check for a droid being within a certain range of a position
bool scrDroidInRange(void);

// Check for a struct being within a certain range of a position
bool scrStructInRange(void);

// return power of a player.
bool scrPlayerPower(void);

// Check for any player object being within a certain area
bool scrObjectInArea(void);

// Check for a droid being within a certain area
bool scrDroidInArea(void);

// Check for a struct being within a certain Area of a position
bool scrStructInArea(void);

// as above, but only visible structures.
bool scrSeenStructInArea(void);

// Check for a players structures but no walls being within a certain area
bool scrStructButNoWallsInArea(void);

// Count the number of player objects within a certain area
bool scrNumObjectsInArea(void);

// Count the number of player droids within a certain area
bool scrNumDroidsInArea(void);

// Count the number of player structures within a certain area
bool scrNumStructsInArea(void);

// Count the number of player structures but not walls within a certain area
bool scrNumStructsButNotWallsInArea(void);

// Count the number of structures in an area of a certain type
bool scrNumStructsByTypeInArea(void);

// Check for a droid having seen a certain object
bool scrDroidHasSeen(void);

// Enable a component to be researched
bool scrEnableComponent(void);

// Make a component available
bool scrMakeComponentAvailable(void);

//Enable a structure type to be built
bool scrEnableStructure(void);

// true if structure is available.
bool scrIsStructureAvailable(void);

// Build a droid
bool scrAddDroid(void);

// Build a droid
bool scrAddDroidToMissionList(void);

//builds a droid in the specified factory//
bool scrBuildDroid(void);

//check for a building to have been destroyed
bool scrBuildingDestroyed(void);

// Add a reticule button to the interface
bool scrAddReticuleButton(void);

//Remove a reticule button from the interface
bool scrRemoveReticuleButton(void);

// add a message to the Intelligence Display
bool scrAddMessage(void);

// add a tutorial message to the Intelligence Display
//extern BOOL scrAddTutorialMessage(void);

//make the droid with the matching id the currently selected droid
bool scrSelectDroidByID(void);

// for a specified player, set the assembly point droids go to when built
bool scrSetAssemblyPoint(void);

// test for structure is idle or not
bool scrStructureIdle(void);

// sends a players droids to a location to attack
bool scrAttackLocation(void);

// enumerate features;
bool scrInitGetFeature(void);
bool scrGetFeature(void);

//Add a feature
bool scrAddFeature(void);

//Destroy a feature
bool scrDestroyFeature(void);

//Add a structure
bool scrAddStructure(void);

//Destroy a structure
bool scrDestroyStructure(void);

// enumerate structures
bool scrInitEnumStruct(void);
bool scrEnumStruct(void);

/*looks to see if a structure (specified by type) exists */
bool scrStructureBeingBuilt(void);

/* almost the same as above, but only for a specific struct*/
// pc multiplayer only for now.
bool scrStructureComplete(void);

/*looks to see if a structure (specified by type) exists and built*/
bool scrStructureBuilt(void);

/*centre theview on an object - can be droid/structure or feature */
bool scrCentreView(void);

/*centre the view on a position */
bool scrCentreViewPos(void);

// Get a pointer to a structure based on a stat - returns NULL if cannot find one
bool scrGetStructure(void);

// Get a pointer to a template based on a component stat - returns NULL if cannot find one
bool scrGetTemplate(void);

// Get a pointer to a droid based on a component stat - returns NULL if cannot find one
bool scrGetDroid(void);

// Sets all the scroll params for the map
bool scrSetScrollParams(void);

// Sets the scroll minX separately for the map
bool scrSetScrollMinX(void);

// Sets the scroll minY separately for the map
bool scrSetScrollMinY(void);

// Sets the scroll maxX separately for the map
bool scrSetScrollMaxX(void);

// Sets the scroll maxY separately for the map
bool scrSetScrollMaxY(void);

// Sets which sensor will be used as the default for a player
bool scrSetDefaultSensor(void);

// Sets which ECM will be used as the default for a player
bool scrSetDefaultECM(void);

// Sets which RepairUnit will be used as the default for a player
bool scrSetDefaultRepair(void);

// Sets the structure limits for a player
bool scrSetStructureLimits(void);

// Sets all structure limits for a player to a specified value
bool scrSetAllStructureLimits(void);

//multiplayer limit handler
bool scrApplyLimitSet(void);

// plays a sound for the specified player - only plays the sound if the 
//specified player = selectedPlayer
bool scrPlaySound(void);

// plays a sound for the specified player - only plays the sound if the 
// specified player = selectedPlayer - saves position
bool scrPlaySoundPos(void);

/* add a text message tothe top of the screen for the selected player*/
bool scrAddConsoleText(void);

// same as above - but it doesn't clear what's there and isn't permanent
bool scrShowConsoleText(void);

/* Adds console text without clearing old */
bool scrTagConsoleText(void);

//demo functions for turning the power on
bool scrTurnPowerOff(void);

//demo functions for turning the power off
bool scrTurnPowerOn(void);

//flags when the tutorial is over so that console messages can be turned on again
bool scrTutorialEnd(void);

//checks to see if there are any droids for the specified player
bool scrAnyDroidsLeft(void);

//checks to see if there are any structures (except walls) for the specified player
bool scrAnyStructButWallsLeft(void);

bool scrAnyFactoriesLeft(void);

//function to call when the game is over, plays a message.
bool scrGameOverMessage(void);

//function to call when the game is over
bool scrGameOver(void);

// set the retreat point for a player
bool scrSetRetreatPoint(void);

// set the retreat force level
bool scrSetRetreatForce(void);

// set the retreat leadership
bool scrSetRetreatLeadership(void);

// set the retreat point for a group
bool scrSetGroupRetreatPoint(void);

bool scrSetGroupRetreatForce(void);

// set the retreat leadership
bool scrSetGroupRetreatLeadership(void);

// set the retreat health level
bool scrSetRetreatHealth(void);
bool scrSetGroupRetreatHealth(void);

//start a Mission
bool scrStartMission(void);

//end a mission NO LONGER CALLED FROM SCRIPT
//extern BOOL scrEndMission(void);

//set Snow (enable disable snow)
bool scrSetSnow(void);

//set Rain (enable disable Rain)
bool scrSetRain(void);

//set Background Fog (replace fade out with fog)
bool scrSetBackgroundFog(void);

//set Depth Fog (gradual fog from mid range to edge of world)
bool scrSetDepthFog(void);

//set Mission Fog colour, may be modified by weather effects
bool scrSetFogColour(void);

// remove a message from the Intelligence Display
bool scrRemoveMessage(void);

// Pop up a message box with a number value in it
bool scrNumMB(void);

// Do an approximation to a square root
bool scrApproxRoot(void);

bool scrRefTest(void);

// is <player> human or a computer? (multiplayer)
bool scrIsHumanPlayer(void);

// Set an alliance between two players
bool scrCreateAlliance(void);

bool scrOfferAlliance(void);

// Break an alliance between two players
bool scrBreakAlliance(void);

// push true if an alliance still exists.
bool scrAllianceExists(void);
bool scrAllianceExistsBetween(void);

// true if player is allied.
bool scrPlayerInAlliance(void);

// push true if group wins are allowed.
//extern BOOL scrAllianceState(void);

// push true if a single alliance is dominant.
bool scrDominatingAlliance(void);

// push true if human player is responsible for 'player'
bool scrMyResponsibility(void);

/*checks to see if a structure of the type specified exists within the 
specified range of an XY location */
bool scrStructureBuiltInRange(void);

// generate a random number
bool scrRandom(void);

// randomise the random number seed
bool scrRandomiseSeed(void);

//explicitly enables a research topic
bool scrEnableResearch(void);

//acts as if the research topic was completed - used to jump into the tree
bool scrCompleteResearch(void);

// start a reticule button flashing
bool scrFlashOn(void);

// stop a reticule button flashing
bool scrFlashOff(void);

//set the initial power level settings for a player
bool scrSetPowerLevel(void);

//add some power for a player
bool scrAddPower(void);

//set the landing Zone position for the map
bool scrSetLandingZone(void);

/*set the landing Zone position for the Limbo droids*/
bool scrSetLimboLanding(void);

//initialises all the no go areas
bool scrInitAllNoGoAreas(void);

//set a no go area for the map - landing zones for the enemy, or player 0
bool scrSetNoGoArea(void);

// set the zoom level for the radar
bool scrSetRadarZoom(void);

//set the time delay for reinforcements for an offworld mission
bool scrSetReinforcementTime(void);

//set how long an offworld mission can last -1 = no limit
bool scrSetMissionTime(void);

// this returns how long is left for the current mission time is 1/100th sec - same units as passed in
bool scrMissionTimeRemaining(void);

// clear all the console messages
bool scrFlushConsoleMessages(void);

// find and manipulate a position to build a structure.
bool scrPickStructLocation(void);

// establish the distance between two points in world coordinates - approximate bounded to 11% out
bool scrDistanceTwoPts(void);

// decides if a base object can see another - you can select whether walls matter to line of sight
bool scrLOSTwoBaseObjects(void);

// destroys all structures of a certain type within a certain area and gives a gfx effect if you want it
bool scrDestroyStructuresInArea(void);

// Estimates a threat from droids within a certain area
bool scrThreatInArea(void);

// gets the nearest gateway to a list of points
bool scrGetNearestGateway(void);

// Lets the user specify which tile goes under water.
bool scrSetWaterTile(void);

// lets the user specify which tile	is used for rubble on skyscraper destruction
bool scrSetRubbleTile(void);

// Tells the game what campaign it's in
bool scrSetCampaignNumber(void);

// tests whether a structure has a module. If structure is null, then any structure
bool scrTestStructureModule(void);

// give a player a template from another player
bool scrAddTemplate(void);

// Sets the transporter entry and exit points for the map
bool scrSetTransporterExit(void);

// Fly transporters in at start of map
bool scrFlyTransporterIn(void);

// Add droid to transporter
bool scrAddDroidToTransporter(void);

bool scrDestroyUnitsInArea(void);

// Removes a droid from thr world without all the graphical hoo ha.
bool scrRemoveDroid(void);

// Sets an object to be a certain percent damaged
bool scrForceDamage(void);

bool scrGetGameStatus(void);

using GAMESTATUS = enum gamestatus
{
  STATUS_ReticuleIsOpen,
  STATUS_BattleMapViewEnabled,
  STATUS_DeliveryReposInProgress
};

//get the colour number used by a player
bool scrGetPlayerColour(void);

//set the colour number to use for a player
bool scrSetPlayerColour(void);

//set all droids in an area to belong to a different player
bool scrTakeOverDroidsInArea(void);

/*this takes over a single droid and passes a pointer back to the new one*/
bool scrTakeOverSingleDroid(void);

// set all droids in an area of a certain experience level or less to belong to
// a different player - returns the number of droids changed
bool scrTakeOverDroidsInAreaExp(void);

/*this takes over a single structure and passes a pointer back to the new one*/
bool scrTakeOverSingleStructure(void);

//set all structures in an area to belong to a different player - returns the number of droids changed
//will not work on factories for the selectedPlayer
bool scrTakeOverStructsInArea(void);

//set Flag for defining what happens to the droids in a Transporter
bool scrSetDroidsToSafetyFlag(void);

//set Flag for defining whether the coded countDown is called
bool scrSetPlayCountDown(void);

//get the number of droids currently onthe map for a player
bool scrGetDroidCount(void);

// fire a weapon stat at an object
bool scrFireWeaponAtObj(void);

// fire a weapon stat at a location
bool scrFireWeaponAtLoc(void);

bool scrClearConsole(void);

// set the number of kills for a droid
bool scrSetDroidKills(void);

// reset the visibility for a player
bool scrResetPlayerVisibility(void);

// set the vtol return pos for a player
bool scrSetVTOLReturnPos(void);

// skirmish function **NOT PSX**
bool scrIsVtol(void);

// init templates for tutorial.
bool scrTutorialTemplates(void);

//called via the script in a Limbo Expand level to set the level to plain ol' expand
bool scrResetLimboMission(void);

// skirmish lassat fire.
bool scrSkFireLassat(void);

#endif
