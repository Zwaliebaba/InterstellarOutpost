#include "pch.h"
#include "user_input.h"
#include "Canvas.h"
#include "app.h"
#include "camera.h"
#include "debug_utils.h"
#include "debugmenu.h"
#include "global_world.h"
#include "input.h"
#include "keydefs.h"
#include "location.h"
#include "math_utils.h"
#include "preferences.h"
#include "profiler.h"
#include "renderer.h"
#include "resource.h"
#include "targetcursor.h"
#include "text_renderer.h"

UserInput::UserInput()
  : m_removeTopLevelMenu(false)
{
  EclInitialise(g_app->m_renderer->ScreenW(), g_app->m_renderer->ScreenH());
}

extern signed char g_keyDeltas[KEY_MAX];

// *** AdvanceMenus
void UserInput::AdvanceMenus()
{
  	if ( g_keyDeltas[KEY_F1] )
  		DebugKeyBindings::DebugMenu();

  InputManager* im = g_inputManager;
  int mouseX = g_target->X();
  int mouseY = g_target->Y();
  bool lmb = im->controlEvent(ControlEclipseLMousePressed);
  bool rmb = im->controlEvent(ControlEclipseRMousePressed);

  EclUpdateMouse(mouseX, mouseY, lmb, rmb);
  EclUpdate();

  if (im->controlEvent(ControlEclipseLMouseDown))
  {
    EclWindow* winUnderMouse = EclGetWindow(mouseX, mouseY);
    if (winUnderMouse)
      im->suppressEvent(ControlEclipseLMouseDown);
  }
}

// *** Advance
void UserInput::Advance()
{
  START_PROFILE("Advance UserInput");

  g_inputManager->Advance();

  if (m_removeTopLevelMenu)
  {
    EclWindow* win = EclGetWindow("dialog_toolsmenu");
    if (win)
      EclRemoveWindow(win->m_name);
    m_removeTopLevelMenu = false;
  }

  AdvanceMenus();

  if (g_inputManager->controlEvent(ControlGamePause))
    g_app->ToggleGamePaused();

#ifdef CHEATMENU_ENABLED
  if (EclGetWindows()->Size() == 0)
    if (g_inputManager->controlEvent(ControlToggleCheatMenu))
      DebugKeyBindings::CheatButton();
#endif

#ifdef NETWORK_STATS_ENABLED
  if (g_inputManager->controlEvent(ControlToggleNetworkStats))
    DebugKeyBindings::NetworkButton();
#endif

  END_PROFILE("Advance UserInput");
}

// *** Render
void UserInput::Render()
{
  START_PROFILE("Render UserInput");

  //
  // Render 2D overlays

  g_editorFont.BeginText2D();

  //
  // Eclipse

  glEnable(GL_BLEND);
  glDisable(GL_CULL_FACE);
  glDisable(GL_DEPTH_TEST);
  glDepthMask(false);

  EclRender();

  glDepthMask(true);
  glEnable(GL_DEPTH_TEST);
  glEnable(GL_CULL_FACE);
  glDisable(GL_BLEND);

  g_editorFont.EndText2D();

  //
  // Render 3d mouse history

  //    glEnable    ( GL_BLEND );
  //    glEnable    ( GL_LINE_SMOOTH );
  //    glDisable   ( GL_DEPTH_TEST );
  //    glLineWidth ( 5.0 );
  //    glBegin     ( GL_LINE_STRIP );   

  //    for( int i = 0; i < m_mousePosHistory.Size(); ++i )
  //    {
  //        float alpha = 1.0 - ((float) i / (float) m_mousePosHistory.Size());
  //        alpha *= 0.5;
  //        glColor4f( 1.0, 1.0, 0.0, alpha );
  //        Vector3 *thisPos = m_mousePosHistory[i];
  //        glVertex3dv( thisPos->GetData() );
  //    }

  //    glEnd       ();
  //    glEnable    ( GL_DEPTH_TEST );
  //    glDisable   ( GL_LINE_SMOOTH );
  //    glDisable   ( GL_BLEND );

  END_PROFILE("Render UserInput");
}

// *** GetMousePos3d
Vector3 UserInput::GetMousePos3d() { return m_mousePos3d; }

// *** RecalcMousePos3d
void UserInput::RecalcMousePos3d()
{
  //if(g_app->m_spectator)
  //{
  //	return;
  //}

  // Get click ray
  Vector3 rayStart;
  Vector3 rayDir;
  g_app->m_camera->GetClickRay(g_target->X(), g_target->Y(), &rayStart, &rayDir);

  ASSERT_VECTOR3_IS_SANE(rayStart);
  ASSERT_VECTOR3_IS_SANE(rayDir);
  rayStart += rayDir * 0.0;

  bool landscapeHit = false;
  if (g_app->m_location)
    landscapeHit = g_app->m_location->m_landscape.RayHit(rayStart, rayDir, &m_mousePos3d);
  else
  {
    // We are in the global world
    // So hit against the outer sphere

    Vector3 sphereCenter(0, 0, 0);
    float sphereRadius = 36000.0;

    rayStart += rayDir * (sphereRadius * 4.0f);
    rayDir = -rayDir;
    landscapeHit = RaySphereIntersection(rayStart, rayDir, sphereCenter, sphereRadius, 1e10, &m_mousePos3d);
    return;
  }

  if (!landscapeHit)
  {
    // OK, we didn't hit against the landscape mesh, so hit against a sphere that 
    // encloses the whole world
    Vector3 sphereCenter;
    sphereCenter.x = g_app->m_globalWorld->GetSize() * 0.5;
    sphereCenter.y = 0.0;
    sphereCenter.z = g_app->m_globalWorld->GetSize() * 0.5;

    float sphereRadius = g_app->m_globalWorld->GetSize() * 40.0;

    rayStart += rayDir * (sphereRadius * 4.0f);
    rayDir = -rayDir;
    landscapeHit = RaySphereIntersection(rayStart, rayDir, sphereCenter, sphereRadius, 1e10, &m_mousePos3d);
  }
}
