#include "pch.h"
#include "GatewayRoute.h"
#include "Gateway.h"
#include "Map.h"

// the open list
static GATEWAY* psOpenList;

// estimate the distance to the target from a gateway
int32_t gwrEstimate(GATEWAY* psGate, int32_t x, int32_t y)
{
  int32_t gwx = (psGate->x1 + psGate->x2) / 2;
  int32_t gwy = (psGate->y1 + psGate->y2) / 2;

  int32_t dx = gwx - x;
  int32_t dy = gwy - y;

  dx = fabs(dx);
  dy = fabs(dy);

  return dx > dy ? dx + dy / 2 : dx / 2 + dy;
}

// add a gateway to the open list
void gwrOpenAdd(GATEWAY* psGate)
{
  psGate->flags &= ~GWR_CLOSED;
  psGate->flags |= GWR_OPEN;
  psGate->psOpen = psOpenList;
  psOpenList = psGate;
}

// get the next gateway from the open list
GATEWAY* gwrOpenGet(void)
{
  GATEWAY* psParent = nullptr,* psFound = nullptr;

  if (psOpenList == nullptr)
    return nullptr;

  GATEWAY* psPrev = nullptr;
  int32_t minDist = INT32_MAX;
  for (GATEWAY* psCurr = psOpenList; psCurr; psCurr = psCurr->psOpen)
  {
    int32_t dist = psCurr->dist + psCurr->est;
    if (dist < minDist)
    {
      minDist = dist;
      psParent = psPrev;
      psFound = psCurr;
    }
    psPrev = psCurr;
  }

  // remove the found gateway from the list
  if (psParent == nullptr)
    psOpenList = psOpenList->psOpen;
  else
    psParent->psOpen = psFound->psOpen;
  psFound->psOpen = nullptr;
  psFound->flags &= ~(GWR_OPEN | GWR_CLOSED);

  return psFound;
}

// check whether a gateway should be considered for routing
// (i.e. whether it is inside the current scroll limits)
bool gwrConsiderGateway(GATEWAY* psGate)
{
  return (psGate->x1 >= scrollMinX) && (psGate->x1 <= scrollMaxX) && (psGate->x2 >= scrollMinX) && (psGate->x2 <= scrollMaxX) && (psGate->y1 >=
    scrollMinY) && (psGate->y1 <= scrollMaxY) && (psGate->y2 >= scrollMinY) && (psGate->y2 <= scrollMaxY) && !(psGate->flags & GWR_BLOCKED);
}

// check whether all the tiles on a gateway are blocked
bool gwrBlockedGateway(GATEWAY* psGate, int32_t player, uint32_t terrain)
{
  UNUSEDPARAMETER(player);

  bool blocked = false;

  MAPTILE* psTile = mapTile((psGate->x1 + psGate->x2) / 2, (psGate->y1 + psGate->y2) / 2);
  if ((TERRAIN_TYPE(psTile) == TER_WATER) && !(terrain & GWR_TER_WATER))
    blocked = true;
  if ((TERRAIN_TYPE(psTile) != TER_WATER) && !(terrain & GWR_TER_LAND))
    blocked = true;
  if (psGate->flags & GWR_IGNORE)
    blocked = true;

  return blocked;
}

// A* findpath for the gateway system
int32_t gwrAStarRoute(int32_t player, uint32_t terrain, int32_t sx, int32_t sy, int32_t fx, int32_t fy, GATEWAY** ppsRoute)
{
  GATEWAY* psCurr,* psNew,* psNext;
  int32_t link, finalLink;

  *ppsRoute = nullptr;
  int32_t tileSX = sx >> TILE_SHIFT;
  int32_t tileSY = sy >> TILE_SHIFT;
  int32_t tileFX = fx >> TILE_SHIFT;
  int32_t tileFY = fy >> TILE_SHIFT;

  // reset the flags on the gateways
  for (psCurr = psGateways; psCurr; psCurr = psCurr->psNext)
  {
    psCurr->flags &= ~GWR_RESET_MASK;
    psCurr->dist = INT16_MAX;
    for (link = 0; link < (psCurr->zone1Links + psCurr->zone2Links); link++)
      psCurr->psLinks[link].flags &= ~GWRL_RESET_MASK;
  }

  // add all the gateways next to the start point
  int32_t zone = gwGetZone(tileSX, tileSY);
  int32_t finalZone = gwGetZone(tileFX, tileFY);
  if (zone == finalZone)
  {
    DBP1(("Route same zone\n"));
    return GWR_SAMEZONE;
  }
  if (zone == 0 || finalZone == 0)
  {
    DBP1(("Route no zone info\n"));
    return GWR_NOZONE;
  }
  psOpenList = nullptr;
  for (psNew = psGateways; psNew; psNew = psNew->psNext)
  {
    bool add = false;
    if (psNew->zone1 == zone)
    {
      psNew->flags |= GWR_ZONE1;
      add = true;
    }
    else if (psNew->zone2 == zone)
    {
      psNew->flags |= GWR_ZONE2;
      add = true;
    }
    else if ((psNew->flags & GWR_WATERLINK) && gwZoneInEquiv(psNew->zone1, zone))
    {
      psNew->flags |= GWR_ZONE2;
      add = true;
    }

    if (gwrBlockedGateway(psNew, player, terrain))
    {
      psNew->flags |= GWR_BLOCKED;
      add = false;
    }

    if (add && gwrConsiderGateway(psNew))
    {
      psNew->dist = static_cast<int16_t>(gwrEstimate(psNew, tileSX, tileSY));
      psNew->est = static_cast<int16_t>(gwrEstimate(psNew, tileFX, tileFY));
      psNew->psRoute = nullptr;
      gwrOpenAdd(psNew);
    }
  }

  // search for a route
  GATEWAY* psRoute = nullptr;
  GATEWAY* psNearest = nullptr;
  while (psOpenList != nullptr)
  {
    psCurr = gwrOpenGet();
    DBP0(("processing gateway (%d,%d)->(%d,%d)\n", psCurr->x1,psCurr->y1, psCurr->x2,psCurr->y2));

    if (psCurr->zone1 == finalZone || psCurr->zone2 == finalZone || ((psCurr->flags & GWR_WATERLINK) && gwZoneInEquiv(psCurr->zone1, finalZone)))
    {
      // reached the target
      psRoute = psCurr;
      DBP0(("Found route\n"));
      break;
    }

    if (psNearest == nullptr || psCurr->est < psNearest->est)
      psNearest = psCurr;

    if (psCurr->flags & GWR_WATERLINK)
    {
      // water link gatway - route can continue to any other
      // gateway apart from the one it came from
      zone = psCurr->zone1;
      link = 0;
      finalLink = psCurr->zone1Links + psCurr->zone2Links;
    }
    else if (psCurr->flags & GWR_ZONE1)
    {
      // route came from zone1 continue with zone2
      zone = psCurr->zone2;
      link = psCurr->zone1Links;
      finalLink = psCurr->zone1Links + psCurr->zone2Links;
    }
    else
    {
      zone = psCurr->zone1;
      link = 0;
      finalLink = psCurr->zone1Links;
    }

    for (; link < finalLink; link += 1)
    {
      // skip any link that is known to be blocked
      if (psCurr->psLinks[link].flags & GWRL_BLOCKED)
        continue;

      psNew = psCurr->psLinks[link].psGateway;
      int32_t currDist = psCurr->dist + psCurr->psLinks[link].dist;

      // don't loop back on the route
      if ((psNew == psCurr->psRoute) ||
        // skip any gates outside the current scroll limits
        !gwrConsiderGateway(psNew) ||
        // skip any gate already visited node by a shorter route
        (psNew->dist <= currDist))
        continue;

      // Now insert the gateway into the appropriate list
      if ((psNew->flags & GWR_RESET_MASK) == 0)
      {
        // Not in open or closed lists - add to the open list
        psNew->dist = static_cast<int16_t>(currDist);
        psNew->est = static_cast<int16_t>(gwrEstimate(psNew, tileFX, tileFY));
        psNew->psRoute = psCurr;
        psNew->flags |= (psNew->zone1 == zone) ? GWR_ZONE1 : GWR_ZONE2;
        gwrOpenAdd(psNew);
        DBP0(("new gateway (%d,%d)->(%d,%d) dist %d est %d\n", psNew->x1, psNew->y1, psNew->x2, psNew->y2, psNew->dist, psNew->est));
      }
      else if (psNew->flags & GWR_OPEN)
      {
        // already in the open list but this is shorter
        DBP0(("new route to open gateway (%d,%d)->(%d,%d) dist %d->%d est %d\n", psNew->x1, psNew->y1, psNew->x2, psNew->y2, currDist, psNew->dist,
               psNew->est));
        psNew->dist = static_cast<int16_t>(currDist);
        psNew->psRoute = psCurr;
      }
      else if (psNew->flags & GWR_CLOSED)
      {
        // already in the closed list but this is shorter
        DBP0(("new route to closed gateway (%d,%d)->(%d,%d) dist %d->%d est %d\n", psNew->x1, psNew->y1, psNew->x2, psNew->y2, currDist, psNew->dist,
               psNew->est));
        psNew->dist = static_cast<int16_t>(currDist);
        psNew->psRoute = psCurr;
        gwrOpenAdd(psNew);
      }

      psNew->flags &= ~(GWR_ZONE1 | GWR_ZONE2);
      psNew->flags |= (psNew->zone1 == zone) ? GWR_ZONE1 : GWR_ZONE2;
    }

    psCurr->flags &= ~(GWR_CLOSED | GWR_OPEN);
    psCurr->flags |= GWR_CLOSED;
  }

  int32_t retval = GWR_OK;
  if (psRoute == nullptr)
  {
    DBP0(("Partial route\n"));
    psRoute = psNearest;
    retval = GWR_NEAREST;
  }

  // get the route in the correct order if one was found
  // (it is currently in reverse order).
  if (psRoute)
  {
    GATEWAY* psParent = nullptr;
    GATEWAY* psPrev = nullptr;
    for (psCurr = psRoute; psCurr; psCurr = psNext)
    {
      psNext = psCurr->psRoute;
      if (!(psCurr->flags & GWR_WATERLINK))
      {
        psCurr->flags |= GWR_INROUTE;
        for (link = 0; link < (psCurr->zone1Links + psCurr->zone2Links); link++)
          // NB link flags are reversed because the route order is being reversed
          if (psCurr->psLinks[link].psGateway == psPrev)
            psCurr->psLinks[link].flags |= GWRL_CHILD;
          else if (psCurr->psLinks[link].psGateway == psNext)
            psCurr->psLinks[link].flags |= GWRL_PARENT;
        psCurr->psRoute = psParent;
        psParent = psCurr;
      }

      // NB psPrev is not quite the same as psParent as it includes water link gateways
      psPrev = psCurr;
    }
    psRoute = psParent;

    DBP1(("Final route:\n"));
    for (psCurr = psRoute; psCurr; psCurr = psCurr->psRoute) DBP1(("   (%d,%d)->(%d,%d) dist %d est %d\n", psCurr->x1, psCurr->y1, psCurr->x2, psCurr
                                                                    ->y2, psCurr->dist, psCurr->est));

    *ppsRoute = psRoute;
  }

  if (psRoute == nullptr)
    retval = GWR_FAILED;

  return retval;
}
