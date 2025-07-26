#ifndef _included_researchitem_h
#define _included_researchitem_h

#include "building.h"

class ResearchItem : public Building
{
  protected:
    float m_reprogrammed;
    ShapeMarker* m_end1;
    ShapeMarker* m_end2;

  public:
    int m_researchType;                             // indexes into GlobalResearch::m_type
    int m_level;
    bool m_inLibrary;
    float m_perCentersearchedSmooth;

    ResearchItem();

    void Initialize(Building* _template) override;
    void SetDetail(int _detail) override;

    bool Advance() override;
    void Render(float _predictionTime) override;
    void RenderAlphas(float _predictionTime) override;
    bool RenderPixelEffect(float _predictionTime) override;

    bool NeedsReprogram();
    float GetReprogrammed();
    bool Reprogram();

    void Read(TextReader* _in, bool _dynamic) override;
    void Write(TextWriter* _out) override;

    void GetEndPositions(Vector3& _end1, Vector3& _end2);

    bool DoesSphereHit(const Vector3& _pos, float _radius) override;
    bool DoesShapeHit(Shape* _shape, Matrix34 _transform) override;
    bool DoesRayHit(const Vector3& _rayStart, const Vector3& _rayDir, float _rayLen, Vector3* _pos, Vector3* norm) override;

    bool IsInView() override;
};

#endif
