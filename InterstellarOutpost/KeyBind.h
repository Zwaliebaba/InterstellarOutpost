#ifndef _keybind_h
#define _keybind_h
#include "Console.h"

// --------------- All those keyboard mappable functions */
void kf_HalveHeights(void);
void kf_DebugDroidInfo(void);
void kf_BuildInfo(void);
void kf_UpdateWindow(void);
void kf_FrameRate(void);
void kf_ShowNumObjects(void);
void kf_ToggleRadar(void);
void kf_ToggleOutline(void);
void kf_TogglePower(void);
void kf_RecalcLighting(void);
void kf_RaiseGamma(void);
void kf_LowerGamma(void);
void kf_ScreenDump(void);
void kf_AllAvailable(void);
void kf_TriFlip(void);
void kf_ToggleWidgets(void);
void kf_ToggleBackgroundFog(void);
void kf_ToggleDistanceFog(void);
void kf_ToggleMistFog(void);
void kf_ToggleFogColour(void);
void kf_ToggleFog(void);
void kf_ToggleCamera(void);
void kf_SimCloseDown(void);
void kf_ToggleGouraud(void);
void kf_RaiseTile(void);
void kf_LowerTile(void);
void kf_SystemClose(void);
void kf_ZoomOut(void);
void kf_ZoomIn(void);
void kf_ShrinkScreen(void);
void kf_ExpandScreen(void);
void kf_RotateLeft(void);
void kf_RotateRight(void);
void kf_PitchBack(void);
void kf_PitchForward(void);
void kf_ResetPitch(void);
void kf_ToggleDimension(void);
void kf_ShowMappings(void);
void kf_SelectGrouping(void);
void kf_AssignGrouping(void);
void kf_SelectMoveGrouping(void);
void kf_ToggleDroidInfo(void);
void kf_addInGameOptions(void);
void kf_AddMissionOffWorld(void);
void kf_EndMissionOffWorld(void);
void kf_NewPlayerPower(void);
void kf_addMultiMenu(void);
void kf_multiAudioStart(void);
void kf_multiAudioStop(void);
void kf_JumpToMapMarker(void);
void kf_TogglePowerBar(void);
void kf_UpGeoOffset(void);
void kf_DownGeoOffset(void);
void kf_UpDroidScale(void);
void kf_DownDroidScale(void);
void kf_ToggleDebugMappings(void);
void kf_ToggleGodMode(void);
void kf_SeekNorth(void);
void kf_MaxScrollLimits(void);
void kf_LevelSea(void);
void kf_TestWater(void);
void kf_ToggleRadarAllign(void);

void kf_ToggleEnergyBars(void);
void kf_ToggleReloadBars(void);
void kf_FinishResearch(void);
void kf_ToggleOverlays(void);
void kf_ChooseOptions(void);
void kf_ChooseCommand(void);
void kf_ChooseManufacture(void);
void kf_ChooseResearch(void);
void kf_ChooseBuild(void);
void kf_ChooseDesign(void);
void kf_ChooseIntelligence(void);
void kf_ChooseCancel(void);
void kf_ToggleWeather(void);
void kf_KillSelected(void);
void kf_ShowGridInfo(void);
void kf_GiveTemplateSet(void);
void kf_SendTextMessage(void);
void kf_SelectPlayer(void);
void kf_ToggleDrivingMode(void);
void kf_ToggleConsole(void);
void kf_SelectAllOnScreenUnits(void);
void kf_SelectAllUnits(void);
void kf_SelectAllVTOLs(void);
void kf_SelectAllHovers(void);
void kf_SelectAllWheeled(void);
void kf_SelectAllTracked(void);
void kf_SelectAllHalfTracked(void);
void kf_SelectAllCombatUnits(void);
void kf_SelectAllSameType(void);

void kf_SetDroidRangeShort(void);
void kf_SetDroidRangeDefault(void);
void kf_SetDroidRangeLong(void);

void kf_SetDroidRetreatMedium(void);
void kf_SetDroidRetreatHeavy(void);
void kf_SetDroidRetreatNever(void);

void kf_SetDroidAttackAtWill(void);
void kf_SetDroidAttackReturn(void);
void kf_SetDroidAttackCease(void);

void kf_SetDroidMoveHold(void);
void kf_SetDroidMovePursue(void); //not there?
void kf_SetDroidMovePatrol(void); // not there?

void kf_SetDroidReturnToBase(void);
void kf_SetDroidGoForRepair(void);
void kf_SetDroidRecycle(void);
void kf_ScatterDroids(void);
void kf_CentreOnBase(void);
void kf_ToggleFog(void);
void kf_MoveToLastMessagePos(void);
void kf_SelectAllDamaged(void);
void kf_RightOrderMenu(void);

extern bool bAllowOtherKeyPresses;

void kf_TriggerRayCast(void);
void kf_ToggleFormationSpeedLimiting(void);
//extern void	kf_ToggleSensorDisplay( void );
void kf_SensorDisplayOn(void);
void kf_SensorDisplayOff(void);
void kf_JumpToResourceExtractor(void);
void kf_JumpToRepairUnits(void);
void kf_JumpToConstructorUnits(void);
void kf_JumpToCommandUnits(void);
void kf_JumpToSensorUnits(void);

void kf_JumpToUnassignedUnits(void);
void kf_ScriptTest(void);
void kf_TriggerShockWave(void);
void kf_ToggleVisibility(void);
void kf_RadarZoomIn(void);
void kf_RadarZoomOut(void);
void kf_SelectNextFactory(void);
void kf_SelectNextCyborgFactory(void);
void kf_SelectNextPowerStation(void);
void kf_SelectNextResearch(void);
void kf_ToggleConsoleDrop(void);
void kf_ToggleShakeStatus(void);
void kf_ToggleMouseInvert(void);
void kf_SetKillerLevel(void);
void kf_SetEasyLevel(void);
void kf_SetNormalLevel(void);
void kf_SetToughUnitsLevel(void);
void kf_UpThePower(void);
void kf_MaxPower(void);
void kf_KillEnemy(void);
void kf_ToggleMissionTimer(void);

void kf_SetHardLevel(void);
void kf_NoFaults(void);
void kf_SelectCommander(void);
void kf_ToggleReopenBuildMenu(void);

// dirty but necessary
extern char sTextToSend[MAX_CONSOLE_STRING_LENGTH];
void kf_FaceNorth(void);
void kf_FaceSouth(void);
void kf_FaceEast(void);
void kf_FaceWest(void);
void kf_ToggleRadarJump(void);

void kf_SpeedUp(void);
void kf_SlowDown(void);
void kf_NormalSpeed(void);

#define SPIN_SCALING	(360*DEG_1)
#define	SECS_PER_SPIN	2
#define MAP_SPIN_RATE	(SPIN_SCALING/SECS_PER_SPIN)


extern int fogCol;

#endif
