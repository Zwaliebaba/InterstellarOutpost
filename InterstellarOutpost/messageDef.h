#pragma once

#include "Deliverance.h"
#include "StructureDef.h"

enum MESSAGE_TYPE  
{
  MSG_RESEARCH,		 
  MSG_CAMPAIGN,		 
  MSG_MISSION,	 
  MSG_PROXIMITY,		 

  MSG_TYPES,
};

enum VIEW_TYPE 
{
  VIEW_RES,		 
  VIEW_RPL,			 
  VIEW_PROX,		 
  VIEW_RPLX,			 

  VIEW_TYPES,
};

enum PROX_TYPE
{
  PROX_ENEMY,				 
  PROX_RESOURCE,		 
  PROX_ARTEFACT,		 

  PROX_TYPES,
};

// info required to view an object in Intelligence screen
struct VIEW_RESEARCH
{
  struct iIMDShape* pIMD;
  struct iIMDShape* pIMD2;				//allows base plates and turrets to be drawn as well
  STRING sequenceName[MAX_STR_LENGTH];	//which windowed flic to display
  STRING* pAudio;						/*name of audio track to play (for this seq)*/
  UWORD numFrames;					
};

using SEQ_DISPLAY = struct _seq_display
{
  STRING sequenceName[MAX_STR_LENGTH];

  UBYTE flag;			//flag data to control video playback 1 = loop till audio finish 
  UBYTE numText;		//the number of textmessages associated with 
  //this sequence
  STRING** ppTextMsg;	//Pointer to text messages - if any
  STRING* pAudio;		/*name of audio track to play (for this seq)*/
  UWORD numFrames;		
};

//info required to view a flic in Intelligence Screen
struct VIEW_REPLAY
{
  UBYTE numSeq;
  SEQ_DISPLAY* pSeqList;
};

// info required to view a proximity message
using VIEW_PROXIMITY = struct _view_proximity
{
  UDWORD x;			//world coords for position of Proximity message
  UDWORD y;
  UDWORD z;
  PROX_TYPE proxType;
  SDWORD audioID;	/*ID of the audio track to play - if any */
};

using VIEWDATA = struct _viewdata
{
  STRING* pName;		//name ID of the message - used for loading in and identifying
  VIEW_TYPE type;		//the type of view
  UBYTE numText;	//the number of textmessages associated with this data
  STRING** ppTextMsg;	//Pointer to text messages - if any
  void* pData;		/*the data required to view - either a 
							  VIEW_RESEARCH, VIEW_PROXIMITY or VIEW_REPLAY*/
};

using MSG_VIEWDATA = void*;

//base structure for each message
struct MESSAGE
{
  MESSAGE_TYPE type;					//The type of message 
  UDWORD id;						//ID number of the message
  MSG_VIEWDATA* pViewData;				//Pointer to view data - if any - should be some!
  BOOL read;					//flag to indicate whether message has been read
  UDWORD player;					//which player this message belongs to

  MESSAGE* psNext;				//pointer to the next in the list
};

//used to display the proximity messages
struct PROXIMITY_DISPLAY : public OBJECT_POSITION
{
  MESSAGE* psMessage;				//message associated with this 'button'
  UDWORD radarX;					//Used to store the radar coords - if to be drawn
  UDWORD radarY;
  UDWORD timeLastDrawn;			//stores the time the 'button' was last drawn for animation
  UDWORD strobe;					//id of image last used
  UDWORD buttonID;				//id of the button for the interface
  PROXIMITY_DISPLAY* psNext;	//pointer to the next in the list
};

//used to display the text messages in 3D view of the Intel display
struct TEXT_DISPLAY
{
  UDWORD totalFrames;			//number of frames for whole message to be displayed
  UDWORD startTime;				//time started text display
  UDWORD font;					//id of which font to use
  UWORD fontColour;				//colour number
  STRING text[MAX_STR_LENGTH - 1];	//storage to hold the currently displayed text
};

struct VIEWDATA_LIST
{
  VIEWDATA* psViewData;	//array of data
  UBYTE numViewData;	//number in array
  struct VIEWDATA_LIST* psNext;		//next array of data
};

