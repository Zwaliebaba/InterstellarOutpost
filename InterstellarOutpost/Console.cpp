#include "pch.h"
#include "Console.h"
#include "Base.h"
#include "GTime.h"
#include "TextDraw.h"
#include "LegacyAudio.h"
#include "audio_id.h"
#include "Renderer.h"    // New unified API
#include "pieBlitFunc.h" // Still needed for pie_DrawFormattedText
#include "piedef.h"
#include "rendmode.h"

/* Alex McLean, Pumpkin Studios, EIDOS Interactive */

/* Is the console history on or off */
static bool bConsoleDropped = false;

/* Stores the console dimensions and states */
static CONSOLE mainConsole;

/* Static storage for the maximum possible number of console messages */
static CONSOLE_MESSAGE consoleStorage[MAX_CONSOLE_MESSAGES];

/* Maximum drop */
#define	MAX_DROP	32
static uint32_t history[MAX_DROP];

/* Pointer to linked list of active messages - points to elements of the array above */
static CONSOLE_MESSAGE* consoleMessages;

/* Where in the array are we - it's cyclic */
static uint32_t messageIndex;

/* How many lines in the console history */
static uint32_t consoleDrop = MAX_DROP;

static uint32_t maxDrop;

#define DROP_DROPPING	1
#define DROP_CLOSING	2
#define DROP_STATIC		3
#define DROP_CLOSED		4
#define DROP_STEP_INTERVAL	(15)

/* Console history state */
static uint32_t dropState;

/* How many messages are presently active */
static uint32_t numActiveMessages;

/* How long do messages last for? */
static uint32_t messageDuration;

static uint32_t lastDropChange = 0;

/* Is there a box under the console text? */
static bool bTextBoxActive;

/* Is the console being displayed? */
static bool bConsoleDisplayEnabled;

/* How many lines are displayed */
static uint32_t consoleVisibleLines;

/* Whether new messages are allowed to be added */
static int allowNewMessages;

/* What's the default justification */
static CONSOLE_TEXT_JUSTIFICATION defJustification;

static uint32_t messageId;	// unique ID

// Global string for new console messages.
char ConsoleString[MAX_CONSOLE_TMP_STRING_LENGTH];

uint32_t displayOldMessages(void);

/* Sets the system up */
void initConsoleMessages(void)
{
  messageIndex = 0;

  /* Console can extend to half screen height */
  maxDrop = ((DISP_HEIGHT / iV_GetTextLineSize()) / 2);

  if (maxDrop > 32)
    maxDrop = 32;

  consoleDrop = maxDrop;//MAX_DROP;

  dropState = DROP_CLOSED;

  /* No active messages to begin with */
  numActiveMessages = 0;

  lastDropChange = 0;

  bConsoleDropped = false;

  /* Linked list is empty */
  consoleMessages = nullptr;

  /* Setup how long messages are displayed for... */
  setConsoleMessageDuration(DEFAULT_MESSAGE_DURATION);

  /* No box under the text */
  setConsoleBackdropStatus(true);

  /* Turn on the console display */
  enableConsoleDisplay(true);

  /* Set left justification as default */
  setDefaultConsoleJust(LEFT_JUSTIFY);

  /*	Set up the console size and postion 
    x,y,width */
  setConsoleSizePos(16, 16, DISP_WIDTH() - 32);

  setConsoleLineInfo(MAX_CONSOLE_MESSAGES / 4 + 4);

  /* We're not initially having permanent messages */
  setConsolePermanence(false,true);

  /* Allow new messages */
  permitNewConsoleMessages(true);
}

void toggleConsoleDrop(void)
{
  /* If it's closed ... */
  if (bConsoleDropped == false)
  {
    dropState = DROP_DROPPING;
    consoleDrop = 0;
    bConsoleDropped = true;

    audio_PlayTrack(ID_SOUND_WINDOWOPEN);
  }
  else
  {
    /* It's already open (or opening) */
    dropState = DROP_CLOSING;
    audio_PlayTrack(ID_SOUND_WINDOWCLOSE);
  }
}

/* Adds a string to the console. */
static bool _addConsoleMessage(const char* messageText, CONSOLE_TEXT_JUSTIFICATION jusType)
{
  CONSOLE_MESSAGE* psMessage;

  /* Just don't add it if there's too many already */
  if (numActiveMessages >= MAX_CONSOLE_MESSAGES - 1)
    return (false);

  /* Don't allow it to be added if we've disabled adding of new messages */
  if (!allowNewMessages)
    return (false);

  /* Is the string too long? */
  uint32_t textLength = strlen(messageText);

  ASSERT_TEXT(textLength<MAX_CONSOLE_STRING_LENGTH,
              "Attempt to add a message to the console that exceeds MAX_CONSOLE_STRING_LENGTH");

  /* Are we using a defualt justification? */
  if (jusType == DEFAULT_JUSTIFY)
  {
    /* Then set it */
    jusType = defJustification;
  }
  /* Precalculate and store (quicker!) the indent for justified text */
  switch (jusType)
  {
    /* Allign to left edge of screen */
    case LEFT_JUSTIFY:
      consoleStorage[messageIndex].JustifyType = FTEXT_LEFTJUSTIFY;
      break;

    /* Allign to right edge of screen */
    case RIGHT_JUSTIFY:
      consoleStorage[messageIndex].JustifyType = FTEXT_RIGHTJUSTIFY;
      break;

    /* Allign to centre of the screen,NOT TO CENTRE OF CONSOLE!!!!!! */
    case CENTRE_JUSTIFY:
      consoleStorage[messageIndex].JustifyType = FTEXT_CENTRE;
      break;
    /* Gone tits up by the looks of it */
    default: Fatal("Weirdy type of text justification for console print");
      break;
  }

  /* Copy over the text of the message */
  strcpy(consoleStorage[messageIndex].text, messageText);

  /* Set the time when it was added - this might not be needed */
  consoleStorage[messageIndex].timeAdded = gameTime2;

  /* This is the present newest message */
  consoleStorage[messageIndex].psNext = nullptr;

  consoleStorage[messageIndex].id = 0;

  /* Are there no messages? */
  if (consoleMessages == nullptr)
    consoleMessages = &consoleStorage[messageIndex];
  else
  {
    /* Get to the last element in our message list */
    for (psMessage = consoleMessages; psMessage->psNext; psMessage = psMessage->psNext) {}
    /* Add it to the end */
    psMessage->psNext = &consoleStorage[messageIndex];
  }

  /* Move on in our array */
  if (messageIndex++ >= MAX_CONSOLE_MESSAGES - 1)
  {
    /* Reset */
    messageIndex = 0;
  }

  /* There's one more active console message */
  numActiveMessages++;
  return (true);
}

bool addConsoleMessage(const char* messageText, CONSOLE_TEXT_JUSTIFICATION jusType)
{
  return _addConsoleMessage(messageText, jusType);
}

uint32_t getNumberConsoleMessages(void) { return (numActiveMessages); }

void updateConsoleMessages(void)
{
  if (dropState == DROP_DROPPING)
  {
    if (gameTime - lastDropChange > DROP_STEP_INTERVAL)
    {
      lastDropChange = gameTime;
      if (++consoleDrop > maxDrop)//MAX_DROP)
      {
        consoleDrop = maxDrop;//MAX_DROP;
        dropState = DROP_STATIC;
      }
    }
  }
  else if (dropState == DROP_CLOSING)
  {
    if (gameTime - lastDropChange > DROP_STEP_INTERVAL)
    {
      lastDropChange = gameTime;
      if (consoleDrop)
        consoleDrop--;
      else
      {
        dropState = DROP_CLOSED;
        bConsoleDropped = false;
      }
    }
  }

  /* Don't do anything for DROP_STATIC */

  /* If there are no messages or we're on permanent then exit */
  if (consoleMessages == nullptr || mainConsole.permanent)
    return;

  /* Time to kill the top one ?*/
  if (gameTime2 - consoleMessages->timeAdded > messageDuration)
  {
    consoleMessages->id = messageId++;
    /* Is this the only message? */
    if (consoleMessages->psNext == nullptr)
    {
      /* Then list is now empty */
      consoleMessages = nullptr;
    }
    else
    {
      /* Otherwise point it at the next one */
      consoleMessages = consoleMessages->psNext;
    }
    /* There's one less active console message */
    numActiveMessages--;
  }
}

/* 
	Allows us to specify how long messages will stay on screen for. 
*/
void setConsoleMessageDuration(uint32_t time) { messageDuration = time; }

/*	
	Allows us to remove the top message on screen.
	This and the function above should be sufficient to allow
	us to put up messages that stay there until we remove them
	ourselves - be sure and reset message duration afterwards 
*/
void removeTopConsoleMessage(void)
{
  /* No point unless there is at least one */
  if (consoleMessages != nullptr)
  {
    /* Is this the only message? */
    if (consoleMessages->psNext == nullptr)
    {
      /* Then list is now empty */
      consoleMessages = nullptr;
    }
    else
    {
      /* Otherwise point it at the next one */
      consoleMessages = consoleMessages->psNext;
    }
    /* There's one less active console message */
    numActiveMessages--;
  }
}

/* Clears all console messages */
void flushConsoleMessages(void)
{
  consoleMessages = nullptr;
  numActiveMessages = 0;
  messageId = 0;
}

/* Displays all the console messages */
void displayConsoleMessages(void)
{
  CONSOLE_MESSAGE* psMessage;
  uint32_t exceed;

  /* Are there any to display? */
  if (consoleMessages == nullptr && !bConsoleDropped)
  {
    /* No point - so get out */
    return;
  }

  /* Return if it's disabled */
  if (!bConsoleDisplayEnabled)
    return;

  /* Haven't done any yet */
  uint32_t numProcessed = 0;

  /* Get the travel to the next line */
  uint32_t linePitch = iV_GetTextLineSize();

  Renderer::SetDepthMode(DepthMode::AlwaysWrite);
  Renderer::SetFogEnabled(false);
  iV_SetTextColour(-1);

  uint32_t drop = 0;
  if (bConsoleDropped)
    drop = displayOldMessages();
  if (consoleMessages == nullptr)
    return;

  /* Do we want a box under it? */
  if (bTextBoxActive)
  {
    for (psMessage = consoleMessages, exceed = 0; psMessage && (numProcessed < consoleVisibleLines) && (exceed < 4)
         ; // ho ho ho!!! 
         psMessage = psMessage->psNext)
      if (static_cast<uint32_t>(iV_GetTextWidth(psMessage->text)) > mainConsole.width)
        exceed++;

    /* How big a box is necessary? */
    uint32_t boxDepth = (numActiveMessages > consoleVisibleLines ? consoleVisibleLines - 1 : numActiveMessages - 1);
    /* Add on the extra - hope it doesn't exceed two lines! */
    boxDepth += exceed;
    /* GET RID OF THE MAGIC NUMBERS BELOW */
    uint32_t clipDepth = (mainConsole.topY + (boxDepth * linePitch) + CON_BORDER_HEIGHT + drop);
    if (clipDepth > (DISP_HEIGHT - linePitch))
      clipDepth = (DISP_HEIGHT - linePitch);
    iV_TransBoxFill(mainConsole.topX - CON_BORDER_WIDTH, mainConsole.topY - mainConsole.textDepth - CON_BORDER_HEIGHT + drop + 1,
                    mainConsole.topX + mainConsole.width, clipDepth);
  }

  /* Stop when we've drawn enough or we're at the end */
  uint32_t MesY = mainConsole.topY + drop;
  for (psMessage = consoleMessages, numProcessed = 0; psMessage && numProcessed < consoleVisibleLines && MesY < (DISP_HEIGHT -
         linePitch); psMessage = psMessage->psNext)
  {
    /* Draw the text string */
    MesY = pie_DrawFormattedText(psMessage->text, mainConsole.topX, MesY, mainConsole.width, psMessage->JustifyType,false);
    /* Move on */
    numProcessed++;
  }
}

/* Do up to the last 8 messages.... Returns how many it did... */
uint32_t displayOldMessages(void)
{
  uint32_t i;
  bool bGotIt;
  uint32_t marker;
  uint32_t linePitch;
  //UDWORD	buildWidth;
  //STRING	buildData[255];

  /* Check there actually are any messages */
  uint32_t thisIndex = messageId;
  uint32_t count = 0;

  if (thisIndex)
  {
    bool bQuit = false;
    while (!bQuit)
    {
      for (i = 0, bGotIt = false; i < MAX_CONSOLE_MESSAGES && !bGotIt; i++)
      {
        if (consoleStorage[i].id == thisIndex - 1)
        {
          bGotIt = true;
          marker = i;
        }
      }
      /* We found an older one */
      if (bGotIt)
        history[count++] = marker;
      else
        bQuit = true;	// count holds how many we got
      if (thisIndex)
      {
        /* Look for an older one */
        thisIndex--;
      }
      else
        bQuit = true;	// We've reached the big bang - there is nothing older...
      /* History can only hold so many */
      if (count >= consoleDrop)
        bQuit = true;
    }
  }

  if (!count)
  {
    /* there are messages - just no old ones yet */
    return (0);
  }

  if (count)
  {
    /* Get the line pitch */
    linePitch = iV_GetTextLineSize();

    iV_TransBoxFill(mainConsole.topX - CON_BORDER_WIDTH, mainConsole.topY - mainConsole.textDepth - CON_BORDER_HEIGHT,
                    mainConsole.topX + mainConsole.width, mainConsole.topY + ((count) * linePitch) + CON_BORDER_HEIGHT - linePitch);
  }

  uint32_t MesY = mainConsole.topY;
  /* Render what we found */
  for (i = count - 1; i > 0; i--)
  {
    /* Draw the text string */
    MesY = pie_DrawFormattedText(consoleStorage[history[i]].text, mainConsole.topX, MesY, mainConsole.width,
                                 consoleStorage[history[i]].JustifyType, false);
  }
  /* Draw the top one */
  (void)pie_DrawFormattedText(consoleStorage[history[0]].text, mainConsole.topX, MesY, mainConsole.width,
                              consoleStorage[history[0]].JustifyType, false);

  /* Return how much to drop the existing console by... Fix this for lines>screenWIDTH */
  if (count)
    return ((count) * linePitch);
  return (0);
}

/* Allows toggling of the box under the console text */
void setConsoleBackdropStatus(bool state) { bTextBoxActive = state; }

/* 
	Turns on and off display of console. It's worth
	noting that this is just the display so if you want
	to make sure that when it's turned back on again, there
	are no messages, the call flushConsoleMessages first.
*/
void enableConsoleDisplay(bool state) { bConsoleDisplayEnabled = state; }

/* Sets the default justification for text */
void setDefaultConsoleJust(CONSOLE_TEXT_JUSTIFICATION defJ)
{
  switch (defJ)
  {
    case LEFT_JUSTIFY:
    case RIGHT_JUSTIFY:
    case CENTRE_JUSTIFY:
      defJustification = defJ;
      break;
    default: Fatal("Weird default text justification for console");
      break;
  }
}

/* Allows positioning of the console on screen */
void setConsoleSizePos(uint32_t x, uint32_t y, uint32_t width)
{
  mainConsole.topX = x;
  mainConsole.topY = y;
  mainConsole.width = width;

  /* Should be done below */
  mainConsole.textDepth = 8;
  flushConsoleMessages();
}

/*	Establishes whether the console messages stay there */
void setConsolePermanence(bool state, bool bClearOld)
{
  if (mainConsole.permanent == true && state == false)
  {
    if (bClearOld)
      flushConsoleMessages();
    mainConsole.permanent = false;
  }
  else
  {
    if (bClearOld)
      flushConsoleMessages();
    mainConsole.permanent = state;
  }
}

/* TRUE or FALSE as to whether the mouse is presently over the console window */
bool mouseOverConsoleBox(void)
{
  if ((static_cast<uint32_t>(mouseX()) > mainConsole.topX)	// condition 1
    && (static_cast<uint32_t>(mouseY()) > mainConsole.topY)	// condition 2
    && (static_cast<uint32_t>(mouseX()) < mainConsole.topX + mainConsole.width)	//condition 3
    && (static_cast<uint32_t>(mouseY()) < (mainConsole.topY + iV_GetTextLineSize() * numActiveMessages))	//condition 4
  )
    return (true);
  return (false);
}

/* Sets up how many lines are allowed and how many are visible */
void setConsoleLineInfo(uint32_t vis)
{
  ASSERT_TEXT(vis<=MAX_CONSOLE_MESSAGES, "Request for more visible lines in the console than exist");
  consoleVisibleLines = vis;
}

/* get how many lines are allowed and how many are visible */
uint32_t getConsoleLineInfo(void) { return consoleVisibleLines; }

void consolePrintf(const char* layout, ...)
{
  char consoleString[MAX_CONSOLE_STRING_LENGTH];
  va_list arguments;		// Formatting info

  /* Boot off the argument List */
  va_start(arguments, layout);

  /* 'print' it out into our buffer */
  (void)vsprintf(consoleString, layout, arguments);

  /* Add the message through the normal channels! */
  addConsoleMessage(consoleString, DEFAULT_JUSTIFY);

  /* Close arguments */
  va_end(arguments);
}

void permitNewConsoleMessages(bool allow) { allowNewMessages = allow; }

bool getConsoleDisplayStatus(void) { return (bConsoleDisplayEnabled); }

void conShowReplayWav(void) {}
