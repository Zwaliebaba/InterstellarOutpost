#include "pch.h"
#include "MapDisplay.h"
#include "Component.h"
#include "Display3d.h"
#include "HCI.h"
#include "IntDisplay.h"
#include "ivisdef.h"
#include "piedef.h"
#include "Renderer.h"
#include "vid.h"

#define MAX_MAP_GRID	32
#define ROTATE_ANGLE	5

int32_t elevation;
iVector mapPos, mapView;
POINT sP1, sP2, sP3, sP4;
POINT* psP1,* psP2,* psP3,* psP4,* psPTemp;

#define MAX_INTEL_SHADES		20

//colours used to 'paint' the background of 3D view
uint32_t intelColours[MAX_INTEL_SHADES];

/* ----------------------------------------------------------------------------------------- */
/* Functions */
iSurface* setUpMapSurface(uint32_t width, uint32_t height)
{
  /* Get the required memory for the render surface */
  void* bufSpace = malloc(width*height);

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
    /* Free up old buffer if necessary */
    if (pSurface->buffer != nullptr)
      free(pSurface->buffer);
    free(pSurface);
  }
}

void renderResearchToBuffer(iSurface* pSurface, RESEARCH* psResearch, uint32_t OriginX, uint32_t OriginY)
{
  static uint32_t angle = 0;

  BASE_STATS* psResGraphic;
  uint32_t IMDType;
  iVector Rotation, Position;
  int32_t scale;

  // Set identity (present) context
  Renderer::PushMatrix();

  Renderer::SetGeometricOffset(OriginX + 10, OriginY + 10);

  // Pitch down a bit 
  //Transform::RotateX(DEG(-30));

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
      uint32_t basePlateSize = getStructureStatSize((STRUCTURE_STATS*)psResearch->psStat);
      if (basePlateSize == 1)
      {
        scale = RESEARCH_COMPONENT_SCALE / 2;
        /*HACK HACK HACK! 
        if its a 'tall thin (ie tower)' structure stat with something on 
        the top - offset the position to show the object on top*/
        if (((STRUCTURE_STATS*)psResearch->psStat)->pIMD->nconnectors && getStructureStatHeight((STRUCTURE_STATS*)psResearch->psStat) > TOWER_HEIGHT)
          Position.y -= 30;
      }
      else if (basePlateSize == 2)
        scale = RESEARCH_COMPONENT_SCALE / 4;
      else
        scale = RESEARCH_COMPONENT_SCALE / 5;
    }
    else
    {
      uint32_t compID = StatIsComponent(psResearch->psStat);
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
    uint32_t Radius = getResearchRadius(psResGraphic);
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
    displayComponentButton(psResGraphic, &Rotation, &Position,true, scale);
  else if (IMDType == IMDTYPE_RESEARCH)
    displayResearchButton(psResGraphic, &Rotation, &Position,true, scale);
  else if (IMDType == IMDTYPE_STRUCTURESTAT)
    displayStructureStatButton((STRUCTURE_STATS*)psResGraphic, selectedPlayer, &Rotation, &Position,true, scale);
  else
    Fatal("renderResearchToBuffer: Unknown PIEType");

  // close matrix context
  Renderer::PopMatrix();
}
