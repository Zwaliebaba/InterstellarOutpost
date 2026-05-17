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
  SDWORD totalScore;

  DWORD recentKills;				// score/kills in last game.
  SDWORD recentScore;

  DWORD killsToAdd;					// things to add next time score is updated.
  SDWORD scoreToAdd;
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
BOOL removeFromForce(UDWORD number);					// remove a droid from force
BOOL addToForce(const DROID_TEMPLATE* templ);			// add a droid (templ) to force
void useTheForce(BOOL bAddTempl);					// place the force in the game
BOOL loadForce(char* name);

// stat defs
SAVEDPLAYERSTATS defaultMultiStats(char* sFName, char* sPlayerName, PLAYERSTATS* playerStats);	// to disk 
BOOL loadMultiStats(char* sPlayerName, PLAYERSTATS* playerStats);					// form disk
PLAYERSTATS getMultiStats(UDWORD player, BOOL bLocal);									// get from net
BOOL setMultiStats(DWORD playerDPID, PLAYERSTATS plStats, BOOL bLocal);			// send to net.
void updateMultiStatsDamage(UDWORD attacker, UDWORD defender, UDWORD inflicted);
void updateMultiStatsGames(void);
void updateMultiStatsWins(void);
void updateMultiStatsLoses(void);
void updateMultiStatsKills(BASE_OBJECT* psKilled, UDWORD player);
