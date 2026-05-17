#ifndef _environ_h
#define _environ_h

// -------------------------------------------------------------------------------
bool waterOnMap(void);
bool environInit(void);
void environUpdate(void);
uint32_t environGetValue(uint32_t x, uint32_t y);
uint32_t environGetData(uint32_t x, uint32_t y);
uint32_t map_MistValue(uint32_t x, uint32_t y);
void environShutDown(void);
//this function is called whenever the map changes - load new level or return from an offWorld map
void environReset(void);

// -------------------------------------------------------------------------------
#endif
