#ifndef __ANYLEVELSELECTBUTTON__
#define __ANYLEVELSELECTBUTTON__

#include "LevelSelectButtonBase.h"

class AnyLevelSelectButton : public LevelSelectButtonBase
{
  void Render(int realX, int realY, bool highlighted, bool clicked) override
  {
    RenderBackground(realX, realY, highlighted, clicked);
    RenderMapName(m_caption, realX, realY, highlighted, clicked);
  }

  void MouseUp() override
  {
    g_app->m_renderer->InitialiseMenuTransition(1.0f, 1);
    auto main = static_cast<GameMenuWindow*>(m_parent);

    main->m_customMapId = -1;
    main->m_newPage = GameMenuWindow::PageJoinGame;
  }
};

#endif
