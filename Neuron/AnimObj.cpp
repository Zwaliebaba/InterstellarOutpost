#include "pch.h"
#include "animobj.h"
#include "gtime.h"
#include <list>
#include <memory>
#include <vector>

static std::list<std::unique_ptr<ANIM_OBJECT>> g_animObjList;
static ANIMOBJDIEDTESTFUNC g_pDiedFunc;

bool animObj_Init(ANIMOBJDIEDTESTFUNC pDiedFunc)
{
  g_animObjList.clear();
  g_pDiedFunc = pDiedFunc;
  return true;
}

bool animObj_Shutdown(void)
{
  g_animObjList.clear();
  return true;
}

void animObj_SetDoneFunc(ANIM_OBJECT* psObj, ANIMOBJDONEFUNC pDoneFunc) { psObj->pDoneFunc = pDoneFunc; }

void animObj_Update(void)
{
  std::vector<ANIM_OBJECT*> snapshot;
  snapshot.reserve(g_animObjList.size());
  for (auto& up : g_animObjList) snapshot.push_back(up.get());

  for (ANIM_OBJECT* psObj : snapshot)
  {
    bool bRemove = false;

    if (g_pDiedFunc != nullptr)
      bRemove = (g_pDiedFunc)(psObj->psParent);

    if ((bRemove == false) && (psObj->uwCycles != 0))
    {
      int32_t dwTime = gameTime - psObj->udwStartTime - psObj->udwStartDelay;

      if (dwTime > (psObj->psAnim->uwAnimTime * psObj->uwCycles))
      {
        if (psObj->pDoneFunc != nullptr)
          (psObj->pDoneFunc)(psObj);

        bRemove = true;
      }
    }

    if (bRemove == true)
    {
      bool removed = false;
      for (auto it = g_animObjList.begin(); it != g_animObjList.end(); ++it)
      {
        if (it->get() == psObj)
        {
          g_animObjList.erase(it);
          removed = true;
          break;
        }
      }
      if (!removed)
        Fatal("animObj_Update: couldn't remove anim obj\n");
    }
  }
}

ANIM_OBJECT* animObj_Add(void* pParentObj, int iAnimID, uint32_t udwStartDelay, uint16_t uwCycles)
{
  BASEANIM* psAnim = anim_GetAnim(static_cast<uint16_t>(iAnimID));
  uint16_t uwObj;

  ASSERT_TEXT(psAnim != NULL, "anim_AddAnimObject: anim id %i not found\n", iAnimID);

  g_animObjList.push_back(std::make_unique<ANIM_OBJECT>());
  ANIM_OBJECT* psObj = g_animObjList.back().get();

  psObj->uwID = static_cast<uint16_t>(iAnimID);
  psObj->psAnim = (ANIM3D*)psAnim;
  psObj->udwStartTime = gameTime;
  psObj->udwStartDelay = udwStartDelay;
  psObj->uwCycles = uwCycles;
  psObj->bVisible = true;
  psObj->psParent = pParentObj;
  psObj->pDoneFunc = nullptr;

  if (psAnim->animType == ANIM_3D_TRANS)
    uwObj = psAnim->uwObj;
  else
    uwObj = psAnim->uwStates;

  if (uwObj > ANIM_MAX_COMPONENTS)
    Fatal("animObj_Add: number of components too small\n");

  for (uint16_t i = 0; i < uwObj; i++)
  {
    psObj->apComponents[i].psParent = pParentObj;
    psObj->apComponents[i].psShape = psObj->psAnim->apFrame[i];
  }

  return psObj;
}

uint16_t animObj_GetFrame3D(ANIM_OBJECT* psObj, uint16_t uwObj, VECTOR3D* psVecPos, VECTOR3D* psVecRot, VECTOR3D* psVecScale)
{
  ANIM3D* psAnim = psObj->psAnim;
  return anim_GetFrame3D(psAnim, uwObj, gameTime, psObj->udwStartTime, psObj->udwStartDelay, psVecPos, psVecRot, psVecScale);
}

ANIM_OBJECT* animObj_Find(void* pParentObj, int iAnimID)
{
  for (auto& up : g_animObjList)
    if (up->psParent == pParentObj && up->uwID == static_cast<uint16_t>(iAnimID))
      return up.get();
  return nullptr;
}

bool animObj_Remove(ANIM_OBJECT** ppsObj, int iAnimID)
{
  for (auto it = g_animObjList.begin(); it != g_animObjList.end(); ++it)
  {
    if (it->get() == *ppsObj)
    {
      g_animObjList.erase(it);
      *ppsObj = nullptr;
      return true;
    }
  }
  *ppsObj = nullptr;
  return false;
}
