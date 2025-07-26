#ifndef INCLUDED_VECTOR2_H
#define INCLUDED_VECTOR2_H

class Vector3;

class Vector2
{
  bool Compare(const Vector2& b) const;

  public:
    float x, y;

    Vector2();
    Vector2(const Vector3&);
    Vector2(float _x, float _y);

    void Zero();
    void Set(float _x, float _y);

    float operator ^(const Vector2& b) const;	// Cross product
    float operator *(const Vector2& b) const;	// Dot product

    Vector2 operator -() const;					// Negate
    Vector2 operator +(const Vector2& b) const;
    Vector2 operator -(const Vector2& b) const;
    Vector2 operator *(float b) const;		// Scale
    Vector2 operator /(float b) const;

    void operator =(const Vector2& b);
    void operator =(const Vector3& b);
    void operator *=(float b);
    void operator /=(float b);
    void operator +=(const Vector2& b);
    void operator -=(const Vector2& b);

    bool operator ==(const Vector2& b) const;		// Uses FLT_EPSILON
    bool operator !=(const Vector2& b) const;		// Uses FLT_EPSILON

    const Vector2& Normalise();
    void SetLength(float _len);

    float Mag() const;
    float MagSquared() const;

    float* GetData();
};

// Operator * between float and Vector2
inline Vector2 operator *(float _scale, const Vector2& _v) { return _v * _scale; }

#endif
