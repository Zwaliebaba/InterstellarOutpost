#ifndef _cheat_h
#define _cheat_h
void setCheatCodeStatus(BOOL val);
BOOL getCheatCodeStatus(void);
BOOL attemptCheatCode(char* pName);
char* xorString(char* string);
#endif
