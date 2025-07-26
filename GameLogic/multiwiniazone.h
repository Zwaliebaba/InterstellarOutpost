#ifndef _included_multiwiniazone_h
#define _included_multiwiniazone_h

#include "building.h"
#include "rgb_colour.h"

class AITarget;
class Flag;

#define BLITZKRIEG_FLAGCAPTURE_RANGE 20.0f

class MultiwiniaZone : public Building
{
  public:
    float m_size;
    float m_life;                         // -1 = live forever.  > 0 = life remaining until delete

    float m_recountTimer;

    int m_totalCount;
    int m_teamCount[NUM_TEAMS];

    Flag* m_blitzkriegFlag;
    AITarget* m_aiTarget;

    LList<int> m_blitzkriegLinks;
    int m_numStandardLinks;

    float m_blitzkriegOwnership;
    int m_blitzkriegCaptureTeam;
    int m_blitzkriegUpOrDown;
    bool m_blitzkriegLocked;

    float m_blitzkriegUnderAttackMessageTimer;

    static int s_blitzkriegBaseZone[NUM_TEAMS];

  protected:
    void Advance_KingOfTheHill();
    void Advance_CaptureTheStatue();
    void Advance_Blitzkrieg();

    void RenderBlitzkrieg();

    static float GetBlitzkriegPriority(int _zoneId, int _teamId);

  public:
    MultiwiniaZone();
    ~MultiwiniaZone() override;

    void Initialize(Building* _template) override;
    void SetDetail(int _detail) override;

    bool Advance() override;
    void Render(float predictionTime) override;
    void RenderAlphas(float predictionTime) override;
    void RenderZoneEdge(float startAngle, float totalAngle, RGBAColour colour, bool animated);

    bool DoesSphereHit(const Vector3& _pos, float _radius) override;
    bool DoesShapeHit(Shape* _shape, Matrix34 _transform) override;
    bool DoesRayHit(const Vector3& _rayStart, const Vector3& _rayDir, float _rayLen = 1e10, Vector3* _pos = nullptr,
                    Vector3* _norm = nullptr) override;

    int GetBuildingLink() override;                             // Allows a building to link to another
    void SetBuildingLink(int _buildingId) override;            // eg control towers

    bool IsBlitzkriegBaseZone();
    bool IsBlitzkriegZoneLocked();
    int GetBaseTeamId();

    void Read(TextReader* _in, bool _dynamic) override;
    void Write(TextWriter* _out) override;

    static int GetNumZones(int _teamId);
};

#endif
