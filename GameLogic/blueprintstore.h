#ifndef _included_blueprintstore_h
#define _included_blueprintstore_h

#include "building.h"

class BlueprintBuilding : public Building
{
  public:
    int m_buildingLink;
    float m_infected;
    int m_segment;

  protected:
    ShapeMarker* m_marker;
    Vector3 m_vel;

  public:
    BlueprintBuilding();

    void Initialise(Building* _template) override;
    bool Advance() override;
    bool IsInView() override;
    void Render(float _predictionTime) override;
    void RenderAlphas(float _predictionTime) override;

    virtual void SendBlueprint(int _segment, bool _infected);

    Matrix34 GetMarker(float _predictionTime);

    void Read(TextReader* _in, bool _dynamic) override;
    void Write(TextWriter* _out) override;

    int GetBuildingLink() override;
    void SetBuildingLink(int _buildingId) override;
};

// ============================================================================

#define BLUEPRINTSTORE_NUMSEGMENTS  4

class BlueprintStore : public BlueprintBuilding
{
  public:
    float m_segments[BLUEPRINTSTORE_NUMSEGMENTS];

    BlueprintStore();

    void GetDisplay(Vector3& _pos, Vector3& _right, Vector3& _up, float& _size);

    void Initialise(Building* _template) override;
    bool Advance() override;
    void Render(float _predictionTime) override;
    void RenderAlphas(float _predictionTime) override;
    void SendBlueprint(int _segment, bool _infected) override;

    void GetObjectiveCounter(UnicodeString& _dest) override;

    int GetNumInfected();                           // Returns number of segments totally infected ie == 100.0
    int GetNumClean();                              // Returns number of segments totally clean ie == 0.0
};

// ============================================================================

class BlueprintConsole : public BlueprintBuilding
{
  public:
    BlueprintConsole();

    void Initialise(Building* _template) override;

    void RecalculateOwnership();
    bool Advance() override;
    void Render(float _predictionTime) override;
    void RenderPorts() override;

    void Read(TextReader* _in, bool _dynamic) override;
    void Write(TextWriter* _out) override;
};

// ============================================================================

class BlueprintRelay : public BlueprintBuilding
{
  public:
    float m_altitude;

    BlueprintRelay();

    void Initialise(Building* _template) override;
    void SetDetail(int _detail) override;

    bool Advance() override;

    void Render(float _predictionTime) override;

    void Read(TextReader* _in, bool _dynamic) override;
    void Write(TextWriter* _out) override;
};

#endif
