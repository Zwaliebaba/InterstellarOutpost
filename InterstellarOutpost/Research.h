/*
 * Research.h
 *
 * structures required for research stats
 *
 */
#ifndef _research_h
#define _research_h

#include "ObjectDef.h"

//used for loading in the research stats into the appropriate list
enum
{
  REQ_LIST,
  RED_LIST,
  RES_LIST
};

enum
{
  RID_ROCKET,
  RID_CANNON,
  RID_HOVERCRAFT,
  RID_ECM,
  RID_PLASCRETE,
  RID_TRACKS,
  RID_DROIDTECH,
  RID_WEAPONTECH,
  RID_COMPUTERTECH,
  RID_POWERTECH,
  RID_SYSTEMTECH,
  RID_STRUCTURETECH,
  RID_CYBORGTECH,
  RID_DEFENCE,
  RID_QUESTIONMARK,
  RID_GRPACC,
  RID_GRPUPG,
  RID_GRPREP,
  RID_GRPROF,
  RID_GRPDAM,
  RID_MAXRID
};

#define NO_RESEARCH_ICON	0

/* The store for the research stats */
extern RESEARCH* asResearch;
extern UDWORD numResearch;

//List of pointers to arrays of PLAYER_RESEARCH[numResearch] for each player
extern PLAYER_RESEARCH* asPlayerResList[MAX_PLAYERS];

//used for Callbacks to say which topic was last researched
extern RESEARCH* psCBLastResearch;

/* Default level of sensor, repair and ECM */
extern UDWORD aDefaultSensor[MAX_PLAYERS];
extern UDWORD aDefaultECM[MAX_PLAYERS];
extern UDWORD aDefaultRepair[MAX_PLAYERS];

//extern BOOL loadResearch(void);
BOOL loadResearch(const char* pResearchData, UDWORD bufferSize);
//Load the pre-requisites for a research list
BOOL loadResearchPR(const char* pPRData, UDWORD bufferSize);
//Load the artefacts for a research list
BOOL loadResearchArtefacts(const char* pArteData, UDWORD bufferSize, UDWORD listNumber);
//Load the pre-requisites for a research list
BOOL loadResearchFunctions(const char* pFunctionData, UDWORD bufferSize);
//Load the Structures for a research list
BOOL loadResearchStructures(const char* pStructData, UDWORD bufferSize, UDWORD listNumber);

/*function to check what can be researched for a particular player at any one 
  instant. Returns the number to research*/
//extern uint8_t fillResearchList(uint8_t *plist, UDWORD playerID, UWORD topic, 
//							   UWORD limit);
//needs to be UWORD sized for Patches
UWORD fillResearchList(UWORD* plist, UDWORD playerID, UWORD topic, UWORD limit);

/* process the results of a completed research topic */
void researchResult(UDWORD researchIndex, uint8_t player, BOOL bDisplay);

//this just inits all the research arrays
BOOL ResearchShutDown(void);
//this free the memory used for the research
BOOL ResearchRelease(void);

/* For a given view data get the research this is related to */
RESEARCH* getResearch(const char* pName, BOOL resName);

/* sets the status of the topic to cancelled and stores the current research
   points accquired */
void cancelResearch(STRUCTURE* psBuilding);

/* For a given view data get the research this is related to */
RESEARCH* getResearchForMsg(struct VIEWDATA* pViewData);

/* Sets the 'possible' flag for a player's research so the topic will appear in 
the research list next time the Research Facilty is selected */
BOOL enableResearch(RESEARCH* psResearch, UDWORD player);

/*find the last research topic of importance that the losing player did and 
'give' the results to the reward player*/
void researchReward(uint8_t losingPlayer, uint8_t rewardPlayer);

/*check to see if any research has been completed that enables self repair*/
BOOL selfRepairEnabled(uint8_t player);

SDWORD mapRIDToIcon(UDWORD rid);
SDWORD mapIconToRID(UDWORD iconID);
BOOL checkResearchStats(void);

/*puts research facility on hold*/
void holdResearch(STRUCTURE* psBuilding);
/*release a research facility from hold*/
void releaseResearch(STRUCTURE* psBuilding);

/*checks the stat to see if its of type wall or defence*/
BOOL wallDefenceStruct(STRUCTURE_STATS* psStats);

void enableSelfRepair(uint8_t player);

void CancelAllResearch(UDWORD pl);

#endif //research.h
