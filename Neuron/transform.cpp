#include "pch.h"

#include "transform.h"
#include "input.h"

using namespace std;

// ==================== class ControlEventFunctor ====================

ControlEventFunctor::ControlEventFunctor(ControlType _type)
  : type(_type) {}

bool ControlEventFunctor::operator()()
{
  if (g_inputManager)
    return g_inputManager->controlEvent(type);
  return false;
}

bool ControlEventFunctor::operator()(InputDetails& details)
{
  if (g_inputManager)
    return g_inputManager->controlEvent(type, details);
  return false;
}

string ControlEventFunctor::noun()
{
  InputDescription desc;
  g_inputManager->getBoundInputDescription(type, desc);
  return desc.noun;
}

// ==================== class ToggleInputTransform ====================

