/*
 * MultiMenu.h
 *
 * Definition for in game,multiplayer, interface.
 */
// 
#ifndef __INCLUDED_MULTIMENU__
#define __INCLUDED_MULTIMENU__

// requester
extern void addMultiRequest(const char* ToFind, UDWORD id, uint8_t mapCam);
extern BOOL multiRequestUp;
extern W_SCREEN* psRScreen;			// requester stuff.
extern BOOL runMultiRequester(UDWORD id, UDWORD* contextmode, char* chosen, UDWORD* chosenValue);
extern void displayRequestOption(WIDGET* psWidget, UDWORD xOffset, UDWORD yOffset, UDWORD* pColours);

// multimenu
extern void intProcessMultiMenu(UDWORD id);
extern BOOL intRunMultiMenu(void);
extern BOOL intCloseMultiMenu(void);
extern void intCloseMultiMenuNoAnim(void);
extern BOOL intAddMultiMenu(void);

extern BOOL MultiMenuUp;
extern BOOL ClosingMultiMenu;

//extern void		intDisplayMiniMultiMenu		(void);

#define MULTIMENU			10600
#define MULTIMENU_FORM		MULTIMENU

#endif
