#include "pch.h"
#include <vector>
#include "multigifts.h"
#include "LegacyAudio.h"
#include "audio_id.h"			// for samples.
#include "console.h"
#include "effects.h"
#include "group.h"
#include "gtime.h"
#include "hci.h"
#include "loop.h"
#include "map.h"
#include "multiplay.h"
#include "NetPlayStub.h"
#include "objmem.h"
#include "power.h"
#include "research.h"
#include "Script.h"
#include "ScriptCB.h"
#include "scriptfuncs.h"		// for objectinrange.
#include "ScriptTabs.h"
#include "text.h"

//////////////////////////////////////////////////////////////////////////////

//#define DMATCH_DROID_LIMIT	25			// max number of droids in a dmatch game (per player).	

#define	ENDFREQUENCY		5000		 // how often to check end game conditions
#define MAXFRAGS			10000		 // max score in a frag match.
#define MAXTIME				(5*60*1000) // max time in a time limit dmatch.

///////////////////////////////////////////////////////////////////////////////
// prototypes
static void giftRadar(uint32_t from, uint32_t to, bool send);
//static void		giftSingleDroid					(DROID *psD,UDWORD from,UDWORD to);
static void recvGiftDroids(uint32_t from, uint32_t to, NETMSG* pMsg);
static void sendGiftDroids(uint32_t from, uint32_t to);
static void giftResearch(uint32_t from, uint32_t to, bool send);

//DROID_TEMPLATE *pickDistribTempl				(UDWORD player);

//BOOL			addDMatchDroid					(UDWORD count);
//BOOL			foundDMatchDroid				(UDWORD player,UDWORD x,UDWORD y);
//BOOL			deathmatchCheck					(void);
//static BOOL		dMatchWinner					(UDWORD winplayer,BOOL bcast);
//BOOL			recvdMatchWinner				(NETMSG *pMsg);
void addLoserGifts(void);

///////////////////////////////////////////////////////////////////////////////
// gifts..

// recieve gift
bool recvGift(NETMSG* pMsg)
{
  uint32_t t = pMsg->body[0];	//decode msg
  uint32_t from = pMsg->body[1];
  uint32_t to = pMsg->body[2];

  switch (t)
  {
    case RADAR_GIFT:
      giftRadar(from, to,false);
      break;
    case DROID_GIFT:
      recvGiftDroids(from, to, pMsg);
      break;
    case RESEARCH_GIFT:
      giftResearch(from, to,false);
      break;
    case POWER_GIFT:
      giftPower(from, to,false);
      break;
    default: Fatal("Unknown Gift recvd");
      return false;
      break;
  }

  // play some audio.
  if (to == selectedPlayer)
  {
    audio_QueueTrack(ID_GIFT);
    switch (t)
    {
      case RADAR_GIFT:
        audio_QueueTrack(ID_SENSOR_DOWNLOAD);
        break;
      case DROID_GIFT:
        audio_QueueTrack(ID_UNITS_TRANSFER);
        break;
      case RESEARCH_GIFT:
        audio_QueueTrack(ID_TECHNOLOGY_TRANSFER);
        break;
      case POWER_GIFT:
        audio_QueueTrack(ID_POWER_TRANSMIT);
        break;
      default:
        break;
    }
  }

  return true;
}

bool sendGift(uint32_t type, uint32_t to)
{
  switch (type)
  {
    case RADAR_GIFT:
      giftRadar(selectedPlayer, to,true);
      audio_QueueTrack(ID_SENSOR_DOWNLOAD);
      break;
    case DROID_GIFT:
      sendGiftDroids(selectedPlayer, to);
      audio_QueueTrack(ID_UNITS_TRANSFER);
      break;
    case RESEARCH_GIFT:
      giftResearch(selectedPlayer, to,true);
      audio_QueueTrack(ID_TECHNOLOGY_TRANSFER);
      break;
    case POWER_GIFT:
      giftPower(selectedPlayer, to,true);
      audio_QueueTrack(ID_POWER_TRANSMIT);
      break;
    default: Fatal("Unknown Gift sent");
      return false;
      break;
  }

  return true;
}

// give radar information
void giftRadar(uint32_t from, uint32_t to, bool send)
{
  NETMSG m;

  hqReward(static_cast<uint8_t>(from), static_cast<uint8_t>(to));

  if (send)
  {
    m.body[0] = RADAR_GIFT;
    m.body[1] = static_cast<uint8_t>(from);
    m.body[2] = static_cast<uint8_t>(to);
    m.type = NET_GIFT;
    m.size = 3;
    NETbcast(&m,true);	//send it
  }
  else { if (to == selectedPlayer) { CONPRINTF(ConsoleString, (ConsoleString,strresGetString(psStringRes, STR_GIFT_VIS),getPlayerName(from))); } }
}

static void recvGiftDroids(uint32_t from, uint32_t to, NETMSG* pMsg)
{
  uint32_t id, pos = 3;
  DROID* pD;

  while (pos < pMsg->size)
  {
    NetGet(pMsg, pos, id);
    pos += sizeof(uint32_t);

    if (IdToDroid(id, from, &pD))	// find the droid.
      //giftSingleDroid(pD,from,to);	// give it away.
      (void)giftSingleDroid(pD, to);	// give it away.
  }

  if (to == selectedPlayer) { CONPRINTF(ConsoleString, (ConsoleString,strresGetString(psStringRes,STR_GIFT_DRO),getPlayerName(from) )); }
}

// give selected droid
static void sendGiftDroids(uint32_t from, uint32_t to)
{
  NETMSG m;

  if (!apsDroidLists[from])
    return;

  m.body[0] = DROID_GIFT;
  m.body[1] = static_cast<uint8_t>(from);
  m.body[2] = static_cast<uint8_t>(to);
  m.type = NET_GIFT;
  m.size = 3;

  uint32_t count = 0;
  std::vector<DROID*> snapshot(apsDroidLists[from].begin(), apsDroidLists[from].end());
  for (DROID* psD : snapshot)
  {
    if (psD->selected)
      // check if recv has too many droids..
      //		if(! IsPlayerDroidLimitReached(to) )
      if (getNumDroids(to) + count < getMaxDroids(to))
      {
        (void)giftSingleDroid(psD, to);

        NetAdd(m, m.size, psD->id);
        m.size += sizeof(psD->id);
        count++;
      }
  }

  if (m.size > 3)
    NETbcast(&m,true);	//send it
}

// give technologies.
static void giftResearch(uint32_t from, uint32_t to, bool send)
{
  PLAYER_RESEARCH* pR,* pRto;
  NETMSG m;

  pR = asPlayerResList[from];
  pRto = asPlayerResList[to];

  for (uint32_t i = 0; i < numResearch; i++)								// do for each topic.
    if (IsResearchCompleted(&pR[i]))
      if (IsResearchCompleted(&pRto[i]) == false)
      {
        MakeResearchCompleted(&pRto[i]);
        researchResult(i, static_cast<uint8_t>(to),false);
      }

  /*	pPlayerRes = asPlayerResList[player];		
	pPlayerRes += index;
	if(IsResearchCompleted(pPlayerRes)==FALSE)
	{
		MakeResearchCompleted(pPlayerRes);
		rese
*/
  if (send)
  {
    m.body[0] = RESEARCH_GIFT;
    m.body[1] = static_cast<uint8_t>(from);
    m.body[2] = static_cast<uint8_t>(to);
    m.type = NET_GIFT;
    m.size = 3;
    NETbcast(&m,true);	//send it
  }
  else { if (to == selectedPlayer) { CONPRINTF(ConsoleString, (ConsoleString,strresGetString(psStringRes,STR_GIFT_TEC),getPlayerName(from) )); } }
}

// give Power
void giftPower(uint32_t from, uint32_t to, bool send)
{
  uint32_t gifval;
  NETMSG m;

  if (from == ANYPLAYER)
    gifval = OILDRUM_POWER;
  else
  {
    gifval = asPower[from]->currentPower / 3;
    //		asPower[from]->currentPower -= gifval;
    usePower(from, gifval);
  }

  addPower(to, gifval);

  if (send)
  {
    m.body[0] = POWER_GIFT;
    m.body[1] = static_cast<uint8_t>(from);
    m.body[2] = static_cast<uint8_t>(to);
    m.type = NET_GIFT;
    m.size = 3;
    NETbcast(&m,true);	//send it
  }
  else { if (to == selectedPlayer) { CONPRINTF(ConsoleString, (ConsoleString,strresGetString(psStringRes,STR_GIFT_POW),getPlayerName(from) )); } }
}

// alliance code......

void requestAlliance(uint8_t from, uint8_t to, bool prop, bool allowAudio)
{
  alliances[from][to] = ALLIANCE_REQUESTED;			// we've asked.
  alliances[to][from] = ALLIANCE_INVITATION;		// they've been invited.

  CBallFrom = from;
  CBallTo = to;
  eventFireCallbackTrigger(static_cast<TRIGGER_TYPE>(CALL_ALLIANCEOFFER));

  if (to == selectedPlayer)
  {
    CONPRINTF(ConsoleString, (ConsoleString,strresGetString(psStringRes,STR_ALLI_REQ),getPlayerName(from) ));
    if (allowAudio)
      audio_QueueTrack(ID_ALLIANCE_OFF);
  }
  if (from == selectedPlayer)
  {
    CONPRINTF(ConsoleString, (ConsoleString,strresGetString(psStringRes,STR_ALLI_OFF),getPlayerName(to) ));
    if (allowAudio)
      audio_QueueTrack(ID_ALLIANCE_OFF);
  }

  if (prop)
    sendAlliance(from, to,ALLIANCE_REQUESTED, 0);
}

void breakAlliance(uint8_t p1, uint8_t p2, bool prop, bool allowAudio)
{
  CHAR tm1[128];
  if (alliances[p1][p2] == ALLIANCE_FORMED)
  {
    strcpy(tm1, getPlayerName(p1));
    CONPRINTF(ConsoleString, (ConsoleString,strresGetString(psStringRes,STR_ALLI_BRK),tm1,getPlayerName(p2) ));
    if (allowAudio && (p1 == selectedPlayer || p2 == selectedPlayer))
      audio_QueueTrack(ID_ALLIANCE_BRO);
  }

  alliances[p1][p2] = ALLIANCE_BROKEN;
  alliances[p2][p1] = ALLIANCE_BROKEN;

  if (prop)
    sendAlliance(p1, p2,ALLIANCE_BROKEN, 0);
}

void formAlliance(uint8_t p1, uint8_t p2, bool prop, bool allowAudio)
{
  CHAR tm1[128];

  // dont add message if already allied,
  if (bMultiPlayer && !(alliances[p1][p2] == ALLIANCE_FORMED))
  {
    strcpy(tm1, getPlayerName(p1));
    CONPRINTF(ConsoleString, (ConsoleString,strresGetString(psStringRes,STR_ALLI_FRM),tm1,getPlayerName(p2) ));
  }

  alliances[p1][p2] = ALLIANCE_FORMED;
  alliances[p2][p1] = ALLIANCE_FORMED;

  if (allowAudio && (p1 == selectedPlayer || p2 == selectedPlayer))
    audio_QueueTrack(ID_ALLIANCE_ACC);

  if (bMultiPlayer)//jps 15apr99
    if (prop)
      sendAlliance(p1, p2,ALLIANCE_FORMED, 0);

  // teamplay init others vis.
  if (bMultiPlayer && game.type == TEAMPLAY && (p1 == selectedPlayer || p2 == selectedPlayer))
  {
    giftRadar(p1, p2,false);
    giftRadar(p2, p1,false);

    // THIS BIT ADDED BY AJL 28th april
    for (uint8_t i = 0; i < MAX_PLAYERS; i++)
      //for each alliance with the selectedPlayer make a new one with the newly allied player
      if (p2 == selectedPlayer)
      {
        if (p1 != i && p2 != i && aiCheckAlliances(p1, i))
          if (!aiCheckAlliances(p2, i))
            formAlliance(p2, i,true,false);
      }
      else
      {
        if (p1 != i && p2 != i && aiCheckAlliances(p2, i))
          if (!aiCheckAlliances(p1, i)) { formAlliance(p1, i,true,false); }
      }
  }

  // clear out any attacking orders.
  turnOffMultiMsg(true);
  for (DROID* psDroid : apsDroidLists[p1])	// from -> to
    if (psDroid->order == DORDER_ATTACK && psDroid->psTarget && psDroid->psTarget->player == p2)
      orderDroid(psDroid, DORDER_STOP);
  for (DROID* psDroid : apsDroidLists[p2])	// to -> from
    if (psDroid->order == DORDER_ATTACK && psDroid->psTarget && psDroid->psTarget->player == p1)
      orderDroid(psDroid, DORDER_STOP);
  turnOffMultiMsg(false);
}

void sendAlliance(uint8_t from, uint8_t to, uint8_t state, int32_t value)
{
  NETMSG m;

  m.size = 0;
  NetAdd(m, m.size, from);
  m.size += sizeof(from);

  NetAdd(m, m.size, to);
  m.size += sizeof(to);

  NetAdd(m, m.size, state);
  m.size += sizeof(state);

  NetAdd(m, m.size, value);
  m.size += sizeof(value);

  m.type = NET_ALLIANCE;
  NETbcast(&m,true);

  /*
    // teamplay init others vis.
    if(bMultiPlayer && state == ALLIANCE_FORMED && game.type == TEAMPLAY && (from == selectedPlayer || to== selectedPlayer))
    {
      giftRadar(from,to,FALSE);
      giftRadar(to,from,FALSE);
    }
  */
}

bool recvAlliance(NETMSG* pMsg, bool allowAudio)
{
  uint8_t to, from, state, pos = 0;
  int32_t value;

  NetGet(pMsg, pos, from);
  pos += sizeof(from);

  NetGet(pMsg, pos, to);
  pos += sizeof(to);

  NetGet(pMsg, pos, state);
  pos += sizeof(state);

  NetGet(pMsg, pos, value);

  switch (state)
  {
    case ALLIANCE_NULL:
      break;
    case ALLIANCE_REQUESTED:
      requestAlliance(from, to,false, allowAudio);
      break;
    case ALLIANCE_FORMED:
      formAlliance(from, to,false, allowAudio);
      break;
    case ALLIANCE_BROKEN:
      breakAlliance(from, to,false, allowAudio);
      break;
    default: Fatal("Unknown alliance state recvd.");
      break;
  }

  return true;
}

// add an artifact on destruction if required.
void technologyGiveAway(const STRUCTURE* pS)
{
  uint32_t i;
  uint32_t x, y;
  int32_t type = FEAT_GEN_ARTE;
  NETMSG m;

  if (pS->pStructureType->type == REF_FACTORY && myResponsibility(pS->player))
  {
    x = (pS->x >> TILE_SHIFT);
    y = (pS->y >> TILE_SHIFT);
    if (!pickATileGen(&x, &y,LOOK_FOR_EMPTY_TILE, zonedPAT))
      Fatal("technologyGiveAway: Unable to find a free location");

    for (i = 0; (i < numFeatureStats) && (asFeatureStats[i].subType != FEAT_GEN_ARTE); i++);
    FEATURE* pF = buildFeature((asFeatureStats + i), x << TILE_SHIFT, y << TILE_SHIFT,false);
    if (pF)
      pF->player = pS->player;

    m.body[0] = static_cast<uint8_t>(1);		// note how many
    m.size = 1;

    // type. 
    NetAdd(m, m.size, type);
    m.size += sizeof(type);

    NetAdd(m, m.size, ((uint16_t)x));
    m.size += sizeof(uint16_t);

    NetAdd(m, m.size, ((uint16_t)y));
    m.size += sizeof(uint16_t);

    NetAdd(m, m.size, pF->id);
    m.size += sizeof(pF->id);

    m.body[m.size] = pS->player;
    m.size += 1;

    m.type = NET_ARTIFACTS;	// send it.
    NETbcast(&m,false);		// tell everyone.
  }
}

///////////////////////////////////////////////////////////////////////////////
// loooosseeeerrr  gifts
// if the player is losing then give a simple gift.

#define GIFTFREQ (1000*(60*5))			// every 5 mins tops..

void addLoserGifts(void)
{
  //	DROID			*psD;
  //	DROID_TEMPLATE	*psTempl;
  //	iVector			position;
  static uint32_t lastgift = 0;
  uint32_t i, x, y;
  NETMSG m;
  int32_t type = FEAT_OIL_DRUM;
  STRUCTURE* psStruct;

  if (lastgift > gameTime)
    lastgift = 0;	// might be a restart

  // player has no power
  if (apsStructLists[selectedPlayer] && asPower[selectedPlayer]->currentPower < 10)	// give some oil drums.
  {
    // only proceed if it's been a while
    if (gameTime - lastgift < GIFTFREQ)
      return;

    // only proceed if no powergen.
    psStruct = nullptr;
    for (STRUCTURE* psS : apsStructLists[selectedPlayer])
      if (psS->pStructureType->type == REF_POWER_GEN) { psStruct = psS; break; }
    if (psStruct)
      return;

    lastgift = gameTime;

    for (i = 0; (i < numFeatureStats) && (asFeatureStats[i].subType != FEAT_OIL_DRUM); i++);
    uint32_t quantity = rand() % 5 + 1;

    m.size = 1;
    m.body[0] = static_cast<uint8_t>(quantity);		// note how many

    NetAdd(m, m.size, type);
    m.size += sizeof(type);

    for (uint32_t count = 0; count < quantity; count++)
    {
      x = apsStructLists[selectedPlayer].front()->x >> TILE_SHIFT;
      y = apsStructLists[selectedPlayer].front()->y >> TILE_SHIFT;
      if (!pickATileGen(&x, &y,LOOK_FOR_EMPTY_TILE, zonedPAT))
        Fatal("addlosergifts: Unable to find a free location");

      NETlogEntry("gift", 0, 0);

      FEATURE* pF = buildFeature((asFeatureStats + i), x << TILE_SHIFT, y << TILE_SHIFT,false);

      NetAdd(m, m.size, ((uint16_t)x));
      m.size += sizeof(uint16_t);
      NetAdd(m, m.size, ((uint16_t)y));
      m.size += sizeof(uint16_t);
      NetAdd(m, m.size, pF->id);
      m.size += sizeof(pF->id);

      m.body[m.size] = ONEPLAYER;
      m.size += 1;
      if (pF)
        pF->player = ONEPLAYER;		// flag for multiplayer artifacts
    }
    audio_QueueTrack(ID_GIFT);
    m.type = NET_ARTIFACTS;
    NETbcast(&m,false);		// tell everyone.
  }

  /* removed. too confusing.. con droids all over!	
    // player has no construction droids
    for(psD=apsDroidLists[selectedPlayer];(psD != NULL)&&(psD->droidType !=DROID_CONSTRUCT);psD = psD->psNext);
    if(!psD)
    {
      for(psTempl=apsDroidTemplates[selectedPlayer];
      psTempl && (psTempl->asParts[COMP_CONSTRUCT] == 0);
      psTempl = psTempl->psNext);
  
      if(psTempl)
      {
        // give player a construction Droid.right now!
        if(apsStructLists[selectedPlayer])
        {
          x = apsStructLists[selectedPlayer]->x >>TILE_SHIFT;
          y = apsStructLists[selectedPlayer]->y >>TILE_SHIFT;
          z = apsStructLists[selectedPlayer]->z >>TILE_SHIFT;
        
          pickATileGen(&x,&y,LOOK_FOR_EMPTY_TILE,normalPAT);
  
          position.x = x<<TILE_SHIFT;				// Add an effect
          position.z = y<<TILE_SHIFT;	
          position.y = z<<TILE_SHIFT;
        
          if(gameTime - lastgift< GIFTFREQ)
          {
            return;
          }
          lastgift = gameTime;
          powerCalc(FALSE);											
          psD=buildDroid(	psTempl, x<<TILE_SHIFT,  y<<TILE_SHIFT, selectedPlayer, FALSE);
          if(psD)
          {	
            audio_QueueTrack(ID_GIFT);
            addDroid(psD,apsDroidLists);							// add droid. telling everyone
            addEffect(&position,EFFECT_EXPLOSION,EXPLOSION_TYPE_DISCOVERY,FALSE,NULL,FALSE);
          }
          powerCalc(TRUE);											// power back on.
        }	
      }
    }
    */
}

///////////////////////////////////////////////////////////////////////////////
// splatter artifact gifts randomly about.
void addMultiPlayerRandomArtifacts(uint32_t quantity, int32_t type)
{
  NETMSG m;
  uint32_t i;
  uint32_t x, y;

  m.type = NET_ARTIFACTS;
  m.size = 1;
  m.body[0] = static_cast<uint8_t>(quantity);		// note how many

  NetAdd(m, m.size, type);
  m.size += sizeof(type);

  for (i = 0; (i < numFeatureStats) && (asFeatureStats[i].subType != type); i++);

  ASSERT_TEXT(mapWidth>20,"map not big enough");
  ASSERT_TEXT(mapHeight>20,"map not big enough");

  for (uint32_t count = 0; count < quantity; count++)
  {
    x = (rand() % (mapWidth - 20)) + 10;		//( between 10 and mapwidth-10)
    y = (rand() % (mapHeight - 20)) + 10;
    if (!pickATileGen(&x, &y,LOOK_FOR_EMPTY_TILE, zonedPAT))
      Fatal("addMultiPlayerRandomArtifacts: Unable to find a free location");

    FEATURE* pF = buildFeature((asFeatureStats + i), x << TILE_SHIFT, y << TILE_SHIFT,false);

    NetAdd(m, m.size, ((uint16_t)x));
    m.size += sizeof(uint16_t);
    NetAdd(m, m.size, ((uint16_t)y));
    m.size += sizeof(uint16_t);

    NetAdd(m, m.size, pF->id);
    m.size += sizeof(pF->id);

    m.body[m.size] = ANYPLAYER;
    m.size += 1;
    if (pF)
      pF->player = ANYPLAYER;		// flag for multiplayer artifacts
  }

  NETbcast(&m,false);		// tell everyone.
}

// ///////////////////////////////////////////////////////////////
bool addDMatchDroid(uint32_t count)
{
  addMultiPlayerRandomArtifacts(count, FEAT_GEN_ARTE);
  return true;
}

// ///////////////////////////////////////////////////////////////
bool addOilDrum(uint32_t count)
{
  addMultiPlayerRandomArtifacts(count, FEAT_OIL_DRUM);
  return true;
}

// ///////////////////////////////////////////////////////////////
// receive splattered artifacts
void recvMultiPlayerRandomArtifacts(NETMSG* pMsg)
{
  uint32_t i, ref;
  int32_t type;
  uint16_t tx, ty;

  uint32_t quantity = static_cast<uint32_t>(pMsg->body[0]);
  uint32_t index = 1;

  NetGet(pMsg, index, type);
  index += sizeof(type);

  for (i = 0; (i < numFeatureStats) && (asFeatureStats[i].subType != type); i++);

  for (uint32_t count = 0; count < quantity; count++)
  {
    NetGet(pMsg, index, tx);
    index += sizeof(tx);

    NetGet(pMsg, index, ty);
    index += sizeof(ty);

    NetGet(pMsg, index, ref);
    index += sizeof(ref);
    FEATURE* pF = buildFeature((asFeatureStats + i), tx << TILE_SHIFT, ty << TILE_SHIFT,false);
    if (pF)
    {
      pF->id = ref;
      pF->player = pMsg->body[index];		// flag for multiplayer artifacts
      index += 1;
    }
  }
}

// ///////////////////////////////////////////////////////////////
void giftArtifact(uint32_t owner, uint32_t x, uint32_t y)
{
  PLAYER_RESEARCH* pO,* pR;
  pR = asPlayerResList[selectedPlayer];

  if (owner == ANYPLAYER)
  {
    //		foundDMatchDroid(selectedPlayer,x,y);
  }
  else if (owner >= MAX_PLAYERS)	//1.04 bodge to stop savegame crash
    return;
  else	// steal a research topic from owner player.
  {
    pO = asPlayerResList[owner];

    for (uint32_t topic = numResearch; topic > 0; topic--)
      if ((IsResearchCompleted(&pO[topic])) && (IsResearchPossible(&pR[topic]) == false))
      {
        MakeResearchPossible(&pR[topic]);
        CONPRINTF(ConsoleString, (ConsoleString,strresGetString(psStringRes, STR_MUL_ARTIF),getName(asResearch[topic].pName)));
        return;
      }
  }
}

// ///////////////////////////////////////////////////////////////
void processMultiPlayerArtifacts(void)
{
  static uint32_t lastCall;
  iVector position;

  // only do this every now and again.
  if (lastCall > gameTime)
    lastCall = 0;
  if ((gameTime - lastCall) < 2000)
    return;
  lastCall = gameTime;

  addLoserGifts();

  std::vector<FEATURE*> snapshot(apsFeatureLists[0].begin(), apsFeatureLists[0].end());
  for (FEATURE* pF : snapshot)
  {
    // artifacts
    if (pF->psStats->subType == FEAT_GEN_ARTE)
    {
      std::vector<BASE_OBJECT*> rangeDroids(apsDroidLists[selectedPlayer].begin(), apsDroidLists[selectedPlayer].end());
      bool found = objectInRange(rangeDroids, pF->x, pF->y, (TILE_UNITS + (TILE_UNITS / 3)));
      if (found)
      {
        position.x = pF->x;				// Add an effect
        position.z = pF->y;
        position.y = pF->z;
        addEffect(&position, EFFECT_EXPLOSION, EXPLOSION_TYPE_DISCOVERY,false, nullptr,false);

        //				if(game.type == DMATCH)
        //				{
        //					x = pF->x;
        //					y = pF->y;
        //					removeFeature(pF);			// remove artifact+ send info.					
        //					foundDMatchDroid(selectedPlayer, x,y);
        //					addDMatchDroid(1);
        //				}
        //				else
        //				{
        uint32_t x = pF->x;
        uint32_t y = pF->y;
        uint32_t pl = pF->player;
        removeFeature(pF);			// remove artifact+ send info.
        giftArtifact(pl, x, y);		// reward player.	
        pF->player = 0;
        audio_QueueTrack(ID_SOUND_ARTIFACT_RECOVERED);
        //				}
      }
    }
  }
}
