#include "pch.h"
#include "Stats.h"
#include "droid.h"
#include "function.h"
#include "group.h"
#include "multiplay.h"
#include "research.h"
#include "structure.h"
#include "text.h"

//holder for all functions
FUNCTION** asFunctions;
uint32_t numFunctions;

/*Returns the Function type based on the string - used for reading in data */
static uint32_t functionType(char* pType);
static bool storeName(FUNCTION* pFunction, char* pNameToStore);
static bool loadUpgradeFunction(const char* pData, uint8_t type);

//array of functions pointers for each load function
bool (*pLoadFunction[NUMFUNCTIONS])(const char* pData) = //, UDWORD functionType) = 
{
  loadProduction, loadProductionUpgradeFunction, loadResearchFunction, loadResearchUpgradeFunction, loadPowerGenFunction, loadResourceFunction,
  loadRepairDroidFunction, loadWeaponUpgradeFunction, loadWallFunction, loadStructureUpgradeFunction, loadWallDefenceUpgradeFunction,
  loadPowerUpgradeFunction, loadRepairUpgradeFunction, loadDroidRepairUpgradeFunction, loadDroidECMUpgradeFunction, loadDroidBodyUpgradeFunction,
  loadDroidSensorUpgradeFunction, loadDroidConstUpgradeFunction, loadReArmFunction, loadReArmUpgradeFunction,
};

//BOOL loadFunctionStats(void)
bool loadFunctionStats(const char* pFunctionData, uint32_t bufferSize)
{
  //, player;
  char FunctionType[MAX_NAME_SIZE];

  uint32_t totalFunctions = numCR((uint8_t*)pFunctionData, bufferSize);

  //allocate storage for the Function pointer array
  asFunctions = static_cast<FUNCTION**>(malloc(totalFunctions*sizeof(FUNCTION*)));
  if (!asFunctions)
  {
    Fatal("Out of memory");
  }
  FUNCTION** pStartList = asFunctions;
  //initialise the storage
  memset(asFunctions, 0, totalFunctions * sizeof(FUNCTION*));
  numFunctions = 0;

  for (uint32_t i = 0; i < totalFunctions; i++)
  {
    //read the data into the storage - the data is delimeted using comma's
    FunctionType[0] = '\0';
    sscanf(pFunctionData, "%[^',']", &FunctionType);
    uint32_t type = functionType(FunctionType);
    pFunctionData += (strlen(FunctionType) + 1);

    if (!(pLoadFunction[type](pFunctionData)))
      return false;
    //increment the pointer to the start of the next record
    pFunctionData = strchr(pFunctionData, '\n') + 1;
  }
  //set the function list pointer to the start				
  asFunctions = pStartList;

  return true;
}

// Allocate storage for the name
bool storeName(FUNCTION* pFunction, char* pNameToStore)
{
  pFunction->pName = static_cast<char*>(malloc(strlen(pNameToStore)+1));
  if (pFunction->pName == nullptr)
  {
    Fatal("Function Name - Out of memory");
    return false;
  }
  strcpy(pFunction->pName, pNameToStore);
  return true;
}

bool loadProduction(const char* pData)
{
  char functionName[MAX_NAME_SIZE], bodySize[MAX_NAME_SIZE];
  uint32_t productionOutput;
  //allocate storage
  PRODUCTION_FUNCTION* psFunction = static_cast<PRODUCTION_FUNCTION*>(malloc(sizeof(PRODUCTION_FUNCTION)));
  if (psFunction == nullptr)
  {
    Fatal("Production Function - Out of memory");
    return false;
  }
  memset(psFunction, 0, sizeof(PRODUCTION_FUNCTION));

  //store the pointer in the Function Array
  *asFunctions = (FUNCTION*)psFunction;
  psFunction->ref = REF_FUNCTION_START + numFunctions;
  numFunctions++;
  asFunctions++;

  //set the type of function
  psFunction->type = PRODUCTION_TYPE;

  //read the data in
  functionName[0] = '\0';
  //propulsionType[0] = '\0';
  bodySize[0] = '\0';
  sscanf(pData, "%[^','],%[^','],%d", &functionName, &bodySize, &productionOutput);

  //allocate storage for the name
  storeName((FUNCTION*)psFunction, functionName);

  if (!getBodySize(bodySize, (uint8_t*)&psFunction->capacity))
  {
    Fatal("loadProduction: unknown body size for %s",psFunction->pName);
  }

  //check prod output < UWORD_MAX
  if (productionOutput < UINT16_MAX)
    psFunction->productionOutput = static_cast<uint16_t>(productionOutput);
  else
  {
    Fatal("loadProduction: production Output too big for %s",psFunction->pName);
  }

  return true;
}

bool loadProductionUpgradeFunction(const char* pData)
{
  char functionName[MAX_NAME_SIZE];
  uint32_t factory, cyborg, vtol;
  uint32_t outputModifier;

  //allocate storage
  PRODUCTION_UPGRADE_FUNCTION* psFunction = static_cast<PRODUCTION_UPGRADE_FUNCTION*>(malloc(sizeof (PRODUCTION_UPGRADE_FUNCTION)));
  if (psFunction == nullptr)
  {
    Fatal("Production Upgrade Function - Out of memory");
    return false;
  }
  memset(psFunction, 0, sizeof(PRODUCTION_UPGRADE_FUNCTION));

  //store the pointer in the Function Array
  *asFunctions = (FUNCTION*)psFunction;
  psFunction->ref = REF_FUNCTION_START + numFunctions;
  numFunctions++;
  asFunctions++;

  //set the type of function
  psFunction->type = PRODUCTION_UPGRADE_TYPE;

  //read the data in
  functionName[0] = '\0';
  sscanf(pData, "%[^','],%d,%d,%d,%d", &functionName, &factory, &cyborg, &vtol, &outputModifier);

  psFunction->outputModifier = static_cast<uint8_t>(outputModifier);
  //allocate storage for the name
  storeName((FUNCTION*)psFunction, functionName);

  //set the factory flags
  if (factory)
    psFunction->factory = true;
  else
    psFunction->factory = false;
  if (cyborg)
    psFunction->cyborgFactory = true;
  else
    psFunction->cyborgFactory = false;
  if (vtol)
    psFunction->vtolFactory = true;
  else
    psFunction->vtolFactory = false;

  //increment the number of upgrades
  //numProductionUpgrades++;
  return true;
}

bool loadResearchFunction(const char* pData)
{
  char functionName[MAX_NAME_SIZE];

  //allocate storage
  RESEARCH_FUNCTION* psFunction = static_cast<RESEARCH_FUNCTION*>(malloc(sizeof(RESEARCH_FUNCTION)));
  if (psFunction == nullptr)
  {
    Fatal("Research Function - Out of memory");
    return false;
  }
  memset(psFunction, 0, sizeof(RESEARCH_FUNCTION));

  //store the pointer in the Function Array
  *asFunctions = (FUNCTION*)psFunction;
  psFunction->ref = REF_FUNCTION_START + numFunctions;
  numFunctions++;
  asFunctions++;

  //set the type of function
  psFunction->type = RESEARCH_TYPE;

  //read the data in
  functionName[0] = '\0';
  sscanf(pData, "%[^','],%d", &functionName, &psFunction->researchPoints);

  //allocate storage for the name
  storeName((FUNCTION*)psFunction, functionName);

  return true;
}

bool loadReArmFunction(const char* pData)
{
  char functionName[MAX_NAME_SIZE];

  //allocate storage
  REARM_FUNCTION* psFunction = static_cast<REARM_FUNCTION*>(malloc(sizeof(REARM_FUNCTION)));
  if (psFunction == nullptr)
  {
    Fatal("ReArm Function - Out of memory");
    return false;
  }
  memset(psFunction, 0, sizeof(REARM_FUNCTION));

  //store the pointer in the Function Array
  *asFunctions = (FUNCTION*)psFunction;
  psFunction->ref = REF_FUNCTION_START + numFunctions;
  numFunctions++;
  asFunctions++;

  //set the type of function
  psFunction->type = REARM_TYPE;

  //read the data in
  functionName[0] = '\0';
  sscanf(pData, "%[^','],%d", &functionName, &psFunction->reArmPoints);

  //allocate storage for the name
  storeName((FUNCTION*)psFunction, functionName);

  return true;
}

//BOOL loadResearchUpgradeFunction(int8_t *pData, UDWORD functionType)
bool loadResearchUpgradeFunction(const char* pData)
{
  if (!loadUpgradeFunction(pData, RESEARCH_UPGRADE_TYPE))
    return false;

  return true;
}

bool loadPowerUpgradeFunction(const char* pData)
{
  if (!loadUpgradeFunction(pData, POWER_UPGRADE_TYPE))
    return false;

  return true;
}

bool loadRepairUpgradeFunction(const char* pData)
{
  if (!loadUpgradeFunction(pData, REPAIR_UPGRADE_TYPE))
    return false;

  return true;
}

bool loadDroidRepairUpgradeFunction(const char* pData)
{
  if (!loadUpgradeFunction(pData, DROIDREPAIR_UPGRADE_TYPE))
    return false;

  return true;
}

bool loadDroidECMUpgradeFunction(const char* pData)
{
  if (!loadUpgradeFunction(pData, DROIDECM_UPGRADE_TYPE))
    return false;

  return true;
}

bool loadDroidConstUpgradeFunction(const char* pData)
{
  if (!loadUpgradeFunction(pData, DROIDCONST_UPGRADE_TYPE))
    return false;

  return true;
}

bool loadReArmUpgradeFunction(const char* pData)
{
  if (!loadUpgradeFunction(pData, REARM_UPGRADE_TYPE))
    return false;

  return true;
}

//generic load function for upgrade type
bool loadUpgradeFunction(const char* pData, uint8_t type)
{
  char functionName[MAX_NAME_SIZE];
  uint32_t modifier;

  //allocate storage
  UPGRADE_FUNCTION* psFunction = static_cast<UPGRADE_FUNCTION*>(malloc(sizeof(UPGRADE_FUNCTION)));
  if (psFunction == nullptr)
  {
    Fatal("Upgrade Function - Out of memory");
    return false;
  }
  memset(psFunction, 0, sizeof(UPGRADE_FUNCTION));

  //store the pointer in the Function Array
  *asFunctions = (FUNCTION*)psFunction;
  psFunction->ref = REF_FUNCTION_START + numFunctions;
  numFunctions++;
  asFunctions++;

  //set the type of function
  psFunction->type = type;

  //read the data in
  functionName[0] = '\0';
  sscanf(pData, "%[^','],%d", &functionName, &modifier);

  //allocate storage for the name
  storeName((FUNCTION*)psFunction, functionName);

  if (modifier > UINT16_MAX)
  {
    Fatal("loadUpgradeFunction: modifier too great for %s", functionName);
    return false;
  }

  //store the % upgrade
  psFunction->upgradePoints = static_cast<uint16_t>(modifier);

  return true;
}

bool loadDroidBodyUpgradeFunction(const char* pData)
{
  char functionName[MAX_NAME_SIZE];
  uint32_t modifier, armourKinetic, armourHeat, body, droid, cyborg;

  //allocate storage
  DROIDBODY_UPGRADE_FUNCTION* psFunction = static_cast<DROIDBODY_UPGRADE_FUNCTION*>(malloc(sizeof(DROIDBODY_UPGRADE_FUNCTION)));
  if (psFunction == nullptr)
  {
    Fatal("UnitBody Upgrade Function - Out of memory");
    return false;
  }
  memset(psFunction, 0, sizeof(DROIDBODY_UPGRADE_FUNCTION));

  //store the pointer in the Function Array
  *asFunctions = (FUNCTION*)psFunction;
  psFunction->ref = REF_FUNCTION_START + numFunctions;
  numFunctions++;
  asFunctions++;

  //set the type of function
  psFunction->type = DROIDBODY_UPGRADE_TYPE;

  //read the data in
  functionName[0] = '\0';
  sscanf(pData, "%[^','],%d,%d,%d,%d,%d,%d", &functionName, &modifier, &body, &armourKinetic, &armourHeat, &droid, &cyborg);

  //allocate storage for the name
  storeName((FUNCTION*)psFunction, functionName);

  if (modifier > UINT16_MAX || armourKinetic > UINT16_MAX || armourHeat > UINT16_MAX || body > UINT16_MAX)
  {
    Fatal("loadUnitBodyUpgradeFunction: one or more modifiers too great");
    return false;
  }

  //store the % upgrades
  psFunction->upgradePoints = static_cast<uint16_t>(modifier);
  psFunction->body = static_cast<uint16_t>(body);
  psFunction->armourValue[WC_KINETIC] = static_cast<uint16_t>(armourKinetic);
  psFunction->armourValue[WC_HEAT] = static_cast<uint16_t>(armourHeat);
  if (droid)
    psFunction->droid = true;
  else
    psFunction->droid = false;
  if (cyborg)
    psFunction->cyborg = true;
  else
    psFunction->cyborg = false;

  return true;
}

bool loadDroidSensorUpgradeFunction(const char* pData)
{
  char functionName[MAX_NAME_SIZE];
  uint32_t modifier, range;

  //allocate storage
  DROIDSENSOR_UPGRADE_FUNCTION* psFunction = static_cast<DROIDSENSOR_UPGRADE_FUNCTION*>(
    malloc(sizeof(DROIDSENSOR_UPGRADE_FUNCTION)));
  if (psFunction == nullptr)
  {
    Fatal("UnitSensor Upgrade Function - Out of memory");
    return false;
  }
  memset(psFunction, 0, sizeof(DROIDSENSOR_UPGRADE_FUNCTION));

  //store the pointer in the Function Array
  *asFunctions = (FUNCTION*)psFunction;
  psFunction->ref = REF_FUNCTION_START + numFunctions;
  numFunctions++;
  asFunctions++;

  //set the type of function
  psFunction->type = DROIDSENSOR_UPGRADE_TYPE;

  //read the data in
  functionName[0] = '\0';
  sscanf(pData, "%[^','],%d,%d", &functionName, &modifier, &range);

  //allocate storage for the name
  storeName((FUNCTION*)psFunction, functionName);

  if (modifier > UINT16_MAX || range > UINT16_MAX)
  {
    Fatal("loadUnitSensorUpgradeFunction: one or more modifiers too great");
    return false;
  }

  //store the % upgrades
  psFunction->upgradePoints = static_cast<uint16_t>(modifier);
  psFunction->range = static_cast<uint16_t>(range);

  return true;
}

bool loadWeaponUpgradeFunction(const char* pData)
{
  char functionName[MAX_NAME_SIZE], weaponSubClass[MAX_NAME_SIZE];
  uint32_t firePause, shortHit, longHit, damage, radiusDamage, incenDamage, radiusHit;

  //allocate storage
  WEAPON_UPGRADE_FUNCTION* psFunction = static_cast<WEAPON_UPGRADE_FUNCTION*>(malloc(sizeof (WEAPON_UPGRADE_FUNCTION)));
  if (psFunction == nullptr)
  {
    Fatal("Weapon Upgrade Function - Out of memory");
    return false;
  }
  memset(psFunction, 0, sizeof(WEAPON_UPGRADE_FUNCTION));

  //store the pointer in the Function Array
  *asFunctions = (FUNCTION*)psFunction;
  psFunction->ref = REF_FUNCTION_START + numFunctions;
  numFunctions++;
  asFunctions++;

  //set the type of function
  psFunction->type = WEAPON_UPGRADE_TYPE;

  //read the data in
  functionName[0] = '\0';
  weaponSubClass[0] = '\0';
  sscanf(pData, "%[^','],%[^','],%d,%d,%d,%d,%d,%d,%d", &functionName, &weaponSubClass, &firePause, &shortHit, &longHit, &damage, &radiusDamage,
         &incenDamage, &radiusHit);

  //allocate storage for the name
  storeName((FUNCTION*)psFunction, functionName);

  psFunction->subClass = static_cast<WEAPON_CLASS>(getWeaponSubClass(weaponSubClass));
  if (psFunction->subClass == INVALID_SUBCLASS)
    return false;

  //check none of the %increases are over uint8_t max
  if (firePause > UINT8_MAX || shortHit > UINT16_MAX || longHit > UINT16_MAX || damage > UINT16_MAX || radiusDamage > UINT16_MAX || incenDamage >
    UINT16_MAX || radiusHit > UINT16_MAX)
  {
    Fatal("A percentage increase for Weapon Upgrade function is too large");
    return false;
  }

  //copy the data across
  psFunction->firePause = static_cast<uint8_t>(firePause);
  psFunction->shortHit = static_cast<uint16_t>(shortHit);
  psFunction->longHit = static_cast<uint16_t>(longHit);
  psFunction->damage = static_cast<uint16_t>(damage);
  psFunction->radiusDamage = static_cast<uint16_t>(radiusDamage);
  psFunction->incenDamage = static_cast<uint16_t>(incenDamage);
  psFunction->radiusHit = static_cast<uint16_t>(radiusHit);

  //increment the number of upgrades
  //numWeaponUpgrades++;

  return true;
}

bool loadStructureUpgradeFunction(const char* pData)
{
  char functionName[MAX_NAME_SIZE];
  uint32_t armour, body, resistance;

  //allocate storage
  STRUCTURE_UPGRADE_FUNCTION* psFunction = static_cast<STRUCTURE_UPGRADE_FUNCTION*>(malloc(sizeof (STRUCTURE_UPGRADE_FUNCTION)));
  if (psFunction == nullptr)
  {
    Fatal("Structure Upgrade Function - Out of memory");
    return false;
  }
  memset(psFunction, 0, sizeof(STRUCTURE_UPGRADE_FUNCTION));

  //store the pointer in the Function Array
  *asFunctions = (FUNCTION*)psFunction;
  psFunction->ref = REF_FUNCTION_START + numFunctions;
  numFunctions++;
  asFunctions++;

  //set the type of function
  psFunction->type = STRUCTURE_UPGRADE_TYPE;

  //read the data in
  functionName[0] = '\0';
  sscanf(pData, "%[^','],%d,%d,%d", &functionName, &armour, &body, &resistance);

  //allocate storage for the name
  storeName((FUNCTION*)psFunction, functionName);

  //check none of the %increases are over UWORD max
  if (armour > UINT16_MAX || body > UINT16_MAX || resistance > UINT16_MAX)
  {
    Fatal("A percentage increase for Structure Upgrade function is too large");
    return false;
  }

  //copy the data across
  psFunction->armour = static_cast<uint16_t>(armour);
  psFunction->body = static_cast<uint16_t>(body);
  psFunction->resistance = static_cast<uint16_t>(resistance);

  return true;
}

bool loadWallDefenceUpgradeFunction(const char* pData)
{
  char functionName[MAX_NAME_SIZE];
  uint32_t armour, body;

  //allocate storage
  WALLDEFENCE_UPGRADE_FUNCTION* psFunction = static_cast<WALLDEFENCE_UPGRADE_FUNCTION*>(malloc(
    sizeof (WALLDEFENCE_UPGRADE_FUNCTION)));
  if (psFunction == nullptr)
  {
    Fatal("WallDefence Upgrade Function - Out of memory");
    return false;
  }
  memset(psFunction, 0, sizeof(WALLDEFENCE_UPGRADE_FUNCTION));

  //store the pointer in the Function Array
  *asFunctions = (FUNCTION*)psFunction;
  psFunction->ref = REF_FUNCTION_START + numFunctions;
  numFunctions++;
  asFunctions++;

  //set the type of function
  psFunction->type = WALLDEFENCE_UPGRADE_TYPE;

  //read the data in
  functionName[0] = '\0';
  sscanf(pData, "%[^','],%d,%d", &functionName, &armour, &body);

  //allocate storage for the name
  storeName((FUNCTION*)psFunction, functionName);

  //check none of the %increases are over UWORD max
  if (armour > UINT16_MAX || body > UINT16_MAX)
  {
    Fatal("A percentage increase for WallDefence Upgrade function is too large");
    return false;
  }

  //copy the data across
  psFunction->armour = static_cast<uint16_t>(armour);
  psFunction->body = static_cast<uint16_t>(body);

  return true;
}

bool loadPowerGenFunction(const char* pData)
{
  char functionName[MAX_NAME_SIZE];

  //allocate storage
  POWER_GEN_FUNCTION* psFunction = static_cast<POWER_GEN_FUNCTION*>(malloc(sizeof (POWER_GEN_FUNCTION)));
  if (psFunction == nullptr)
  {
    Fatal("Power Gen Function - Out of memory");
    return false;
  }
  memset(psFunction, 0, sizeof(POWER_GEN_FUNCTION));

  //store the pointer in the Function Array
  *asFunctions = (FUNCTION*)psFunction;
  psFunction->ref = REF_FUNCTION_START + numFunctions;
  numFunctions++;
  asFunctions++;

  //set the type of function
  psFunction->type = POWER_GEN_TYPE;

  //read the data in
  functionName[0] = '\0';
  sscanf(pData, "%[^','],%d,%d,%d,%d,%d,%d", &functionName, &psFunction->powerOutput, &psFunction->powerMultiplier, &psFunction->criticalMassChance,
         &psFunction->criticalMassRadius, &psFunction->criticalMassDamage, &psFunction->radiationDecayTime);

  if (bMultiPlayer)
    modifyResources(psFunction);

  //allocate storage for the name
  storeName((FUNCTION*)psFunction, functionName);

  return true;
}

bool loadResourceFunction(const char* pData)
{
  char functionName[MAX_NAME_SIZE];

  //allocate storage
  RESOURCE_FUNCTION* psFunction = static_cast<RESOURCE_FUNCTION*>(malloc(sizeof (RESOURCE_FUNCTION)));
  if (psFunction == nullptr)
  {
    Fatal("Resource Function - Out of memory");
    return false;
  }
  memset(psFunction, 0, sizeof(RESOURCE_FUNCTION));

  //store the pointer in the Function Array
  *asFunctions = (FUNCTION*)psFunction;
  psFunction->ref = REF_FUNCTION_START + numFunctions;
  numFunctions++;
  asFunctions++;

  //set the type of function
  psFunction->type = RESOURCE_TYPE;

  //read the data in
  functionName[0] = '\0';
  sscanf(pData, "%[^','],%d", &functionName, &psFunction->maxPower);

  //allocate storage for the name
  storeName((FUNCTION*)psFunction, functionName);

  return true;
}

bool loadRepairDroidFunction(const char* pData)
{
  char functionName[MAX_NAME_SIZE];

  //allocate storage
  REPAIR_DROID_FUNCTION* psFunction = static_cast<REPAIR_DROID_FUNCTION*>(malloc(sizeof (REPAIR_DROID_FUNCTION)));
  if (psFunction == nullptr)
  {
    Fatal("Repair Droid Function - Out of memory");
    return false;
  }
  memset(psFunction, 0, sizeof(REPAIR_DROID_FUNCTION));

  //store the pointer in the Function Array
  *asFunctions = (FUNCTION*)psFunction;
  psFunction->ref = REF_FUNCTION_START + numFunctions;
  numFunctions++;
  asFunctions++;

  //set the type of function
  psFunction->type = REPAIR_DROID_TYPE;

  //read the data in
  functionName[0] = '\0';
  sscanf(pData, "%[^','],%d", &functionName, &psFunction->repairPoints);

  //allocate storage for the name
  storeName((FUNCTION*)psFunction, functionName);

  return true;
}

/*loads the corner stat to use for a particular wall stat */
bool loadWallFunction(const char* pData)
{
  char functionName[MAX_NAME_SIZE];
  char structureName[MAX_NAME_SIZE];

  //allocate storage
  WALL_FUNCTION* psFunction = static_cast<WALL_FUNCTION*>(malloc(sizeof(WALL_FUNCTION)));
  if (psFunction == nullptr)
  {
    Fatal("Wall Function - Out of memory");
  }
  memset(psFunction, 0, sizeof(WALL_FUNCTION));

  //store the pointer in the Function Array
  *asFunctions = (FUNCTION*)psFunction;
  psFunction->ref = REF_FUNCTION_START + numFunctions;
  numFunctions++;
  asFunctions++;

  //set the type of function
  psFunction->type = WALL_TYPE;

  //read the data in
  functionName[0] = '\0';
  structureName[0] = '\0';
  sscanf(pData, "%[^','],%[^','],%*d", &functionName, &structureName);

  //allocate storage for the name
  storeName((FUNCTION*)psFunction, functionName);

  //store the structure name - cannot set the stat pointer here because structures 
  //haven't been loaded in yet!
  /*psFunction->pStructName = (STRING *)malloc(strlen(structureName)+1);
  if (psFunction->pStructName == NULL)
  {
    DBERROR(("Function Name - Out of memory"));
    return FALSE;
  }	
  strcpy(psFunction->pStructName,structureName);*/
  if (!allocateName(&psFunction->pStructName, structureName))
  {
    Fatal("Structure Stats Invalid for function - {}", functionName);
    return false;
  }
  psFunction->pCornerStat = nullptr;

  return true;
}

void productionUpgrade(FUNCTION* pFunction, uint8_t player)
{
  PRODUCTION_UPGRADE_FUNCTION* pUpgrade = (PRODUCTION_UPGRADE_FUNCTION*)pFunction;

  //check upgrades increase all values
  if (pUpgrade->factory)
    if (asProductionUpgrade[player][FACTORY_FLAG].modifier < pUpgrade->outputModifier)
      asProductionUpgrade[player][FACTORY_FLAG].modifier = pUpgrade->outputModifier;
  if (pUpgrade->cyborgFactory)
    if (asProductionUpgrade[player][CYBORG_FLAG].modifier < pUpgrade->outputModifier)
      asProductionUpgrade[player][CYBORG_FLAG].modifier = pUpgrade->outputModifier;
  if (pUpgrade->vtolFactory)
    if (asProductionUpgrade[player][VTOL_FLAG].modifier < pUpgrade->outputModifier)
      asProductionUpgrade[player][VTOL_FLAG].modifier = pUpgrade->outputModifier;
}

void researchUpgrade(FUNCTION* pFunction, uint8_t player)
{
  RESEARCH_UPGRADE_FUNCTION* pUpgrade = (RESEARCH_UPGRADE_FUNCTION*)pFunction;

  //check upgrades increase all values
  if (asResearchUpgrade[player].modifier < pUpgrade->upgradePoints)
    asResearchUpgrade[player].modifier = pUpgrade->upgradePoints;
}

void repairFacUpgrade(FUNCTION* pFunction, uint8_t player)
{
  REPAIR_UPGRADE_FUNCTION* pUpgrade = (REPAIR_UPGRADE_FUNCTION*)pFunction;

  //check upgrades increase all values
  if (asRepairFacUpgrade[player].modifier < pUpgrade->upgradePoints)
    asRepairFacUpgrade[player].modifier = pUpgrade->upgradePoints;
}

void powerUpgrade(FUNCTION* pFunction, uint8_t player)
{
  POWER_UPGRADE_FUNCTION* pUpgrade = (POWER_UPGRADE_FUNCTION*)pFunction;

  //check upgrades increase all values
  if (asPowerUpgrade[player].modifier < pUpgrade->upgradePoints)
    asPowerUpgrade[player].modifier = pUpgrade->upgradePoints;
}

void reArmUpgrade(FUNCTION* pFunction, uint8_t player)
{
  REARM_UPGRADE_FUNCTION* pUpgrade = (REARM_UPGRADE_FUNCTION*)pFunction;

  //check upgrades increase all values
  if (asReArmUpgrade[player].modifier < pUpgrade->upgradePoints)
    asReArmUpgrade[player].modifier = pUpgrade->upgradePoints;
}

void structureBodyUpgrade(FUNCTION* pFunction, STRUCTURE* psBuilding)
{
  uint16_t increase;

  switch (psBuilding->pStructureType->type)
  {
    case REF_WALL:
    case REF_WALLCORNER:
    case REF_DEFENSE:
    case REF_BLASTDOOR:
      increase = ((WALLDEFENCE_UPGRADE_FUNCTION*)pFunction)->body;
      break;
    default:
      increase = ((STRUCTURE_UPGRADE_FUNCTION*)pFunction)->body;
      break;
  }

  uint16_t prevBaseBody = static_cast<uint16_t>(structureBody(psBuilding));
  //newBaseBody = (UWORD)(psBuilding->pStructureType->bodyPoints + (psBuilding->
  //	pStructureType->bodyPoints * increase) / 100);
  uint16_t newBaseBody = static_cast<uint16_t>(structureBaseBody(psBuilding) + (structureBaseBody(psBuilding) * increase) / 100);

  if (newBaseBody > prevBaseBody)
    psBuilding->body = static_cast<uint16_t>((psBuilding->body * newBaseBody) / prevBaseBody);
  //psBuilding->baseBodyPoints = newBaseBody;
}

void structureArmourUpgrade(FUNCTION* pFunction, STRUCTURE* psBuilding)
{
  uint16_t increase;

  switch (psBuilding->pStructureType->type)
  {
    case REF_WALL:
    case REF_WALLCORNER:
    case REF_DEFENSE:
    case REF_BLASTDOOR:
      increase = ((WALLDEFENCE_UPGRADE_FUNCTION*)pFunction)->armour;
      break;
    default:
      increase = ((STRUCTURE_UPGRADE_FUNCTION*)pFunction)->armour;
      break;
  }

  uint16_t prevBaseArmour = static_cast<uint16_t>(structureArmour(psBuilding->pStructureType, psBuilding->player));
  uint16_t newBaseArmour = static_cast<uint16_t>(psBuilding->pStructureType->armourValue + (psBuilding->pStructureType->armourValue *
    increase) / 100);

  if (newBaseArmour > prevBaseArmour)
    psBuilding->armour = static_cast<uint16_t>((psBuilding->armour * newBaseArmour) / prevBaseArmour);
}

void structureResistanceUpgrade(FUNCTION* pFunction, STRUCTURE* psBuilding)
{
  uint16_t increase = ((STRUCTURE_UPGRADE_FUNCTION*)pFunction)->resistance;

  uint16_t prevBaseResistance = static_cast<uint16_t>(structureResistance(psBuilding->pStructureType, psBuilding->player));
  uint16_t newBaseResistance = static_cast<uint16_t>(psBuilding->pStructureType->resistance + (psBuilding->pStructureType->resistance *
    increase) / 100);

  if (newBaseResistance > prevBaseResistance)
    psBuilding->resistance = static_cast<uint16_t>((psBuilding->resistance * newBaseResistance) / prevBaseResistance);
}

void structureProductionUpgrade(STRUCTURE* psBuilding)
{
  uint32_t type;

  switch (psBuilding->pStructureType->type)
  {
    case REF_FACTORY:
      type = FACTORY_FLAG;
      break;
    case REF_CYBORG_FACTORY:
      type = CYBORG_FLAG;
      break;
    case REF_VTOL_FACTORY:
      type = VTOL_FLAG;
      break;
    default: Fatal("structureProductionUpgrade: Invalid factory type");
      return;
  }

  //upgrade the Output
  FACTORY* pFact = (FACTORY*)psBuilding->pFunctionality;
  
  PRODUCTION_FUNCTION* pFactFunc = (PRODUCTION_FUNCTION*)psBuilding->pStructureType->asFuncList[0];
  
  //current base value depends on whether there are modules attached to the structure
  uint32_t baseOutput = pFactFunc->productionOutput;
  STRUCTURE_STATS* psStat = getModuleStat(psBuilding);
  if (psStat)
    for (uint32_t i = 0; i < pFact->capacity; i++)
      baseOutput += ((PRODUCTION_FUNCTION*)psStat->asFuncList[0])->productionOutput;

  pFact->productionOutput = static_cast<uint8_t>(baseOutput + (pFactFunc->productionOutput * asProductionUpgrade[psBuilding->player][type].modifier) /
    100);
}

void structureResearchUpgrade(STRUCTURE* psBuilding)
{
  //upgrade the research points
  RESEARCH_FACILITY* pRes = (RESEARCH_FACILITY*)psBuilding->pFunctionality;
  
  RESEARCH_FUNCTION* pResFunc = (RESEARCH_FUNCTION*)psBuilding->pStructureType->asFuncList[0];
  
  //current base value depends on whether there are modules attached to the structure
  uint32_t baseOutput = pResFunc->researchPoints;
  STRUCTURE_STATS* psStat = getModuleStat(psBuilding);
  if (psStat)
    if (pRes->capacity)
      baseOutput += ((RESEARCH_FUNCTION*)psStat->asFuncList[0])->researchPoints;
  pRes->researchPoints = baseOutput + (pResFunc->researchPoints * asResearchUpgrade[psBuilding->player].modifier) / 100;
}

void structureReArmUpgrade(STRUCTURE* psBuilding)
{
  //upgrade the reArm points
  REARM_PAD* pPad = (REARM_PAD*)psBuilding->pFunctionality;
  
  REARM_FUNCTION* pPadFunc = (REARM_FUNCTION*)psBuilding->pStructureType->asFuncList[0];
  
  pPad->reArmPoints = pPadFunc->reArmPoints + (pPadFunc->reArmPoints * asReArmUpgrade[psBuilding->player].modifier) / 100;
}

void structurePowerUpgrade(STRUCTURE* psBuilding)
{
  //upgrade the research points
  POWER_GEN* pPowerGen = (POWER_GEN*)psBuilding->pFunctionality;
  
  POWER_GEN_FUNCTION* pPGFunc = (POWER_GEN_FUNCTION*)psBuilding->pStructureType->asFuncList[0];
  
  //current base value depends on whether there are modules attached to the structure
  uint32_t baseOutput = pPGFunc->powerMultiplier;
  STRUCTURE_STATS* psStat = getModuleStat(psBuilding);
  if (psStat)
    if (pPowerGen->capacity)
      baseOutput += ((POWER_GEN_FUNCTION*)psStat->asFuncList[0])->powerOutput;
  pPowerGen->multiplier = baseOutput + (pPGFunc->powerMultiplier * asPowerUpgrade[psBuilding->player].modifier) / 100;
}

void structureRepairUpgrade(STRUCTURE* psBuilding)
{
  //upgrade the research points
  REPAIR_FACILITY* pRepair = (REPAIR_FACILITY*)psBuilding->pFunctionality;
  
  REPAIR_DROID_FUNCTION* pRepairFunc = (REPAIR_DROID_FUNCTION*)psBuilding->pStructureType->asFuncList[0];
  
  pRepair->power = pRepairFunc->repairPoints + (pRepairFunc->repairPoints * asRepairFacUpgrade[psBuilding->player].modifier) / 100;
}

void structureSensorUpgrade(STRUCTURE* psBuilding)
{
  //reallocate the sensor range and power since the upgrade
  if (psBuilding->pStructureType->pSensor)
  {
    psBuilding->sensorRange = static_cast<uint16_t>(sensorRange(psBuilding->pStructureType->pSensor, psBuilding->player));
    psBuilding->sensorPower = static_cast<uint16_t>(sensorPower(psBuilding->pStructureType->pSensor, psBuilding->player));
  }
  else
  {
    //give them the default sensor for droids if not
    psBuilding->sensorRange = static_cast<uint16_t>(sensorRange(&asSensorStats[aDefaultSensor[psBuilding->player]], psBuilding->player));
    psBuilding->sensorPower = static_cast<uint16_t>(sensorPower(&asSensorStats[aDefaultSensor[psBuilding->player]], psBuilding->player));
  }
}

void structureECMUpgrade(STRUCTURE* psBuilding)
{
  //reallocate the sensor range and power since the upgrade
  if (psBuilding->pStructureType->pECM)
    psBuilding->ecmPower = static_cast<uint16_t>(ecmPower(psBuilding->pStructureType->pECM, psBuilding->player));
  else
    psBuilding->ecmPower = 0;
}

void droidSensorUpgrade(DROID* psDroid)
{
  //reallocate the sensor range and power since the upgrade
  psDroid->sensorRange = sensorRange((&asSensorStats[psDroid->asBits[COMP_SENSOR].nStat]), psDroid->player);
  psDroid->sensorPower = sensorPower((&asSensorStats[psDroid->asBits[COMP_SENSOR].nStat]), psDroid->player);
}

void droidECMUpgrade(DROID* psDroid)
{
  //reallocate the ecm power since the upgrade
  psDroid->ECMMod = ecmPower((&asECMStats[psDroid->asBits[COMP_ECM].nStat]), psDroid->player);
}

void droidBodyUpgrade(FUNCTION* pFunction, DROID* psDroid)
{
  uint32_t increase = ((DROIDBODY_UPGRADE_FUNCTION*)pFunction)->body;

  uint32_t prevBaseBody = psDroid->originalBody;
  uint32_t base = calcDroidBaseBody(psDroid);
  uint32_t newBaseBody = base + (base * increase) / 100;

  if (newBaseBody > prevBaseBody)
  {
    psDroid->body = (psDroid->body * newBaseBody) / prevBaseBody;
    psDroid->originalBody = newBaseBody;
  }
  //if a transporter droid then need to upgrade the contents
  if (psDroid->droidType == DROID_TRANSPORTER)
    for (DROID* psCurr = psDroid->psGroup->psList; psCurr != nullptr; psCurr = psCurr->psGrpNext)
      if (psCurr != psDroid)
        droidBodyUpgrade(pFunction, psCurr);
}

//upgrade the weapon stats for the correct subclass
void weaponUpgrade(FUNCTION* pFunction, uint8_t player)
{
  WEAPON_UPGRADE_FUNCTION* pUpgrade = (WEAPON_UPGRADE_FUNCTION*)pFunction;

  //check upgrades increase all values!
  if (asWeaponUpgrade[player][pUpgrade->subClass].firePause < pUpgrade->firePause)
  {
    //make sure don't go less than 100%
    if (pUpgrade->firePause > 100)
      pUpgrade->firePause = 100;
    asWeaponUpgrade[player][pUpgrade->subClass].firePause = pUpgrade->firePause;
  }
  if (asWeaponUpgrade[player][pUpgrade->subClass].shortHit < pUpgrade->shortHit)
    asWeaponUpgrade[player][pUpgrade->subClass].shortHit = pUpgrade->shortHit;
  if (asWeaponUpgrade[player][pUpgrade->subClass].longHit < pUpgrade->longHit)
    asWeaponUpgrade[player][pUpgrade->subClass].longHit = pUpgrade->longHit;
  if (asWeaponUpgrade[player][pUpgrade->subClass].damage < pUpgrade->damage)
    asWeaponUpgrade[player][pUpgrade->subClass].damage = pUpgrade->damage;
  if (asWeaponUpgrade[player][pUpgrade->subClass].radiusDamage < pUpgrade->radiusDamage)
    asWeaponUpgrade[player][pUpgrade->subClass].radiusDamage = pUpgrade->radiusDamage;
  if (asWeaponUpgrade[player][pUpgrade->subClass].incenDamage < pUpgrade->incenDamage)
    asWeaponUpgrade[player][pUpgrade->subClass].incenDamage = pUpgrade->incenDamage;
  if (asWeaponUpgrade[player][pUpgrade->subClass].radiusHit < pUpgrade->radiusHit)
    asWeaponUpgrade[player][pUpgrade->subClass].radiusHit = pUpgrade->radiusHit;
}

//upgrade the sensor stats 
void sensorUpgrade(FUNCTION* pFunction, uint8_t player)
{
  DROIDSENSOR_UPGRADE_FUNCTION* pUpgrade = (DROIDSENSOR_UPGRADE_FUNCTION*)pFunction;

  //check upgrades increase all values!
  if (asSensorUpgrade[player].range < pUpgrade->range)
    asSensorUpgrade[player].range = pUpgrade->range;
  if (asSensorUpgrade[player].power < pUpgrade->upgradePoints)
    asSensorUpgrade[player].power = pUpgrade->upgradePoints;
}

//upgrade the repair stats 
void repairUpgrade(FUNCTION* pFunction, uint8_t player)
{
  DROIDREPAIR_UPGRADE_FUNCTION* pUpgrade = (DROIDREPAIR_UPGRADE_FUNCTION*)pFunction;

  //check upgrades increase all values!
  if (asRepairUpgrade[player].repairPoints < pUpgrade->upgradePoints)
    asRepairUpgrade[player].repairPoints = pUpgrade->upgradePoints;
}

//upgrade the repair stats 
void ecmUpgrade(FUNCTION* pFunction, uint8_t player)
{
  DROIDECM_UPGRADE_FUNCTION* pUpgrade = (DROIDECM_UPGRADE_FUNCTION*)pFunction;

  //check upgrades increase all values!
  if (asECMUpgrade[player].power < pUpgrade->upgradePoints)
    asECMUpgrade[player].power = pUpgrade->upgradePoints;
}

//upgrade the repair stats 
void constructorUpgrade(FUNCTION* pFunction, uint8_t player)
{
  DROIDCONSTR_UPGRADE_FUNCTION* pUpgrade = (DROIDCONSTR_UPGRADE_FUNCTION*)pFunction;

  //check upgrades increase all values!
  if (asConstUpgrade[player].constructPoints < pUpgrade->upgradePoints)
    asConstUpgrade[player].constructPoints = pUpgrade->upgradePoints;
}

//upgrade the body stats 
void bodyUpgrade(FUNCTION* pFunction, uint8_t player)
{
  uint8_t inc;

  DROIDBODY_UPGRADE_FUNCTION* pUpgrade = (DROIDBODY_UPGRADE_FUNCTION*)pFunction;

  //check upgrades increase all values!
  if (pUpgrade->droid)
  {
    if (asBodyUpgrade[player][DROID_BODY_UPGRADE].powerOutput < pUpgrade->upgradePoints)
      asBodyUpgrade[player][DROID_BODY_UPGRADE].powerOutput = pUpgrade->upgradePoints;
    if (asBodyUpgrade[player][DROID_BODY_UPGRADE].body < pUpgrade->body)
      asBodyUpgrade[player][DROID_BODY_UPGRADE].body = pUpgrade->body;
    for (inc = 0; inc < NUM_WEAPON_CLASS; inc++)
      if (asBodyUpgrade[player][DROID_BODY_UPGRADE].armourValue[inc] < pUpgrade->armourValue[inc])
        asBodyUpgrade[player][DROID_BODY_UPGRADE].armourValue[inc] = pUpgrade->armourValue[inc];
  }
  if (pUpgrade->cyborg)
  {
    if (asBodyUpgrade[player][CYBORG_BODY_UPGRADE].powerOutput < pUpgrade->upgradePoints)
      asBodyUpgrade[player][CYBORG_BODY_UPGRADE].powerOutput = pUpgrade->upgradePoints;
    if (asBodyUpgrade[player][CYBORG_BODY_UPGRADE].body < pUpgrade->body)
      asBodyUpgrade[player][CYBORG_BODY_UPGRADE].body = pUpgrade->body;
    for (inc = 0; inc < NUM_WEAPON_CLASS; inc++)
      if (asBodyUpgrade[player][CYBORG_BODY_UPGRADE].armourValue[inc] < pUpgrade->armourValue[inc])
        asBodyUpgrade[player][CYBORG_BODY_UPGRADE].armourValue[inc] = pUpgrade->armourValue[inc];
  }
}

//upgrade the structure stats for the correct player
void structureUpgrade(FUNCTION* pFunction, uint8_t player)
{
  STRUCTURE_UPGRADE_FUNCTION* pUpgrade = (STRUCTURE_UPGRADE_FUNCTION*)pFunction;

  //check upgrades increase all values!
  if (asStructureUpgrade[player].armour < pUpgrade->armour)
    asStructureUpgrade[player].armour = pUpgrade->armour;
  if (asStructureUpgrade[player].body < pUpgrade->body)
    asStructureUpgrade[player].body = pUpgrade->body;
  if (asStructureUpgrade[player].resistance < pUpgrade->resistance)
    asStructureUpgrade[player].resistance = pUpgrade->resistance;
}

//upgrade the wall/Defence structure stats for the correct player
void wallDefenceUpgrade(FUNCTION* pFunction, uint8_t player)
{
  WALLDEFENCE_UPGRADE_FUNCTION* pUpgrade = (WALLDEFENCE_UPGRADE_FUNCTION*)pFunction;

  //check upgrades increase all values!
  if (asWallDefenceUpgrade[player].armour < pUpgrade->armour)
    asWallDefenceUpgrade[player].armour = pUpgrade->armour;
  if (asWallDefenceUpgrade[player].body < pUpgrade->body)
    asWallDefenceUpgrade[player].body = pUpgrade->body;
}

/*upgrades the droids inside a Transporter uwith the appropriate upgrade function*/
void upgradeTransporterDroids(DROID* psTransporter, void (*pUpgradeFunction)(DROID* psDroid))
{
  ASSERT_TEXT(psTransporter->droidType == DROID_TRANSPORTER, "upgradeTransporterUnits: invalid unit type");

  //loop thru' each unit in the Transporter
  for (DROID* psCurr = psTransporter->psGroup->psList; psCurr != nullptr; psCurr = psCurr->psGrpNext)
    if (psCurr != psTransporter)
      //apply upgrade if not the transporter itself
      pUpgradeFunction(psCurr);
}

bool FunctionShutDown()
{
  //, player;
  FUNCTION** pStartList = asFunctions;

  for (uint32_t inc = 0; inc < numFunctions; inc++)
  {
    FUNCTION* pFunction = *asFunctions;
    free(pFunction->pName);

#if !defined (RESOURCE_NAMES) && !defined(STORE_RESOURCE_ID)
		if (pFunction->type == WALL_TYPE)
		{
			free(((WALL_FUNCTION *)pFunction)->pStructName);
		}
#endif
    free(pFunction);
    asFunctions++;
  }
  free(pStartList);
  return true;
}

/*Returns the Function type based on the string - used for reading in data */
uint32_t functionType(char* pType)
{
  if (!strcmp(pType, "Production"))
    return PRODUCTION_TYPE;
  if (!strcmp(pType, "Production Upgrade"))
    return PRODUCTION_UPGRADE_TYPE;
  if (!strcmp(pType, "Research"))
    return RESEARCH_TYPE;
  if (!strcmp(pType, "Research Upgrade"))
    return RESEARCH_UPGRADE_TYPE;
  if (!strcmp(pType, "Power Generator"))
    return POWER_GEN_TYPE;
  if (!strcmp(pType, "Resource"))
    return RESOURCE_TYPE;
  if (!strcmp(pType, "Repair Droid"))
    return REPAIR_DROID_TYPE;
  if (!strcmp(pType, "Weapon Upgrade"))
    return WEAPON_UPGRADE_TYPE;
  if (!strcmp(pType, "Wall Function"))
    return WALL_TYPE;
  if (!strcmp(pType, "Structure Upgrade"))
    return STRUCTURE_UPGRADE_TYPE;
  if (!strcmp(pType, "WallDefence Upgrade"))
    return WALLDEFENCE_UPGRADE_TYPE;
  if (!strcmp(pType, "Power Upgrade"))
    return POWER_UPGRADE_TYPE;
  if (!strcmp(pType, "Repair Upgrade"))
    return REPAIR_UPGRADE_TYPE;
  if (!strcmp(pType, "VehicleRepair Upgrade"))
    return DROIDREPAIR_UPGRADE_TYPE;
  if (!strcmp(pType, "VehicleECM Upgrade"))
    return DROIDECM_UPGRADE_TYPE;
  if (!strcmp(pType, "VehicleConst Upgrade"))
    return DROIDCONST_UPGRADE_TYPE;
  if (!strcmp(pType, "VehicleBody Upgrade"))
    return DROIDBODY_UPGRADE_TYPE;
  if (!strcmp(pType, "VehicleSensor Upgrade"))
    return DROIDSENSOR_UPGRADE_TYPE;
  if (!strcmp(pType, "ReArm"))
    return REARM_TYPE;
  if (!strcmp(pType, "ReArm Upgrade"))
    return REARM_UPGRADE_TYPE;
  Fatal("Unknown Function Type");
}
