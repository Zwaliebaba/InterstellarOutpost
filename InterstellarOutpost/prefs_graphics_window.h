#ifndef _included_prefsgraphicswindow_h
#define _included_prefsgraphicswindow_h

#include "darwinia_window.h"
#include "mainmenus.h"

class PrefsGraphicsWindow : public GameOptionsWindow
{
  public:
    int m_landscapeDetail;
    int m_waterDetail;
    int m_cloudDetail;
    int m_buildingDetail;
    int m_entityDetail;
    int m_pixelEffectRange;

    PrefsGraphicsWindow();
    ~PrefsGraphicsWindow() override;

    void Create() override;
    void Render(bool _hasFocus) override;
};

#endif
