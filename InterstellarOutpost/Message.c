#include "pch.h"
#include "Console.h"
#include "Frame.h"
#include "HCI.h"
#include "audio.h"
#include "audio_id.h"
#include "map.h"
#include "message.h"
#include "multiplay.h"
#include "objMem.h"
#include "stats.h"
#include "text.h"

/* Allocation sizes for the message heaps */
#define MESSAGE_INIT		20
#define MESSAGE_EXT			5
#define VIEWDATA_INIT		5		// was 2 ... but that wasn't enough
#define VIEWDATA_EXT		1

/* Allocation sizes for the proximity display heaps - this should coincide with 
the number of Proximity Messages for a mission*/
#define PROXDISP_INIT		10
#define PROXDISP_EXT		5

//max number of text strings or sequences for viewdata
#define MAX_DATA		4

//array of pointers for the view data
VIEWDATA_LIST* apsViewData;

/* The memory heaps for the messages and viewData*/
OBJ_HEAP* psMsgHeap;
OBJ_HEAP* psViewDataHeap;

/* The memory heap for the proximity displays */
OBJ_HEAP* psProxDispHeap;

/* The id number for the next message allocated
 * Each message will have a unique id number irrespective of type
 */
UDWORD msgID = 0;

static currentNumProxDisplays;
/* The list of messages allocated */
MESSAGE* apsMessages[MAX_PLAYERS];

/* The list of proximity displays allocated */
PROXIMITY_DISPLAY* apsProxDisp[MAX_PLAYERS];

/* The current tutorial message - there is only ever one at a time. They are displayed 
when called by the script. They are not to be re-displayed*/
//MESSAGE		tutorialMessage;

/* The IMD to use for the proximity messages */
iIMDShape* pProximityMsgIMD;

//function declarations
static void addProximityDisplay(MESSAGE* psMessage, BOOL proxPos, UDWORD player);
static void removeProxDisp(const MESSAGE* psMessage, UDWORD player);
//static void checkMessages(VIEWDATA *psViewData);
static void checkMessages(const MSG_VIEWDATA* psViewData);

/* Creating a new message 
 * new is a pointer to a pointer to the new message
 * type is the type of the message
 */
// ajl modified for netgames
extern UDWORD selectedPlayer;

#define CREATE_MSG(heap, new, msgType) \
	if (HEAP_ALLOC(heap, (new))) \
	{ \
		(*(new))->type = msgType; \
		(*(new))->id = (msgID<<3)|selectedPlayer; \
		msgID++; \
	}

/* Add the message to the BOTTOM of the list
 * list is a pointer to the message list
 * Order is now CAMPAIGN, MISSION, RESEARCH/PROXIMITY
 */
#define ADD_MSG(list, msg, player) \
	ASSERT((PTRVALID((msg), sizeof(MESSAGE)), \
		"addMessage: Invalid message pointer")); \
	if (list[player] == NULL) \
	{ \
		list[player] = msg; \
	} \
	else \
	{ \
		MESSAGE *psCurr, *psPrev; \
        switch (msg->type) \
        { \
            case MSG_CAMPAIGN: \
                /*add to bottom of the list*/ \
    		    for(psCurr = list[player]; psCurr->psNext != NULL; \
	    		    psCurr = psCurr->psNext) \
		        { \
		        } \
		        psCurr->psNext = msg; \
                msg->psNext = NULL; \
                break; \
            case MSG_MISSION: \
                /*add it before the first campaign message */ \
    		    for(psCurr = list[player]; psCurr->psNext != NULL AND psCurr->type == MSG_CAMPAIGN; \
	    		    psCurr = psCurr->psNext) \
		        { \
                    psPrev = psCurr; \
		        } \
                psPrev->psNext = msg; \
                msg->psNext = psCurr; \
                break; \
            case MSG_RESEARCH: \
            case MSG_PROXIMITY: \
                /*add it before the first mission message */ \
    		    for(psCurr = list[player]; psCurr->psNext != NULL AND psCurr->type == MSG_MISSION; \
	    		    psCurr = psCurr->psNext) \
		        { \
                   psPrev = psCurr; \
		        } \
		        psPrev->psNext = msg; \
                msg->psNext = psCurr; \
                break; \
        } \
	}

void add_msg(MESSAGE* list[MAX_PLAYERS], MESSAGE* msg, const UDWORD player)
{
  ASSERT((PTRVALID((msg), sizeof(MESSAGE)), "addMessage: Invalid message pointer"));
  if (list[player] == NULL)
  {
    list[player] = msg;
    msg->psNext = NULL;
  }
  else
  {
    MESSAGE* psPrev;

    MESSAGE* psCurr = psPrev = NULL;
    switch (msg->type)
    {
      case MSG_CAMPAIGN:
        /*add it before the first mission/research/prox message */
        for (psCurr = list[player]; psCurr != NULL; psCurr = psCurr->psNext)
        {
          if (psCurr->type == MSG_MISSION OR psCurr->type == MSG_RESEARCH OR psCurr->type == MSG_PROXIMITY)
            break;
          psPrev = psCurr;
        }
        if (psPrev)
        {
          psPrev->psNext = msg;
          msg->psNext = psCurr;
        }
        else
        {
          //must be top of list
          psPrev = list[player];
          list[player] = msg;
          msg->psNext = psPrev;
        }
        break;
      case MSG_MISSION:
        /*add it before the first research/prox message */
        for (psCurr = list[player]; psCurr != NULL; psCurr = psCurr->psNext)
        {
          if (psCurr->type == MSG_RESEARCH OR psCurr->type == MSG_PROXIMITY)
            break;
          psPrev = psCurr;
        }
        if (psPrev)
        {
          psPrev->psNext = msg;
          msg->psNext = psCurr;
        }
        else
        {
          //must be top of list
          psPrev = list[player];
          list[player] = msg;
          msg->psNext = psPrev;
        }
        break;
      case MSG_RESEARCH:
      case MSG_PROXIMITY:
        /*add it to the bottom of the list */
        for (psCurr = list[player]; psCurr->psNext != NULL; psCurr = psCurr->psNext) {}
        psCurr->psNext = msg;
        msg->psNext = NULL;
        break;
    }
  }
}

/* Remove a message from the list 
 * list is a pointer to the message list
 * del is a pointer to the message to remove
*/
#define REMOVEMSG(list, heap, del, player) \
	ASSERT((PTRVALID(del, sizeof(MESSAGE)), \
		"removeMessage: Invalid message pointer")); \
	if (list[player] == del) \
	{ \
		list[player] = list[player]->psNext; \
		HEAP_FREE(heap, del); \
	} \
	else \
	{ \
		MESSAGE *psPrev = NULL, *psCurr; \
		for(psCurr = list[player]; (psCurr != del) && (psCurr != NULL); \
			psCurr = psCurr->psNext) \
		{ \
			psPrev = psCurr; \
		} \
		ASSERT((psCurr != NULL, \
			"removeMessage: message not found")); \
		if (psCurr != NULL) \
		{ \
			psPrev->psNext = psCurr->psNext; \
			HEAP_FREE(heap, del); \
		} \
	}

#define RELEASEALLMSG(list, heap) \
	{ \
		UDWORD	i; \
		MESSAGE	*psCurr, *psNext; \
		for(i=0; i<MAX_PLAYERS; i++) \
		{ \
			for(psCurr = list[i]; psCurr != NULL; psCurr = psNext) \
			{ \
		 		psNext = psCurr->psNext; \
				HEAP_FREE(heap, psCurr); \
			} \
			list[i] = NULL; \
		} \
	}

BOOL messageInitVars(void)
{
  psMsgHeap = NULL;
  psProxDispHeap = NULL;
  psViewDataHeap = NULL;
  msgID = 0;
  currentNumProxDisplays = 0;

  for (int i = 0; i < MAX_PLAYERS; i++)
  {
    apsMessages[i] = NULL;
    apsProxDisp[i] = NULL;
  }

  pProximityMsgIMD = NULL;

  return TRUE;
}

//allocates the viewdata heap
BOOL initViewData(void)
{
  //initialise the viewData heap - needs to be done before the data is loaded
  if (!HEAP_CREATE(&psViewDataHeap, sizeof(VIEWDATA), VIEWDATA_INIT, VIEWDATA_EXT))
    return FALSE;
  return TRUE;
}

//destroys the viewdata heap
void viewDataHeapShutDown(void) { HEAP_DESTROY(psViewDataHeap); }

/*Add a message to the list */
MESSAGE* addMessage(const UDWORD msgType, const BOOL proxPos, const UDWORD player)
{
  MESSAGE* psMsgToAdd = NULL;

  //first create a message of the required type
  CREATE_MSG(psMsgHeap, &psMsgToAdd, msgType);
  if (!psMsgToAdd)
    return NULL;

  //then add to the players' list
  add_msg(apsMessages, psMsgToAdd, player);

  //initialise the message data
  psMsgToAdd->player = player;
  psMsgToAdd->pViewData = NULL;
  psMsgToAdd->read = FALSE;

  //add a proximity display
  if (msgType == MSG_PROXIMITY)
    addProximityDisplay(psMsgToAdd, proxPos, player);

  return psMsgToAdd;
}

/* adds a proximity display - holds varaibles that enable the message to be 
 displayed in the Intelligence Screen*/
void addProximityDisplay(MESSAGE* psMessage, const BOOL proxPos, const UDWORD player)
{
  PROXIMITY_DISPLAY* psToAdd;

  //create the proximity display
  if (HEAP_ALLOC(psProxDispHeap, &psToAdd))
  {
    if (proxPos)
      psToAdd->type = POS_PROXOBJ;
    else
      psToAdd->type = POS_PROXDATA;
    psToAdd->psMessage = psMessage;
    psToAdd->screenX = 0;
    psToAdd->screenY = 0;
    psToAdd->screenR = 0;
    psToAdd->player = player;
    psToAdd->timeLastDrawn = 0;
    psToAdd->frameNumber = 0;
    psToAdd->selected = FALSE;
    psToAdd->strobe = 0;
  }

  //now add it to the top of the list
  psToAdd->psNext = apsProxDisp[player];
  apsProxDisp[player] = psToAdd;

  //add a button to the interface
  intAddProximityButton(psToAdd, currentNumProxDisplays);
  currentNumProxDisplays++;
}

/*remove a message */
void removeMessage(MESSAGE* psDel, const UDWORD player)
{
  if (psDel->type == MSG_PROXIMITY)
    removeProxDisp(psDel, player);
  REMOVEMSG(apsMessages, psMsgHeap, psDel, player);
}

/* remove a proximity display */
void removeProxDisp(const MESSAGE* psMessage, const UDWORD player)
{
  PROXIMITY_DISPLAY* psCurr;

  //find the proximity display for this message
  if (apsProxDisp[player]->psMessage == psMessage)
  {
    psCurr = apsProxDisp[player];
    apsProxDisp[player] = apsProxDisp[player]->psNext;
    intRemoveProximityButton(psCurr);
    HEAP_FREE(psProxDispHeap, psCurr);
  }
  else
  {
    PROXIMITY_DISPLAY* psPrev = apsProxDisp[player];
    for (psCurr = apsProxDisp[player]; psCurr != NULL; psCurr = psCurr->psNext)
    {
      //compare the pointers
      if (psCurr->psMessage == psMessage)
      {
        psPrev->psNext = psCurr->psNext;
        intRemoveProximityButton(psCurr);
        HEAP_FREE(psProxDispHeap, psCurr);
        break;
      }
      psPrev = psCurr;
    }
  }
}

/* Remove all Messages*/
void freeMessages(void)
{
  releaseAllProxDisp();
  RELEASEALLMSG(apsMessages, psMsgHeap);
}

/* removes all the proximity displays */
void releaseAllProxDisp(void)
{
  PROXIMITY_DISPLAY* psNext;

  for (UDWORD player = 0; player < MAX_PLAYERS; player++)
  {
    for (PROXIMITY_DISPLAY* psCurr = apsProxDisp[player]; psCurr != NULL; psCurr = psNext)
    {
      psNext = psCurr->psNext;
      //remove message associated with this display
      removeMessage(psCurr->psMessage, player);
      //HEAP_FREE(psProxDispHeap, psCurr);
    }
    apsProxDisp[player] = NULL;
  }
  //re-initialise variables
  currentNumProxDisplays = 0;
}

/* Initialise the message heaps */
BOOL initMessage(void)
{
#ifdef VIDEO_TEST
	MESSAGE *psMessage;
#endif

  //set up the imd used for proximity messages
  pProximityMsgIMD = (iIMDShape*)resGetData("IMD", "arrow.pie");
  if (pProximityMsgIMD == NULL)
  {
    DBERROR(("Unable to load Proximity Message PIE"));
    return FALSE;
  }

  //initialise the tutorial message - only used by scripts
  /*tutorialMessage.id = msgID;
  tutorialMessage.type = MSG_TUTORIAL;
  tutorialMessage.pViewData = NULL;
  tutorialMessage.read = FALSE;
  tutorialMessage.player = MAX_PLAYERS + 1;
  tutorialMessage.psNext = NULL;*/

  if (!HEAP_CREATE(&psMsgHeap, sizeof(MESSAGE), MESSAGE_INIT, MESSAGE_EXT))
    return FALSE;

  //initialise the proximity display heap
  if (!HEAP_CREATE(&psProxDispHeap, sizeof(PROXIMITY_DISPLAY), PROXDISP_INIT, PROXDISP_EXT))
    return FALSE;

  //JPS add message to get on screen video
#ifdef VIDEO_TEST
    //mission
	psMessage = addMessage(MSG_MISSION, FALSE, 0);
	if (psMessage)
	{
		psMessage->pViewData = (MSG_VIEWDATA *)getViewData("MB1A_MSG");
	}
    //campaign
	psMessage = addMessage(MSG_CAMPAIGN, FALSE, 0);
	if (psMessage)
	{
		psMessage->pViewData = (MSG_VIEWDATA *)getViewData("CMB1_MSG");
	}
#endif

  return TRUE;
}

BOOL addToViewDataList(VIEWDATA* psViewData, const UBYTE numData)
{
  VIEWDATA_LIST* psAdd;

  if (HEAP_ALLOC(psViewDataHeap, (void**)&psAdd))
  {
    psAdd->psViewData = psViewData;
    psAdd->numViewData = numData;
    //add to top of list
    psAdd->psNext = apsViewData;
    apsViewData = psAdd;
    return TRUE;
  }
  return FALSE;
}

/*load the view data for the messages from the file */
VIEWDATA* loadViewData(const char* pViewMsgData, const UDWORD bufferSize)
{
  int cnt;
  UDWORD id, dataInc, numFrames, count, count2;
  VIEW_RESEARCH* psViewRes;
  VIEW_REPLAY* psViewReplay;
  STRING name[MAX_STR_LENGTH], imdName[MAX_NAME_SIZE], string[MAX_STR_LENGTH], imdName2[MAX_NAME_SIZE];
  STRING audioName[MAX_STR_LENGTH];
  SDWORD LocX, LocY, LocZ, proxType, audioID;

  //keep the start so we release it at the end
  //pData = pViewMsgData;

  UDWORD numData = numCR((UBYTE*)pViewMsgData, bufferSize);
  if (numData > UBYTE_MAX)
  {
    DBERROR(("loadViewData: Didn't expect 256 viewData messages!"));
    return NULL;
  }

  //allocate space for the data
  VIEWDATA* psViewData = MALLOC(numData * sizeof(VIEWDATA));
  if (psViewData == NULL)
  {
    DBERROR(("Unable to allocate memory for viewdata"));
    return NULL;
  }

  //add to array list
  addToViewDataList(psViewData, (UBYTE)numData);

  //psViewData = asViewData;
  //save so can pass the value back
  VIEWDATA* pData = psViewData;

  for (UDWORD i = 0; i < numData; i++)
  {
    UDWORD numText;

    memset(psViewData, 0, sizeof(VIEWDATA));

    name[0] = '\0';

    //read the data into the storage - the data is delimeted using comma's
    sscanf(pViewMsgData, "%[^','],%d,%n", &name, &numText, &cnt);
    pViewMsgData += cnt;

    //check not loading up too many text strings
    if (numText > MAX_DATA)
    {
      DBERROR(("loadViewData: too many text strings for %s", psViewData->pName));
      return NULL;
    }
    psViewData->numText = (UBYTE)numText;

    //allocate storage for the name
    psViewData->pName = (STRING*)MALLOC((strlen(name))+1);
    if (psViewData->pName == NULL)
    {
      DBERROR(("ViewData Name - Out of memory"));
      return NULL;
    }
    strcpy(psViewData->pName, name);

    //allocate space for text strings
    if (psViewData->numText)
      psViewData->ppTextMsg = (STRING**)MALLOC(psViewData->numText * sizeof(STRING *));

    //read in the data for the text strings
    for (dataInc = 0; dataInc < psViewData->numText; dataInc++)
    {
      name[0] = '\0';
      sscanf(pViewMsgData, "%[^','],%n", &name, &cnt);
      pViewMsgData += cnt;

      //get the ID for the string
      if (!strresGetIDNum(psStringRes, name, &id))
      {
        DBERROR(("Cannot find the view data string id %s ", name));
        return NULL;
      }
      //get the string from the id
      psViewData->ppTextMsg[dataInc] = strresGetString(psStringRes, id);
    }

    sscanf(&pViewMsgData, "%d,%n", &psViewData->type, &cnt);
    pViewMsgData += cnt;

    //allocate data according to type
    switch (psViewData->type)
    {
      case VIEW_RES:
        psViewData->pData = (VIEW_RESEARCH*)MALLOC(sizeof(VIEW_RESEARCH));
        if (psViewData->pData == NULL)
        {
          DBERROR(("Unable to allocate memory"));
          return NULL;
        }
        imdName[0] = '\0';
        imdName2[0] = '\0';
        string[0] = '\0';
        audioName[0] = '\0';

        sscanf(pViewMsgData, "%[^','],%[^','],%[^','],%[^','],%d,%n", &imdName, &imdName2, &string, &audioName, &numFrames, &cnt);
        pViewMsgData += cnt;

        psViewRes = (VIEW_RESEARCH*)psViewData->pData;
        psViewRes->pIMD = (iIMDShape*)resGetData("IMD", imdName);
        if (psViewRes->pIMD == NULL)
        {
          DBERROR(("Cannot find the PIE for message %s", name));
          return NULL;
        }
        if (strcmp(imdName2, "0"))
        {
          psViewRes->pIMD2 = (iIMDShape*)resGetData("IMD", imdName2);
          if (psViewRes->pIMD2 == NULL)
          {
            DBERROR(("Cannot find the 2nd PIE for message %s", name));
            return NULL;
          }
        }
        else
          psViewRes->pIMD2 = NULL;
        strcpy(psViewRes->sequenceName, string);
        //get the audio text string
        if (strcmp(audioName, "0"))
        {
          //allocate space
          psViewRes->pAudio = (STRING*)MALLOC(strlen(audioName) + 1);
          if (psViewRes->pAudio == NULL)
          {
            DBERROR(("loadViewData - Out of memory"));
            return NULL;
          }
          strcpy(psViewRes->pAudio, audioName);
        }
        else
          psViewRes->pAudio = NULL;
        //this is for the PSX only
        psViewRes->numFrames = (UWORD)numFrames;
        break;
      case VIEW_RPL:
      case VIEW_RPLX:
        // This is now also used for the stream playing on the PSX 
        // NOTE: on the psx the last entry (audioID) is used as the number of frames in the stream
        psViewData->pData = (VIEW_REPLAY*)MALLOC(sizeof(VIEW_REPLAY));
        if (psViewData->pData == NULL)
        {
          DBERROR(("Unable to allocate memory"));
          return NULL;
        }
        psViewReplay = (VIEW_REPLAY*)psViewData->pData;

        //read in number of sequences for this message
        sscanf(pViewMsgData, "%d,%n", &count, &cnt);
        pViewMsgData += cnt;

        if (count > MAX_DATA)
        {
          DBERROR(("loadViewData: too many sequence for %s", psViewData->pName));
          return NULL;
        }

        psViewReplay->numSeq = (UBYTE)count;

        //allocate space for the sequences
        psViewReplay->pSeqList = (SEQ_DISPLAY*)MALLOC(psViewReplay->numSeq * sizeof(SEQ_DISPLAY));

        //read in the data for the sequences
        for (dataInc = 0; dataInc < psViewReplay->numSeq; dataInc++)
        {
          name[0] = '\0';
          //load extradat for extended type only
          if (psViewData->type == VIEW_RPL)
          {
            sscanf(pViewMsgData, "%[^','],%d,%n", &name, &count, &cnt);
            pViewMsgData += cnt;

            if (count > MAX_DATA)
            {
              DBERROR(("loadViewData: too many strings for %s", psViewData->pName));
              return NULL;
            }
            psViewReplay->pSeqList[dataInc].numText = (UBYTE)count;
            //set the flag to default
            psViewReplay->pSeqList[dataInc].flag = 0;
          }
          else //extended type
          {
            sscanf(pViewMsgData, "%[^','],%d,%d,%n", &name, &count, &count2, &cnt);
            pViewMsgData += cnt;

            if (count > MAX_DATA)
            {
              DBERROR(("loadViewData: invalid video playback flag %s", psViewData->pName));
              return NULL;
            }
            psViewReplay->pSeqList[dataInc].flag = (UBYTE)count;
            //check not loading up too many text strings
            if (count2 > MAX_DATA)
            {
              DBERROR(("loadViewData: too many text strings for seq for %s", psViewData->pName));
              return NULL;
            }
            psViewReplay->pSeqList[dataInc].numText = (UBYTE)count2;
          }
          strcpy(psViewReplay->pSeqList[dataInc].sequenceName, name);

          //get the text strings for this sequence - if any
          //allocate space for text strings
          if (psViewReplay->pSeqList[dataInc].numText)
          {
            psViewReplay->pSeqList[dataInc].ppTextMsg = (STRING**)MALLOC(
              psViewReplay->pSeqList[dataInc].numText * sizeof(STRING *));
          }
          //read in the data for the text strings
          for (UDWORD seqInc = 0; seqInc < psViewReplay->pSeqList[dataInc].numText; seqInc++)
          {
            name[0] = '\0';
            sscanf(pViewMsgData, "%[^','],%n", &name, &cnt);
            pViewMsgData += cnt;

            //get the ID for the string
            if (!strresGetIDNum(psStringRes, name, &id))
            {
              DBERROR(("Cannot find the view data string id %s ", name));
              return NULL;
            }
#ifdef _WIN32
            //get the string from the id
            psViewReplay->pSeqList[dataInc].ppTextMsg[seqInc] = strresGetString(psStringRes, id);
#else
				// Playstation version stored the hashname and resolves it later 
				// This is because we have to load the researchstrings
					psViewReplay->pSeqList[dataInc].ppTextMsg[seqInc] = (STRING*)HashString(name);
#endif
          }
          //get the audio text string
          sscanf(pViewMsgData, "%[^','], %d,%n", &audioName, &count, &cnt);
          pViewMsgData += cnt;

          ASSERT((count < UWORD_MAX, "loadViewData: numFrames too high for ", name));

          psViewReplay->pSeqList[dataInc].numFrames = (UWORD)count;

          if (strcmp(audioName, "0"))
          {
            //allocate space
            psViewReplay->pSeqList[dataInc].pAudio = (STRING*)MALLOC(strlen(audioName) + 1);
            if (psViewReplay->pSeqList[dataInc].pAudio == NULL)
            {
              DBERROR(("loadViewData - Out of memory"));
              return NULL;
            }
            strcpy(psViewReplay->pSeqList[dataInc].pAudio, audioName);
          }
          else
            psViewReplay->pSeqList[dataInc].pAudio = NULL;
        }
        psViewData->type = VIEW_RPL;//no longer need to know if it is extended type
        break;

      case VIEW_PROX:
        psViewData->pData = (VIEW_PROXIMITY*)MALLOC(sizeof(VIEW_PROXIMITY));
        if (psViewData->pData == NULL)
        {
          DBERROR(("Unable to allocate memory"));
          return NULL;
        }

#ifdef _WIN32
        audioName[0] = '\0';
        sscanf(pViewMsgData, "%d,%d,%d,%[^','],%d%n", &LocX, &LocY, &LocZ, &audioName, &proxType, &cnt);
        pViewMsgData += cnt;

        //allocate audioID
        if (strcmp(audioName, "0") == 0)
          audioID = NO_SOUND;
        else
        {
          if (audioID_GetIDFromStr(audioName, &audioID) == FALSE)
          {
            DBERROR(("loadViewData: couldn't get ID %d for weapon sound %s", audioID, audioName));
            return FALSE;
          }

          if (((audioID < 0) || (audioID >= ID_MAX_SOUND)) && (audioID != NO_SOUND))
          {
            DBERROR(("Invalid Weapon Sound ID - %d for weapon %s", audioID, audioName));
            return FALSE;
          }
        }
#else
			sscanf(pViewMsgData, "%d,%d,%d,%d,%d", &LocX, &LocY, &LocZ, 
				&audioID,&proxType);
#ifdef _DEBUG
			if ( ((audioID < 0) || (audioID >= ID_MAX_SOUND)) &&
				 (audioID != NO_SOUND) )
			{
				DBERROR(("Invalid Proximity message Sound ID - %d for message %s", 
						audioID, audioName));
				return FALSE;
			}
#endif
#endif

        ((VIEW_PROXIMITY*)psViewData->pData)->audioID = audioID;

        if (LocX < 0)
        {
          ASSERT((FALSE, "loadViewData: Negative X coord for prox message - %s",name));
          return NULL;
        }
        ((VIEW_PROXIMITY*)psViewData->pData)->x = (UDWORD)LocX;
        if (LocY < 0)
        {
          ASSERT((FALSE, "loadViewData: Negative Y coord for prox message - %s",name));
          return NULL;
        }
        ((VIEW_PROXIMITY*)psViewData->pData)->y = (UDWORD)LocY;
        if (LocZ < 0)
        {
          ASSERT((FALSE, "loadViewData: Negative Z coord for prox message - %s",name));
          return NULL;
        }
        ((VIEW_PROXIMITY*)psViewData->pData)->z = (UDWORD)LocZ;

        if (proxType > PROX_TYPES)
        {
          //printf("proxType %d > %d\n",proxType,PROX_TYPES);
          ASSERT((FALSE, "Invalid proximity message sub type - %s", name));
          return NULL;
        }
        ((VIEW_PROXIMITY*)psViewData->pData)->proxType = proxType;
        break;
      default: DBERROR(("Unknown ViewData type"));
        return NULL;
    }
    //increment the pointer to the start of the next record
    pViewMsgData = strchr(pViewMsgData, '\n') + 1;
    //increment the list to the start of the next storage block
    psViewData++;
  }
  //	FREE(pData);

  //return TRUE;
  return pData;
}

/*get the view data identified by the name */
VIEWDATA* getViewData(STRING* pName)
{
  //VIEWDATA		*psViewData;// = asViewData;
  //UDWORD			i;

  ASSERT((strlen(pName)< MAX_STR_SIZE,"getViewData: verbose message name"));

  for (VIEWDATA_LIST* psList = apsViewData; psList != NULL; psList = psList->psNext)
  {
    for (UBYTE i = 0; i < psList->numViewData; i++)
    {
      //compare the strings
      if (!strcmp(psList->psViewData[i].pName, pName))
      {
        //return psViewData;
        return &psList->psViewData[i];
      }
    }
  }

  DBERROR(("Unable to find viewdata for message %s", pName));
  return NULL;
}

/* Release the message heaps */
BOOL messageShutdown(void)
{
  freeMessages();
  HEAP_DESTROY(psMsgHeap);
  HEAP_DESTROY(psProxDispHeap);

  return TRUE;
}

/* Release the viewdata memory */
void viewDataShutDown(VIEWDATA* psViewData)
{
  VIEWDATA_LIST* psList;
  //VIEWDATA		*psData;// = asViewData;
  //UDWORD		inc, numData;

  VIEWDATA_LIST* psPrev = apsViewData;

  for (psList = apsViewData; psList != NULL; psList = psList->psNext)
  {
    if (psList->psViewData == psViewData)
    {
      for (UBYTE i = 0; i < psList->numViewData; i++)
      {
        psViewData = &psList->psViewData[i];

        //check for any messages using this viewdata
        checkMessages((MSG_VIEWDATA*)psViewData);

        FREE(psViewData->pName);
        //free the space allocated for the text messages
        if (psViewData->numText) { FREE(psViewData->ppTextMsg); }

        //free the space allocated for multiple sequences
        if (psViewData->type == VIEW_RPL)
        {
          VIEW_REPLAY* psViewReplay = psViewData->pData;
          if (psViewReplay->numSeq)
          {
            for (UDWORD seqInc = 0; seqInc < psViewReplay->numSeq; seqInc++)
            {
              //free the space allocated for the text messages
              if (psViewReplay->pSeqList[seqInc].numText) { FREE(psViewReplay->pSeqList[seqInc].ppTextMsg); }
              if (psViewReplay->pSeqList[seqInc].pAudio) { FREE(psViewReplay->pSeqList[seqInc].pAudio); }
            }
            FREE(psViewReplay->pSeqList);
          }
        }
        else if (psViewData->type == VIEW_RES)
        {
          VIEW_RESEARCH* psViewRes = psViewData->pData;
          if (psViewRes->pAudio) { FREE(psViewRes->pAudio); }
        }
        FREE(psViewData->pData);
      }
      FREE(psList->psViewData);
      //remove viewData list from the heap
      if (psList == apsViewData)
      {
        apsViewData = psList->psNext;
        HEAP_FREE(psViewDataHeap, psList);
      }
      else
      {
        psPrev->psNext = psList->psNext;
        HEAP_FREE(psViewDataHeap, psList);
      }
      break;
    }
  }
  psPrev = psList;
}

/* Looks through the players list of messages to find one with the same viewData 
pointer and which is the same type of message - used in scriptFuncs */
MESSAGE* findMessage(const MSG_VIEWDATA* pViewData, const MESSAGE_TYPE type, const UDWORD player)
{
  for (MESSAGE* psCurr = apsMessages[player]; psCurr != NULL; psCurr = psCurr->psNext)
  {
    if (psCurr->type == type AND psCurr->pViewData == pViewData)
      return psCurr;
  }

  //not found the message so return NULL
  return NULL;
}

/* 'displays' a proximity display*/
void displayProximityMessage(const PROXIMITY_DISPLAY* psProxDisp)
{
  if (psProxDisp->type == POS_PROXDATA)
  {
    VIEWDATA* psViewData = (VIEWDATA*)psProxDisp->psMessage->pViewData;

    //display text - if any
    if (psViewData->ppTextMsg)
      addConsoleMessage(psViewData->ppTextMsg[0], DEFAULT_JUSTIFY);

    //play message - if any
    VIEW_PROXIMITY* psViewProx = psViewData->pData;
    if (psViewProx->audioID != NO_AUDIO_MSG)
      audio_QueueTrackPos(psViewProx->audioID, psViewProx->x, psViewProx->y, psViewProx->z);
  }
  else if (psProxDisp->type == POS_PROXOBJ)
  {
    ASSERT(( ((BASE_OBJECT *)psProxDisp->psMessage->pViewData)->type == OBJ_FEATURE, "displayProximityMessage: invalid feature" ));

    FEATURE* psFeature = (FEATURE*)psProxDisp->psMessage->pViewData;
    if (psFeature->psStats->subType == FEAT_OIL_RESOURCE)
    {
      //play default audio message for oil resource
      audio_QueueTrackPos(ID_SOUND_RESOURCE_HERE, psFeature->x, psFeature->y, psFeature->z);
    }
    else if (psFeature->psStats->subType == FEAT_GEN_ARTE)
    {
      //play default audio message for artefact
      audio_QueueTrackPos(ID_SOUND_ARTIFACT, psFeature->x, psFeature->y, psFeature->z);
    }
  }

  //set the read flag
  psProxDisp->psMessage->read = TRUE;
}

/*void storeProximityScreenCoords(MESSAGE *psMessage, SDWORD x, SDWORD y)
{
	PROXIMITY_DISPLAY		*psProxDisp = NULL;

	psProxDisp = getProximityDisplay(psMessage);
	if (psProxDisp)
	{
		psProxDisp->screenX = x;
		psProxDisp->screenY = y;
	}
	else
	{
		ASSERT((FALSE, "Unable to find proximity display"));
	}
}*/

PROXIMITY_DISPLAY* getProximityDisplay(const MESSAGE* psMessage)
{
  if (apsProxDisp[psMessage->player]->psMessage == psMessage)
    return apsProxDisp[psMessage->player];
  for (PROXIMITY_DISPLAY* psCurr = apsProxDisp[psMessage->player]; psCurr != NULL; psCurr = psCurr->psNext)
  {
    if (psCurr->psMessage == psMessage)
      return psCurr;
  }
  return NULL;
}

//check for any messages using this viewdata and remove them
//void checkMessages(VIEWDATA *psViewData)
void checkMessages(const MSG_VIEWDATA* psViewData)
{
  MESSAGE* psNext;

  for (UDWORD i = 0; i < MAX_PLAYERS; i++)
  {
    for (MESSAGE* psCurr = apsMessages[i]; psCurr != NULL; psCurr = psNext)
    {
      psNext = psCurr->psNext;
      if (psCurr->pViewData == psViewData)
        removeMessage(psCurr, i);
    }
  }
}

//add proximity messages for all untapped VISIBLE oil resources
void addOilResourceProximities(void)
{
  //look thru the features to find oil resources
  for (FEATURE* psFeat = apsFeatureLists[0]; psFeat != NULL; psFeat = psFeat->psNext)
  {
    if (psFeat->psStats->subType == FEAT_OIL_RESOURCE)
    {
      //check to see if the feature is visible to the selected player
      if (psFeat->visible[selectedPlayer])
      {
        //if there isn't an oil derrick built on it
        if (!TILE_HAS_STRUCTURE(mapTile(psFeat->x >> TILE_SHIFT, psFeat->y >> TILE_SHIFT)))
        {
          //add a proximity message
          MESSAGE* psMessage = addMessage(MSG_PROXIMITY, TRUE, selectedPlayer);
          if (psMessage)
            psMessage->pViewData = (MSG_VIEWDATA*)psFeat;
        }
      }
    }
  }
}

#ifdef PSX

void PlayAllMessages(void)
{
	VIEWDATA_LIST *CurrentMessage;
	STRING String[256];

// Now we loop through all the messages in order

	DBPRINTF(("Starting messages\n"));
	CurrentMessage=apsViewData;

	while(CurrentMessage!=NULL)
	{
		UDWORD MessageCnt;
		UDWORD Message;

		 MessageCnt=CurrentMessage->numViewData;
		 for (Message=0;Message<MessageCnt;Message++)
		 {
			VIEWDATA *mess;
			MESSAGE psMessage;


			mess=&CurrentMessage->psViewData[Message];
#ifdef PSX
			sprintf(String,"Message %d of %d [%s] type=%d\n",Message,MessageCnt-1,mess->pName, mess->type);
			prnt(1,String,0,0);
#endif

			psMessage.type=MSG_MISSION;
			psMessage.pViewData=mess;
			psMessage.psNext=NULL;
			StartMessageSequences(&psMessage,TRUE);
			seq_WaitSequenceListEmpty();
			
		 }														 


		CurrentMessage=CurrentMessage->psNext;
	}

}

#endif
