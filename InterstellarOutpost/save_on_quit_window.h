#ifndef INCLUDED_SAVE_ON_QUIT_WINDOW_H
#define INCLUDED_SAVE_ON_QUIT_WINDOW_H

#include "darwinia_window.h"

class SaveOnQuitWindow : public DarwiniaWindow
{
  public:
    SaveOnQuitWindow(const char* _name);

    void Create() override;
    void Render(bool hasFocus) override;
};

#endif
