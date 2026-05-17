#include "pch.h"
#include "Gateway.h"
#include "Astar.h"
#include "FPath.h"
#include "Map.h"

// the list of gateways on the current map
GATEWAY *psGateways;

// the RLE map zones for each tile
uint8_t **apRLEZones;

// the number of map zones
SDWORD gwNumZones;

// The zone equivalence tables - shows which land zones
// border on a water zone
uint8_t *aNumEquiv;
uint8_t **apEquivZones;

// note which zones have a gateway to them and can therefore be reached
uint8_t *aZoneReachable;

// link all the gateways together
BOOL gwLinkGateways(void);

// Initialize the gateway system
BOOL gwInitialize(void)
{
  ASSERT_TEXT(psGateways == NULL, "gwInitialize: gatway list has not been reset");

  psGateways = nullptr;

  return TRUE;
}

// Shutdown the gateway system
void gwShutDown(void)
{
  while (psGateways != nullptr)
  {
    GATEWAY *psNext = psGateways->psNext;
    gwFreeGateway(psGateways);
    psGateways = psNext;
  }

  gwFreeZoneMap();
  gwFreeEquivTable();

  if (aZoneReachable != nullptr)
  {
    free(aZoneReachable);
    aZoneReachable = nullptr;
  }
}

// Add a gateway to the system
BOOL gwNewGateway(SDWORD x1, SDWORD y1, SDWORD x2, SDWORD y2)
{
  SDWORD pos, temp;

  if ((x1 < 0) || (x1 >= gwMapWidth()) || (y1 < 0) || (y1 >= gwMapHeight()) || (x2 < 0) || (x2 >= gwMapWidth()) || (y2 < 0) || (y2 >= gwMapHeight()) || ((x1 != x2) && (y1 != y2)))
  {
    ASSERT_TEXT(FALSE, "gwNewGateway: invalid coordinates");
    return FALSE;
  }

  auto psNew = static_cast<GATEWAY *>(malloc(sizeof(GATEWAY)));
  if (!psNew)
  {
    Fatal("gwNewGateway: out of memory");
    return FALSE;
  }

  // make sure the first coordinate is always the smallest
  if (x2 < x1)
  {
    // y is the same, swap x
    temp = x2;
    x2 = x1;
    x1 = temp;
  }
  else if (y2 < y1)
  {
    // x is the same, swap y
    temp = y2;
    y2 = y1;
    y1 = temp;
  }

  // initialise the gateway
  psNew->x1 = static_cast<uint8_t>(x1);
  psNew->y1 = static_cast<uint8_t>(y1);
  psNew->x2 = static_cast<uint8_t>(x2);
  psNew->y2 = static_cast<uint8_t>(y2);
  psNew->zone1 = 0;
  psNew->zone2 = 0;
  psNew->psLinks = nullptr;
  psNew->flags = 0;

  // add the gateway to the list
  psNew->psNext = psGateways;
  psGateways = psNew;

  // set the map flags
  if (x1 == x2)
  {
    // vertical gateway
    for (pos = y1; pos <= y2; pos++) gwSetGatewayFlag(x1, pos);
  }
  else
  {
    // horizontal gateway
    for (pos = x1; pos <= x2; pos++) gwSetGatewayFlag(pos, y1);
  }

  return TRUE;
}

// Add a land/water link gateway to the system
BOOL gwNewLinkGateway(SDWORD x, SDWORD y)
{
  if ((x < 0) || (x >= gwMapWidth()) || (y < 0) || (y >= gwMapHeight()))
  {
    ASSERT_TEXT(FALSE, "gwNewLinkGateway: invalid coordinates");
    return FALSE;
  }

  auto psNew = static_cast<GATEWAY *>(malloc(sizeof(GATEWAY)));
  if (!psNew)
  {
    Fatal("gwNewGateway: out of memory");
    return FALSE;
  }

  // initialise the gateway
  psNew->x1 = static_cast<uint8_t>(x);
  psNew->y1 = static_cast<uint8_t>(y);
  psNew->x2 = static_cast<uint8_t>(x);
  psNew->y2 = static_cast<uint8_t>(y);
  psNew->zone1 = 0;
  psNew->zone2 = 0;
  psNew->psLinks = nullptr;
  psNew->flags = GWR_WATERLINK;

  // add the gateway to the list
  psNew->psNext = psGateways;
  psGateways = psNew;

  return TRUE;
}

BOOL gwBlockingTile(SDWORD x, SDWORD y)
{
  if (x < 1 || y < 1 || x >= static_cast<SDWORD>(mapWidth) - 1 || y >= static_cast<SDWORD>(mapHeight) - 1)
    // coords off map - auto blocking tile
    return TRUE;

  MAPTILE *psTile = mapTile(static_cast<UDWORD>(x), static_cast<UDWORD>(y));
  if (TERRAIN_TYPE(psTile) == TER_CLIFFFACE) return TRUE;

  return FALSE;
}

// scan for a particular zone on the map
// given a start point
static BOOL gwFindZone(SDWORD zone, SDWORD cx, SDWORD cy, SDWORD *px, SDWORD *py)
{
  SDWORD x;

  SDWORD maxDist = gwMapWidth() > gwMapHeight() ? gwMapWidth() : gwMapHeight();

  for (SDWORD dist = 0; dist < maxDist; dist += 1)
  {
    // scan accross the top
    SDWORD y = cy - dist;
    for (x = cx - dist; x <= cx + dist; x += 1)
    {
      if (x >= 0 && x < gwMapWidth() && y >= 0 && y < gwMapHeight() && gwGetZone(x, y) == zone)
      {
        *px = x;
        *py = y;
        return TRUE;
      }
    }

    // scan down the left
    x = cx - dist;
    for (y = cy - dist; y <= cy + dist; y += 1)
    {
      if (x >= 0 && x < gwMapWidth() && y >= 0 && y < gwMapHeight() && gwGetZone(x, y) == zone)
      {
        *px = x;
        *py = y;
        return TRUE;
      }
    }

    // scan down the right
    x = cx + dist;
    for (y = cy - dist; y <= cy + dist; y += 1)
    {
      if (x >= 0 && x < gwMapWidth() && y >= 0 && y < gwMapHeight() && gwGetZone(x, y) == zone)
      {
        *px = x;
        *py = y;
        return TRUE;
      }
    }

    // scan accross the bottom
    y = cy + dist;
    for (x = cx - dist; x <= cx + dist; x += 1)
    {
      if (x >= 0 && x < gwMapWidth() && y >= 0 && y < gwMapHeight() && gwGetZone(x, y) == zone)
      {
        *px = x;
        *py = y;
        return TRUE;
      }
    }
  }

  return FALSE;
}

// find a rough center position for a zone
static void gwCalcZoneCenter(SDWORD zone, SDWORD *px, SDWORD *py)
{
  SDWORD ysum, numtiles;
  SDWORD x, y;

  SDWORD xsum = ysum = numtiles = 0;
  for (y = 0; y < gwMapHeight(); y += 1)
  {
    for (x = 0; x < gwMapWidth(); x += 1)
    {
      if (gwGetZone(x, y) == zone)
      {
        xsum += x;
        ysum += y;
        numtiles += 1;
      }
    }
  }

  ASSERT_TEXT(numtiles != 0, "gwCalcZoneCenter: zone not found on map");

  x = xsum / numtiles;
  y = ysum / numtiles;

  if (!gwFindZone(zone, x, y, px, py))
  {
    *px = x;
    *py = y;
  }
}

// check all the zones are of reasonable sizes
void gwCheckZoneSizes(void)
{
  SDWORD ysum, numtiles, inzone;
  SDWORD x, y, cx, cy;

  for (SDWORD zone = 1; zone < UBYTE_MAX; zone += 1)
  {
    SDWORD xsum = ysum = numtiles = inzone = 0;
    for (y = 0; y < gwMapHeight(); y += 1)
    {
      for (x = 0; x < gwMapWidth(); x += 1)
      {
        if (gwGetZone(x, y) == zone)
        {
          xsum += x;
          ysum += y;
          numtiles += 1;
          if (!gwBlockingTile(x, y)) inzone += 1;
        }
      }
    }

    if (numtiles > 0)
    {
      x = xsum / numtiles;
      y = ysum / numtiles;

      if (!gwFindZone(zone, x, y, &cx, &cy))
      {
        cx = x;
        cy = y;
      }

      if (inzone > FPATH_NODEINIT) DebugTrace("gwCheckZoneSizes: warning zone {} at ({},{}) is too large {} tiles (max {})\n", zone, cx, cy, inzone, FPATH_NODEINIT);
    }
  }
}

// add the land/water link gateways
BOOL gwGenerateLinkGates(void)
{
  SDWORD cx, cy;

  ASSERT_TEXT(apEquivZones != NULL, "gwGenerateLinkGates: no zone equivalence table");

  DebugTrace("Generating water link Gateways....");

  for (SDWORD zone = 1; zone < gwNumZones; zone += 1)
  {
    if (aNumEquiv[zone] > 0)
    {
      // got a water zone that borders on land
      // find it's center
      gwCalcZoneCenter(zone, &cx, &cy);
      if (!gwNewLinkGateway(cx, cy)) return FALSE;
      DBP1(("\nnew water link gateway at (%d,%d) for zone %d ", cx,cy, zone));
    }
  }

  DebugTrace("Done\n");

  return TRUE;
}

GATEWAY *gwGetGateways(void) { return psGateways; }

// Release a gateway
void gwFreeGateway(GATEWAY *psDel)
{
  SDWORD pos;

  LIST_REMOVE(psGateways, psDel, GATEWAY);

  if (psMapTiles)// this lines fixes the bug where we were closing the gateways after freeing the map 
  {
    // clear the map flags
    if (psDel->x1 == psDel->x2)
    {
      // vertical gateway
      for (pos = psDel->y1; pos <= psDel->y2; pos++) gwClearGatewayFlag(psDel->x1, pos);
    }
    else
    {
      // horizontal gateway
      for (pos = psDel->x1; pos <= psDel->x2; pos++) gwClearGatewayFlag(pos, psDel->y1);
    }
  }

  if (psDel->psLinks != nullptr)
    free(psDel->psLinks);
  free(psDel);
}

// load a gateway list

// check if a zone is in the equivalence table for a water zone
BOOL gwZoneInEquiv(SDWORD mainZone, SDWORD checkZone)
{
  if (apEquivZones == nullptr) return FALSE;
  //	ASSERT_TEXT(apEquivZones != NULL,
  //		"gwZoneInEquiv: no zone equivalence table"));

  for (SDWORD i = 0; i < aNumEquiv[mainZone]; i += 1) { if (apEquivZones[mainZone][i] == checkZone) return TRUE; }

  return FALSE;
}

// find a route between two gateways and return
// its length
SDWORD gwRouteLength(GATEWAY *psStart, GATEWAY *psEnd)
{
  SDWORD ret, sx, sy, ex, ey, xdiff, ydiff;
  ASTAR_ROUTE sRoute;
  SDWORD routeMode, dist;

  fpathBlockingTile = gwBlockingTile;

  sx = (psStart->x1 + psStart->x2) / 2;
  sy = (psStart->y1 + psStart->y2) / 2;
  ex = (psEnd->x1 + psEnd->x2) / 2;
  ey = (psEnd->y1 + psEnd->y2) / 2;

  // force the router to finish a route
  routeMode = ASR_NEWROUTE;
  sRoute.asPos[0].x = -1;
  sRoute.asPos[0].y = -1;
  do
  {
    astarResetCounters();
    sRoute.numPoints = 0;
    ret = fpathAStarRoute(routeMode, &sRoute, sx << TILE_SHIFT, sy << TILE_SHIFT, ex << TILE_SHIFT, ey << TILE_SHIFT);
    if (ret == ASR_PARTIAL) routeMode = ASR_CONTINUE;
  } while (ret == ASR_PARTIAL);

  ASSERT_TEXT(ret != ASR_FAILED, "gwRouteLength: no route between gateways at (%d,%d) and (%d,%d)", sx, sy, ex, ey);

#ifdef _DEBUG
  if (ret == ASR_NEAREST)
  {
    SDWORD zone = (psStart->zone1 == psEnd->zone1) || (psStart->zone1 == psEnd->zone2) ? psStart->zone1 : psStart->zone2;
    DebugTrace("gwRouteLength: warning only partial route between gateways at {}({},{}) and {}({},{}) zone {}\n", psStart->flags & GWR_WATERLINK ? "W" : "", sx, sy, psStart->flags & GWR_WATERLINK ? "W" : "", ex, ey, zone);
  }
#endif

  // calculate the length of the route
  dist = 0;
  for (SDWORD i = 0; i < sRoute.numPoints; i += 1)
  {
    xdiff = sx - sRoute.asPos[i].x;
    ydiff = sy - sRoute.asPos[i].y;
    dist += static_cast<SDWORD>(iSQRT(xdiff*xdiff + ydiff*ydiff));
    sx = sRoute.asPos[i].x;
    sy = sRoute.asPos[i].y;
  }
  xdiff = sx - ex;
  ydiff = sy - ey;
  dist += static_cast<SDWORD>(iSQRT(xdiff*xdiff + ydiff*ydiff));

  fpathBlockingTile = fpathGroundBlockingTile;

  return dist;
}

#ifdef _DEBUG
// check that the initial flood fill tiles are not on a blocking tile
BOOL gwCheckFloodTiles(const GATEWAY *psGate)
{
  SDWORD floodX, floodY;

  // first zone is left/above
  if (psGate->x1 == psGate->x2)
  {
    // vertical - go left
    floodX = psGate->x1 - 1;
    floodY = (psGate->y2 - psGate->y1) / 2 + psGate->y1;
  }
  else
  {
    // horizontal - go above
    floodX = (psGate->x2 - psGate->x1) / 2 + psGate->x1;
    floodY = psGate->y1 - 1;
  }

  if (gwBlockingTile(floodX, floodY)) return FALSE;

  // second zone is right/below
  if (psGate->x1 == psGate->x2)
  {
    // vertical - go right
    floodX = psGate->x1 + 1;
    floodY = (psGate->y2 - psGate->y1) / 2 + psGate->y1;
  }
  else
  {
    // horizontal - go below
    floodX = (psGate->x2 - psGate->x1) / 2 + psGate->x1;
    floodY = psGate->y1 + 1;
  }

  if (gwBlockingTile(floodX, floodY)) return FALSE;

  return TRUE;
}
#endif

// link all the gateways together
BOOL gwLinkGateways(void)
{
  GATEWAY *psCurr, *psLink;
  SDWORD x, y;

  // note which zones have a gateway
  aZoneReachable = static_cast<uint8_t *>(malloc(sizeof(uint8_t) * gwNumZones));
  if (aZoneReachable == nullptr) Fatal("gwLinkGateways: out of memory");
  memset(aZoneReachable, 0, sizeof(uint8_t) * gwNumZones);

  // initialise the zones for the gateways
  for (psCurr = psGateways; psCurr; psCurr = psCurr->psNext)
  {
    // a gateway is always in it's own zone1
    psCurr->zone1 = static_cast<uint8_t>(gwGetZone(psCurr->x1, psCurr->y1));

    if (psCurr->flags & GWR_WATERLINK)
    {
      // a water link gateway is only in one zone
      x = psCurr->x1;
      y = psCurr->y1;
    }
    else if (psCurr->x1 == psCurr->x2)
    {
      // vertical - go right
      x = psCurr->x1 + 1;
      y = (psCurr->y2 - psCurr->y1) / 2 + psCurr->y1;
    }
    else
    {
      // horizontal - go below
      x = (psCurr->x2 - psCurr->x1) / 2 + psCurr->x1;
      y = psCurr->y1 + 1;
    }
    psCurr->zone2 = static_cast<uint8_t>(gwGetZone(x, y));

    ASSERT_TEXT(psCurr->flags & GWR_WATERLINK || gwCheckFloodTiles(psCurr), "gwLinkGateways: Gateway at (%d,%d)->(%d,%d) is too close to a blocking tile. Zones %d, %d", psCurr->x1, psCurr->y1, psCurr->x2, psCurr->y2, psCurr->zone1, psCurr->zone2);

    aZoneReachable[psCurr->zone1] = TRUE;
    aZoneReachable[psCurr->zone2] = TRUE;
  }

  // now link all the gateways together
  for (psCurr = psGateways; psCurr; psCurr = psCurr->psNext)
  {
    // count the number of links
    SDWORD zone1Links = 0;
    SDWORD zone2Links = 0;
    for (psLink = psGateways; psLink; psLink = psLink->psNext)
    {
      if (psLink == psCurr)
        // don't link a gateway to itself
        continue;
      if ((psLink->zone1 == psCurr->zone1) || (psLink->zone2 == psCurr->zone1) || ((psLink->flags & GWR_WATERLINK) && gwZoneInEquiv(psLink->zone1, psCurr->zone1) && !gwZoneInEquiv(psLink->zone1, psCurr->zone2))) zone1Links += 1;
      if (psCurr->flags & GWR_WATERLINK)
      {
        // calculating links for a water link gateway
        if (gwZoneInEquiv(psCurr->zone1, psLink->zone1) || gwZoneInEquiv(psCurr->zone1, psLink->zone2)) zone2Links += 1;
      }
      else if ((psLink->zone1 == psCurr->zone2) || (psLink->zone2 == psCurr->zone2) || ((psLink->flags & GWR_WATERLINK) && gwZoneInEquiv(psLink->zone1, psCurr->zone2) && !gwZoneInEquiv(psLink->zone1, psCurr->zone1))) zone2Links += 1;
    }
    if (zone1Links + zone2Links > 0)
    {
      psCurr->psLinks = static_cast<GATEWAY_LINK *>(malloc(sizeof(GATEWAY_LINK) * (zone1Links+zone2Links)));
      if (psCurr->psLinks == nullptr) Fatal("gwLinkGateways: out of memory");
    }
    else psCurr->psLinks = nullptr;
    psCurr->zone1Links = static_cast<uint8_t>(zone1Links);
    psCurr->zone2Links = static_cast<uint8_t>(zone2Links);

    // generate the links starting with all those through zone1
    SDWORD link = 0;
    SDWORD zone = psCurr->zone1;
    SDWORD otherZone = psCurr->zone2;
    SDWORD zoneLinks = zone1Links;
    BOOL bZone1 = TRUE;
    while (link < (zone1Links + zone2Links))
    {
      for (psLink = psGateways; psLink && (link < zoneLinks); psLink = psLink->psNext)
      {
        if (psLink == psCurr)
          // don't link a gateway to itself
          continue;
        BOOL bAddLink = FALSE;
        if (!bZone1 && (psCurr->flags & GWR_WATERLINK))
        {
          // calculating links for a water link gateway
          if (gwZoneInEquiv(psCurr->zone1, psLink->zone1) || gwZoneInEquiv(psCurr->zone1, psLink->zone2)) bAddLink = TRUE;
        }
        else if ((psLink->zone1 == zone) || (psLink->zone2 == zone) || ((psLink->flags & GWR_WATERLINK) && gwZoneInEquiv(psLink->zone1, zone) && !gwZoneInEquiv(psLink->zone1, otherZone))) bAddLink = TRUE;

        if (bAddLink)
        {
          DBP0(("Linking %sgateway (%d,%d)->(%d,%d) through %s to gateway (%d,%d)->(%d,%d)\n", (psCurr->flags & GWR_WATERLINK) ? "water " : "", psCurr ->x1,psCurr->y1, psCurr->x2,psCurr->y2, bZone1 ? "zone1" : "zone2", psLink->x1,psLink->y1, psLink->x2,psLink->y2));
          psCurr->psLinks[link].psGateway = psLink;
          psCurr->psLinks[link].flags = 0;
          psCurr->psLinks[link].dist = static_cast<SWORD>(gwRouteLength(psCurr, psLink));
          link += 1;
        }
      }

      // found all the links to zone1, now do it for zone2
      zone = psCurr->zone2;
      otherZone = psCurr->zone1;
      zoneLinks = zone1Links + zone2Links;
      bZone1 = FALSE;
    }
  }

  return TRUE;
}

/******************************************************************************************************/
/*                            RLE Zone data access functions                                          */

// Get number of zone lines.
UDWORD gwNumZoneLines(void) { return gwMapHeight(); }

// Get the size of a zone line.
UDWORD gwZoneLineSize(UDWORD Line)
{
  UDWORD pos = 0;
  UDWORD x = 0;

  ASSERT_TEXT(Line < static_cast<UDWORD>(gwMapHeight()), "gwNewZoneLine : Invalid line requested");
  ASSERT_TEXT(apRLEZones != NULL, "gwNewZoneLine : NULL Zone map");

  uint8_t *pCode = apRLEZones[Line];

  while (x < static_cast<UDWORD>(gwMapWidth()))
  {
    x += pCode[pos];
    pos += 2;
  }

  return pos;
}

// Create a new empty zone map but don't allocate the actual zones yet.
//
BOOL gwNewZoneMap(void)
{
  if (apRLEZones != nullptr) gwFreeZoneMap();

  apRLEZones = static_cast<uint8_t **>(malloc(sizeof(uint8_t *) * gwMapHeight()));
  if (apRLEZones == nullptr) Fatal("gwNewZoneMap: Out of memory");

  for (UWORD i = 0; i < gwMapHeight(); i++) apRLEZones[i] = nullptr;

  return TRUE;
}

// Create a new empty zone map line in the zone map.
//
uint8_t *gwNewZoneLine(UDWORD Line, UDWORD Size)
{
  ASSERT_TEXT(Line < static_cast<UDWORD>(gwMapHeight()), "gwNewZoneLine : Invalid line requested");
  ASSERT_TEXT(apRLEZones != NULL, "gwNewZoneLine : NULL Zone map");

  if (apRLEZones[Line] != nullptr)
    free(apRLEZones[Line]);

  apRLEZones[Line] = static_cast<uint8_t *>(malloc(Size));
  if (apRLEZones[Line] == nullptr) Fatal("gwNewZoneLine: Out of memory");

  return apRLEZones[Line];
}

// Create a NULL zone map for when there is no zone info loaded
BOOL gwCreateNULLZoneMap(void)
{
  if (!gwNewZoneMap()) return FALSE;

  for (SDWORD y = 0; y < gwMapHeight(); y++)
  {
    uint8_t *pBuf = gwNewZoneLine(y, 2);
    if (!pBuf) return FALSE;
    pBuf[0] = static_cast<uint8_t>(gwMapWidth());
    pBuf[1] = 0;
  }

  return TRUE;
}

// release the RLE Zone map
void gwFreeZoneMap(void)
{
  if (apRLEZones)
  {
    for (SDWORD i = 0; i < gwMapHeight(); i++)
    {
      free(apRLEZones[i]);
      apRLEZones[i] = nullptr;
    }
    free(apRLEZones);
    apRLEZones = nullptr;
  }
}

// Look up the zone for a coordinate
SDWORD gwGetZone(SDWORD x, SDWORD y)
{
  SDWORD zone;
  if ((x >= 0) && (x < gwMapWidth()) && (y >= 0) && (y < gwMapHeight()))
  {
    SDWORD rlePos = 0;
    SDWORD xPos = 0;
    do
    {
      xPos += *(apRLEZones[y] + rlePos);
      zone = *(apRLEZones[y] + rlePos + 1);
      rlePos += 2;
    } while (xPos <= x);// xPos is where the next zone starts
  }
  else Fatal("gwGetZone: invalid coordinates");

  return zone;
}

/******************************************************************************************************/
/*                   Zone equivalence data access functions                                           */

// create an empty equivalence table
BOOL gwNewEquivTable(SDWORD numZones)
{
  SDWORD i;

  ASSERT_TEXT(numZones < UBYTE_MAX, "gwNewEquivTable: invalid number of zones");

  gwNumZones = numZones;
  aNumEquiv = static_cast<uint8_t *>(malloc(sizeof(uint8_t) * numZones));
  if (aNumEquiv == nullptr) Fatal("gwNewEquivTable: out of memory");
  for (i = 0; i < numZones; i += 1) aNumEquiv[i] = 0;

  apEquivZones = static_cast<uint8_t **>(malloc(sizeof(uint8_t *) * numZones));
  if (apEquivZones == nullptr) Fatal("gwNewEquivTable: out of memory");
  for (i = 0; i < numZones; i += 1) apEquivZones[i] = nullptr;

  return TRUE;
}

// release the equivalence table
void gwFreeEquivTable(void)
{
  SDWORD numZones = gwNumZones;  // Save the count first

  if (aNumEquiv)
  {
    free(aNumEquiv);
    aNumEquiv = nullptr;  // Prevent double-free
  }

  if (apEquivZones)
  {
    for (SDWORD i = 0; i < numZones; i += 1)  // Use saved value
    {
      if (apEquivZones[i])
      {
        free(apEquivZones[i]);
        apEquivZones[i] = nullptr;
      }
    }
    free(apEquivZones);
    apEquivZones = nullptr;  // Prevent double-free
  }

  gwNumZones = 0;
}

// set the zone equivalence for a zone
BOOL gwSetZoneEquiv(SDWORD zone, SDWORD numEquiv, uint8_t *pEquiv)
{
  ASSERT_TEXT(aNumEquiv != NULL && apEquivZones != NULL, "gwSetZoneEquiv: equivalence arrays not initialised");
  ASSERT_TEXT(zone < gwNumZones, "gwSetZoneEquiv: invalid zone");
  ASSERT_TEXT(numEquiv <= gwNumZones, "gwSetZoneEquiv: invalid number of zone equivalents");

  apEquivZones[zone] = static_cast<uint8_t *>(malloc(sizeof(uint8_t) * numEquiv));
  if (apEquivZones[zone] == nullptr) Fatal("gwSetZoneEquiv: out of memory");

  aNumEquiv[zone] = static_cast<uint8_t>(numEquiv);
  for (SDWORD i = 0; i < numEquiv; i += 1) apEquivZones[zone][i] = pEquiv[i];

  return TRUE;
}

// get the size of the map
SDWORD gwMapWidth(void) { return static_cast<SDWORD>(mapWidth); }
SDWORD gwMapHeight(void) { return static_cast<SDWORD>(mapHeight); }

// set the gateway flag on a tile
void gwSetGatewayFlag(SDWORD x, SDWORD y) { mapTile(static_cast<UDWORD>(x), static_cast<UDWORD>(y))->tileInfoBits |= BITS_GATEWAY; }
// clear the gateway flag on a tile
void gwClearGatewayFlag(SDWORD x, SDWORD y) { mapTile(static_cast<UDWORD>(x), static_cast<UDWORD>(y))->tileInfoBits &= ~BITS_GATEWAY; }

// check whether a tile is water
BOOL gwTileIsWater(UDWORD x, UDWORD y) { return TERRAIN_TYPE(mapTile(x ,y)) == TER_WATER; }

// see if a zone is reachable
BOOL gwZoneReachable(SDWORD zone)
{
  ASSERT_TEXT(zone >= 0 && zone < gwNumZones, "gwZoneReachable: invalid zone");

  return aZoneReachable[zone];
}