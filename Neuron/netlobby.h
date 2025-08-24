#pragma once

#include "Netplay.h"

extern BOOL NETcheckRegistryEntries(char* name, char* guid);
extern BOOL NETsetRegistryEntries(char* name, char* guid, char* file, char* cline, char* path, char* cdir);
extern BOOL NETconnectToLobby(LPNETPLAY lpNetPlay);
