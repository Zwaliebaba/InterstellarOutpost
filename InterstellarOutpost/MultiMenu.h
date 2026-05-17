/*
 * MultiMenu.h
 *
 * Definition for in game,multiplayer, interface.
 */
// 
#ifndef __INCLUDED_MULTIMENU__
#define __INCLUDED_MULTIMENU__

// requester
void addMultiRequest(const char* ToFind, UDWORD id, uint8_t mapCam);
extern bool multiRequestUp;
extern W_SCREEN* psRScreen;			// requester stuff.
bool runMultiRequester(UDWORD id, UDWORD* contextmode, char* chosen, UDWORD* chosenValue);
void displayRequestOption(WIDGET* psWidget, UDWORD xOffset, UDWORD yOffset, UDWORD* pColours);

// multimenu
void intProcessMultiMenu(UDWORD id);
bool intRunMultiMenu(void);
bool intCloseMultiMenu(void);
void intCloseMultiMenuNoAnim(void);
bool intAddMultiMenu(void);

extern bool MultiMenuUp;
extern bool ClosingMultiMenu;

//extern void		intDisplayMiniMultiMenu		(void);

#define MULTIMENU			10600
#define MULTIMENU_FORM		MULTIMENU

#endif
