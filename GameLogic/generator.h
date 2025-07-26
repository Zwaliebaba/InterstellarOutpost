#ifndef _included_generator_h
#define _included_generator_h

#include "building.h"

class TextWriter;

struct PowerSurge
{
  int m_teamId;
  float m_percent;
};

class PowerBuilding : public Building
{
  protected:
    int m_powerLink;
    ShapeMarker* m_powerLocation;

    LList<PowerSurge*> m_surges;

  public:
    PowerBuilding();
    ~PowerBuilding() override;

    void Initialize(Building* _template) override;
    bool Advance() override;
    void Render(float _predictionTime) override;
    void RenderAlphas(float _predictionTime) override;

    bool IsInView() override;
    Vector3 GetPowerLocation();

    virtual void TriggerSurge(float _initValue, int teamId = 255);

    void Read(TextReader* _in, bool _dynamic) override;
    void Write(TextWriter* _out) override;

    int GetBuildingLink() override;
    void SetBuildingLink(int _buildingId) override;
};

class Generator : public PowerBuilding
{
  protected:
    ShapeMarker* m_counter;

    float m_timerSync;
    int m_numThisSecond;
    bool m_enabled;

  public:
    float m_throughput;

    Generator();

    void TriggerSurge(float _initValue, int teamId = 255) override;

    void ReprogramComplete() override;

    void GetObjectiveCounter(UnicodeString& _dest) override;

    bool Advance() override;
    void Render(float _predictionTime) override;
};

class Pylon : public PowerBuilding
{
  public:
    Pylon();
    bool Advance() override;
};

class PylonStart : public PowerBuilding
{
  public:
    int m_reqBuildingId;

    PylonStart();

    void Initialize(Building* _template) override;
    bool Advance() override;
    void RenderAlphas(float _predictionTime) override;

    void Read(TextReader* _in, bool _dynamic) override;
    void Write(TextWriter* _out) override;
};

class PylonEnd : public PowerBuilding
{
  public:
    PylonEnd();

    void TriggerSurge(float _initValue, int teamId = 255) override;
    void RenderAlphas(float _predictionTime) override;
};

// ****************************************************************************
// Class SolarPanel
// ****************************************************************************

#define SOLARPANEL_NUMGLOWS 4
#define SOLARPANEL_NUMSTATUSMARKERS 5

class SolarPanel : public PowerBuilding
{
  protected:
    ShapeMarker* m_glowMarker[SOLARPANEL_NUMGLOWS];
    ShapeMarker* m_statusMarkers[SOLARPANEL_NUMSTATUSMARKERS];

    bool m_operating;
    int m_startingTeam;

  public:
    SolarPanel();

    void Initialize(Building* _template) override;
    bool Advance() override;

    void RecalculateOwnership();

    void Render(float _predictionTime) override;
    void RenderPorts() override;
    void RenderAlphas(float _predictionTime) override;

    bool IsOperating();
};

// ****************************************************************************
// Class 
// ****************************************************************************

class PowerSplitter : public PowerBuilding
{
  public:
    LList<int> m_links;

    PowerSplitter();

    void Initialize(Building* _template) override;

    void TriggerSurge(float _initValue, int teamId = 255) override;

    void Render(float _predictionTime) override;
    void RenderAlphas(float _predictionTime) override;

    void SetBuildingLink(int _buildingId) override;

    void Read(TextReader* _in, bool _dynamic) override;
    void Write(TextWriter* _out) override;
};

#endif
