#ifndef _included_debug_render_h
#define _included_debug_render_h

#ifdef DEBUG_RENDER_ENABLED

#include "rgb_colour.h"

void RenderSquare2d(float x, float y, float size, const RGBAColour& _col = RGBAColour(255, 255, 255));

void RenderCube(const Vector3& _centre, float _sizeX, float _sizeY, float _sizeZ,
                const RGBAColour& _col = RGBAColour(255, 255, 255));
void RenderSphereRings(const Vector3& _centre, float _radius, const RGBAColour& _col = RGBAColour(255, 255, 255));
void RenderSphere(const Vector3& _centre, float _radius, const RGBAColour& _col = RGBAColour(255, 255, 255));
void RenderSphereFilled(const Vector3& _centre, float _radius, const RGBAColour& _col = RGBAColour(255, 255, 255));

void RenderVerticalCylinder(const Vector3& _centreBase, const Vector3& _verticalAxis, float _height, float _radius,
                            const RGBAColour& _col = RGBAColour(255, 255, 255));

void RenderArrow(const Vector3& start, const Vector3& end, float width, const RGBAColour& _col = RGBAColour(255, 255, 255));
void RenderPointMarker(const Vector3& point, const char* text, ...);

void PrintMatrix(const char* _name, GLenum _whichMatrix);
void PrintMatrices(const char* _title);

#endif // DEBUG_RENDER_ENABLED

#endif
