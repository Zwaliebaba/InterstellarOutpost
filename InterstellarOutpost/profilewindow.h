#ifndef _included_profilewindow_h
#define _included_profilewindow_h

#include "darwinia_window.h"

class ProfiledElement;

//*****************************************************************************
// Class ProfileWindow
//*****************************************************************************

class ProfileWindow : public DarwiniaWindow
{
  protected:
    int m_yPos;

    void RenderElementProfile(ProfiledElement* _pe, unsigned int _indent);
    void RenderFrameTimes(float x, float y, float w, float h);

  public:
    bool m_totalPerSecond;

    ProfileWindow(const char* name);
    ~ProfileWindow() override;

    void Render(bool hasFocus) override;
    void Create() override;
    void Remove() override;
};

#endif
