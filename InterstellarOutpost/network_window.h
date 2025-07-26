#ifndef _included_networkwindow_h
#define _included_networkwindow_h

#include "darwinia_window.h"

class NetworkWindow : public DarwiniaWindow
{
  public:
    NetworkWindow(const char* name);

    void Create() override;
    void Render(bool hasFocus) override;
};

#endif
