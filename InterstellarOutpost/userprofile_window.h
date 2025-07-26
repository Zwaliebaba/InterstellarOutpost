#ifndef _included_userprofilewindow_h
#define _included_userprofilewindow_h

#include "darwinia_window.h"
#include "mainmenus.h"

class UserProfileWindow : public GameOptionsWindow
{
  public:
    UserProfileWindow();

    void Render(bool hasFocus) override;
    void Create() override;
};

class ResetProfileButton : public GameMenuButton
{
  public:
    ResetProfileButton();

    void MouseUp() override;
};

class NewUserProfileWindow : public DarwiniaWindow
{
  public:
    static char s_profileName[256];

    NewUserProfileWindow();
    void Create() override;
};

#endif
