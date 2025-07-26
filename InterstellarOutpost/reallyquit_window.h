#ifndef _included_reallyquit_window_h
#define _included_reallyquit_window_h

#include "darwinia_window.h"

#define REALLYQUIT_WINDOWNAME "Really Quit?"

class ReallyQuitWindow : public DarwiniaWindow
{
  public:
    ReallyQuitWindow();
    void Create() override;
};

#endif // _included_reallyquit_window_h
