#ifndef _scores_h
#define _scores_h
// --------------------------------------------------------------------
using DATA_INDEX = enum data_index
{
  WD_UNITS_BUILT,
  WD_UNITS_KILLED,
  WD_UNITS_LOST,
  WD_STR_BUILT,
  WD_STR_KILLED,
  WD_STR_LOST,
  WD_ARTEFACTS_FOUND,
  WD_MISSION_STARTED,
  WD_SHOTS_ON_TARGET,
  WD_SHOTS_OFF_TARGET,
  WD_BARBARIANS_MOWED_DOWN
};

// --------------------------------------------------------------------
/* The mission results data */
struct MISSION_DATA
{
  uint32_t unitsBuilt;		// How many units were built
  uint32_t unitsKilled;	// How many enemy units you blew up
  uint32_t unitsLost;		// How many units were lost
  uint32_t strBuilt;		// How many structures we built
  uint32_t strKilled;		// How many enemy structures you blew up
  uint32_t strLost;		// How many structures were lost
  uint32_t artefactsFound;	// How many artefacts were found
  uint32_t missionStarted;	// When was the mission started
  uint32_t shotsOnTarget;	// How many hits
  uint32_t shotsOffTarget;	// How many misses
  uint32_t babasMowedDown; // How many barbarians did we mow down?
};

// Could use widgets, but hey.....
struct STAT_BAR
{
  uint32_t topX, topY;		// Obvious
  uint32_t width, height;	// Height down screen and width _unfilled_
  uint32_t percent;		// What percentage full is it?
  uint32_t stringID;		// String resource name to stick next to it.
  uint32_t queTime;		// How many game ticks before it's active?
  bool bQueued;		// Already fired off?
  bool bActive;		// Is this one active?
  uint32_t number;			// %d string for the associated text string.
  uint32_t colour;			// What colour is this bar then?
};

enum
{
  STAT_UNIT_LOST,
  STAT_UNIT_KILLED,
  STAT_STR_LOST,
  STAT_STR_BLOWN_UP,
  STAT_UNITS_BUILT,
  STAT_UNITS_NOW,
  STAT_STR_BUILT,
  STAT_STR_NOW,
  STAT_ROOKIE,
  STAT_GREEN,
  STAT_TRAINED,
  STAT_REGULAR,
  STAT_VETERAN,
  STAT_CRACK,
  STAT_ELITE,
  STAT_SPECIAL,
  STAT_ACE
};

bool scoreInitSystem(void);
void scoreUpdateVar(DATA_INDEX var);
void scoreDataToConsole(void);
void scoreDataToScreen(void);
void constructTime(char* psText, uint32_t hours, uint32_t minutes, uint32_t seconds);
void getAsciiTime(char* psText, uint32_t time);
bool readScoreData(uint8_t* pFileData, uint32_t fileSize);
bool writeScoreData(char* pFileName);

#endif
