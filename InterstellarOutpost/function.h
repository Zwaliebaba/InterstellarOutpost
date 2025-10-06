/*
 * Function.h
 *
 * Definitions for the Structure Functions.
 *
 */
#ifndef _function_h
#define _function_h

#include "ObjectDef.h"

//holder for all functions
extern FUNCTION** asFunctions;
extern UDWORD numFunctions;

//lists the current Upgrade level that can be applied to a structure through research
//extern FUNCTION_UPGRADE		*apProductionUpgrades[MAX_PLAYERS];
//extern UDWORD		numProductionUpgrades;
//extern FUNCTION_UPGRADE		*apResearchUpgrades[MAX_PLAYERS];
//extern UDWORD		numResearchUpgrades;
//extern FUNCTION_UPGRADE		*apArmourUpgrades[MAX_PLAYERS];
//extern UDWORD		numArmourUpgrades;
//extern FUNCTION_UPGRADE		*apBodyUpgrades[MAX_PLAYERS];
//extern UDWORD		numBodyUpgrades;
//extern FUNCTION_UPGRADE		*apRepairUpgrades[MAX_PLAYERS];
//extern UDWORD		numRepairUpgrades;
//extern FUNCTION_UPGRADE		*apResistanceUpgrades[MAX_PLAYERS];
//extern UDWORD		numResistanceUpgrades;
//extern FUNCTION_UPGRADE		*apWeaponUpgrades[MAX_PLAYERS];
//extern UDWORD		numWeaponUpgrades;

extern BOOL loadFunctionStats(const char* pFunctionData, UDWORD bufferSize);

//load the specific stats for each function
extern BOOL loadRepairDroidFunction(const char* pData);//, UDWORD functionType);
extern BOOL loadPowerGenFunction(const char* pData);//, UDWORD functionType);
extern BOOL loadResourceFunction(const char* pData);
extern BOOL loadProduction(const char* pData);//, UDWORD functionType);
extern BOOL loadProductionUpgradeFunction(const char* pData);//, UDWORD functionType);
extern BOOL loadResearchFunction(const char* pData);
extern BOOL loadResearchUpgradeFunction(const char* pData);//, UDWORD functionType);
extern BOOL loadHQFunction(const char* pData);
extern BOOL loadWeaponUpgradeFunction(const char* pData);
extern BOOL loadWallFunction(const char* pData);
extern BOOL loadStructureUpgradeFunction(const char* pData);
extern BOOL loadWallDefenceUpgradeFunction(const char* pData);
extern BOOL loadRepairUpgradeFunction(const char* pData);
extern BOOL loadPowerUpgradeFunction(const char* pData);
extern BOOL loadDroidRepairUpgradeFunction(const char* pData);
extern BOOL loadDroidECMUpgradeFunction(const char* pData);
extern BOOL loadDroidBodyUpgradeFunction(const char* pData);
extern BOOL loadDroidSensorUpgradeFunction(const char* pData);
extern BOOL loadDroidConstUpgradeFunction(const char* pData);
extern BOOL loadReArmFunction(const char* pData);
extern BOOL loadReArmUpgradeFunction(const char* pData);

//extern BOOL loadFunction(int8_t *pData, UDWORD functionType);
//extern BOOL loadDefensiveStructFunction(int8_t *pData);//, UDWORD functionType);
//extern BOOL loadArmourUpgradeFunction(int8_t *pData);//, UDWORD functionType);
//extern BOOL loadPowerRegFunction(int8_t *pData);//, UDWORD functionType);
//extern BOOL loadPowerRelayFunction(int8_t *pData);//, UDWORD functionType);
//extern BOOL loadRadarMapFunction(int8_t *pData);//, UDWORD functionType);
//extern BOOL loadRepairUpgradeFunction(int8_t *pData);//, UDWORD functionType);
//extern BOOL loadResistanceUpgradeFunction(int8_t *pData);//, UDWORD functionType);
//extern BOOL loadBodyUpgradeFunction(int8_t *pData);//, UDWORD functionType);

extern void productionUpgrade(FUNCTION* pFunction, uint8_t player);
extern void researchUpgrade(FUNCTION* pFunction, uint8_t player);
extern void powerUpgrade(FUNCTION* pFunction, uint8_t player);
extern void reArmUpgrade(FUNCTION* pFunction, uint8_t player);
extern void repairFacUpgrade(FUNCTION* pFunction, uint8_t player);
extern void weaponUpgrade(FUNCTION* pFunction, uint8_t player);
extern void structureUpgrade(FUNCTION* pFunction, uint8_t player);
extern void wallDefenceUpgrade(FUNCTION* pFunction, uint8_t player);
extern void structureBodyUpgrade(FUNCTION* pFunction, STRUCTURE* psBuilding);
extern void structureArmourUpgrade(FUNCTION* pFunction, STRUCTURE* psBuilding);
extern void structureResistanceUpgrade(FUNCTION* pFunction, STRUCTURE* psBuilding);
extern void structureProductionUpgrade(STRUCTURE* psBuilding);
extern void structureResearchUpgrade(STRUCTURE* psBuilding);
extern void structurePowerUpgrade(STRUCTURE* psBuilding);
extern void structureRepairUpgrade(STRUCTURE* psBuilding);
extern void structureSensorUpgrade(STRUCTURE* psBuilding);
extern void structureReArmUpgrade(STRUCTURE* psBuilding);
extern void structureECMUpgrade(STRUCTURE* psBuilding);
extern void sensorUpgrade(FUNCTION* pFunction, uint8_t player);
extern void repairUpgrade(FUNCTION* pFunction, uint8_t player);
extern void ecmUpgrade(FUNCTION* pFunction, uint8_t player);
extern void constructorUpgrade(FUNCTION* pFunction, uint8_t player);
extern void bodyUpgrade(FUNCTION* pFunction, uint8_t player);
extern void droidSensorUpgrade(DROID* psDroid);
extern void droidECMUpgrade(DROID* psDroid);
extern void droidBodyUpgrade(FUNCTION* pFunction, DROID* psDroid);
extern void upgradeTransporterDroids(DROID* psTransporter, void (*pUpgradeFunction)(DROID* psDroid));

//extern void armourUpgrade(FUNCTION *pFunction, STRUCTURE *psBuilding);
//extern void repairUpgrade(FUNCTION *pFunction, STRUCTURE *psBuilding);
//extern void bodyUpgrade(FUNCTION *pFunction, STRUCTURE *psBuilding);
//extern void resistanceUpgrade(FUNCTION *pFunction, STRUCTURE *psBuilding);

extern BOOL FunctionShutDown();

#endif //_function_h
