#pragma once

// the size of the file loading buffer
#define FILE_LOAD_BUFF_SIZE		(1024*1024)

BOOL InitializeGlobals(void);
BOOL systemInitialize(void);
BOOL systemShutdown(void);
BOOL frontendInitialize(const char* ResourceFile);
BOOL frontendShutdown(void);
BOOL stageOneInitialize(void);
BOOL stageOneShutDown(void);
BOOL stageTwoInitialize(void);
BOOL stageTwoShutDown(void);
BOOL stageThreeInitialize(void);
BOOL stageThreeShutDown(void);
BOOL gameReset(void);
BOOL newMapInitialize(void);
// Reset the game between campaigns
BOOL campaignReset(void);
// Reset the game when loading a save game
BOOL saveGameReset(void);
