#include "pch.h"
#include "MapDisplay.h"
#include "Component.h"
#include "Display3d.h"
#include "HCI.h"
#include "IntDisplay.h"
#include "intelmap.h"
#include "IntImage.h"
#include "ivisdef.h"
#include "Map.h"
#include "piedef.h"
#include "pieMatrix.h"
#include "piestate.h"
#include "Texture.h"
#include "vid.h"

#define MAX_MAP_GRID	32
#define ROTATE_ANGLE	5

//only used in software
/*fills the map buffer with a bitmap prior to drawing in it*/
static void fillMapBufferWithBitmap(iSurface* surface);

//fill the intelColours array with the colours used for the background
//static void setUpIntelColours(void);
/* ----------------------------------------------------------------------------------------- */

static iTexture texturePage = {6, 64, 64, nullptr};
SDWORD elevation;
iVector mapPos, mapView;
static SDWORD mapGridWidth, mapGridHeight, mapGridMidX, mapGridMidY;
static SDWORD mapGridX, mapGridZ;
static SDWORD gridDivX, gridDivZ;
static iVector tileScreenCoords[MAX_MAP_GRID][MAX_MAP_GRID];
POINT sP1, sP2, sP3, sP4;
POINT* psP1,* psP2,* psP3,* psP4,* psPTemp;

/*Flag to switch code for bucket sorting in renderFeatures etc 
  for the renderMapToBuffer code */
/*This is no longer used but may be useful for testing so I've left it in - maybe
get rid of it eventually? - AB 1/4/98*/
BOOL doBucket = TRUE;

#define MAX_INTEL_SHADES		20

//colours used to 'paint' the background of 3D view
UDWORD intelColours[MAX_INTEL_SHADES];

/* ----------------------------------------------------------------------------------------- */
/* Functions */
iSurface* setUpMapSurface(UDWORD width, UDWORD height)
{
  /* Get the required memory for the render surface */
  void* bufSpace = MALLOC(width*height);

  //initialise the buffer
  memset(bufSpace, 0, (width * height));

  /* Exit if we can't get it! */
  ASSERT_TEXT(bufSpace!=NULL,"Can't get the memory for the map buffer");

  /* Build our new surface */
  iSurface* pMapSurface = iV_SurfaceCreate(REND_SURFACE_USR, width, height, 10, 10, static_cast<uint8*>(bufSpace));

  /* Exit if we can't get it! */
  ASSERT_TEXT(pMapSurface!=NULL,"Whoa - can't make surface for map");

  /*	Return a pointer to our surface - from this they can get the rendered buffer
    as well as info about width and height etc. */
  return (pMapSurface);
}

void releaseMapSurface(iSurface* pSurface)
{
  /* Free up old alloaction if necessary */
  if (pSurface != nullptr)
  {
#ifdef _WIN32
    /* Free up old buffer if necessary */
    if (pSurface->buffer != nullptr)
      FREE(pSurface->buffer);
#endif
    FREE(pSurface);
  }
}

//only used in software
/*fills the map buffer with a bitmap*/
void fillMapBufferWithBitmap(iSurface* surface)
{
  UBYTE* toFill = surface->buffer;
  UDWORD extraWidth = MSG_BUFFER_WIDTH - surface->width;

  IMAGEDEF* pImageDef = &IntImages->ImageDefs[IMAGE_BUT0_UP];
  UDWORD Modulus = IntImages->TexturePages[pImageDef->TPageID].width;

  iBitmap* pBitmapBuffer = IntImages->TexturePages[pImageDef->TPageID].bmp;
  UDWORD x0 = static_cast<UDWORD>(pImageDef->Tu) + 5;
  UDWORD y0 = static_cast<UDWORD>(pImageDef->Tv) + 5;
  //pBitmapBuffer += (x0 + y0 * Modulus);

  UDWORD bitmapWidth = pImageDef->Width - 10;
  UDWORD bitmapHeight = pImageDef->Height - 10;
  UDWORD surfaceWidth = static_cast<UDWORD>(surface->width);
  UDWORD surfaceHeight = static_cast<UDWORD>(surface->height);

  for (UDWORD y = 0; y < surfaceHeight; y++)
  {
    for (UDWORD x = 0; x < surfaceWidth; x++)
    {
      //get the source x/y for this destination
      UDWORD xSource = x * bitmapWidth / surfaceWidth;
      UDWORD ySource = y * bitmapHeight / surfaceHeight;

      *toFill++ = pBitmapBuffer[x0 + xSource + (y0 + ySource) * Modulus];
    }
    toFill += extraWidth;
  }
}

void renderResearchToBuffer(iSurface* pSurface, RESEARCH* psResearch, UDWORD OriginX, UDWORD OriginY)
{
  static UDWORD angle = 0;

  BASE_STATS* psResGraphic;
  UDWORD IMDType;
  iVector Rotation, Position;
  SDWORD scale;

  if (!pie_Hardware())
  {
    //Ensure all rendering is done to our bitmap and not to back or primary buffer
    iV_RenderAssign(iV_MODE_SURFACE, pSurface);
    //fill with IMAGE_BUT0 graphic
    fillMapBufferWithBitmap(pSurface);
  }

  // Set identity (present) context
  pie_MatBegin();

  if (pie_Hardware())
    pie_SetGeometricOffset(OriginX + 10, OriginY + 10);
  else
    pie_SetGeometricOffset(pSurface->width / 2, pSurface->height / 2);

  // Pitch down a bit 
  //pie_MatRotX(DEG(-30));

  // Rotate round
  angle += ROTATE_ANGLE;
  if (angle > 360)
    angle -= 360;

  Position.x = 0;
  Position.y = 0;
  Position.z = BUTTON_DEPTH;

  // Rotate round
  Rotation.x = -30;
  Rotation.y = angle;
  Rotation.z = 0;

  //draw the IMD for the research
  if (psResearch->psStat)
  {
    //we have a Stat associated with this research topic
    if (StatIsStructure(psResearch->psStat))
    {
      //this defines how the button is drawn
      IMDType = IMDTYPE_STRUCTURESTAT;
      psResGraphic = psResearch->psStat;
      //set up the scale
      UDWORD basePlateSize = getStructureStatSize((STRUCTURE_STATS*)psResearch->psStat);
      if (basePlateSize == 1)
      {
        scale = RESEARCH_COMPONENT_SCALE / 2;
        /*HACK HACK HACK! 
        if its a 'tall thin (ie tower)' structure stat with something on 
        the top - offset the position to show the object on top*/
        if (((STRUCTURE_STATS*)psResearch->psStat)->pIMD->nconnectors AND getStructureStatHeight((STRUCTURE_STATS*)psResearch->psStat) > TOWER_HEIGHT)
          Position.y -= 30;
      }
      else if (basePlateSize == 2)
        scale = RESEARCH_COMPONENT_SCALE / 4;
      else
        scale = RESEARCH_COMPONENT_SCALE / 5;
    }
    else
    {
      UDWORD compID = StatIsComponent(psResearch->psStat);
      if (compID != COMP_UNKNOWN)
      {
        //this defines how the button is drawn
        IMDType = IMDTYPE_COMPONENT;
        psResGraphic = psResearch->psStat;
        scale = RESEARCH_COMPONENT_SCALE;
      }
      else
      {
        Fatal("intDisplayMessageButton: invalid stat");
        IMDType = IMDTYPE_RESEARCH;
        psResGraphic = (BASE_STATS*)psResearch;
      }
    }
  }
  else
  {
    //no Stat for this research topic so use the research topic to define what is drawn
    psResGraphic = (BASE_STATS*)psResearch;
    IMDType = IMDTYPE_RESEARCH;
  }

  //scale the research according to size of IMD
  if (IMDType == IMDTYPE_RESEARCH)
  {
    UDWORD Radius = getResearchRadius(psResGraphic);
    if (Radius <= 100)
      scale = RESEARCH_COMPONENT_SCALE / 2;
    else if (Radius <= 128)
      scale = RESEARCH_COMPONENT_SCALE / 3;
    else if (Radius <= 256)
      scale = RESEARCH_COMPONENT_SCALE / 4;
    else
      scale = RESEARCH_COMPONENT_SCALE / 5;
  }

  /* display the IMDs */
  if (IMDType == IMDTYPE_COMPONENT)
    displayComponentButton(psResGraphic, &Rotation, &Position,TRUE, scale);
  else if (IMDType == IMDTYPE_RESEARCH)
    displayResearchButton(psResGraphic, &Rotation, &Position,TRUE, scale);
  else if (IMDType == IMDTYPE_STRUCTURESTAT)
    displayStructureStatButton((STRUCTURE_STATS*)psResGraphic, selectedPlayer, &Rotation, &Position,TRUE, scale);
  else
    Fatal("renderResearchToBuffer: Unknown PIEType");

  // close matrix context
  pie_MatEnd();

  if (!pie_Hardware())
    // Tell renderer we're back to back buffer 
    iV_RenderAssign(iV_MODE_4101, &rendSurface);
}
