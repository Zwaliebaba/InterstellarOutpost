#pragma once

#include "DroidDef.h"
#include "StructureDef.h"

#define IDORDER_FORM	8000
#define IDORDER_CLOSE	8001

extern BOOL OrderUp;

BOOL intUpdateOrder(DROID* psDroid);	 
BOOL intAddOrder(BASE_OBJECT* psObj);		 
void intRunOrder(void);
void intProcessOrder(UDWORD id);
void intRemoveOrder(void);
void intRemoveOrderNoAnim(void);
BOOL intRefreshOrder(void);

//new function added to bring up the RMB order form for Factories as well as droids
void intAddFactoryOrder(STRUCTURE* psStructure);

