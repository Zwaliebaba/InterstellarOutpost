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
extern BOOL multiRequestUp;
extern W_SCREEN* psRScreen;			// requester stuff.
BOOL runMultiRequester(UDWORD id, UDWORD* contextmode, char* chosen, UDWORD* chosenValue);
void displayRequestOption(WIDGET* psWidget, UDWORD xOffset, UDWORD yOffset, UDWORD* pColours);

// multimenu
void intProcessMultiMenu(UDWORD id);
BOOL intRunMultiMenu(void);
BOOL intCloseMultiMenu(void);
void intCloseMultiMenuNoAnim(void);
BOOL intAddMultiMenu(void);

extern BOOL MultiMenuUp;
extern BOOL ClosingMultiMenu;

//extern void		intDisplayMiniMultiMenu		(void);

#define MULTIMENU			10600
#define MULTIMENU_FORM		MULTIMENU

#endif
