#include "pch.h"
#include "debug_render.h"
#include "app.h"
#include "camera.h"
#include "math_utils.h"
#include "sphere_renderer.h"
#include "text_renderer.h"

#ifdef DEBUG_RENDER_ENABLED

static Sphere aSphere;

void RenderSphereFilled(const Vector3& _Center, float _radius, const RGBAColour& _col)
{
  if (Sphere::s_regenerateDisplayList)
    aSphere.GenerateDisplayList();

  glColor4ubv(_col.GetData());
  aSphere.RenderFilled(_Center, _radius);
}

void RenderVerticalCylinder(const Vector3& _CenterBase, const Vector3& _verticalAxis, float _height, float _radius,
                            const RGBAColour& _col)
{
  Vector3 axis1 = _verticalAxis;
  axis1.Normalise();
  Vector3 axis2;
  Vector3 axis3;

  if (axis1.x > 0.5)
    axis2.Set(0, 1, 0);
  else
    axis2.Set(1, 0, 0);

  axis3 = axis1 ^ axis2;
  axis2 = axis1 ^ axis3;

  glDisable(GL_LIGHTING);
  glDisable(GL_COLOR_MATERIAL);
  glDisable(GL_TEXTURE_2D);
  glLineWidth(1.0f);
  glColor3ubv(_col.GetData());

  constexpr int numEdges = 16;

  // Base
  glBegin(GL_LINE_LOOP);
  for (int i = 0; i < numEdges; ++i)
  {
    Vector3 pos = _CenterBase;
    float theta = M_PI * 2.0 * static_cast<float>(i) / static_cast<float>(numEdges);
    pos += axis2 * sin(theta) * _radius;
    pos += axis3 * cos(theta) * _radius;
    glVertex3dv(pos.GetData());
  }
  glEnd();

  // Top
  glBegin(GL_LINE_LOOP);
  for (int i = 0; i < numEdges; ++i)
  {
    Vector3 pos = _CenterBase + axis1 * _height;
    float theta = M_PI * 2.0 * static_cast<float>(i) / static_cast<float>(numEdges);
    pos += axis2 * sin(theta) * _radius;
    pos += axis3 * cos(theta) * _radius;
    glVertex3dv(pos.GetData());
  }
  glEnd();

  // Middle
  glBegin(GL_LINE_LOOP);
  for (int i = 0; i < numEdges; ++i)
  {
    Vector3 pos = _CenterBase;
    float theta = M_PI * 2.0 * static_cast<float>(i) / static_cast<float>(numEdges);
    pos += axis2 * sin(theta) * _radius;
    pos += axis3 * cos(theta) * _radius;
    glVertex3dv(pos.GetData());
    pos += axis1 * _height;
    glVertex3dv(pos.GetData());
  }
  glEnd();

  glEnable(GL_LIGHTING);
}

void RenderArrow(const Vector3& start, const Vector3& end, float width, const RGBAColour& _col/* =RGBAColour */)
{
  Camera* cam = g_app->m_camera;
  Vector3 midPoint = (start + end) * 0.5;
  Vector3 midPointToCamera = cam->GetPos() - midPoint;
  float midPointToCameraDist = midPointToCamera.Mag();
  Vector3 invDir = start - end;
  Vector3 sidewaysDir = ((cam->GetPos() - end) ^ invDir).Normalise();
  float arrowLen = invDir.Mag();
  invDir.SetLength(arrowLen * 0.2);

  if (_col.a != 255)
    glEnable(GL_BLEND);

  glLineWidth(width / midPointToCameraDist * arrowLen);
  glColor3ubv(_col.GetData());

  glBegin(GL_LINES);
  glVertex3dv(start.GetDataConst());
  glVertex3dv(end.GetDataConst());

  Vector3 p1 = end + invDir + sidewaysDir * arrowLen * 0.1;
  Vector3 p2 = end + invDir - sidewaysDir * arrowLen * 0.1;
  glVertex3dv(p1.GetDataConst());
  glVertex3dv(end.GetDataConst());
  glVertex3dv(p2.GetDataConst());
  glVertex3dv(end.GetDataConst());
  glEnd();

  glDisable(GL_LINE_SMOOTH);
  glDisable(GL_BLEND);
}

void RenderPointMarker(const Vector3& point, const char* _fmt, ...)
{
  char buf[512];
  va_list ap;
  va_start(ap, _fmt);
  vsprintf(buf, _fmt, ap);

  Vector3 end(point + Vector3(20, 20, 20));
  RenderArrow(end, point, 2.0f);
  g_editorFont.DrawText3DCenter(end, 3.0, buf);
}

void PrintMatrix(const char* _name, GLenum _whichMatrix)
{
  GLdouble matrix[16];

  glGetDoublev(_whichMatrix, matrix);

  DebugTrace("\tMatrix: %s\n", _name);
  for (int row = 0; row < 4; row++)
  {
    DebugTrace("\t\t");
    for (int col = 0; col < 4; col++)
      DebugTrace("% 13.1 ", matrix[col * 4 + row]);
    DebugTrace("\n");
  }
  DebugTrace("\n");
}

void PrintMatrices(const char* _title)
{
  static int numTimes = 0;
  numTimes++;
  if (numTimes > 10)
    return;

  DebugTrace(
#ifdef USE_DIRECT3D
    "Direct3D: "
#else
		"OpenGL:   "
#endif
    "%s\n", _title);
  PrintMatrix("Model View", GL_MODELVIEW_MATRIX);
  PrintMatrix("Projection", GL_PROJECTION_MATRIX);
}

#endif // ifdef DEBUG_RENDER_ENABLED
