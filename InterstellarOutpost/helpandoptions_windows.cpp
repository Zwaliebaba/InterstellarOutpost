#include "pch.h"
#include "helpandoptions_windows.h"
#include "AuthPageButton.h"
#include "crate.h"
#include "game_menu.h"
#include "language_table.h"
#include "preferences.h"
#include "resource.h"
#include "scrollbar.h"
#include "text_renderer.h"
#include "unicode_string.h"

#define MAX_PAGES 5

class OptionsButton : public GameMenuButton
{
  public:
    OptionsButton()
      : GameMenuButton("dialog_options") {}

    void MouseUp() override
    {
      if (!EclGetWindow("dialog_options"))
      {
        g_app->m_soundSystem->TriggerOtherEvent(nullptr, "MenuSelect", SoundSourceBlueprint::TypeMultiwiniaInterface);
        g_app->m_renderer->InitialiseMenuTransition(1.0f, 1);
        EclRegisterWindow(new OptionsMenuWindow(), m_parent);
        g_app->m_doMenuTransition = true;
      }
    }
};

TextButton::TextButton(const char* _string)
  : DarwiniaButton(),
    m_rightAligned(false),
    m_shadow(false)
{
  if (_string)
    m_string = _strdup(_string);
}

TextButton::TextButton(const UnicodeString& _unicode)
{
  TextButton(nullptr);
  m_unicode = _unicode;
}

void TextButton::ChangeString(char* _newString)
{
  if (m_string)
  {
    delete m_string;
    m_string = nullptr;
  }

  m_string = _strdup(_newString);
}

void TextButton::Render(int realX, int realY, bool highlighted, bool clicked)
{
  glColor4f(1.0f, 1.0f, 1.0f, 1.0f);
  UnicodeString string;
  if (m_unicode.Length() > 0)
    string = m_unicode;
  else
    string = LANGUAGEPHRASE(m_string);
  LList<UnicodeString*>* wrapped = WordWrapText(string, m_w * 1.5f, m_fontSize);
  int y = realY + m_h * 0.05f;
  int x = realX + m_w * 0.05f;

  if (m_centered)
    x = realX + m_w / 2.0f;

  for (int i = 0; i < wrapped->Size(); ++i)
  {
    if (m_centered)
    {
      if (m_shadow)
      {
        g_editorFont.SetRenderOutline(true);
        glColor4f(1.0f, 1.0f, 1.0f, 0.0f);
        g_editorFont.DrawText2DCenter(x, y, m_fontSize, *wrapped->GetData(i));
        g_editorFont.SetRenderOutline(false);
        glColor4f(1.0f, 1.0f, 1.0f, 1.0f);
      }

      g_editorFont.DrawText2DCenter(x, y, m_fontSize, *wrapped->GetData(i));
    }
    else if (m_rightAligned)
      g_editorFont.DrawText2DRight(x, y, m_fontSize, *wrapped->GetData(i));
    else
    {
      if (m_shadow)
      {
        g_editorFont.SetRenderOutline(true);
        glColor4f(1.0f, 1.0f, 1.0f, 0.0f);
        g_editorFont.DrawText2D(x, y, m_fontSize, *wrapped->GetData(i));
        g_editorFont.SetRenderOutline(false);
        glColor4f(1.0f, 1.0f, 1.0f, 1.0f);
      }
      g_editorFont.DrawText2D(x, y, m_fontSize, *wrapped->GetData(i));
    }
    y += m_fontSize * 1.2f;
  }
  wrapped->EmptyAndDelete();
  delete wrapped;
}

OptionsWindow::OptionsWindow()
  : GameOptionsWindow("multiwinia_menu_helpandoptions")
{
  int w = g_app->m_renderer->ScreenW();
  int h = g_app->m_renderer->ScreenH();

  SetMenuSize(w, h);
  SetPosition(0, 0);
  SetMovable(false);
  m_resizable = false;
}

void OptionsWindow::Create()
{
  int w = g_app->m_renderer->ScreenW();
  int h = g_app->m_renderer->ScreenH();

  SetTitle(LANGUAGEPHRASE("multiwinia_mainmenu_title"));

  float leftX, leftY, leftW, leftH;
  float fontLarge, fontMed, fontSmall;
  float buttonW, buttonH, gap;
  GetPosition_LeftBox(leftX, leftY, leftW, leftH);
  GetFontSizes(fontLarge, fontMed, fontSmall);
  GetButtonSizes(buttonW, buttonH, gap);

  float buttonX = leftX + (leftW - buttonW) / 2.0f;
  float yPos = leftY;
  float fontSize = fontMed;

  yPos += buttonH * 0.5f;
  auto title = new GameMenuTitleButton();
  title->SetShortProperties("title", leftX + 10, leftY + 10, leftW - 20, buttonH * 1.5f, LANGUAGEPHRASE(m_name));
  title->m_fontSize = fontMed;
  RegisterButton(title);
  yPos += buttonH * 1.3f;

  GameMenuButton* button = new OptionsButton();
  button->SetShortProperties("multiwinia_menu_options", buttonX, yPos += buttonH + gap, buttonW, buttonH,
                             LANGUAGEPHRASE("multiwinia_menu_settings"));
  button->m_fontSize = fontSize;
  RegisterButton(button);
  m_buttonOrder.PutData(button);

  if (g_app->m_atMainMenu)
  {
    auto auth = new AuthPageButton();
    auth->SetShortProperties("auth_page_button", buttonX, yPos += buttonH + gap, buttonW, buttonH,
                             LANGUAGEPHRASE("multiwinia_auth"));
    auth->m_fontSize = fontSize;
    RegisterButton(auth);
    m_buttonOrder.PutData(auth);
  }

  yPos = leftY + leftH - buttonH * 2;

  button = new MenuCloseButton("close");
  button->SetShortProperties("multiwinia_menu_back", buttonX, yPos, buttonW, buttonH, LANGUAGEPHRASE("multiwinia_menu_back"));
  button->m_fontSize = fontSize;
  RegisterButton(button);
  m_buttonOrder.PutData(button);
  m_backButton = button;
}

CrateButton::CrateButton(int _crateNumber, float _fontSize)
  : m_noTexture(false),
    m_crateNumber(_crateNumber),
    m_startTime(-1),
    m_imageWidth(0),
    m_imageHeight(0),
    m_wrapped(nullptr),
    m_yOffset(0),
    m_reset(true)
{
  m_fontSize = _fontSize;

  Crate c;

  sprintf(m_textureName, "icons/icon_%s.bmp", c.GetName(_crateNumber));
  if (!g_app->m_resource->DoesTextureExist(m_textureName))
    m_noTexture = true;

  char temp[256];
  sprintf(temp, "cratename_%s", c.GetName(_crateNumber));
  m_crateName = LANGUAGEPHRASE(temp);

  m_imageWidth = g_app->m_renderer->ScreenW() / 20;
  m_imageHeight = m_imageWidth;//Keep it square

  sprintf(temp, "crate_tooltip_%s", c.GetName(_crateNumber));

  if (m_wrapped)
  {
    m_wrapped->EmptyAndDelete();
    delete m_wrapped;
  }

  UnicodeString hint;
  char hintName[256];
  sprintf(hintName, "crate_hint_%s", c.GetName(_crateNumber));
  if (stricmp(hintName, LANGUAGEPHRASE(hintName).m_charstring) != 0)
  {
    hint = UnicodeString("\n") + LANGUAGEPHRASE("crate_hint_message");
    hint.ReplaceStringFlag(L'H', LANGUAGEPHRASE(hintName));
  }

  m_caption = m_crateName + UnicodeString("\n") + LANGUAGEPHRASE(temp) + hint;
}

CrateButton::~CrateButton()
{
  if (m_wrapped)
  {
    m_wrapped->EmptyAndDelete();
    delete m_wrapped;
  }
}

void CrateButton::Render(int realX, int realY, bool highlighted, bool clicked)
{
  highlighted = false;
  m_highlightedThisFrame = false;
  m_disabled = true;
  m_inactive = true;
  clicked = false;

  if (m_reset)
  {
    if (!g_app->m_renderer->IsMenuTransitionComplete())
      return;

    m_startTime = GetHighResTime();
    m_reset = false;
  }

  if (!m_wrapped)
  {
    int fontWidth = g_editorFont.GetTextWidth(1, m_fontSize);
    m_wrapped = WordWrapText(m_caption, (m_w - m_imageWidth) * 0.9f, fontWidth);
    m_caption = UnicodeString();
  }

  // Background colour
  glColor4f(0.4f, 0.4f, 0.4f, 0.5f);
  glBegin(GL_QUADS);
  glVertex2f(realX - m_imageWidth / 10, realY - m_imageHeight / 10);
  glVertex2f(realX + m_w, realY - m_imageHeight / 10);
  glVertex2f(realX + m_w, realY + m_imageHeight * 1.2f);
  glVertex2f(realX - m_imageWidth / 10, realY + m_imageHeight * 1.2f);
  glEnd();

  Vector2 iconCenter(realX + m_imageWidth / 2, realY + m_imageHeight / 2);
  float delta = m_imageWidth / 2;

  glEnable(GL_TEXTURE_2D);
  glBindTexture(GL_TEXTURE_2D, g_app->m_resource->GetTexture("icons\\icon_shadow.bmp"));
  glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_COLOR);
  glDepthMask(false);
  glColor4f(0.9f, 0.9f, 0.9f, 0.0f);

  glBegin(GL_QUADS);
  glTexCoord2i(0, 1);
  glVertex2f(iconCenter.x - delta, iconCenter.y - delta);
  glTexCoord2i(1, 1);
  glVertex2f(iconCenter.x + delta, iconCenter.y - delta);
  glTexCoord2i(1, 0);
  glVertex2f(iconCenter.x + delta, iconCenter.y + delta);
  glTexCoord2i(0, 0);
  glVertex2f(iconCenter.x - delta, iconCenter.y + delta);
  glEnd();

  glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
  glDisable(GL_TEXTURE_2D);
  glDepthMask(true);

  // Crate icon
  glEnable(GL_TEXTURE_2D);
  glBindTexture(GL_TEXTURE_2D, g_app->m_resource->GetTexture(m_noTexture ? "icons/icon_template.bmp" : m_textureName));
  glBlendFunc(GL_SRC_ALPHA, GL_ONE);

  glColor4f(1.0f, 1.0f, 1.0f, 1.0f);

  glBegin(GL_QUADS);
  glTexCoord2i(0, 1);
  glVertex2f(iconCenter.x - delta, iconCenter.y - delta);
  glTexCoord2i(1, 1);
  glVertex2f(iconCenter.x + delta, iconCenter.y - delta);
  glTexCoord2i(1, 0);
  glVertex2f(iconCenter.x + delta, iconCenter.y + delta);
  glTexCoord2i(0, 0);
  glVertex2f(iconCenter.x - delta, iconCenter.y + delta);
  glEnd();

  glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
  glDisable(GL_TEXTURE_2D);

  // Text 
  // First line is name, the rest is description
  if (m_wrapped)
  {
    UnicodeString newString;
    int gap = m_fontSize * 1.2f;
    int space = m_h * 0.075f;
    int x = realX + m_imageWidth + m_w * 0.05f;
    int y = realY + space;

    for (int i = 0; i < m_wrapped->Size(); i++)
    {
      if (!m_wrapped->ValidIndex(i))
        continue;

      newString = *(m_wrapped->GetData(i));
      float fontSize = m_fontSize;
      if (i == 0)
        fontSize *= 1.25f;

      glColor4f(1.0f, 1.0f, 1.0f, 0.0f);
      g_editorFont.SetRenderOutline(true);
      g_editorFont.DrawText2DSimple(x, y, fontSize, newString);

      glColor4f(1.0f, 1.0f, 1.0f, 1.0f);
      g_editorFont.SetRenderOutline(false);
      g_editorFont.DrawText2DSimple(x, y, fontSize, newString);

      y += fontSize * 1.2f;
    }
  }

  g_app->m_renderer->EndClip();
}
