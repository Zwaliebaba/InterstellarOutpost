#ifndef INCLUDED_INPUT_TYPES_H
#define INCLUDED_INPUT_TYPES_H

#include <memory>
#include <string>
#include "auto_vector.h"

enum InputType
{
  INPUT_TYPE_FAIL   = 0,   // The InputDetails are invalid
  INPUT_TYPE_BOOL   = 1,   // Buttons, etc.
  INPUT_TYPE_ANALOG = 2, // Contains axis information
  INPUT_TYPE_1D     = 6,     // XInput trigger buttons (implies ANALOG)
  INPUT_TYPE_2D     = 10,    // Mouse or joystick axes (implies ANALOG)
  INPUT_TYPE_ANY    = 15    // Not concerned (just want to know if it triggered)
};

struct InputDetails
{
  InputType type;  // Determines what we can expect in x and y
  int x;           // Only meaningful if type is INPUT_TYPE_1D or INPUT_TYPE_2D
  int y;           // Only meaningful if type is INPUT_TYPE_2D
  int controller;	 // Only meaningful if set by XInput

  InputDetails()
    : type(INPUT_TYPE_FAIL),
      x(0),
      y(0),
      controller(-1) {}
};

using InputDetailsList = auto_vector<InputDetails>;
using InputDetailsPtr = std::unique_ptr<InputDetails>;

class InputDescription
{
  public:
    InputDescription();

    InputDescription(const InputDescription& _desc);

    InputDescription(const std::string& _noun, const std::string& _verb, const std::string& _pref, bool _translated = false);

    void translate();

    std::string noun;

    std::string verb;

    std::string pref;

    bool translated;
};

enum InputMode
{
  INPUT_MODE_NONE,       // Describes a driver not associated with a specific input mode
  INPUT_MODE_KEYBOARD,   // Describes a driver that accepts input from Keyboard or Mouse
  INPUT_MODE_GAMEPAD     // Describes a driver that accepts input from a Gamepad
};

#endif INCLUDED_INPUT_TYPES_H
