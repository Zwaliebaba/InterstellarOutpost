#include "pch.h"
#include "darwinia_window.h"
#include "app.h"
#include "control_bindings.h"
#include "input.h"
#include "input_field.h"
#include "language_table.h"
#include "renderer.h"
#include "resource.h"
#include "text_renderer.h"

DarwiniaButton::DarwiniaButton()
  : EclButton(),
    m_fontSize(11.0f),
    m_centered(false),
    m_disabled(false),
    m_highlightedThisFrame(false),
    m_mouseHighlightMode(false) {}

void DarwiniaButton::SetShortProperties(const char* _name, int _x, int _y, int _w, int _h, const UnicodeString& _caption,
                                        const UnicodeString& _tooltip)
{
  UnicodeString caption = _caption;

  if (_caption.Length() == 0)
    caption = UnicodeString(_name);

  if (_w == -1)
  {
    if (_caption.Length() > 0)
      _w = _caption.Length() * 7 + 9;
    else
      _w = strlen(_name) * 7 + 9;
  }

  if (_h == -1)
    _h = 15;

  SetProperties(_name, _x, _y, _w, _h, caption, _tooltip);
}

void DarwiniaButton::SetDisabled(bool _disabled) { m_disabled = _disabled; }

void DarwiniaButton::Render(int realX, int realY, bool highlighted, bool clicked)
{
  //    if      ( clicked )         glColor4f( 0.9, 0.9, 1.0, 0.6 );    
  //    else if ( highlighted )     glColor4f( 0.9, 0.9, 0.9, 0.3 );    
  //    else                        glColor4f( 0.5, 0.5, 0.5, 0.2 );

  float y = 7.5 + realY + (m_h - m_fontSize) / 2;

  auto parent = static_cast<DarwiniaWindow*>(m_parent);

  UpdateButtonHighlight();

  if (!m_mouseHighlightMode)
    highlighted = false;

  if (parent->m_buttonOrder[parent->m_currentButton] == this)
    highlighted = true;

  if (highlighted || clicked)
  {
    glShadeModel(GL_SMOOTH);
    glBegin(GL_QUADS);
    glColor4ub(199, 214, 220, 255);
    if (clicked)
      glColor4ub(255, 255, 255, 255);
    glVertex2f(realX, realY);
    glVertex2f(realX + m_w, realY);
    glColor4ub(112, 141, 168, 255);
    if (clicked)
      glColor4ub(162, 191, 208, 255);
    glVertex2f(realX + m_w, realY + m_h);
    glVertex2f(realX, realY + m_h);
    glEnd();

    glShadeModel(GL_FLAT);

    g_editorFont.SetRenderShadow(true);

    if (m_disabled)
      glColor4ub(128, 128, 75, 30);
    else
      glColor4ub(255, 255, 150, 30);

    if (m_centered)
    {
      g_editorFont.DrawText2DCenter(realX + m_w / 2, y, m_fontSize, m_caption);
      g_editorFont.DrawText2DCenter(realX + m_w / 2, y, m_fontSize, m_caption);
    }
    else
    {
      g_editorFont.DrawText2D(realX + 5, y, m_fontSize, m_caption);
      g_editorFont.DrawText2D(realX + 5, y, m_fontSize, m_caption);
    }
    g_editorFont.SetRenderShadow(false);
  }
  else
  {
    glColor4ub(107, 37, 39, 64);
    //glColor4ub( 82, 56, 102, 64 );
    glBegin(GL_QUADS);
    glVertex2f(realX, realY);
    glVertex2f(realX + m_w, realY);
    glVertex2f(realX + m_w, realY + m_h);
    glVertex2f(realX, realY + m_h);
    glEnd();

    glLineWidth(1.0f);
    glBegin(GL_LINES);
    glColor4ub(100, 34, 34, 200);
    glVertex2f(realX, realY + m_h);
    glVertex2f(realX, realY);

    glVertex2f(realX, realY);
    glVertex2f(realX + m_w, realY);

    glColor4f(0.1, 0.0, 0.0, 1.0f);
    glVertex2f(realX + m_w, realY);
    glVertex2f(realX + m_w, realY + m_h);

    glVertex2f(realX + m_w, realY + m_h);
    glVertex2f(realX, realY + m_h);
    glEnd();

    if (m_disabled)
      glColor4f(0.5, 0.5, 0.5, 1.0f);
    else
      glColor4f(1.0, 1.0, 1.0, 1.0f);

    if (m_centered)
      g_editorFont.DrawText2DCenter(realX + m_w / 2, y, m_fontSize, m_caption);
    else
      g_editorFont.DrawText2D(realX + 5, y, m_fontSize, m_caption);
  }

  glColor4f(1.0, 1.0, 1.0, 1.0f);

  EclButton::Render(realX, realY, highlighted, clicked);
}

void DarwiniaButton::UpdateButtonHighlight()
{
  auto parent = static_cast<DarwiniaWindow*>(m_parent);

  if (parent->m_buttonChangedThisUpdate)
    m_mouseHighlightMode = false;

  if (EclMouseInButton(m_parent, this) && g_inputManager->getInputMode() == INPUT_MODE_KEYBOARD)
  {
    if (!m_highlightedThisFrame)
    {
      parent->SetCurrentButton(this);
      m_highlightedThisFrame = true;
      m_mouseHighlightMode = true;
    }
  }
  else
    m_highlightedThisFrame = false;
}

bool DarwiniaButton::SpecialScroll(int direction) { return false; }

// ============================================================================

BorderlessButton::BorderlessButton()
  : DarwiniaButton() {}

void BorderlessButton::SetShortProperties(const char* _name, int _x, int _y, int _w, int _h, const UnicodeString& _caption,
                                          const UnicodeString& _tooltip)
{
  if (_w == -1)
    _w = strlen(_name) * 7 + 9;

  if (_h == -1)
    _h = 15;

  SetProperties(_name, _x, _y, _w, _h, _caption, _tooltip);
}

void BorderlessButton::Render(int realX, int realY, bool highlighted, bool clicked)
{
  auto parent = static_cast<DarwiniaWindow*>(m_parent);
  if (parent->m_buttonOrder[parent->m_currentButton] == this)
    clicked = true;
  if (clicked)
  {
    glShadeModel(GL_SMOOTH);
    glBegin(GL_QUADS);
    glColor4ub(199, 214, 220, 255);
    glVertex2f(realX, realY);
    glVertex2f(realX + m_w, realY);
    glColor4ub(112, 141, 168, 255);
    glVertex2f(realX + m_w, realY + m_h);
    glVertex2f(realX, realY + m_h);
    glEnd();
    glShadeModel(GL_FLAT);

    g_editorFont.SetRenderShadow(true);
    glColor4ub(255, 255, 150, 30);
    if (m_centered)
    {
      g_editorFont.DrawText2DCenter(realX + m_w / 2, realY + 10, parent->GetMenuSize(m_fontSize), m_caption);
      g_editorFont.DrawText2DCenter(realX + m_w / 2, realY + 10, parent->GetMenuSize(m_fontSize), m_caption);
    }
    else
    {
      g_editorFont.DrawText2D(realX + 5, realY + 10, parent->GetMenuSize(m_fontSize), m_caption);
      g_editorFont.DrawText2D(realX + 5, realY + 10, parent->GetMenuSize(m_fontSize), m_caption);
    }
    g_editorFont.SetRenderShadow(false);
  }
  else
  {
    glColor4ub(107, 37, 39, 64);

    if (highlighted)
    {
      parent->SetCurrentButton(this);
      glLineWidth(1.0f);
      glBegin(GL_LINES);
      glColor4ub(100, 34, 34, 250);
      glVertex2f(realX, realY + m_h);
      glVertex2f(realX, realY);

      glVertex2f(realX, realY);
      glVertex2f(realX + m_w, realY);

      glColor4f(0.0, 0.0, 0.0, 1.0f);
      glVertex2f(realX + m_w, realY);
      glVertex2f(realX + m_w, realY + m_h);

      glVertex2f(realX + m_w, realY + m_h);
      glVertex2f(realX, realY + m_h);
      glEnd();
    }

    glColor4f(1.0, 1.0, 1.0, 1.0f);
    if (m_centered)
      g_editorFont.DrawText2DCenter(realX + m_w / 2, realY + 10, parent->GetMenuSize(m_fontSize), m_caption);
    else
      g_editorFont.DrawText2D(realX + 5, realY + 10, parent->GetMenuSize(m_fontSize), m_caption);

    if (highlighted)
    {
      glColor4f(1.0, 1.0, 1.0, 0.5);
      if (m_centered)
        g_editorFont.DrawText2DCenter(realX + m_w / 2, realY + 10, parent->GetMenuSize(m_fontSize), m_caption);
      else
        g_editorFont.DrawText2D(realX + 5, realY + 10, parent->GetMenuSize(m_fontSize), m_caption);
    }
  }

  glColor4f(1.0, 1.0, 1.0, 1.0f);

  EclButton::Render(realX, realY, highlighted, clicked);
}

DarwiniaWindow::DarwiniaWindow(const char* name)
  : EclWindow((char*)name),
    m_currentButton(0),
    m_buttonChangedThisUpdate(false),
    m_skipUpdate(false),
    m_closeable(true),
    m_lockMenu(false),
    m_backButton(nullptr)
{
  UnicodeString tempUString;
  if (g_app->m_langTable)
    tempUString = LANGUAGEPHRASE(name);
  else
    tempUString = UnicodeString(name);
  tempUString.StrUpr();
  SetTitle(tempUString);

  EclSetCurrentFocus(m_name);
}

DarwiniaWindow::~DarwiniaWindow()
{
  LList<EclWindow*>* windows = EclGetWindows();
  if (windows->GetData(0))
    EclSetCurrentFocus(windows->GetData(0)->m_name);
}

void DarwiniaWindow::CreateValueControl(const char* name, int* value, int y, float change, float _lowBound, float _highBound,
                                        DarwiniaButton* callback, int x, int w)
{
  CreateValueControl(name, InputField::TypeInt, value, y, change, _lowBound, _highBound, callback, x, w);
}

void DarwiniaWindow::CreateValueControl(const char* name, float* value, int y, float change, float _lowBound, float _highBound,
                                        DarwiniaButton* callback, int x, int w)
{
  CreateValueControl(name, InputField::TypeFloat, value, y, change, _lowBound, _highBound, callback, x, w);
}

void DarwiniaWindow::CreateValueControl(const char* name, char* value, int y, float change, float _lowBound, float _highBound,
                                        DarwiniaButton* callback, int x, int w)
{
  CreateValueControl(name, InputField::TypeString, value, y, change, _lowBound, _highBound, callback, x, w);
}

void DarwiniaWindow::CreateValueControl(const char* name, unsigned char* value, int y, float change, float _lowBound,
                                        float _highBound, DarwiniaButton* callback, int x, int w)
{
  CreateValueControl(name, InputField::TypeChar, value, y, change, _lowBound, _highBound, callback, x, w);
}

void DarwiniaWindow::CreateValueControl(const char* name, bool* value, int y, float change, float _lowBound, float _highBound,
                                        DarwiniaButton* callback, int x, int w)
{
  CreateValueControl(name, InputField::TypeBool, value, y, change, _lowBound, _highBound, callback, x, w);
}

void DarwiniaWindow::CreateValueControl(const char* name, int dataType, void* value, int y, float change, float _lowBound,
                                        float _highBound, DarwiniaButton* callback, int x, int w)
{
  if (x == -1)
    x = 10;
  if (w == -1)
    w = m_w - x * 2;

  auto input = new InputField();

  if (dataType == InputField::TypeString || dataType == InputField::TypeUnicodeString)
  {
    if (g_app->m_langTable && ISLANGUAGEPHRASE(name))
      input->SetShortProperties(name, x, y, w, GetMenuSize(15), LANGUAGEPHRASE(name));
    else
      input->SetShortProperties(name, x, y, w, GetMenuSize(15), UnicodeString(name));
  }
  else
  {
    if (g_app->m_langTable && ISLANGUAGEPHRASE(name))
      input->SetShortProperties(name, x, y, w - 37, GetMenuSize(15), LANGUAGEPHRASE(name));
    else
      input->SetShortProperties(name, x, y, w - 37, GetMenuSize(15), UnicodeString(name));
  }

  input->SetCallback(callback);
  switch (dataType)
  {
    case InputField::TypeChar:
      input->RegisterChar(static_cast<unsigned char*>(value), _lowBound, _highBound);
      break;
    case InputField::TypeBool:
      input->RegisterBool(static_cast<bool*>(value), _lowBound, _highBound);
      break;
    case InputField::TypeInt:
      input->RegisterInt(static_cast<int*>(value), _lowBound, _highBound);
      break;
    case InputField::TypeFloat:
      input->RegisterFloat(static_cast<float*>(value), _lowBound, _highBound);
      break;
    case InputField::TypeDouble:
      input->RegisterDouble(static_cast<float*>(value), _lowBound, _highBound);
      break;
    case InputField::TypeString:
      input->RegisterString(static_cast<char*>(value), _highBound);
      break;
    case InputField::TypeUnicodeString:
      input->RegisterUnicodeString(*static_cast<UnicodeString*>(value));
      break;
  }
  RegisterButton(input);

  if (dataType != InputField::TypeString && dataType != InputField::TypeUnicodeString)
  {
    char nameLeft[64];
    sprintf(nameLeft, "%s left", name);
    auto left = new InputScroller();
    left->SetProperties(nameLeft, input->m_x + input->m_w + 5, y, 15, 15, UnicodeString("<"), UnicodeString("Value left"));
    left->m_inputField = input;
    left->m_change = -change;
    RegisterButton(left);

    char nameRight[64];
    sprintf(nameRight, "%s right", name);
    auto right = new InputScroller();
    right->SetProperties(nameRight, input->m_x + input->m_w + 22, y, 15, 15, UnicodeString(">"), UnicodeString("Value right"));
    right->m_inputField = input;
    right->m_change = change;
    RegisterButton(right);
  }
}

void DarwiniaWindow::RemoveValueControl(char* name)
{
  RemoveButton(name);

  char nameLeft[64];
  sprintf(nameLeft, "%s left", name);
  RemoveButton(nameLeft);

  char nameRight[64];
  sprintf(nameRight, "%s right", name);
  RemoveButton(nameRight);
}

void DarwiniaWindow::CreateColourControl(const char* name, int* value, int y, DarwiniaButton* callback, int x, int w)
{
  if (x == -1)
    x = 10;
  if (w == -1)
    w = m_w - x;

  auto cw = new ColourWidget();
  cw->SetShortProperties(name, x, y, w - 13, -1, UnicodeString(name));
  cw->SetCallback(callback);
  cw->SetValue(value);
  RegisterButton(cw);
}

void DarwiniaWindow::Create()
{
  auto close = new CloseButton();
  close->SetProperties("Close", m_w - 12, 2, 10, 10, UnicodeString("Close"), UnicodeString("Close this window"));
  close->m_iconised = true;
  RegisterButton(close);
}

void DarwiniaWindow::Remove()
{
  while (m_buttons.Size() > 0)
  {
    EclButton* button = m_buttons.GetData(0);
    if (button && button->m_name)
    {
      char name[512];
      strcpy(name, button->m_name);
      RemoveButton(name);
    }
  }
  m_buttonOrder.Empty();
  m_currentButton = 0;
  EndTextEdit();
}

// Get the coordinates of the drawable area on the rectangle
int DarwiniaWindow::GetClientRectX1() { return 2; }

int DarwiniaWindow::GetClientRectX2() { return m_w - 2; }

int DarwiniaWindow::GetClientRectY1() { return GetMenuSize(15) + 1; }

int DarwiniaWindow::GetClientRectY2() { return m_h - 2; }

void DarwiniaWindow::Render(bool hasFocus)
{
  //
  // Main body fill

  glEnable(GL_TEXTURE_2D);
  glBindTexture(GL_TEXTURE_2D, g_app->m_resource->GetTexture("textures/interface_red.bmp"));
  glTexParameterf(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR);
  glTexParameterf(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
  glTexParameterf(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_REPEAT);
  glTexParameterf(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_REPEAT);

  float texH = 1.0;
  float texW = texH * 512.0 / 64.0;

  //glColor4f( 0.3, 0.3, 0.4, 0.95 );
  glColor4f(1.0, 1.0, 1.0, 0.96);
  glBegin(GL_QUADS);
  glTexCoord2f(0.0, 0.0f);
  glVertex2f(m_x, m_y);
  glTexCoord2f(texW, 0.0f);
  glVertex2f(m_x + m_w, m_y);
  glTexCoord2f(texW, texH);
  glVertex2f(m_x + m_w, m_y + m_h);
  glTexCoord2f(0.0, texH);
  glVertex2f(m_x, m_y + m_h);
  glEnd();

  glDisable(GL_TEXTURE_2D);

  //
  // Title bar fill

  float titleBarHeight = GetClientRectY1() - 1;
  glShadeModel(GL_SMOOTH);
  glBegin(GL_QUADS);
  glColor4ub(199, 214, 220, 255);
  glVertex2f(m_x, m_y);
  glVertex2f(m_x + m_w, m_y);
  glColor4ub(112, 141, 168, 255);
  glVertex2f(m_x + m_w, m_y + titleBarHeight);
  glVertex2f(m_x, m_y + titleBarHeight);
  glEnd();
  glShadeModel(GL_FLAT);

  //glColor4ub( 112, 141, 168, 120 );
  //glBegin( GL_LINES );
  //    glVertex2f( m_x, m_y+1 );
  //    glVertex2f( m_x+m_w, m_y+1 );
  //glEnd();

  //
  // Border lines

  glLineWidth(2.0f);
  //glColor4ub( 100, 34, 34, 255 );
  glColor4ub(199, 214, 220, 255);
  glBegin(GL_LINES);                        // top
  glVertex2f(m_x, m_y);
  glVertex2f(m_x + m_w, m_y);
  glEnd();

  glBegin(GL_LINES);                        // left
  glVertex2f(m_x, m_y);
  glVertex2f(m_x, m_y + m_h);
  glEnd();

  //glColor4f( 0.0, 0.0, 0.1, 1.0 );
  glBegin(GL_LINES);
  glVertex2f(m_x + m_w, m_y);           // right
  glVertex2f(m_x + m_w, m_y + m_h);
  glEnd();

  glBegin(GL_LINES);                        // bottom
  glVertex2f(m_x, m_y + m_h);
  glVertex2f(m_x + m_w, m_y + m_h);
  glEnd();

  glLineWidth(1.0f);
  glColor4ub(42, 56, 82, 255);
  glBegin(GL_LINE_LOOP);
  glVertex2f(m_x - 2, m_y - 2);
  glVertex2f(m_x + m_w + 1, m_y - 2);
  glVertex2f(m_x + m_w + 1, m_y + m_h + 1);
  glVertex2f(m_x - 2, m_y + m_h + 1);
  glEnd();

  //glColor4f( 1.0, 1.0, 1.0, 1.0 );    
  g_gameFont.SetRenderShadow(true);
  glColor4ub(255, 255, 150, 30);
  int y = m_y + 9;
  int fontSize = GetMenuSize(12);
  if (g_app->m_largeMenus)
    y = m_y + fontSize / 2;

  if (g_app->m_langTable)
  {
    g_gameFont.DrawText2DCenter(m_x + m_w / 2, y, fontSize, LANGUAGEPHRASE("multiwinia_mainmenu_title"));
    g_gameFont.DrawText2DCenter(m_x + m_w / 2, y, fontSize, LANGUAGEPHRASE("multiwinia_mainmenu_title"));
    //g_gameFont.DrawText2DCenter( m_x + m_w/2, y, fontSize, m_title );
    //g_gameFont.DrawText2DCenter( m_x + m_w/2, y, fontSize, m_title );
  }
  else
  {
    g_gameFont.DrawText2DCenter(m_x + m_w / 2, y, fontSize, m_title);
    g_gameFont.DrawText2DCenter(m_x + m_w / 2, y, fontSize, m_title);
  }
  g_gameFont.SetRenderShadow(false);

  EclWindow::Render(hasFocus);
}

int DarwiniaWindow::GetMenuSize(int _value)
{
  if (g_app->m_largeMenus)
  {
    //int h = m_originalH;
    //float scale = float(m_h)/float(h);
    int screenH = g_app->m_renderer->ScreenH();
    float scale = 0.96 * (static_cast<float>(screenH) / 460.0f);

    return _value * scale;
  }
  return _value;
}

void DarwiniaWindow::SetMenuSize(int _w, int _h)
{
  if (g_app->m_largeMenus)
  {
    int screenH = g_app->m_renderer->ScreenH();

    float ratio = 0.96 * (static_cast<float>(screenH) / 460.0f);

    _h *= ratio;
    _w *= ratio;
  }

  SetSize(_w, _h);
}

void DarwiniaWindow::Update()
{
  if (m_lockMenu)
    return;
  m_buttonChangedThisUpdate = false;
  if (m_skipUpdate)
  {
    m_skipUpdate = false;
    return;
  }

  if (strcmp(EclGetCurrentFocus(), m_name) == 0)
  {
    if (m_buttonOrder.Size() > 0)
    {
      if (g_inputManager->controlEvent(ControlMenuDown))
      {
        auto button = dynamic_cast<DarwiniaButton*>(m_buttons[m_currentButton]);

        if (!button || !button->SpecialScroll(1))
        {
          m_buttonChangedThisUpdate = true;
          int num = 0;
          while (num++ <= m_buttonOrder.Size())
          {
            m_currentButton++;
            //m_currentButton = min( m_currentButton, m_buttonOrder.Size()-1 );
            if (m_currentButton >= m_buttonOrder.Size())
              m_currentButton = 0;
            if (!m_buttonOrder[m_currentButton]->m_inactive)
              break;
          }
        }
      }
      if (g_inputManager->controlEvent(ControlMenuUp))
      {
        auto button = dynamic_cast<DarwiniaButton*>(m_buttons[m_currentButton]);

        if (!button || !button->SpecialScroll(-1))
        {
          m_buttonChangedThisUpdate = true;
          int num = 0;
          while (num <= m_buttonOrder.Size())
          {
            m_currentButton--;
            //m_currentButton = max(0, m_currentButton);
            if (m_currentButton < 0)
              m_currentButton = m_buttonOrder.Size() - 1;
            if (!m_buttonOrder[m_currentButton]->m_inactive)
              break;
          }
        }
      }
    }

    // Reset to default
    m_details = InputDetails();

    if ((g_app->m_atMainMenu && g_inputManager->controlEvent(ControlMainMenuActivate, m_details)) || g_inputManager->
      controlEvent(ControlMenuActivate, m_details))
    {
      EclButton* b = m_buttonOrder.GetData(m_currentButton);
      if (b)
        b->MouseUp();
    }

    if (m_closeable)
    {
      if (g_inputManager->controlEvent(ControlMenuClose))
      {
        if (m_backButton)
          m_backButton->MouseUp();
      }
    }
  }
}

void DarwiniaWindow::SetCurrentButton(EclButton* button)
{
  for (int i = 0; i < m_buttonOrder.Size(); ++i)
  {
    if (m_buttonOrder[i] == button)
    {
      m_currentButton = i;
      return;
    }
  }
}

// ****************************************************************************
// Class GameExitButton
// ****************************************************************************

void GameExitButton::MouseUp()
{
  //g_app->m_requestQuit = true;
  g_app->m_atMainMenu = true;
  g_app->m_renderer->StartFadeOut();
}

// ****************************************************************************
// Class CloseButton
// ****************************************************************************

CloseButton::CloseButton()
  : DarwiniaButton(),
    m_iconised(false) {}

void CloseButton::MouseUp() { EclRemoveWindow(m_parent->m_name); }

void CloseButton::Render(int realX, int realY, bool highlighted, bool clicked)
{
  if (m_iconised)
  {
    if (highlighted || clicked)
      glColor4ub(160, 137, 139, 64);
    else
      glColor4ub(60, 37, 39, 64);

    glBegin(GL_QUADS);
    glVertex2f(realX, realY);
    glVertex2f(realX + m_w, realY);
    glVertex2f(realX + m_w, realY + m_h);
    glVertex2f(realX, realY + m_h);
    glEnd();

    glLineWidth(1.0f);
    glBegin(GL_LINES);
    glColor4ub(0, 0, 150, 100);
    glVertex2f(realX, realY + m_h);
    glVertex2f(realX, realY);

    glVertex2f(realX, realY);
    glVertex2f(realX + m_w, realY);

    glColor4f(0.1, 0.0, 0.0, 1.0f);
    glVertex2f(realX + m_w, realY);
    glVertex2f(realX + m_w, realY + m_h);

    glVertex2f(realX + m_w, realY + m_h);
    glVertex2f(realX, realY + m_h);
    glEnd();
  }
  else
    DarwiniaButton::Render(realX, realY, highlighted, clicked);
}

// ****************************************************************************
// Class InvertexBox
// ****************************************************************************

void InvertedBox::Render(int realX, int realY, bool highlighted, bool clicked)
{
  //DarwiniaButton::Render( realX, realY, highlighted, clicked );

  glColor4f(0.05, 0.0, 0.0, 0.4);
  glBegin(GL_QUADS);
  glVertex2f(realX, realY);
  glVertex2f(realX + m_w, realY);
  glVertex2f(realX + m_w, realY + m_h);
  glVertex2f(realX, realY + m_h);
  glEnd();

  //
  // Border lines

  glColor4f(0.0, 0.0, 0.0, 1.0f);
  glBegin(GL_LINES);                        // top
  glVertex2f(realX, realY);
  glVertex2f(realX + m_w, realY);
  glEnd();

  glBegin(GL_LINES);                        // left
  glVertex2f(realX, realY);
  glVertex2f(realX, realY + m_h);
  glEnd();

  glColor4ub(100, 34, 34, 150);
  glBegin(GL_LINES);
  glVertex2f(realX + m_w, realY);
  glVertex2f(realX + m_w, realY + m_h);
  glEnd();

  glBegin(GL_LINES);                        // bottom
  glVertex2f(realX, realY + m_h);
  glVertex2f(realX + m_w, realY + m_h);
  glEnd();
}

void LabelButton::Render(int realX, int realY, bool highlighted, bool clicked)
{
  if (m_disabled)
    glColor4f(0.5, 0.5, 0.5, 1.0f);
  else
    glColor4f(1.0, 1.0, 1.0, 1.0f);
  g_editorFont.DrawText2D(realX + 5, realY + 10, 11.0, m_caption);
}
