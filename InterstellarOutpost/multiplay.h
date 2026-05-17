#pragma once

#include "FeatureDef.h"
#include "FunctionDef.h"
#include "Group.h"

// Different Message Structures allowed to be sent between players. 
// Each message must have type = to one of these.
using MESSAGE_TYPES = enum _msgtype
{
  NET_DROID,				//0 a new droid
  NET_DROIDINFO,			//1 update a droid order.
  NET_DROIDDEST,			//2 issue a droid destruction
  NET_DROIDMOVE,			//3 move a droid, don't change anything else though..
  NET_GROUPORDER,			//4 order a group of droids.
  NET_TEMPLATE,			//5 a new template
  NET_TEMPLATEDEST,		//6 remove template
  NET_FEATUREDEST,		//7 destroy a game feature.
  NET_PING,				//8 ping players.
  NET_CHECK_DROID,		//9 check & update bot position and damage.
  NET_CHECK_STRUCT,		//10 check & update struct damage.
  NET_CHECK_POWER,		//11 power levels for a player.
  NET_VERSION,			//12 VERSION data
  NET_BUILD,				//13 build a new structure
  NET_STRUCTDEST,			//14 specify a strucutre to destroy
  NET_BUILDFINISHED,		//15 a building is complete.
  NET_RESEARCH,			//16 Research has been completed.
  NET_TEXTMSG,			//17 A simple text message between machines.
  NET_LEAVING,			//18 A player is leaving, (nicely)
  NET_REQUESTDROID,		//19 a message has been recvd for an unknown droid, request the droid to resolve issues.

  // JOINING TYPES. these msgs are used when a player joins a game in progress.
  NET_PLAYERCOMPLETE,		//20 All Setup information about player x has been sent
  NET_REQUESTPLAYER,		//21 NOTUSED please send me info about a player 
  NET_STRUCT,				//22 a complete structure
  NET_WHOLEDROID,			//23 a complete droid
  NET_FEATURES,			//24 information regarding features.			
  NET_PLAYERRESPONDING,	//25 computer that sent this is now playing warzone!

  // RECENT TYPES
  NET_OPTIONS,			//26 welcome a player to a game.
  NET_KICK,				//27 kick a player .
  NET_SECONDARY,			//28 set a droids secondary order

  NET_FIREUP,				//29 campaign game has started, we can go too.. Shortcut message, not to be used in dmatch.
  NET_ALLIANCE,			//30 alliance data.
  NET_GIFT,				//31 a luvly gift between players.
  NET_DEMOLISH,			//32 a demolish is complete.
  NET_COLOURREQUEST,		//33 player requests a colour change.
  NET_ARTIFACTS,			//34 artifacts randomly placed.
  NET_DMATCHWIN,			//35 winner of a deathmatch. NOTUSED
  NET_SCORESUBMIT,		//36 submission of scores to host.
  NET_DESTROYXTRA,		//37 destroy droid with destroyer intact.
  NET_VTOL,				//38 vtol rearmed
  NET_VTOLREARM,			//39 vtol rearm

  NET_WHITEBOARD,			//40 whiteboard.
  NET_SECONDARY_ALL,      //41 complete secondary order.
  NET_DROIDEMBARK,        //42 droid embarked on a Transporter
  NET_DROIDDISEMBARK,     //43 droid disembarked from a Transporter

  NET_RESEARCHSTATUS,		//44 105, research state.
  NET_LASSAT,				//45 107, lassat firing.

  NET_REQUESTMAP			//46 107 dont have map, please send it.
};

// /////////////////////////////////////////////////////////////////////////////////////////////////
// holder for gamespy info.
typedef struct
{
  bool bGameSpy;
} GAMESPY,* LPGAMESPY;

extern GAMESPY gameSpy;

// /////////////////////////////////////////////////////////////////////////////////////////////////
// Game Options Structure. Enough info to completely describe the static stuff in amultiplay game.
typedef struct
{
  uint8_t type;						// DMATCH/CAMPAIGN/SKIRMISH/TEAMPLAY etc...
  char map[128];					// name of multiplayer map being used.
  uint8_t version[8];					// version of warzone
  uint8_t maxPlayers;					// max players to allow
  char name[128];					// game name   (to be used)
  bool bComputerPlayers;			// Allow computer players
  bool fog;
  uint32_t power;						// power level for arena game
  //	UDWORD		techLevel;					// tech levels to use . 0= all levels.
  uint8_t base;						// clean/base/base&defence
  uint8_t alliance;					// none/groupwin/nogroupwin.
  uint8_t limit;						// limit no/time/frag
  uint16_t bytesPerSec;				// maximum bitrate achieved before dropping checks.
  uint8_t packetsPerSec;				// maximum packets to send before dropping checks.
  uint8_t encryptKey;					// key to use for encryption.
  //	uint8_t		skirmishPlayers[MAX_PLAYERS];// players to use in skirmish game.
  uint8_t skDiff[MAX_PLAYERS];			// skirmish game difficulty settings.
} MULTIPLAYERGAME,* LPMULTIPLAYERGAME;

// info used inside games.
typedef struct
{
  uint32_t PingTimes[MAX_PLAYERS];				// store for pings.
  bool localOptionsReceived;				// used to show if we have game options yet..
  bool localJoiningInProgress;				// used before we know our player number.
  bool JoiningInProgress[MAX_PLAYERS];
  bool bHostSetup;
  uint32_t startTime;
  uint32_t modem;								// modem to use.
  uint32_t numStructureLimits;					// number of limits
  uint8_t* pStructureLimits;					// limits chunk.

  uint32_t skScores[MAX_PLAYERS][2];			// score+kills for local skirmish players.

  CHAR phrases[5][255];					// 5 favourite text messages.
} MULTIPLAYERINGAME,* LPMULTIPLAYERINGAME;

// ////////////////////////////////////////////////////////////////////////////
// Game Options and stats. 
extern MULTIPLAYERGAME game;						// the game description.
extern MULTIPLAYERINGAME ingame;						// the game description.

extern bool bMultiPlayer;				// true when more than 1 player.
extern uint32_t selectedPlayer;
extern DWORD player2dpid[MAX_PLAYERS];	// note this is of type DPID, not DWORD
extern bool openchannels[MAX_PLAYERS];
extern uint8_t bDisplayMultiJoiningStatus;	// draw load progress?

// ////////////////////////////////////////////////////////////////////////////
// defines

// permissable bitrates for connection types. NOTE MUST DIFFER!
#define DEFAULTBYTESPERSEC		1000		// 1   Ks-1
#define DEFAULTPACKETS			5

#define MODEMBYTESPERSEC		1200
#define MODEMPACKETS			8

#define INETBYTESPERSEC			1201
#define INETPACKETS				5

#define IPXBYTESPERSEC			2000
#define IPXPACKETS				10

#define CABLEBYTESPERSEC		1202
#define CABLEPACKETS			8

#define S_WARZONEGUID "{48AB0B01-FEC0-11d1-980C-00A0243870A8}"

#define ANYPLAYER				99
#define ONEPLAYER				98

//#define DMATCH					11			// to easily distinguish game types when joining.
#define CAMPAIGN				12
#define TEAMPLAY				13

#define	SKIRMISH				14
#define MULTI_SKIRMISH2			18
#define MULTI_SKIRMISH3			19
//#define MULTI_SKIRMISHA			20

#define MULTI_CAMPAIGN2			15
#define MULTI_CAMPAIGN3			16
//#define MULTI_CAMPAIGNA			17

#define NOLIMIT					0			// limit options for dmatch.
#define FRAGLIMIT				1
#define TIMELIMIT				2

#define CAMP_CLEAN				0			// campaign subtypes
#define CAMP_BASE				1
#define CAMP_WALLS				2

#define	FORCEEDITPLAYER			0
#define DEATHMATCHTEMPLATES		4			// game templates are stored in player x.
#define CAMPAIGNTEMPLATES		5

#define PING_LO					0			// this ping is kickin'.
#define PING_MED				600			// this ping is crusin'.
#define PING_HI					1200		// this ping is crawlin'.
#define PING_LIMIT				2000		// if ping is bigger than this, then worry and panic.

#define LEV_LOW					100			// how many points to allocate for res levels???
#define LEV_MED					400
#define LEV_HI					700

// ////////////////////////////////////////////////////////////////////////////
// functions

BASE_OBJECT* IdToPointer(uint32_t id, uint32_t player);
STRUCTURE* IdToStruct(uint32_t id, uint32_t player);
bool IdToDroid(uint32_t id, uint32_t player, DROID** psDroid);
FEATURE* IdToFeature(uint32_t id, uint32_t player);
DROID_TEMPLATE* IdToTemplate(uint32_t tempId, uint32_t player);
DROID_TEMPLATE* NameToTemplate(CHAR* sName, uint32_t player);

char* getPlayerName(uint32_t player);
bool isHumanPlayer(uint32_t player);				//to tell if the player is a computer or not.
bool myResponsibility(uint32_t player);
bool responsibleFor(uint32_t player, uint32_t playerinquestion);
uint32_t whosResponsible(uint32_t player);
iVector cameraToHome(uint32_t player, bool scroll);

bool multiPlayerLoop(void);							// for loop.c						

bool recvMessage(void);
bool sendTemplate(DROID_TEMPLATE* t);
bool SendDestroyTemplate(DROID_TEMPLATE* t);
bool SendResearch(uint8_t player, uint32_t index);
bool SendDestroyFeature(FEATURE* pF);					// send a destruct feature message.      
bool sendTextMessage(const char* pStr, bool cast);			// send a text message

bool turnOffMultiMsg(bool bDoit);

bool multiplayerWinSequence(bool firstCall);

/////////////////////////////////////////////////////////
// definitions of functions in multiplay's other c files.

// Buildings . multistruct
bool sendBuildStarted(STRUCTURE* psStruct, DROID* psDroid);
bool SendDestroyStructure(STRUCTURE* s);
bool SendBuildFinished(STRUCTURE* psStruct);
bool sendLasSat(uint8_t player, STRUCTURE* psStruct, BASE_OBJECT* psObj);

// droids . multibot
bool SendDroid(DROID_TEMPLATE* pTemplate, uint32_t x, uint32_t y, uint8_t player, uint32_t id);
bool SendDestroyDroid(DROID* d);
bool SendDemolishFinished(STRUCTURE* psS, DROID* psD);
bool SendDroidInfo(DROID* psDroid, DROID_ORDER order, uint32_t x, uint32_t y, BASE_OBJECT* psObj);
bool SendDroidMove(DROID* psDroid, uint32_t x, uint32_t y, bool bFormation);
bool SendGroupOrderSelected(uint8_t player, uint32_t x, uint32_t y, BASE_OBJECT* psObj);
bool SendCmdGroup(DROID_GROUP* psGroup, uint16_t x, uint16_t y, BASE_OBJECT* psObj);

bool SendGroupOrderGroup(DROID_GROUP* psGroup, DROID_ORDER order, uint32_t x, uint32_t y, BASE_OBJECT* psObj);

bool sendDroidSecondary(DROID* psDroid, SECONDARY_ORDER sec, SECONDARY_STATE state);
bool sendDroidSecondaryAll(DROID* psDroid);
bool sendDroidEmbark(DROID* psDroid);
bool sendDroidDisEmbark(DROID* psDroid);
bool sendDestroyExtra(BASE_OBJECT* psKilled, BASE_OBJECT* psKiller);
bool sendHappyVtol(DROID* psDroid);
bool sendVtolRearm(DROID* psDroid, STRUCTURE* psStruct, uint8_t chosen);

// Startup. mulitopt
bool multiTemplateSetup(void);
bool multiInitialize(void);							// for Init.c
bool lobbyInitialize(void);							// for Init.c
bool multiShutdown(void);
bool sendLeavingMsg(void);

bool hostCampaign(char* sGame, char* sPlayer);
bool joinCampaign(uint32_t gameNumber, char* playername);

void playerResponding(void);
bool multiGameInit(void);
bool multiGameShutdown(void);
bool copyTemplateSet(uint32_t from, uint32_t to);
bool addTemplateSet(uint32_t from, uint32_t to);
bool addTemplate(uint32_t player, DROID_TEMPLATE* psNew);

// syncing.
bool sendCheck(void);							//send/recv  check info
bool sendScoreCheck(void);							//score check only(frontend)
bool sendPowerCheck(bool now);
bool sendPing(void);							// allow game to request pings.
uint32_t averagePing(void);

// multijoin
void modifyResources(POWER_GEN_FUNCTION* psFunction);

bool sendReseachStatus(STRUCTURE* psBuilding, uint32_t index, uint8_t player, bool bStart);
