#ifndef _included_chatinput_window_h
#define _included_chatinput_window_h

#include "darwinia_window.h"
#include "input_field.h"

class ChatInputWindow : public DarwiniaWindow
{
  public:
    char m_currentChatMessage[256];

    ChatInputWindow();

    void Create() override;
    void Render(bool _hasFocus) override;
    void Update() override;

    static bool IsChatVisible();
    static void CloseChat();
};

class ChatInputField : public InputField
{
  public:
    ChatInputField()
      : InputField() {}

    void MouseUp() override;
    void Render(int _realX, int _realY, bool highlighted, bool clicked) override;
    void Keypress(int _keyCode, bool shift, bool ctrl, bool alt, unsigned char ascii) override;
};

#endif
