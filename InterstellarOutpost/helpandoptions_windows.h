#ifndef _included_helpoptionswindow_h
#define _included_helpoptionswindow_h

#include "darwinia_window.h"
#include "mainmenus.h"

#include "llist.h"

class OptionsWindow : public GameOptionsWindow
{
  public:
    OptionsWindow();
    void Create() override;
};

class CrateButton : public DarwiniaButton
{
  bool m_noTexture;
  char m_textureName[256];
  int m_crateNumber;
  float m_startTime;
  unsigned int m_imageWidth;
  unsigned int m_imageHeight;
  LList<UnicodeString*>* m_wrapped;

  public:
    float m_yOffset;
    bool m_reset;
    UnicodeString m_crateName;
    CrateButton(int _crateNumber, float _fontSize);
    ~CrateButton() override;

    void Render(int realX, int realY, bool highlighted, bool clicked) override;
};

class TextButton : public DarwiniaButton
{
  public:
    char* m_string;
    bool m_rightAligned;
    bool m_shadow;
    UnicodeString m_unicode;
    TextButton(const char* _string);
    TextButton(const UnicodeString& _unicode);
    void Render(int realX, int realY, bool highlighted, bool clicked) override;
    void ChangeString(char* _newString);
};

#endif
