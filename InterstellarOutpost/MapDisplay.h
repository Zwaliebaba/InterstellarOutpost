#pragma once

#include "ivisdef.h"
#include "ResearchDef.h"

/* MapDisplay.h */

#define BUFFER_GRIDX	22
#define BUFFER_GRIDY	22

/*Flag to switch code for bucket sorting in renderFeatures etc 
  for the renderMapToBuffer code */
/*This is no longer used but may be useful for testing so I've left it in - maybe
get rid of it eventually? - AB 1/4/98*/
extern bool godMode;

// The surface to render Message information into for the Intelligence Screen
extern iSurface* mapSurface;

/*	Sets up a map surface by allocating the necessary memory and assigning world
	variables for the renderer to work with */
iSurface* setUpMapSurface(UDWORD width, UDWORD height);

void renderResearchToBuffer(iSurface* pSurface, RESEARCH* psResearch, UDWORD OriginX, UDWORD OriginY);

void releaseMapSurface(struct iSurface* pSurface);
