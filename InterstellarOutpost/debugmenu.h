#ifndef _included_debugmenu_h
#define _included_debugmenu_h

#include "darwinia_window.h"

class DebugMenu : public DarwiniaWindow
{
  public:
    DebugMenu(const char* name);

    void Advance();
    void Create() override;
    void Render(bool hasFocus) override;
};

class DebugKeyBindings
{
  public:
    static void DebugMenu();
    static void NetworkButton();
    static void DebugCameraButton();
    static void FollowCameraButton();
    static void FPSButton();
    static void InputLogButton();
    static void ProfileButton();
#ifdef CHEATMENU_ENABLED
    static void CheatButton();
#endif
    static void ReallyQuitButton();
    static void ToggleFullscreenButton();
};

#endif
