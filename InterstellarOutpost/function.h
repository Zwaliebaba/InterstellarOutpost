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
extern uint32_t numFunctions;

//lists the current Upgrade level that can be applied to a structure through research

bool loadFunctionStats(const char* pFunctionData, uint32_t bufferSize);

//load the specific stats for each function
bool loadRepairDroidFunction(const char* pData);//, UDWORD functionType);
bool loadPowerGenFunction(const char* pData);//, UDWORD functionType);
bool loadResourceFunction(const char* pData);
bool loadProduction(const char* pData);//, UDWORD functionType);
bool loadProductionUpgradeFunction(const char* pData);//, UDWORD functionType);
bool loadResearchFunction(const char* pData);
bool loadResearchUpgradeFunction(const char* pData);//, UDWORD functionType);
bool loadHQFunction(const char* pData);
bool loadWeaponUpgradeFunction(const char* pData);
bool loadWallFunction(const char* pData);
bool loadStructureUpgradeFunction(const char* pData);
bool loadWallDefenceUpgradeFunction(const char* pData);
bool loadRepairUpgradeFunction(const char* pData);
bool loadPowerUpgradeFunction(const char* pData);
bool loadDroidRepairUpgradeFunction(const char* pData);
bool loadDroidECMUpgradeFunction(const char* pData);
bool loadDroidBodyUpgradeFunction(const char* pData);
bool loadDroidSensorUpgradeFunction(const char* pData);
bool loadDroidConstUpgradeFunction(const char* pData);
bool loadReArmFunction(const char* pData);
bool loadReArmUpgradeFunction(const char* pData);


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


bool FunctionShutDown();

#endif //_function_h
