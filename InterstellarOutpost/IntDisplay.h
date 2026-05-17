#ifndef _intdisplay_h
#define _intdisplay_h

#include "DroidDef.h"
#include "form.h"
#include "ivisdef.h"
#include "pieTypes.h"
#include "StatsDef.h"
#include "StructureDef.h"
#include "Widget.h"

#define NUM_OBJECTSURFACES		(10)
#define NUM_TOPICSURFACES		(5)
#define NUM_STATSURFACES		(20)
#define NUM_SYSTEM0SURFACES		(10)
#define NUM_OBJECTBUFFERS		(NUM_OBJECTSURFACES*4)
#define NUM_STATBUFFERS			(NUM_STATSURFACES*4)
#define NUM_TOPICBUFFERS		(NUM_TOPICSURFACES*4)
#define NUM_SYSTEM0BUFFERS		(NUM_SYSTEM0SURFACES*8)

/* Power levels are divided by this for power bar display. The extra factor has 
been included so that the levels appear the same for the power bar as for the
power values in the buttons */
#define POWERBAR_SCALE			(5 * WBAR_SCALE/STAT_PROGBARWIDTH)

#define BUTTONOBJ_ROTSPEED		90	// Speed to rotate objects rendered in
// buttons ( degrees per second )

//the two types of button used in the object display (bottom bar)
#define		TOPBUTTON			0
#define		BTMBUTTON			1

enum
{
  IMDTYPE_NONE,
  IMDTYPE_DROID,
  IMDTYPE_DROIDTEMPLATE,
  IMDTYPE_COMPONENT,
  IMDTYPE_STRUCTURE,
  IMDTYPE_RESEARCH,
  IMDTYPE_STRUCTURESTAT,
};

struct TOKENID
{
  char* Token;
  int16_t ID;
};

struct RESEARCHICON
{
  char* Token;
  int16_t ID;
  int16_t IMD;
};

struct BUTTON_SURFACE
{
  uint8* Buffer;		// Bitmap buffer.
  struct iSurface* Surface;	// Ivis surface definition.
};


// I tried to get the PC code working with the above PSX structure but it was having none of it
//  ... sorry about that ... TC
#define RENDERBUTTON_INUSE(x)  ((x)->InUse=true)
#define RENDERBUTTON_NOTINUSE(x)  ((x)->InUse=false)

#define RENDERBUTTON_INITIALISED(x)  ((x)->Initialized=true)
#define RENDERBUTTON_NOTINITIALISED(x)  ((x)->Initialized=false)

#define IsBufferInitialized(x) ((x)->Initialized)
#define IsBufferInUse(x) ((x)->InUse)

struct RENDERED_BUTTON
{
  bool InUse;			// Is it in use.
  bool Initialized;	// Is it initialised.
  int32_t ImdRotation;	// Rotation if button is an IMD.
  uint32_t State;		// Copy of widget's state so we know if state has changed.
  void* Data;			// Any data we want to attach.
  void* Data2;		// Any data we want to attach.
  BUTTON_SURFACE* ButSurf;	// Surface to render the button into.
  //	uint8 *Buffer;		// Bitmap buffer.
  //	iSurface *Surface;	// Ivis surface definition.
};


extern RENDERED_BUTTON TopicBuffers[NUM_TOPICBUFFERS];
extern RENDERED_BUTTON ObjectBuffers[NUM_OBJECTBUFFERS];
extern RENDERED_BUTTON StatBuffers[NUM_STATBUFFERS];
extern RENDERED_BUTTON System0Buffers[NUM_SYSTEM0BUFFERS];
//extern RENDERED_BUTTON System1Buffers[NUM_OBJECTBUFFERS];
//extern RENDERED_BUTTON System2Buffers[NUM_OBJECTBUFFERS];
extern BUTTON_SURFACE TopicSurfaces[NUM_TOPICSURFACES];
extern BUTTON_SURFACE ObjectSurfaces[NUM_OBJECTSURFACES];
extern BUTTON_SURFACE StatSurfaces[NUM_STATSURFACES];
extern BUTTON_SURFACE System0Surfaces[NUM_SYSTEM0SURFACES];

extern uint32_t ManuPower;		// Power required to manufacture the current item.
extern uint16_t ButXPos;
extern uint16_t ButYPos;
extern uint16_t ButWidth, ButHeight;

extern BASE_STATS* CurrentStatsTemplate;

// Set audio IDs for form opening/closing anims.
void SetFormAudioIDs(int OpenID, int CloseID);

// Initialize interface graphics.
void intInitializeGraphics(void);

// Free up interface graphics.
void intDeleteGraphics(void);

// Intialise button surfaces.
void InitializeButtonData(void);

// Free up button surfaces.
void DeleteButtonData(void);

// Get a free RENDERED_BUTTON structure for an object window button.
int32_t GetObjectBuffer(void);

// Clear ( make unused ) all RENDERED_BUTTON structures for the object window.
void ClearObjectBuffers(void);

// Clear ( make unused ) all RENDERED_BUTTON structures for the topic window.
void ClearTopicBuffers(void);

// Clear ( make unused ) a RENDERED_BUTTON structure.
void ClearObjectButtonBuffer(int32_t BufferID);

// Clear ( make unused ) a RENDERED_BUTTON structure.
void ClearTopicButtonBuffer(int32_t BufferID);

void RefreshObjectButtons(void);
void RefreshSystem0Buttons(void);
//void RefreshSystem1Buttons(void);
//void RefreshSystem2Buttons(void);
void RefreshTopicButtons(void);
void RefreshStatsButtons(void);

// Get a free RENDERED_BUTTON structure for a stat window button.
int32_t GetStatBuffer(void);

// Clear ( make unused ) all RENDERED_BUTTON structures for the stat window.
void ClearStatBuffers(void);

/*these have been set up for the Transporter - the design screen DOESN'T use them*/
// Clear ( make unused ) *all* RENDERED_BUTTON structures.
void ClearSystem0Buffers(void);
// Clear ( make unused ) a RENDERED_BUTTON structure.
void ClearSystem0ButtonBuffer(int32_t BufferID);
// Get a free RENDERED_BUTTON structure.
int32_t GetSystem0Buffer(void);

// callback to update the command droid size label
void intUpdateCommandSize(WIDGET* psWidget, struct W_CONTEXT* psContext);

// callback to update the command droid experience
void intUpdateCommandExp(WIDGET* psWidget, struct W_CONTEXT* psContext);

// callback to update the command droid factories
void intUpdateCommandFact(WIDGET* psWidget, struct W_CONTEXT* psContext);

void intUpdateProgressBar(WIDGET* psWidget, struct W_CONTEXT* psContext);

void intUpdateQuantity(WIDGET* psWidget, struct W_CONTEXT* psContext);
//callback to display the factory number
void intAddFactoryInc(WIDGET* psWidget, struct W_CONTEXT* psContext);
//callback to display the production quantity number for a template
void intAddProdQuantity(WIDGET* psWidget, struct W_CONTEXT* psContext);

void intDisplayPowerBar(WIDGET* psWidget, uint32_t xOffset, uint32_t yOffset, uint32_t* pColours);

void intDisplayStatusButton(WIDGET* psWidget, uint32_t xOffset, uint32_t yOffset, uint32_t* pColours);

void intDisplayObjectButton(WIDGET* psWidget, uint32_t xOffset, uint32_t yOffset, uint32_t* pColours);

void intDisplayStatsButton(WIDGET* psWidget, uint32_t xOffset, uint32_t yOffset, uint32_t* pColours);

void AdjustTabFormSize(W_TABFORM* Form, uint32_t* x0, uint32_t* y0, uint32_t* x1, uint32_t* y1);

void intDisplayObjectForm(WIDGET* psWidget, uint32_t xOffset, uint32_t yOffset, uint32_t* pColours);

void intDisplayStatsForm(WIDGET* psWidget, uint32_t xOffset, uint32_t yOffset, uint32_t* pColours);

void intOpenPlainForm(WIDGET* psWidget, uint32_t xOffset, uint32_t yOffset, uint32_t* pColours);

void intClosePlainForm(WIDGET* psWidget, uint32_t xOffset, uint32_t yOffset, uint32_t* pColours);

void intDisplayPlainForm(WIDGET* psWidget, uint32_t xOffset, uint32_t yOffset, uint32_t* pColours);

void intDisplayImage(WIDGET* psWidget, uint32_t xOffset, uint32_t yOffset, uint32_t* pColours);

void intDisplayImageHilight(WIDGET* psWidget, uint32_t xOffset, uint32_t yOffset, uint32_t* pColours);

void intDisplayButtonHilight(WIDGET* psWidget, uint32_t xOffset, uint32_t yOffset, uint32_t* pColours);
void intDisplayAltButtonHilight(WIDGET* psWidget, uint32_t xOffset, uint32_t yOffset, uint32_t* pColours);

void intDisplayButtonFlash(WIDGET* psWidget, uint32_t xOffset, uint32_t yOffset, uint32_t* pColours);

void intDisplayButtonPressed(WIDGET* psWidget, uint32_t xOffset, uint32_t yOffset, uint32_t* pColours);

void intDisplayReticuleButton(WIDGET* psWidget, uint32_t xOffset, uint32_t yOffset, uint32_t* pColours);

void intDisplayTab(WIDGET* psWidget, uint32_t TabType, uint32_t Position, uint32_t Number, bool Selected, bool Hilight, uint32_t x, uint32_t y, uint32_t Width,
                   uint32_t Height);
void intDisplaySystemTab(WIDGET* psWidget, uint32_t TabType, uint32_t Position, uint32_t Number, bool Selected, bool Hilight, uint32_t x, uint32_t y,
                         uint32_t Width, uint32_t Height);
void intDisplaySlider(WIDGET* psWidget, uint32_t xOffset, uint32_t yOffset, uint32_t* pColours);

void intDisplayNumber(WIDGET* psWidget, uint32_t xOffset, uint32_t yOffset, uint32_t* pColours);
void intAddLoopQuantity(WIDGET* psWidget, struct W_CONTEXT* psContext);

void intDisplayEditBox(WIDGET* psWidget, uint32_t xOffset, uint32_t yOffset, uint32_t* pColours);

void OpenButtonRender(uint16_t XPos, uint16_t YPos, uint16_t Width, uint16_t Height);
void CloseButtonRender(void);

void ClearButton(bool Down, uint32_t Size, uint32_t buttonType);

void RenderToButton(IMAGEFILE* ImageFile, uint16_t ImageID, void* Object, uint32_t Player, RENDERED_BUTTON* Buffer, bool Down, uint32_t IMDType,
                    uint32_t buttonType);

void CreateIMDButton(IMAGEFILE* ImageFile, uint16_t ImageID, void* Object, uint32_t Player, RENDERED_BUTTON* Buffer, bool Down, uint32_t IMDType,
                     uint32_t buttonType);

void CreateImageButton(IMAGEFILE* ImageFile, uint16_t ImageID, RENDERED_BUTTON* Buffer, bool Down, uint32_t buttonType);

void CreateBlankButton(RENDERED_BUTTON* Buffer, bool Down, uint32_t buttonType);

void RenderButton(WIDGET* psWidget, RENDERED_BUTTON* Buffer, uint32_t x, uint32_t y, uint32_t buttonType, bool Down);
void RenderImageToButton(IMAGEFILE* ImageFile, uint16_t ImageID, RENDERED_BUTTON* Buffer, bool Down, uint32_t buttonType);
void RenderBlankToButton(RENDERED_BUTTON* Buffer, bool Down, uint32_t buttonType);

//void RenderCompositeDroid(UDWORD Index,iVector *Rotation,iVector *Position);

bool DroidIsRepairing(DROID* Droid);

bool DroidIsBuilding(DROID* Droid);
STRUCTURE* DroidGetBuildStructure(DROID* Droid);
bool DroidGoingToBuild(DROID* Droid);
BASE_STATS* DroidGetBuildStats(DROID* Droid);
iIMDShape* DroidGetIMD(DROID* Droid);
uint32_t DroidGetIMDIndex(DROID* Droid);

bool StructureIsManufacturing(STRUCTURE* Structure);
RESEARCH_FACILITY* StructureGetResearch(STRUCTURE* Structure);
bool StructureIsResearching(STRUCTURE* Structure);
FACTORY* StructureGetFactory(STRUCTURE* Structure);
iIMDShape* StructureGetIMD(STRUCTURE* Structure);

DROID_TEMPLATE* FactoryGetTemplate(FACTORY* Factory);

bool StatIsStructure(BASE_STATS* Stat);
iIMDShape* StatGetStructureIMD(BASE_STATS* Stat, uint32_t Player);
bool StatIsTemplate(BASE_STATS* Stat);
bool StatIsFeature(BASE_STATS* Stat);

int32_t StatIsComponent(BASE_STATS* Stat);
bool StatGetComponentIMD(BASE_STATS* Stat, int32_t compID, iIMDShape** CompIMD, iIMDShape** MountIMD);

bool StatIsResearch(BASE_STATS* Stat);
void StatGetResearchImage(BASE_STATS* psStat, int32_t* Image, iIMDShape** Shape, BASE_STATS** ppGraphicData, bool drawTechIcon);

//displays a border for a form
void intDisplayBorderForm(WIDGET* psWidget, uint32_t xOffset, uint32_t yOffset, uint32_t* pColours);

/* Draws a stats bar for the design screen */
void intDisplayStatsBar(WIDGET* psWidget, uint32_t xOffset, uint32_t yOffset, uint32_t* pColours);
/* Draws a Template Power Bar for the Design Screen */
void intDisplayDesignPowerBar(WIDGET* psWidget, uint32_t xOffset, uint32_t yOffset, uint32_t* pColours);

// Widget callback function to play an audio track.
void WidgetAudioCallback(int AudioID);

// Widget callback to display a contents button for the Transporter
void intDisplayTransportButton(WIDGET* psWidget, uint32_t xOffset, uint32_t yOffset, uint32_t* pColours);
/*draws blips on radar to represent Proximity Display*/
void drawRadarBlips();

/*Displays the proximity messages blips over the world*/
void intDisplayProximityBlips(WIDGET* psWidget, uint32_t xOffset, uint32_t yOffset, uint32_t* pColours);

void intUpdateQuantitySlider(WIDGET* psWidget, struct W_CONTEXT* psContext);

void intDisplayDPButton(WIDGET* psWidget, uint32_t xOffset, uint32_t yOffset, uint32_t* pColours);

void intDisplayTime(WIDGET* psWidget, uint32_t xOffset, uint32_t yOffset, uint32_t* pColours);
void intDisplayNum(WIDGET* psWidget, uint32_t xOffset, uint32_t yOffset, uint32_t* pColours);

void intDisplayResSubGroup(WIDGET* psWidget, uint32_t xOffset, uint32_t yOffset, uint32_t* pColours);

void intDisplayMissionClock(WIDGET* psWidget, uint32_t xOffset, uint32_t yOffset, uint32_t* pColours);

void intDisplayAllyIcon(WIDGET* psWidget, uint32_t xOffset, uint32_t yOffset, uint32_t* pColours);

bool DroidIsDemolishing(DROID* Droid);

void drawBlueBox(uint32_t x, uint32_t y, uint32_t w, uint32_t h);

#endif
