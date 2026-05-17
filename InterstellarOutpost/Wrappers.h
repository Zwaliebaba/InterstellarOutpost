/* Wrappers.h */

#ifndef _wrappers_h
#define _wrappers_h

using TITLECODE = enum
{
  TITLECODE_CONTINUE,
  TITLECODE_STARTGAME,
  TITLECODE_QUITGAME,
  TITLECODE_SAVEGAMELOAD,
};

//used to set the scriptWinLoseVideo variable
#define PLAY_NONE   0
#define PLAY_WIN    1
#define PLAY_LOSE   2

BOOL frontendInitVars(void);
TITLECODE titleLoop(void);

void clearTitle(void);
void displayTitleScreen(void);

void initLoadingScreen(BOOL drawbdrop, BOOL bRenderActive);
void closeLoadingScreen(void);
void loadingScreenCallback(void);

BOOL displayGameOver(BOOL success);
void setPlayerHasLost(BOOL val);
BOOL testPlayerHasLost(void);
BOOL testPlayerHasWon(void);
void setPlayerHasWon(BOOL val);
void setScriptWinLoseVideo(uint8_t val);
uint8_t getScriptWinLoseVideo(void);

#endif
