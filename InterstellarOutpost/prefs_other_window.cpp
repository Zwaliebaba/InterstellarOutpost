#include "pch.h"
#include "prefs_other_window.h"
#include "app.h"
#include "clienttoserver.h"
#include "drop_down_menu.h"
#include "language_table.h"
#include "level_file.h"
#include "location.h"
#include "main.h"
#include "network_defines.h"
#include "preferences.h"
#include "renderer.h"
#include "resource.h"
#include "water.h"

class ApplyOtherButton : public GameMenuButton
{
  public:
    ApplyOtherButton()
      : GameMenuButton("dialog_apply") {}

    void MouseUp() override
    {
      if (m_inactive)
        return;

      auto parent = static_cast<PrefsOtherWindow*>(m_parent);

      if (g_app->m_location)
      {
        LandscapeDef* def = &g_app->m_location->m_levelFile->m_landscape;
        g_app->m_location->m_landscape.Init(def);

        delete g_app->m_location->m_water;
        g_app->m_location->m_water = new Water();
      }

      // Network settings

      if (g_prefsManager->GetInt(OTHER_USEPORTFORWARDING) != parent->m_usePortForwarding || g_prefsManager->GetInt(OTHER_SERVERPORT)
        != parent->m_serverPort || g_prefsManager->GetInt(OTHER_CLIENTPORT) != parent->m_clientPort)
      {
        g_prefsManager->SetInt(OTHER_USEPORTFORWARDING, parent->m_usePortForwarding);
        g_prefsManager->SetInt(OTHER_SERVERPORT, parent->m_serverPort);
        g_prefsManager->SetInt(OTHER_CLIENTPORT, parent->m_clientPort);

        if (g_app->m_clientToServer)
          g_app->m_clientToServer->OpenConnections();
      }

      bool removeWindows = false;
      char* desiredLanguage = parent->m_languages[parent->m_language];
      if (stricmp(desiredLanguage, g_prefsManager->GetString(OTHER_LANGUAGE)) != 0)
      {
        g_prefsManager->SetString(OTHER_LANGUAGE, desiredLanguage);
        g_app->SetLanguage(desiredLanguage, false);

        removeWindows = true;
      }

      g_prefsManager->SetInt(OTHER_AUTOMATICCAM, parent->m_automaticCamera);

      bool oldMode = g_app->m_largeMenus;
      g_prefsManager->SetInt(OTHER_LARGEMENUS, parent->m_largeMenus);
      if (parent->m_largeMenus == 2) // (todo) or is running in media center and tenFootMode == -1
        g_app->m_largeMenus = true;
#ifdef TARGET_OS_VISTA
        else if( parent->m_largeMenus == 0 &&
            g_mediaCenter == true )
        {
            g_app->m_largeMenus = true;
        }
#endif
      else
        g_app->m_largeMenus = false;

      if (oldMode != g_app->m_largeMenus) // tenFootMode option has changed, close all windows
        removeWindows = true;

      if (removeWindows)
      {
        RemoveAllWindows();
        if (g_app->m_atMainMenu)
          g_app->m_gameMenu->CreateMenu();
        else
          EclRegisterWindow(new LocationWindow());
      }

      g_prefsManager->Save();
    }

    void Render(int realX, int realY, bool highlighted, bool clicked) override
    {
      auto parent = static_cast<PrefsOtherWindow*>(m_parent);

      bool langMatch = false;
      for (int i = 0; i < parent->m_languages.Size(); ++i)
      {
        if (stricmp(parent->m_languages[i], g_prefsManager->GetString(OTHER_LANGUAGE)) == 0)
        {
          if (parent->m_language == i)
            langMatch = true;
        }
      }

      if (langMatch && g_prefsManager->GetInt(OTHER_USEPORTFORWARDING) == parent->m_usePortForwarding && 
        g_prefsManager->GetInt(OTHER_SERVERPORT) == parent->m_serverPort && 
        g_prefsManager->GetInt(OTHER_CLIENTPORT) == parent->m_clientPort)
        m_inactive = true;
      else
        m_inactive = false;

      GameMenuButton::Render(realX, realY, highlighted, clicked);
    }
};

PrefsOtherWindow::PrefsOtherWindow()
  : GameOptionsWindow("dialog_otheroptions")
{
  int w = g_app->m_renderer->ScreenW();
  int h = g_app->m_renderer->ScreenH();
  SetMenuSize(w, h);
  SetPosition(0, 0);
  SetMovable(false);
  m_resizable = false;

  m_usePortForwarding = g_prefsManager->GetInt(OTHER_USEPORTFORWARDING, 0);
  m_serverPort = g_prefsManager->GetInt(OTHER_SERVERPORT, 4000);
  m_clientPort = g_prefsManager->GetInt(OTHER_CLIENTPORT, 4001);

  m_christmas = g_prefsManager->GetInt(OTHER_CHRISTMASENABLED, 1);

  m_largeMenus = g_prefsManager->GetInt(OTHER_LARGEMENUS, 0);
  m_automaticCamera = g_prefsManager->GetInt(OTHER_AUTOMATICCAM, 0);

  ListAvailableLanguages();
  m_language = -1;
  for (int i = 0; i < m_languages.Size(); ++i)
  {
    if (stricmp(m_languages[i], g_prefsManager->GetString(OTHER_LANGUAGE)) == 0)
      m_language = i;
  }
}

void PrefsOtherWindow::ListAvailableLanguages()
{
  m_languages.EmptyAndDelete();

  auto fileList = g_app->m_resource->ListResources("language\\", "*.*", false);
  for (auto lang : fileList)
  {
    auto dot = (char*)strrchr(lang.c_str(), '.');
    if (dot)
      *dot = '\x0';
    m_languages.PutData(_strdup(lang.c_str()));
  }
}

void PrefsOtherWindow::Create()
{
  SetTitle(LANGUAGEPHRASE("multiwinia_mainmenu_title"));

  int w = g_app->m_renderer->ScreenW();
  int h = g_app->m_renderer->ScreenH();

  float leftX, leftY, leftW, leftH;
  float fontLarge, fontMed, fontSmall;
  float buttonW, buttonH, gap;
  GetPosition_LeftBox(leftX, leftY, leftW, leftH);
  GetFontSizes(fontLarge, fontMed, fontSmall);
  GetButtonSizes(buttonW, buttonH, gap);

  float x = leftX + (leftW - buttonW) / 2.0;
  float y = leftY;
  float fontSize = fontSmall;

  y += buttonH * 0.5f;
  auto title = new GameMenuTitleButton();
  title->SetShortProperties("title", leftX + 10, leftY + 10, leftW - 20, buttonH * 1.5f, LANGUAGEPHRASE(m_name));
  title->m_fontSize = fontMed;
  RegisterButton(title);
  y += buttonH * 1.3f;

  buttonH *= 0.65f;
  float border = gap + buttonH;

  // Keep all the coordinates on integer offsets so that we don't get
  // rounding error creeping in

  y = static_cast<int>(y);
  border = static_cast<int>(border);
  buttonH = static_cast<int>(buttonH);

  bool networkingOptionDisabled = g_app->m_server != nullptr;

  auto usePortforwarding = new GameMenuCheckBox();
  usePortforwarding->SetShortProperties("dialog_useportforwarding", x, y += border, buttonW, buttonH,
                                        LANGUAGEPHRASE("dialog_useportforwarding"));
  usePortforwarding->RegisterInt(&m_usePortForwarding);
  usePortforwarding->m_fontSize = fontSize;
  usePortforwarding->m_disabled = networkingOptionDisabled;
  RegisterButton(usePortforwarding);
  m_buttonOrder.PutData(usePortforwarding);

  auto serverPort = new GameMenuInputField();
  serverPort->SetShortProperties("dialog_serverport", x, y += border, buttonW, buttonH, LANGUAGEPHRASE("dialog_serverport"));
  NetworkInt* serverPortNI = new LocalInt(m_serverPort);
  serverPortNI->SetBounds(0.0, 65535.1);
  serverPort->RegisterNetworkValue(InputField::TypeString, new NetworkIntAsString(serverPortNI));
  serverPort->m_fontSize = fontSize;
  serverPort->m_disabled = networkingOptionDisabled;
  RegisterButton(serverPort);
  m_buttonOrder.PutData(serverPort);

  auto clientPort = new GameMenuInputField();
  clientPort->SetShortProperties("dialog_clientport", x, y += border, buttonW, buttonH, LANGUAGEPHRASE("dialog_clientport"));
  NetworkInt* clientPortNI = new LocalInt(m_clientPort);
  clientPortNI->SetBounds(0.0, 65535.1);
  clientPort->RegisterNetworkValue(InputField::TypeString, new NetworkIntAsString(clientPortNI));
  clientPort->m_fontSize = fontSize;
  clientPort->m_disabled = networkingOptionDisabled;
  RegisterButton(clientPort);
  m_buttonOrder.PutData(clientPort);

  auto language = new GameMenuDropDown();
  language->SetShortProperties("dialog_language", x, y += border, buttonW, buttonH, LANGUAGEPHRASE("dialog_language"));
  for (int i = 0; i < m_languages.Size(); ++i)
  {
    char languageString[256];
    sprintf(languageString, "language_%s", m_languages[i]);

    if (ISLANGUAGEPHRASE(languageString))
      language->AddOption(languageString);
    else
      language->AddOption(m_languages[i]);
  }
  language->RegisterInt(&m_language);
  language->m_fontSize = fontSize;
  RegisterButton(language);
  m_buttonOrder.PutData(language);

  buttonH /= 0.65f;
  int buttonY = leftY + leftH - buttonH * 3;

  auto apply = new ApplyOtherButton();
  apply->SetShortProperties("dialog_apply", x, buttonY, buttonW, buttonH, LANGUAGEPHRASE("dialog_apply"));
  apply->m_fontSize = fontMed;
  //apply->m_centered = true;
  RegisterButton(apply);
  m_buttonOrder.PutData(apply);

  auto cancel = new MenuCloseButton("dialog_close");
  cancel->SetShortProperties("dialog_close", x, buttonY + buttonH + 5, buttonW, buttonH, LANGUAGEPHRASE("multiwinia_menu_back"));
  cancel->m_fontSize = fontMed;
  //cancel->m_centered = true;    
  RegisterButton(cancel);
  m_buttonOrder.PutData(cancel);
  m_backButton = cancel;
}

void PrefsOtherWindow::Render(bool _hasFocus) { GameOptionsWindow::Render(_hasFocus); }
