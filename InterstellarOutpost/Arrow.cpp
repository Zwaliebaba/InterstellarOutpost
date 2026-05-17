#include "pch.h"
#include "arrow.h"
#include "Renderer.h"      // New unified API
#include "pieTypes.h"      // For iVector (still needed for legacy types)

struct ARROW
{
  iVector vecBase;
  iVector vecHead;
  UDWORD iColour;
};

std::vector<ARROW> g_psArrowList;

bool arrowAdd(SDWORD iBaseX, SDWORD iBaseY, SDWORD iBaseZ, SDWORD iHeadX, SDWORD iHeadY, SDWORD iHeadZ, UDWORD iColour)
{
  ARROW psArrow;

  /* ivis y,z swapped */
  psArrow.vecBase.x = iBaseX;
  psArrow.vecBase.y = iBaseZ;
  psArrow.vecBase.z = iBaseY;

  psArrow.vecHead.x = iHeadX;
  psArrow.vecHead.y = iHeadZ;
  psArrow.vecHead.z = iHeadY;

  psArrow.iColour = iColour;

  /* add to list */
  g_psArrowList.emplace_back(psArrow);
  return true;
}

void arrowDrawAll(void)
{
  Renderer::SetDepthMode(DepthMode::AlwaysWrite);
  Renderer::SetFogEnabled(false);

  /* draw and clear list */
  for (auto& psArrow : g_psArrowList)
  {
    draw3dLine(&psArrow.vecHead, &psArrow.vecBase, psArrow.iColour);
  }

  /* reset list */
  g_psArrowList.clear();

  Renderer::SetDepthMode(DepthMode::TestAndWrite);
}
