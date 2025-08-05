/*
 * Init.h
 *
 * Interface to the initialisation routines.
 *
 */
#ifndef _init_h
#define _init_h

// the size of the file loading buffer
#define FILE_LOAD_BUFF_SIZE		(1024*1024)

extern BOOL InitializeGlobals(void);
extern BOOL systemInitialize(void);
extern BOOL systemShutdown(void);
extern BOOL frontendInitialize(char* ResourceFile);
extern BOOL frontendShutdown(void);
extern BOOL stageOneInitialize(void);
extern BOOL stageOneShutDown(void);
extern BOOL stageTwoInitialize(void);
extern BOOL stageTwoShutDown(void);
extern BOOL stageThreeInitialize(void);
extern BOOL stageThreeShutDown(void);
extern BOOL gameReset(void);
extern BOOL newMapInitialize(void);
// Reset the game between campaigns
extern BOOL campaignReset(void);
// Reset the game when loading a save game
extern BOOL saveGameReset(void);

#endif
