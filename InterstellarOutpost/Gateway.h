/*
 * Gateway.h
 *
 * Interface to routing gateway code.
 *
 */
#ifndef _gateway_h
#define _gateway_h

#include "GatewayDef.h"

// the list of gateways on the current map
extern GATEWAY* psGateways;
// the RLE map zones for each tile
extern uint8_t** apRLEZones;

// the number of map zones
extern int32_t gwNumZones;

// The zone equivalence tables
extern uint8_t* aNumEquiv;
extern uint8_t** apEquivZones;

extern uint8_t* aZoneReachable;

// Initialize the gateway system
bool gwInitialize(void);

// Shutdown the gateway system
void gwShutDown(void);

// Add a gateway to the system
bool gwNewGateway(int32_t x1, int32_t y1, int32_t x2, int32_t y2);

// Add a land/water link gateway to the system
bool gwNewLinkGateway(int32_t x, int32_t y);

// add the land/water link gateways
bool gwGenerateLinkGates(void);

// Release a gateway
void gwFreeGateway(GATEWAY* psDel);

// load a gateway list

// Process the map to create all the map zones
bool gwProcessMap(void);

// Create a new blank RLE Zone map suitable for creating zones in
bool gwCreateBlankZoneMap(void);

// link all the gateways together
bool gwLinkGateways(void);

// check all the zones are of reasonable sizes
void gwCheckZoneSizes(void);

// check if a zone is in the equivalence table for a water zone
bool gwZoneInEquiv(int32_t mainZone, int32_t checkZone);

// Set the zone for a coordinate
void gwSetZone(int32_t x, int32_t y, int32_t zone);

// Look up the zone for a coordinate
int32_t gwGetZone(int32_t x, int32_t y);

// Create a new empty zone map but don't allocate the actual zones yet.
bool gwNewZoneMap(void);

// Create a new empty zone map line in the zone map.
uint8_t* gwNewZoneLine(uint32_t Line, uint32_t Size);

// Create a NULL zone map for when there is no zone info loaded
bool gwCreateNULLZoneMap(void);

// release the RLE Zone map
void gwFreeZoneMap(void);

// get the size of the map
int32_t gwMapWidth(void);
int32_t gwMapHeight(void);

// set the gateway flag on a tile
void gwSetGatewayFlag(int32_t x, int32_t y);
// clear the gateway flag on a tile
void gwClearGatewayFlag(int32_t x, int32_t y);

// check whether a tile is water
bool gwTileIsWater(uint32_t x, uint32_t y);

// Get the gateway list.
GATEWAY* gwGetGateways(void);

// Get number of zone lines.
uint32_t gwNumZoneLines(void);

// Get size of a zone line in bytes.
uint32_t gwZoneLineSize(uint32_t Line);

// create an empty equivalence table
bool gwNewEquivTable(int32_t numZones);

// release the equivalence table
void gwFreeEquivTable(void);

// set the zone equivalence for a zone
bool gwSetZoneEquiv(int32_t zone, int32_t numEquiv, uint8_t* pEquiv);

// see if a zone is reachable
bool gwZoneReachable(int32_t zone);

#endif
