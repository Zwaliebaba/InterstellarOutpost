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
BOOL objectInRange(const std::vector<BASE_OBJECT*>& objList, SDWORD x, SDWORD y, SDWORD range);

// Check for any player object being within a certain range of a position
BOOL scrObjectInRange(void);

// Check for a droid being within a certain range of a position
BOOL scrDroidInRange(void);

// Check for a struct being within a certain range of a position
BOOL scrStructInRange(void);

// return power of a player.
BOOL scrPlayerPower(void);

// Check for any player object being within a certain area
BOOL scrObjectInArea(void);

// Check for a droid being within a certain area
BOOL scrDroidInArea(void);

// Check for a struct being within a certain Area of a position
BOOL scrStructInArea(void);

// as above, but only visible structures.
BOOL scrSeenStructInArea(void);

// Check for a players structures but no walls being within a certain area
BOOL scrStructButNoWallsInArea(void);

// Count the number of player objects within a certain area
BOOL scrNumObjectsInArea(void);

// Count the number of player droids within a certain area
BOOL scrNumDroidsInArea(void);

// Count the number of player structures within a certain area
BOOL scrNumStructsInArea(void);

// Count the number of player structures but not walls within a certain area
BOOL scrNumStructsButNotWallsInArea(void);

// Count the number of structures in an area of a certain type
BOOL scrNumStructsByTypeInArea(void);

// Check for a droid having seen a certain object
BOOL scrDroidHasSeen(void);

// Enable a component to be researched
BOOL scrEnableComponent(void);

// Make a component available
BOOL scrMakeComponentAvailable(void);

//Enable a structure type to be built
BOOL scrEnableStructure(void);

// true if structure is available.
BOOL scrIsStructureAvailable(void);

// Build a droid
BOOL scrAddDroid(void);

// Build a droid
BOOL scrAddDroidToMissionList(void);

//builds a droid in the specified factory//
BOOL scrBuildDroid(void);

//check for a building to have been destroyed
BOOL scrBuildingDestroyed(void);

// Add a reticule button to the interface
BOOL scrAddReticuleButton(void);

//Remove a reticule button from the interface
BOOL scrRemoveReticuleButton(void);

// add a message to the Intelligence Display
BOOL scrAddMessage(void);

// add a tutorial message to the Intelligence Display
//extern BOOL scrAddTutorialMessage(void);

//make the droid with the matching id the currently selected droid
BOOL scrSelectDroidByID(void);

// for a specified player, set the assembly point droids go to when built
BOOL scrSetAssemblyPoint(void);

// test for structure is idle or not
BOOL scrStructureIdle(void);

// sends a players droids to a location to attack
BOOL scrAttackLocation(void);

// enumerate features;
BOOL scrInitGetFeature(void);
BOOL scrGetFeature(void);

//Add a feature
BOOL scrAddFeature(void);

//Destroy a feature
BOOL scrDestroyFeature(void);

//Add a structure
BOOL scrAddStructure(void);

//Destroy a structure
BOOL scrDestroyStructure(void);

// enumerate structures
BOOL scrInitEnumStruct(void);
BOOL scrEnumStruct(void);

/*looks to see if a structure (specified by type) exists */
BOOL scrStructureBeingBuilt(void);

/* almost the same as above, but only for a specific struct*/
// pc multiplayer only for now.
BOOL scrStructureComplete(void);

/*looks to see if a structure (specified by type) exists and built*/
BOOL scrStructureBuilt(void);

/*centre theview on an object - can be droid/structure or feature */
BOOL scrCentreView(void);

/*centre the view on a position */
BOOL scrCentreViewPos(void);

// Get a pointer to a structure based on a stat - returns NULL if cannot find one
BOOL scrGetStructure(void);

// Get a pointer to a template based on a component stat - returns NULL if cannot find one
BOOL scrGetTemplate(void);

// Get a pointer to a droid based on a component stat - returns NULL if cannot find one
BOOL scrGetDroid(void);

// Sets all the scroll params for the map
BOOL scrSetScrollParams(void);

// Sets the scroll minX separately for the map
BOOL scrSetScrollMinX(void);

// Sets the scroll minY separately for the map
BOOL scrSetScrollMinY(void);

// Sets the scroll maxX separately for the map
BOOL scrSetScrollMaxX(void);

// Sets the scroll maxY separately for the map
BOOL scrSetScrollMaxY(void);

// Sets which sensor will be used as the default for a player
BOOL scrSetDefaultSensor(void);

// Sets which ECM will be used as the default for a player
BOOL scrSetDefaultECM(void);

// Sets which RepairUnit will be used as the default for a player
BOOL scrSetDefaultRepair(void);

// Sets the structure limits for a player
BOOL scrSetStructureLimits(void);

// Sets all structure limits for a player to a specified value
BOOL scrSetAllStructureLimits(void);

//multiplayer limit handler
BOOL scrApplyLimitSet(void);

// plays a sound for the specified player - only plays the sound if the 
//specified player = selectedPlayer
BOOL scrPlaySound(void);

// plays a sound for the specified player - only plays the sound if the 
// specified player = selectedPlayer - saves position
BOOL scrPlaySoundPos(void);

/* add a text message tothe top of the screen for the selected player*/
BOOL scrAddConsoleText(void);

// same as above - but it doesn't clear what's there and isn't permanent
BOOL scrShowConsoleText(void);

/* Adds console text without clearing old */
BOOL scrTagConsoleText(void);

//demo functions for turning the power on
BOOL scrTurnPowerOff(void);

//demo functions for turning the power off
BOOL scrTurnPowerOn(void);

//flags when the tutorial is over so that console messages can be turned on again
BOOL scrTutorialEnd(void);

//checks to see if there are any droids for the specified player
BOOL scrAnyDroidsLeft(void);

//checks to see if there are any structures (except walls) for the specified player
BOOL scrAnyStructButWallsLeft(void);

BOOL scrAnyFactoriesLeft(void);

//function to call when the game is over, plays a message.
BOOL scrGameOverMessage(void);

//function to call when the game is over
BOOL scrGameOver(void);

// set the retreat point for a player
BOOL scrSetRetreatPoint(void);

// set the retreat force level
BOOL scrSetRetreatForce(void);

// set the retreat leadership
BOOL scrSetRetreatLeadership(void);

// set the retreat point for a group
BOOL scrSetGroupRetreatPoint(void);

BOOL scrSetGroupRetreatForce(void);

// set the retreat leadership
BOOL scrSetGroupRetreatLeadership(void);

// set the retreat health level
BOOL scrSetRetreatHealth(void);
BOOL scrSetGroupRetreatHealth(void);

//start a Mission
BOOL scrStartMission(void);

//end a mission NO LONGER CALLED FROM SCRIPT
//extern BOOL scrEndMission(void);

//set Snow (enable disable snow)
BOOL scrSetSnow(void);

//set Rain (enable disable Rain)
BOOL scrSetRain(void);

//set Background Fog (replace fade out with fog)
BOOL scrSetBackgroundFog(void);

//set Depth Fog (gradual fog from mid range to edge of world)
BOOL scrSetDepthFog(void);

//set Mission Fog colour, may be modified by weather effects
BOOL scrSetFogColour(void);

// remove a message from the Intelligence Display
BOOL scrRemoveMessage(void);

// Pop up a message box with a number value in it
BOOL scrNumMB(void);

// Do an approximation to a square root
BOOL scrApproxRoot(void);

BOOL scrRefTest(void);

// is <player> human or a computer? (multiplayer)
BOOL scrIsHumanPlayer(void);

// Set an alliance between two players
BOOL scrCreateAlliance(void);

BOOL scrOfferAlliance(void);

// Break an alliance between two players
BOOL scrBreakAlliance(void);

// push true if an alliance still exists.
BOOL scrAllianceExists(void);
BOOL scrAllianceExistsBetween(void);

// true if player is allied.
BOOL scrPlayerInAlliance(void);

// push true if group wins are allowed.
//extern BOOL scrAllianceState(void);

// push true if a single alliance is dominant.
BOOL scrDominatingAlliance(void);

// push true if human player is responsible for 'player'
BOOL scrMyResponsibility(void);

/*checks to see if a structure of the type specified exists within the 
specified range of an XY location */
BOOL scrStructureBuiltInRange(void);

// generate a random number
BOOL scrRandom(void);

// randomise the random number seed
BOOL scrRandomiseSeed(void);

//explicitly enables a research topic
BOOL scrEnableResearch(void);

//acts as if the research topic was completed - used to jump into the tree
BOOL scrCompleteResearch(void);

// start a reticule button flashing
BOOL scrFlashOn(void);

// stop a reticule button flashing
BOOL scrFlashOff(void);

//set the initial power level settings for a player
BOOL scrSetPowerLevel(void);

//add some power for a player
BOOL scrAddPower(void);

//set the landing Zone position for the map
BOOL scrSetLandingZone(void);

/*set the landing Zone position for the Limbo droids*/
BOOL scrSetLimboLanding(void);

//initialises all the no go areas
BOOL scrInitAllNoGoAreas(void);

//set a no go area for the map - landing zones for the enemy, or player 0
BOOL scrSetNoGoArea(void);

// set the zoom level for the radar
BOOL scrSetRadarZoom(void);

//set the time delay for reinforcements for an offworld mission
BOOL scrSetReinforcementTime(void);

//set how long an offworld mission can last -1 = no limit
int scrSetMissionTime(void);

// this returns how long is left for the current mission time is 1/100th sec - same units as passed in
BOOL scrMissionTimeRemaining(void);

// clear all the console messages
BOOL scrFlushConsoleMessages(void);

// find and manipulate a position to build a structure.
BOOL scrPickStructLocation(void);

// establish the distance between two points in world coordinates - approximate bounded to 11% out
BOOL scrDistanceTwoPts(void);

// decides if a base object can see another - you can select whether walls matter to line of sight
BOOL scrLOSTwoBaseObjects(void);

// destroys all structures of a certain type within a certain area and gives a gfx effect if you want it
BOOL scrDestroyStructuresInArea(void);

// Estimates a threat from droids within a certain area
BOOL scrThreatInArea(void);

// gets the nearest gateway to a list of points
BOOL scrGetNearestGateway(void);

// Lets the user specify which tile goes under water.
BOOL scrSetWaterTile(void);

// lets the user specify which tile	is used for rubble on skyscraper destruction
BOOL scrSetRubbleTile(void);

// Tells the game what campaign it's in
BOOL scrSetCampaignNumber(void);

// tests whether a structure has a module. If structure is null, then any structure
BOOL scrTestStructureModule(void);

// give a player a template from another player
BOOL scrAddTemplate(void);

// Sets the transporter entry and exit points for the map
BOOL scrSetTransporterExit(void);

// Fly transporters in at start of map
BOOL scrFlyTransporterIn(void);

// Add droid to transporter
BOOL scrAddDroidToTransporter(void);

BOOL scrDestroyUnitsInArea(void);

// Removes a droid from thr world without all the graphical hoo ha.
BOOL scrRemoveDroid(void);

// Sets an object to be a certain percent damaged
BOOL scrForceDamage(void);

BOOL scrGetGameStatus(void);

using GAMESTATUS = enum gamestatus
{
  STATUS_ReticuleIsOpen,
  STATUS_BattleMapViewEnabled,
  STATUS_DeliveryReposInProgress
};

//get the colour number used by a player
BOOL scrGetPlayerColour(void);

//set the colour number to use for a player
BOOL scrSetPlayerColour(void);

//set all droids in an area to belong to a different player
BOOL scrTakeOverDroidsInArea(void);

/*this takes over a single droid and passes a pointer back to the new one*/
BOOL scrTakeOverSingleDroid(void);

// set all droids in an area of a certain experience level or less to belong to
// a different player - returns the number of droids changed
BOOL scrTakeOverDroidsInAreaExp(void);

/*this takes over a single structure and passes a pointer back to the new one*/
BOOL scrTakeOverSingleStructure(void);

//set all structures in an area to belong to a different player - returns the number of droids changed
//will not work on factories for the selectedPlayer
BOOL scrTakeOverStructsInArea(void);

//set Flag for defining what happens to the droids in a Transporter
BOOL scrSetDroidsToSafetyFlag(void);

//set Flag for defining whether the coded countDown is called
BOOL scrSetPlayCountDown(void);

//get the number of droids currently onthe map for a player
BOOL scrGetDroidCount(void);

// fire a weapon stat at an object
BOOL scrFireWeaponAtObj(void);

// fire a weapon stat at a location
BOOL scrFireWeaponAtLoc(void);

BOOL scrClearConsole(void);

// set the number of kills for a droid
BOOL scrSetDroidKills(void);

// reset the visibility for a player
BOOL scrResetPlayerVisibility(void);

// set the vtol return pos for a player
BOOL scrSetVTOLReturnPos(void);

// skirmish function **NOT PSX**
BOOL scrIsVtol(void);

// init templates for tutorial.
BOOL scrTutorialTemplates(void);

//called via the script in a Limbo Expand level to set the level to plain ol' expand
BOOL scrResetLimboMission(void);

// skirmish lassat fire.
BOOL scrSkFireLassat(void);

#endif
