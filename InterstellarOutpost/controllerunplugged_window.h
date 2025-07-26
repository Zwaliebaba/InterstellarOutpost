#ifndef _included_controllerunplugged_window_h
#define _included_controllerunplugged_window_h

#include "mainmenus.h"

class ControllerUnpluggedWindow : public GameOptionsWindow
{
  public:
    bool m_dialogCreated;

    ControllerUnpluggedWindow();

    void Update() override;
    void Render(bool _hasFocus) override;
};

#endif
