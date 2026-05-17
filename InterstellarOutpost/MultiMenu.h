/*
 * MultiMenu.h
 *
 * Definition for in game,multiplayer, interface.
 */
// 
#ifndef __INCLUDED_MULTIMENU__
#define __INCLUDED_MULTIMENU__

// requester
void addMultiRequest(const char* ToFind, uint32_t id, uint8_t mapCam);
extern bool multiRequestUp;
extern W_SCREEN* psRScreen;			// requester stuff.
bool runMultiRequester(uint32_t id, uint32_t* contextmode, char* chosen, uint32_t* chosenValue);
void displayRequestOption(WIDGET* psWidget, uint32_t xOffset, uint32_t yOffset, uint32_t* pColours);

// multimenu
void intProcessMultiMenu(uint32_t id);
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
