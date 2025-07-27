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

void ToggleInputTransform::Advance()
{
  bool On = (*m_on)(), Off = (*m_off)();
  m_state = (m_state && !Off) || (!m_state && On);
  m_change = On || Off;
}

bool ToggleInputTransform::operator()() { return on(); }

bool ToggleInputTransform::on()
{
  Advance();
  return m_state;
}

bool ToggleInputTransform::changed()
{
  Advance();
  return m_change;
}
