#pragma once

#include "Base.h"

// maximum number of lines in a formation
#define F_MAXLINES		4
// maximum number of unit members of a formation (cannot be more that 128)
#define F_MAXMEMBERS	20

// information about a formation line
// a linked list of the formation members on this line is maintained
// using their index in the asMembers array.  (-1 == 'NULL')
// (cuts down the memory use over proper pointers)
struct F_LINE
{
  int16_t xoffset, yoffset;	// position relative to center
  int16_t dir;				// orientation of line
  int8_t member;				// first member in the 'linked list' of members
};

// information about a formation member
struct F_MEMBER
{
  int8_t line;			// which line this member is on
  int8_t next;			// the next member on this line
  int16_t dist;			// distance along the line
  BASE_OBJECT* psObj;			// the member unit
};

// information about a formation
struct FORMATION
{
  int16_t refCount;	// number of units using the formation

  int16_t size;	// maximum length of the lines
  int16_t rankDist;	// seperation between the ranks
  int16_t dir;	// direction of the formation
  int32_t x, y;	// position of the front of the formation

  // the lines that make up a formation
  F_LINE asLines[F_MAXLINES];
  int16_t numLines;
  uint8_t maxRank;

  // the units that have a position allocated in the formation
  int8_t free;
  F_MEMBER asMembers[F_MAXMEMBERS];

  // formation speed (currently speed of slowest member) - GJ - sorry.
  uint32_t iSpeed;

  struct FORMATION* psNext;
};

