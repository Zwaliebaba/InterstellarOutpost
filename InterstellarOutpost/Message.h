/*
 * Message.h
 *
 * Functions for the messages shown in the Intelligence Map View
 */
#ifndef _message_h
#define _message_h

#include "deliverance.h"
#include "messageDef.h"
#include "structure.h"

#define NO_AUDIO_MSG		-1

/* The lists of messages allocated */
extern MESSAGE* apsMessages[MAX_PLAYERS];
/* The current tutorial message - there is only ever one at a time. They are displayed 
when called by the script. They are not to be re-displayed*/
//extern MESSAGE		tutorialMessage;
/* The IMD to use for the proximity messages */
extern struct iIMDShape* pProximityMsgIMD;

/* The list of proximity displays allocated */
extern PROXIMITY_DISPLAY* apsProxDisp[MAX_PLAYERS];

/* Initialize the message heaps */
bool initMessage(void);
/* Release the message heaps */
bool messageShutdown(void);

/*Add a messgae to the list */
MESSAGE* addMessage(uint32_t msgType, bool proxPos, uint32_t player);
/*remove a message */
void removeMessage(MESSAGE* psDel, uint32_t player);
/* Remove all Messages*/
void freeMessages(void);
/* removes all the proximity displays */
void releaseAllProxDisp(void);

/*load the view data for the messages from the file exported from the world editor*/
VIEWDATA* loadViewData(const char* pViewMsgData, uint32_t bufferSize);
/*get the view data that contains the text message pointer passed in */
VIEWDATA* getViewData(const char* pTextMsg);
/* Release the viewdata memory */
void viewDataShutDown(const VIEWDATA* psViewData);

/* Looks through the players list of messages to find one with the same viewData
pointer and which is the same type of message - used in scriptFuncs */
MESSAGE* findMessage(MSG_VIEWDATA* pViewdata, MESSAGE_TYPE type, uint32_t player);

/*'displays' a proximity display*/
void displayProximityMessage(PROXIMITY_DISPLAY* psProxDisp);

//add proximity messages for all untapped VISIBLE oil resources
void addOilResourceProximities(void);

#endif // message_h
