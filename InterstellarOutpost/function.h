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

BOOL loadFunctionStats(const char* pFunctionData, UDWORD bufferSize);

//load the specific stats for each function
BOOL loadRepairDroidFunction(const char* pData);//, UDWORD functionType);
BOOL loadPowerGenFunction(const char* pData);//, UDWORD functionType);
BOOL loadResourceFunction(const char* pData);
BOOL loadProduction(const char* pData);//, UDWORD functionType);
BOOL loadProductionUpgradeFunction(const char* pData);//, UDWORD functionType);
BOOL loadResearchFunction(const char* pData);
BOOL loadResearchUpgradeFunction(const char* pData);//, UDWORD functionType);
BOOL loadHQFunction(const char* pData);
BOOL loadWeaponUpgradeFunction(const char* pData);
BOOL loadWallFunction(const char* pData);
BOOL loadStructureUpgradeFunction(const char* pData);
BOOL loadWallDefenceUpgradeFunction(const char* pData);
BOOL loadRepairUpgradeFunction(const char* pData);
BOOL loadPowerUpgradeFunction(const char* pData);
BOOL loadDroidRepairUpgradeFunction(const char* pData);
BOOL loadDroidECMUpgradeFunction(const char* pData);
BOOL loadDroidBodyUpgradeFunction(const char* pData);
BOOL loadDroidSensorUpgradeFunction(const char* pData);
BOOL loadDroidConstUpgradeFunction(const char* pData);
BOOL loadReArmFunction(const char* pData);
BOOL loadReArmUpgradeFunction(const char* pData);

//extern BOOL loadFunction(int8_t *pData, UDWORD functionType);
//extern BOOL loadDefensiveStructFunction(int8_t *pData);//, UDWORD functionType);
//extern BOOL loadArmourUpgradeFunction(int8_t *pData);//, UDWORD functionType);
//extern BOOL loadPowerRegFunction(int8_t *pData);//, UDWORD functionType);
//extern BOOL loadPowerRelayFunction(int8_t *pData);//, UDWORD functionType);
//extern BOOL loadRadarMapFunction(int8_t *pData);//, UDWORD functionType);
//extern BOOL loadRepairUpgradeFunction(int8_t *pData);//, UDWORD functionType);
//extern BOOL loadResistanceUpgradeFunction(int8_t *pData);//, UDWORD functionType);
//extern BOOL loadBodyUpgradeFunction(int8_t *pData);//, UDWORD functionType);

void productionUpgrade(FUNCTION* pFunction, uint8_t player);
void researchUpgrade(FUNCTION* pFunction, uint8_t player);
void powerUpgrade(FUNCTION* pFunction, uint8_t player);
void reArmUpgrade(FUNCTION* pFunction, uint8_t player);
void repairFacUpgrade(FUNCTION* pFunction, uint8_t player);
void weaponUpgrade(FUNCTION* pFunction, uint8_t player);
void structureUpgrade(FUNCTION* pFunction, uint8_t player);
void wallDefenceUpgrade(FUNCTION* pFunction, uint8_t player);
void structureBodyUpgrade(FUNCTION* pFunction, STRUCTURE* psBuilding);
void structureArmourUpgrade(FUNCTION* pFunction, STRUCTURE* psBuilding);
void structureResistanceUpgrade(FUNCTION* pFunction, STRUCTURE* psBuilding);
void structureProductionUpgrade(STRUCTURE* psBuilding);
void structureResearchUpgrade(STRUCTURE* psBuilding);
void structurePowerUpgrade(STRUCTURE* psBuilding);
void structureRepairUpgrade(STRUCTURE* psBuilding);
void structureSensorUpgrade(STRUCTURE* psBuilding);
void structureReArmUpgrade(STRUCTURE* psBuilding);
void structureECMUpgrade(STRUCTURE* psBuilding);
void sensorUpgrade(FUNCTION* pFunction, uint8_t player);
void repairUpgrade(FUNCTION* pFunction, uint8_t player);
void ecmUpgrade(FUNCTION* pFunction, uint8_t player);
void constructorUpgrade(FUNCTION* pFunction, uint8_t player);
void bodyUpgrade(FUNCTION* pFunction, uint8_t player);
void droidSensorUpgrade(DROID* psDroid);
void droidECMUpgrade(DROID* psDroid);
void droidBodyUpgrade(FUNCTION* pFunction, DROID* psDroid);
void upgradeTransporterDroids(DROID* psTransporter, void (*pUpgradeFunction)(DROID* psDroid));

//extern void armourUpgrade(FUNCTION *pFunction, STRUCTURE *psBuilding);
//extern void repairUpgrade(FUNCTION *pFunction, STRUCTURE *psBuilding);
//extern void bodyUpgrade(FUNCTION *pFunction, STRUCTURE *psBuilding);
//extern void resistanceUpgrade(FUNCTION *pFunction, STRUCTURE *psBuilding);

BOOL FunctionShutDown();

#endif //_function_h
