#ifndef __PASTEKEYBUTTON__
#define __PASTEKEYBUTTON__

class PasteKeyButton : public GameMenuButton
{
  public:
    PasteKeyButton()
      : GameMenuButton("") { m_transitionDirection = -1; }

    void MouseUp() override
    {
      auto parent = static_cast<GameMenuWindow*>(m_parent);
      parent->PasteFromClipboard();
    }
};

#endif
