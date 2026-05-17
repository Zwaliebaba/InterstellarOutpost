#ifndef _console_h
#define _console_h

#define MAX_CONSOLE_MESSAGES			(64)
#define MAX_CONSOLE_STRING_LENGTH		(255)
#define MAX_CONSOLE_TMP_STRING_LENGTH	(255)

#define	DEFAULT_MESSAGE_DURATION		GAME_TICKS_PER_SEC * 3

#define CON_BORDER_WIDTH				4
#define CON_BORDER_HEIGHT				4

#define	DISPLAY_ACROSS (DISP_WIDTH())

using CONSOLE_TEXT_JUSTIFICATION = enum
{
  LEFT_JUSTIFY,
  RIGHT_JUSTIFY,
  CENTRE_JUSTIFY,
  DEFAULT_JUSTIFY
};

struct CONSOLE
{
  uint32_t topX;
  uint32_t topY;
  uint32_t width;
  uint32_t textDepth;
  bool permanent;
};

/* Definition of a message */
struct CONSOLE_MESSAGE
{
  char text[MAX_CONSOLE_STRING_LENGTH];		// Text of the message
  uint32_t timeAdded;								// When was it added to our list?
  uint32_t JustifyType;
  uint32_t id;
  struct CONSOLE_MESSAGE* psNext;
};

extern char ConsoleString[MAX_CONSOLE_TMP_STRING_LENGTH];

void consolePrintf(const char* layout, ...);
bool addConsoleMessage(const char* messageText, CONSOLE_TEXT_JUSTIFICATION jusType);
void updateConsoleMessages(void);
void initConsoleMessages(void);
void setConsoleMessageDuration(uint32_t time);
void removeTopConsoleMessage(void);
void displayConsoleMessages(void);
void flushConsoleMessages(void);
void setConsoleBackdropStatus(bool state);
void enableConsoleDisplay(bool state);
bool getConsoleDisplayStatus(void);
void setDefaultConsoleJust(CONSOLE_TEXT_JUSTIFICATION defJ);
void setConsoleSizePos(uint32_t x, uint32_t y, uint32_t width);
void setConsolePermanence(bool state, bool bClearOld);
bool mouseOverConsoleBox(void);
uint32_t getNumberConsoleMessages(void);
void setConsoleLineInfo(uint32_t vis);
uint32_t getConsoleLineInfo(void);
void permitNewConsoleMessages(bool allow);
void toggleConsoleDrop(void);

/* Basic wrapper to sprintf - allows convenient printf style game info to be displayed */

//	#ifdef _DEBUG 
//	#define DBCONPRINTF(x)			consolePrintf x
//	#else
//	#define DBCONPRINTF(x)
//	#endif
//
//	#define CONPRINTF(x)			consolePrintf x

/*
 Usage:

  CONPRINTF(StringPointer,(StringPointer,"format",data));
  DBCONPRINTF(StringPointer,(StringPointer,"format",data));

  StringPointer should always be ConsoleString.

 eg.

	CONPRINTF(ConsoleString,(ConsoleString,"Hello %d",123));

	Doing it this way will work on both PC and Playstation.

	Be very carefull that the resulting string is no longer
	than MAX_CONSOLE_TMP_STRING_LENGTH.
*/

#define CONPRINTF(s,x) \
	sprintf x; \
	addConsoleMessage(s,DEFAULT_JUSTIFY);
#ifdef _DEBUG
#define DBCONPRINTF(s,x) \
	sprintf x; \
	addConsoleMessage(s,DEFAULT_JUSTIFY)
#else
#define DBCONPRINTF(s,x)
#endif

#endif
