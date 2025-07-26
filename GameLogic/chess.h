#ifndef _included_chess_h
#define _included_chess_h

#include "building.h"
#include "carryablebuilding.h"

class ChessBase : public Building
{
  public:
    float m_width;
    float m_depth;
    float m_sparePoints;
    float m_timer;

    ChessBase();

    void Initialise(Building* _template) override;

    void SpawnPiece(float _scale);

    bool Advance() override;
    void Render(float _precictionTime) override;

    void Read(TextReader* _in, bool _dynamic) override;
    void Write(TextWriter* _out) override;
};

class ChessPiece : public CarryableBuilding
{
  public:
    int m_chessBaseId;
    float m_damage;

    ChessPiece();

    void Initialise(Building* _template) override;

    bool Advance() override;

    void ExplodeShape(float _fraction);

    void SetWaypoint(const Vector3& _waypoint);
    void HandleCollision(float _force) override;
    void HandleSuccess();                                       // we arrived at an enemy's chess base
};

#endif
