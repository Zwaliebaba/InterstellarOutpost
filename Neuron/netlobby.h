/*
 * netlobby.h
 * alex lee , pumpkin studios, nov 97
 */

// ////////////////////////////////////////////////////////////////////////
// Prototypes.

extern BOOL NETcheckRegistryEntries(const char* name, const char* guid);
extern BOOL NETsetRegistryEntries(const char* name, const char* guid, const char* file, const char* cline, const char* path, const char* cdir);
extern BOOL NETconnectToLobby(LPNETPLAY lpNetPlay);
