#pragma once

#include "messageDef.h"

/* Intelligence Map screen IDs */
#define IDINTMAP_FORM			6000	//The intelligence map base form
#define IDINTMAP_MSGVIEW		6002	//The message 3D view for the intelligence screen

/*dimensions for PIE view section relative to IDINTMAP_MSGVIEW*/
#define	INTMAP_PIEWIDTH			238
#define INTMAP_PIEHEIGHT		169

#define	INTMAP_TEXTWINDOWHEIGHT	(30)

// The current message being displayed
extern MESSAGE* psCurrentMsg;
// The display stats for the current messages' text
extern TEXT_DISPLAY currentTextDisplay;

/* Add the Intelligence Map widgets to the widget screen */
bool intAddIntelMap(void);
/*Add the 3D world view for the current message */
bool intAddMessageView(MESSAGE* psMessage);
/* Remove the Message View from the Intelligence screen */
void intRemoveMessageView(bool animated);

/* Process return codes from the Intelligence Map */
void intProcessIntelMap(uint32_t id);

/* Remove the Intelligence Map widgets from the screen */
void intRemoveIntelMap(void);

/* Remove the Intelligence Map widgets from the screen without animation*/
void intRemoveIntelMapNoAnim(void);

/*sets psCurrentMsg for the Intelligence screen*/
void setCurrentMsg(void);

/*sets which states need to be paused when the intelligence screen is up*/
void setIntelligencePauseState(void);
/*resets the pause states */
void resetIntelligencePauseState(void);

// tell the intelligence screen to play this message immediately
void displayImmediateMessage(MESSAGE* psMessage);

// return whether a message is immediate
bool messageIsImmediate(void);
/*sets the flag*/
void setMessageImmediate(bool state);

