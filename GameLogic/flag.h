#ifndef _included_flag_h
#define _included_flag_h

#include "vector3.h"

#define FLAG_RESOLUTION 6

class Flag
{
  protected:
    Vector3 m_flag[FLAG_RESOLUTION][FLAG_RESOLUTION];

    int m_texId;
    Vector3 m_pos;
    Vector3 m_target;
    Vector3 m_front;
    Vector3 m_up;
    bool m_viewFlipped;
    double m_size;

    Vector3 m_centre;
    float m_radius;

  public:
    bool m_isSelected;
    bool m_isHighlighted;

    Flag();

    void Initialise();

    void SetTexture(int _textureId);
    void SetPosition(const Vector3& _pos);
    void SetTarget(const Vector3& _pos);
    void SetOrientation(const Vector3& _front, const Vector3& _up);
    void SetSize(double _size);
    void SetViewFlipped(bool _flipped);

    void Render(int _teamId = -1, const char* _fileName = nullptr);
    void RenderText(int _posX, int _posY, char* _caption);

    bool RayHit(const Vector3& rayStart, const Vector3& rayDir);
};

#endif
