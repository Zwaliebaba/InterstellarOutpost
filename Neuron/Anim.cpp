#include "pch.h"
#include "anim.h"
#include "Transform.h"
#include "maxpidef.h"
#include "Json.h"

ANIMGLOBALS g_animGlobals;

/* running ID assigned to anims as they load; the anim config resets it */
static int g_iCurAnimID = 0;

BOOL anim_Init(GETSHAPEFUNC pGetShapeFunc)
{
  int iSizeAnim2D = sizeof(ANIM2D), iSizeAnim3D = sizeof(ANIM3D);

  /* ensure ANIM2D and ANIM3D structs same size */
  if (iSizeAnim2D != iSizeAnim3D)
    Fatal("anim_Init: ANIM2D and ANIM3D structs not same size in anim.h!");

  /* init globals */
  g_animGlobals.psAnimList = nullptr;
  g_animGlobals.uwCurObj = 0;
  g_animGlobals.uwCurState = 0;
  g_animGlobals.pGetShapeFunc = pGetShapeFunc;

  return TRUE;
}

void anim_ReleaseAnim(const BASEANIM* psAnim)
{
  // remove the anim from the list
  LIST_REMOVE(g_animGlobals.psAnimList, psAnim, BASEANIM);

  /* free anim scripts */
  free(psAnim->psStates);

  /* free anim shape */
  if (psAnim->animType == ANIM_3D_FRAMES || psAnim->animType == ANIM_3D_TRANS)
  {
    ANIM3D* psAnim3D = (ANIM3D*)psAnim;
    free(psAnim3D->apFrame);
  }

  free((void*)psAnim);
}

BOOL anim_Shutdown(void)
{
  if (g_animGlobals.psAnimList != nullptr)
    DebugTrace("anim_Shutdown: warning anims still allocated");

  /* empty anim list */
  BASEANIM* psAnim = g_animGlobals.psAnimList;
  while (psAnim != nullptr)
  {
    BASEANIM* psAnimTmp = psAnim->psNext;
    anim_ReleaseAnim(psAnim);
    psAnim = psAnimTmp;
  }

  return TRUE;
}

static void anim_InitBaseMembers(BASEANIM* psAnim, UWORD uwStates, UWORD uwFrameRate, UWORD uwObj, uint8_t ubType, UWORD uwID)
{
  psAnim->uwStates = uwStates;
  psAnim->uwFrameRate = uwFrameRate;
  psAnim->uwObj = uwObj;
  psAnim->ubType = ubType;
  psAnim->uwID = uwID;
  psAnim->uwAnimTime = static_cast<UWORD>(uwStates * 1000 / psAnim->uwFrameRate);

  /* allocate frames */
  psAnim->psStates = static_cast<ANIM_STATE*>(malloc(uwObj*psAnim->uwStates*sizeof(ANIM_STATE)));
}

BOOL anim_Create3D(char szPieFileName[], UWORD uwStates, UWORD uwFrameRate, UWORD uwObj, uint8_t ubType, UWORD uwID)
{
  ANIM3D* psAnim3D;

  /* allocate anim */
  if ((psAnim3D = static_cast<ANIM3D*>(malloc(sizeof(ANIM3D)))) == nullptr)
    return FALSE;

  /* get local pointer to shape */
  psAnim3D->psFrames = static_cast<iIMDShape*>((g_animGlobals.pGetShapeFunc)(szPieFileName));

  /* count frames in imd */
  iIMDShape* psFrames = psAnim3D->psFrames;
  UWORD uwFrames = 0;
  while (psFrames != nullptr)
  {
    uwFrames++;
    psFrames = psFrames->next;
  }

  /* check frame count matches script */
  if (ubType == ANIM_3D_TRANS && uwObj != uwFrames)
  {
    Fatal("anim_Create3D: frames in pie {} != script objects {}\n", szPieFileName, uwObj);
    return FALSE;
  }

  /* get pointers to individual frames */
  psAnim3D->apFrame = static_cast<iIMDShape**>(malloc(uwFrames*sizeof(iIMDShape *)));
  psFrames = psAnim3D->psFrames;
  for (UWORD i = 0; i < uwFrames; i++)
  {
    psAnim3D->apFrame[i] = psFrames;
    psFrames = psFrames->next;
  }

  /* init members */
  psAnim3D->animType = ubType;
  anim_InitBaseMembers((BASEANIM*)psAnim3D, uwStates, uwFrameRate, uwObj, ubType, uwID);

  /* add to head of list */
  psAnim3D->psNext = g_animGlobals.psAnimList;
  g_animGlobals.psAnimList = (BASEANIM*)psAnim3D;

  /* update globals */
  g_animGlobals.uwCurObj = 0;

  return TRUE;
}

void anim_BeginScript(void)
{
  /* update globals */
  g_animGlobals.uwCurState = 0;
}

BOOL anim_EndScript(void)
{
  /* get pointer to current anim */
  BASEANIM* psAnim = g_animGlobals.psAnimList;

  if (g_animGlobals.uwCurState != psAnim->uwStates)
  {
    Fatal("anim_End3D: states in current anim not consistent with header\n");
    return FALSE;
  }

  /* update globals */
  g_animGlobals.uwCurObj++;

  return TRUE;
}

BOOL anim_AddFrameToAnim(int iFrame, VECTOR3D vecPos, VECTOR3D vecRot, VECTOR3D vecScale)
{
  /* get pointer to current anim */
  BASEANIM* psAnim = g_animGlobals.psAnimList;

  /* check current anim valid */
  ASSERT_TEXT(psAnim != NULL, "anim_AddFrameToAnim: NULL current anim\n");

  /* check frame number in range */
  ASSERT_TEXT(iFrame<psAnim->uwStates, "anim_AddFrameToAnim: frame number %i > %i frames in imd\n", iFrame, psAnim->uwObj);

  /* get state */
  UWORD uwState = (g_animGlobals.uwCurObj * psAnim->uwStates) + g_animGlobals.uwCurState;
  ANIM_STATE* psState = &psAnim->psStates[uwState];

  /* set state pointer */
  psState->uwFrame = static_cast<UWORD>(iFrame);

  psState->vecPos.x = vecPos.x;
  psState->vecPos.y = vecPos.y;
  psState->vecPos.z = vecPos.z;

  /* max anims right-handed; Necromancer anims left */
  psState->vecAngle.x = vecRot.x;
  psState->vecAngle.y = vecRot.y;
  psState->vecAngle.z = vecRot.z;

  psState->vecScale.x = vecScale.x;
  psState->vecScale.y = vecScale.y;
  psState->vecScale.z = vecScale.z;

  /* update globals */
  g_animGlobals.uwCurState++;

  return TRUE;
}

BASEANIM* anim_GetAnim(UWORD uwAnimID)
{
  /* find matching anim id in list */
  BASEANIM* psAnim = g_animGlobals.psAnimList;
  while (psAnim != nullptr && psAnim->uwID != uwAnimID)
    psAnim = psAnim->psNext;

  return psAnim;
}

void anim_SetVals(char szFileName[], UWORD uwAnimID)
{
  /* get track pointer from resource */
  auto psAnim = static_cast<BASEANIM*>(resGetData("ANI", szFileName));

  if (psAnim == nullptr)
    Fatal("anim_SetVals: can't find anim {}\n", szFileName);

  /* set anim vals */
  psAnim->uwID = uwAnimID;
  strcpy(psAnim->szFileName, szFileName);
}

static VECTOR3D anim_ReadVector(const JsonValue& arr)
{
  VECTOR3D vec;
  vec.x = arr[static_cast<size_t>(0)].AsInt();
  vec.y = arr[static_cast<size_t>(1)].AsInt();
  vec.z = arr[static_cast<size_t>(2)].AsInt();
  return vec;
}

static void anim_LoadStates(const JsonValue& states)
{
  for (size_t i = 0; i < states.Size(); i++)
  {
    const JsonValue& state = states[i];
    VECTOR3D vecPos = anim_ReadVector(state[L"pos"]);
    VECTOR3D vecRot = anim_ReadVector(state[L"rotation"]);
    VECTOR3D vecScale = anim_ReadVector(state[L"scale"]);
    anim_AddFrameToAnim(state[L"frame"].AsInt(), vecPos, vecRot, vecScale);
  }
}

BASEANIM* anim_LoadFromBuffer(const char* pBuffer, UDWORD size)
{
  std::wstring text = jsonWiden(pBuffer, size);
  JsonValue root;
  std::wstring error;
  if (!jsonParse(text.data(), text.size(), root, error))
    Fatal("anim_LoadFromBuffer: {}", jsonNarrow(error));

  std::string model = jsonNarrow(root[L"model"].AsString());
  std::string type = jsonNarrow(root[L"type"].AsString());
  UWORD frames = static_cast<UWORD>(root[L"frames"].AsInt());
  UWORD frameRate = static_cast<UWORD>(root[L"frameRate"].AsInt());

  if (type == "frames")
  {
    /* single-object animation: one script of frame states */
    anim_Create3D(model.data(), frames, frameRate, 1, ANIM_3D_FRAMES, static_cast<UWORD>(g_iCurAnimID));
    anim_BeginScript();
    anim_LoadStates(root[L"states"]);
    anim_EndScript();
    g_iCurAnimID++;
  }
  else if (type == "trans")
  {
    /* multi-object animation: one script per object */
    const JsonValue& objects = root[L"objects"];
    anim_Create3D(model.data(), frames, frameRate, static_cast<UWORD>(objects.Size()), ANIM_3D_TRANS,
                  static_cast<UWORD>(g_iCurAnimID));
    for (size_t i = 0; i < objects.Size(); i++)
    {
      anim_BeginScript();
      anim_LoadStates(objects[i][L"states"]);
      anim_EndScript();
    }
    g_iCurAnimID++;
  }
  else
  {
    Fatal("anim_LoadFromBuffer: unknown anim type '{}'", type);
  }

  /* loaded anim is at head of list */
  return g_animGlobals.psAnimList;
}

UWORD anim_GetFrame3D(ANIM3D* psAnim, UWORD uwObj, UDWORD udwGameTime, UDWORD udwStartTime, UDWORD udwStartDelay, VECTOR3D* psVecPos,
                      VECTOR3D* psVecRot, VECTOR3D* psVecScale)
{
  /* calculate current anim frame */
  DWORD dwTime = udwGameTime - udwStartTime - udwStartDelay;

  /* return NULL if animation still delayed */
  if (dwTime < 0)
    return ANIM_DELAYED;

  UWORD uwFrame = static_cast<UWORD>((dwTime % psAnim->uwAnimTime) * psAnim->uwFrameRate / 1000);

  /* check in range */
  ASSERT_TEXT(uwFrame<psAnim->uwStates, "anim_GetObjectFrame3D: error in animation calculation\n");

  /* find current state */
  UWORD uwState = (uwObj * psAnim->uwStates) + uwFrame;
  ANIM_STATE* psState = &psAnim->psStates[uwState];

  psVecPos->x = psState->vecPos.x / INT_SCALE;
  psVecPos->y = psState->vecPos.y / INT_SCALE;
  psVecPos->z = psState->vecPos.z / INT_SCALE;

  psVecRot->x = psState->vecAngle.x * DEG_1 / INT_SCALE;
  psVecRot->y = psState->vecAngle.y * DEG_1 / INT_SCALE;
  psVecRot->z = psState->vecAngle.z * DEG_1 / INT_SCALE;

  psVecScale->x = psState->vecScale.x;
  psVecScale->y = psState->vecScale.y;
  psVecScale->z = psState->vecScale.z;

  if (psAnim->ubType == ANIM_3D_TRANS)
    return uwFrame;
  return psAnim->psStates[uwState].uwFrame;
}
