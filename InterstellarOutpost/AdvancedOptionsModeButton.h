#ifndef __ADVANCEDOPTIONSMODEBUTTON__
#define __ADVANCEDOPTIONSMODEBUTTON__
#include "authentication.h"

class AdvancedOptionsModeButton : public GameMenuButton
{
  public:
    AdvancedOptionsModeButton()
      : GameMenuButton("AdvancedOptions") {}

    void MouseUp() override
    {
      char authKey[256];
      Authentication_GetKey(authKey);

      GameMenuButton::MouseUp();
      static_cast<GameMenuWindow*>(m_parent)->m_newPage = GameMenuWindow::PageAdvancedOptions;
    }
};

#endif
