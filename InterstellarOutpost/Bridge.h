#ifndef _bridge_h
#define _bridge_h

#include "StructureDef.h"

/* Shift these out into a header file */
#define MINIMUM_BRIDGE_SPAN 2
#define MAXIMUM_BRIDGE_SPAN	12
#define BRIDGE_END_HORIZ 1
#define BRIDGE_END_VERT  2
#define BRIDGE_MID_HORIZ 3
#define BRIDGE_MID_VERT  4

struct BRIDGE_INFO
{
  uint32_t startX, startY, endX, endY;			// Copy of coordinates of bridge. 
  uint32_t heightChange;						// How much to raise lowest end by.
  uint32_t bridgeHeight;						// How high are the sections?
  uint32_t bridgeLength;						// How many tiles long?
  bool bConstantX, startHighest;			// Which axis is it on and which end is highest?
};

/* Establishes whether a bridge could be built along the coordinates given */
bool bridgeValid(uint32_t startX, uint32_t startY, uint32_t endX, uint32_t endY);
/* Draws a wall section - got to be in world matrix context thogh! */
bool renderBridgeSection(const STRUCTURE* _psStructure);
/* Will provide you with everything you ever wanted to know about your bridge but were afraid to ask */
void getBridgeInfo(uint32_t startX, uint32_t startY, uint32_t endX, uint32_t endY, BRIDGE_INFO* info);

/* FIX ME - this is used in debug to test the bridge build code */
void testBuildBridge(uint32_t startX, uint32_t startY, uint32_t endX, uint32_t endY);

#endif
