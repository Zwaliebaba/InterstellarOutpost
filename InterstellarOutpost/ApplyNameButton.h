#ifndef __APPLYNAMEBUTTON__
#define __APPLYNAMEBUTTON__

#include "prefs_sound_window.h"

class ApplyNameButton : public BackPageButton
{
  public:
    ApplyNameButton(int page)
      : BackPageButton(page) {}

    void MouseUp() override
    {
      auto parent = static_cast<GameMenuWindow*>(m_parent);
      g_prefsManager->SetString("PlayerName", parent->m_teamName.Get());
      g_prefsManager->Save();
      BackPageButton::MouseUp();
    }
};

#endif
