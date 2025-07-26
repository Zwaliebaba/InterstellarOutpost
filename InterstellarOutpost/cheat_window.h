#ifndef _included_cheatwindow_h
#define _included_cheatwindow_h

#include "darwinia_window.h"

class CheatWindow : public DarwiniaWindow
{
  public:
    CheatWindow(char* _name);

    void Create() override;
};

#endif
