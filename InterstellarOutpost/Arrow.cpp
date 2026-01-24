#include "pch.h"
#include "arrow.h"
#include "Renderer.h"      // New unified API
#include "pieTypes.h"      // For iVector (still needed for legacy types)

struct ARROW
{
  iVector vecBase;
  iVector vecHead;
  uint8_t iColour;
};

std::vector<ARROW> g_psArrowList;

BOOL arrowAdd(SDWORD iBaseX, SDWORD iBaseY, SDWORD iBaseZ, SDWORD iHeadX, SDWORD iHeadY, SDWORD iHeadZ, uint8_t iColour)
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
  return TRUE;
}

void arrowDrawAll(void)
{
  Renderer::SetDepthMode(DepthMode::AlwaysWrite);
  Renderer::SetFogEnabled(FALSE);

  /* draw and clear list */
  for (auto& psArrow : g_psArrowList)
  {
    draw3dLine(&psArrow.vecHead, &psArrow.vecBase, psArrow.iColour);
  }

  /* reset list */
  g_psArrowList.clear();

  Renderer::SetDepthMode(DepthMode::TestAndWrite);
}
