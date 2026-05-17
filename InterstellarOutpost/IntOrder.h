#pragma once

#include "DroidDef.h"
#include "StructureDef.h"

#define IDORDER_FORM	8000
#define IDORDER_CLOSE	8001

extern bool OrderUp;

bool intUpdateOrder(DROID* psDroid);	 
bool intAddOrder(BASE_OBJECT* psObj);		 
void intRunOrder(void);
void intProcessOrder(uint32_t id);
void intRemoveOrder(void);
void intRemoveOrderNoAnim(void);
bool intRefreshOrder(void);

//new function added to bring up the RMB order form for Factories as well as droids
void intAddFactoryOrder(STRUCTURE* psStructure);

