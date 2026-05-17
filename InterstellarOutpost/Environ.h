#ifndef _environ_h
#define _environ_h

// -------------------------------------------------------------------------------
BOOL waterOnMap(void);
BOOL environInit(void);
void environUpdate(void);
UDWORD environGetValue(UDWORD x, UDWORD y);
UDWORD environGetData(UDWORD x, UDWORD y);
UDWORD map_MistValue(UDWORD x, UDWORD y);
void environShutDown(void);
//this function is called whenever the map changes - load new level or return from an offWorld map
void environReset(void);

// -------------------------------------------------------------------------------
#endif
