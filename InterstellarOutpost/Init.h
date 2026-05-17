#pragma once

// the size of the file loading buffer
#define FILE_LOAD_BUFF_SIZE		(1024*1024)

bool InitializeGlobals(void);
bool systemInitialize(void);
bool systemShutdown(void);
bool frontendInitialize(const char* ResourceFile);
bool frontendShutdown(void);
bool stageOneInitialize(void);
bool stageOneShutDown(void);
bool stageTwoInitialize(void);
bool stageTwoShutDown(void);
bool stageThreeInitialize(void);
bool stageThreeShutDown(void);
bool gameReset(void);
bool newMapInitialize(void);
// Reset the game between campaigns
bool campaignReset(void);
// Reset the game when loading a save game
bool saveGameReset(void);
