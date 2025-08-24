#pragma once

#include "ivisdef.h"

void tpInit(void);
void tpAddPIE(char* FileName, iIMDShape* pIMD);
int tpGetNumPIEs(void);
iIMDShape* tpGetPIE(int Index);
char* tpGetPIEName(int Index);
int tpGetNumLevels(int Index);
int tpGetLevel(int Index, int LevelIndex);
