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
  VIEW_RES = 0,		 
  VIEW_PROX = 2,

  VIEW_TYPES = 4,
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
  char sequenceName[MAX_STR_LENGTH];	//which windowed flic to display
  char* pAudio;						/*name of audio track to play (for this seq)*/
  uint16_t numFrames;					
};

// info required to view a proximity message
struct VIEW_PROXIMITY
{
  uint32_t x;			//world coords for position of Proximity message
  uint32_t y;
  uint32_t z;
  PROX_TYPE proxType;
  int32_t audioID;	/*ID of the audio track to play - if any */
};

struct VIEWDATA
{
  char* pName;		//name ID of the message - used for loading in and identifying
  VIEW_TYPE type;		//the type of view
  uint8_t numText;	//the number of textmessages associated with this data
  char** ppTextMsg;	//Pointer to text messages - if any
  void* pData;		/*the data required to view - either a VIEW_RESEARCH, VIEW_PROXIMITY*/
};

using MSG_VIEWDATA = void*;

//base structure for each message
struct MESSAGE
{
  MESSAGE_TYPE type;					//The type of message 
  uint32_t id;						//ID number of the message
  MSG_VIEWDATA* pViewData;				//Pointer to view data - if any - should be some!
  bool read;					//flag to indicate whether message has been read
  uint32_t player;					//which player this message belongs to

  MESSAGE* psNext;				//pointer to the next in the list
};

//used to display the proximity messages
struct PROXIMITY_DISPLAY : public OBJECT_POSITION
{
  MESSAGE* psMessage;				//message associated with this 'button'
  uint32_t radarX;					//Used to store the radar coords - if to be drawn
  uint32_t radarY;
  uint32_t timeLastDrawn;			//stores the time the 'button' was last drawn for animation
  uint32_t strobe;					//id of image last used
  uint32_t buttonID;				//id of the button for the interface
  PROXIMITY_DISPLAY* psNext;	//pointer to the next in the list
};

//used to display the text messages in 3D view of the Intel display
struct TEXT_DISPLAY
{
  uint32_t totalFrames;			//number of frames for whole message to be displayed
  uint32_t startTime;				//time started text display
  uint32_t font;					//id of which font to use
  uint16_t fontColour;				//colour number
  char text[MAX_STR_LENGTH - 1];	//storage to hold the currently displayed text
};

struct VIEWDATA_LIST
{
  VIEWDATA* psViewData;	//array of data
  uint8_t numViewData;	//number in array
  struct VIEWDATA_LIST* psNext;		//next array of data
};

