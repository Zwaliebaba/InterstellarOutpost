/*
 *  multistat.h
 * 
 *   Alex Lee
 * 
 * Pumpkin Studios, Eidos PLC, Jan98.
 * Definitions for multi player statistics and scores for league tables.
 * Also Definitions for saved Arena Forces to enable teams to be saved to disk
 */

typedef struct
{
  DWORD played;						/// propogated stats.
  DWORD wins;
  DWORD loses;
  DWORD totalKills;
  int32_t totalScore;

  DWORD recentKills;				// score/kills in last game.
  int32_t recentScore;

  DWORD killsToAdd;					// things to add next time score is updated.
  int32_t scoreToAdd;
} PLAYERSTATS,* LPPLAYERSTATS;

typedef struct
{								// complete info.
  char name[255];
  PLAYERSTATS stats;
  uint8_t padding[4];					// used to fill encryption array & confuse enduser.
} SAVEDPLAYERSTATS,* LPSAVEDPLAYERSTATS;

struct FORCE_MEMBER
{
  DROID_TEMPLATE* pTempl;			// pointer to template to use for this droid
  struct FORCE_MEMBER* psNext;			// Pointer to next template
};

struct FORCE
{
  DROID_TEMPLATE* pForceTemplates;
  FORCE_MEMBER* pMembers;
};

extern FORCE Force;														// the selected force.

//  Force defs.
bool removeFromForce(uint32_t number);					// remove a droid from force
bool addToForce(const DROID_TEMPLATE* templ);			// add a droid (templ) to force
void useTheForce(bool bAddTempl);					// place the force in the game
bool loadForce(char* name);

// stat defs
SAVEDPLAYERSTATS defaultMultiStats(char* sFName, char* sPlayerName, PLAYERSTATS* playerStats);	// to disk 
bool loadMultiStats(char* sPlayerName, PLAYERSTATS* playerStats);					// form disk
PLAYERSTATS getMultiStats(uint32_t player, bool bLocal);									// get from net
bool setMultiStats(DWORD playerDPID, PLAYERSTATS plStats, bool bLocal);			// send to net.
void updateMultiStatsDamage(uint32_t attacker, uint32_t defender, uint32_t inflicted);
void updateMultiStatsGames(void);
void updateMultiStatsWins(void);
void updateMultiStatsLoses(void);
void updateMultiStatsKills(BASE_OBJECT* psKilled, uint32_t player);
