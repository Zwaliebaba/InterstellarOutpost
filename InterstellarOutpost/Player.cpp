#include "pch.h"
#include "Player.h"
#include "Order.h"
#include "MultiPlay.h"

/* The position for the computer players to attack */
#define ATTACKX		39
#define ATTACKY		42

struct _position2
{
  UDWORD x, y;
};

/* location of computer player bases */
struct _position2 aBasePos[MAX_PLAYERS] = {{0, 0}, {0, 0}, {0, 0}, {0, 0}, {0, 0}, {0, 0}, {20, 40}, {34, 19},};

/* distance from base to check for enemy droids */
#define DROID_SCAN		7

UDWORD attackPoints[MAX_PLAYERS] =	// Number of points for the attack group
{
  7, 7, 7, 7, 7, 7, 9, 9,			// first 7 was a 0, changed for multiplayer (ajl)
};

struct PLAYER_AI
{
  DROID* psAttackGrp;		// The group of droids that have been built to attack the player
  UDWORD groupPoints;
  BOOL building;			// Whether the player is building an attack group
};

PLAYER_AI* asPlayerAI;

/* Initialise the player AI system */
BOOL playerInitialise(void)
{
  asPlayerAI = static_cast<PLAYER_AI*>(MALLOC(sizeof(PLAYER_AI) * MAX_PLAYERS));
  if (!asPlayerAI)
  {
    DBERROR(("Out of memory"));
    return FALSE;
  }
  memset(asPlayerAI, 0, sizeof(PLAYER_AI) * MAX_PLAYERS);

  return TRUE;
}

/* Reset the player AI after a load game */
void playerReset(void) { memset(asPlayerAI, 0, sizeof(PLAYER_AI) * MAX_PLAYERS); }

/* Shutdown the player AI system */
void playerShutDown(void)
{
  FREE(asPlayerAI);
}

/* Check a group list for dead droids */
/*static void playerCheckGroup(DROID **ppsDroid)
{
	UNUSEDPARAMETER(ppsDroid);
	DROID	*psPrev = NULL, *psCurr;;

	while (*ppsDroid && (*ppsDroid)->died)
	{
		*ppsDroid = (*ppsDroid)->sAI.psGroup;
	}
	for(psCurr = *ppsDroid; psCurr; psCurr = psCurr->sAI.psGroup)
	{
		if (psCurr->died)
		{
			psPrev->sAI.psGroup = psCurr->sAI.psGroup;
		}
		else
		{
			psPrev = psCurr;
		}
	}
}*/

/* Update the AI for a player */
void playerUpdate(UDWORD player)
{
  //	DROID		*psCurr;
  //	STRUCTURE	*psStruct;

#ifdef _WIN32
  if ((!bMultiPlayer) && (player == 0))		// this'll have to come out to allow p1 AI
    // currently stops the whole thing crashing. 
    return;
  if (bMultiPlayer && (isHumanPlayer(player)))
    return;
#else
	if (player == 0) 
	{
		return;
	}
#endif
}

/* deal with a new droid being built by a factory */
void playerNewDroid(DROID* psDroid)
{
  UNUSEDPARAMETER(psDroid);
}

/* sends players droids to attack a specified x/y. Checks to see if any enemy 
droids are near to the home base first*/
void attackLocation(UDWORD x, UDWORD y, UDWORD player)
{
  UNUSEDPARAMETER(x);
  UNUSEDPARAMETER(y);
  UNUSEDPARAMETER(player);
}
