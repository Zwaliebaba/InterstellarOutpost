#ifndef INCLUDED_INPUTTRANSFORM_H
#define INCLUDED_INPUTTRANSFORM_H

#include <memory>
#include <string>

#include "input.h"

class InputTransform
{
  public:
    virtual bool operator()() = 0;
};

// ==================== class ControlEventFunctor ====================

class ControlEventFunctor : public InputTransform
{
  ControlType type;

  public:
    ControlEventFunctor(ControlType _type);

    bool operator()() override;

    bool operator()(InputDetails& details);

    std::string noun();
};

// ==================== class ToggleInputTransform ====================

#endif // INCLUDED_INPUTTRANSFORM_H
