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

bool frontendInitVars(void);
TITLECODE titleLoop(void);

void clearTitle(void);
void displayTitleScreen(void);

void initLoadingScreen(bool drawbdrop, bool bRenderActive);
void closeLoadingScreen(void);
void loadingScreenCallback(void);

bool displayGameOver(bool success);
void setPlayerHasLost(bool val);
bool testPlayerHasLost(void);
bool testPlayerHasWon(void);
void setPlayerHasWon(bool val);
void setScriptWinLoseVideo(uint8_t val);
uint8_t getScriptWinLoseVideo(void);

#endif
