#ifndef _included_feedingtube_h
#define _included_feedingtube_h

#include "building.h"

class FeedingTube : public Building
{
  protected:
    ShapeMarker* m_focusMarker;

    int m_receiverId;
    float m_range;
    float m_signal;

    Vector3 GetDishPos(float _predictionTime);      // Returns the position of the transmission point
    Vector3 GetDishFront(float _predictionTime);      // Returns the front vector of the dish
    Vector3 GetForwardsClippingDir(float _predictionTime, FeedingTube* _sender);// Returns a good clipping direction for signal

    void RenderSignal(float _predictionTime, float _radius, float _alpha);

  public:
    FeedingTube();

    void Initialise(Building* _template) override;
    void Read(TextReader* _in, bool _dynamic) override;
    void Write(TextWriter* _out) override;

    bool Advance() override;
    void Render(float _predictionTime) override;
    void RenderAlphas(float _predictionTime) override;

    Vector3 GetStartPoint();
    Vector3 GetEndPoint();

    int GetBuildingLink() override;
    void SetBuildingLink(int _buildingId) override;

    bool DoesSphereHit(const Vector3& _pos, float _radius) override;

    bool IsInView() override;
};

#endif
