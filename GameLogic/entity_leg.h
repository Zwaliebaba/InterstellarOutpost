#ifndef INCLUDED_ENTITY_LEG_H
#define INCLUDED_ENTITY_LEG_H

#include "shape.h"
#include "vector3.h"

class Entity;

//*****************************************************************************
// Class EntityFoot
//*****************************************************************************

class EntityFoot
{
  public:
    enum FootState
    {
      OnGround,
      Swinging,
      Pouncing
    };

    Vector3 m_pos;
    Vector3 m_targetPos;
    FootState m_state;
    float m_leftGroundTimeStamp;
    Vector3 m_lastGroundPos;
    Vector3 m_bodyToFoot;			// Used whilst pouncing
};

//*****************************************************************************
// Class EntityLeg
//*****************************************************************************

class EntityLeg
{
  public:
    float m_legLift;				// How high to lift the foot (in metres)
    float m_idealLegSlope;		// 0.0 means vertical 1.0 means 45 degrees.
    float m_legSwingDuration;
    float m_lookAheadCoef;		// Amount of velocity to add on to foot home pos to calc foot target pos

    int m_legNum;
    EntityFoot m_foot;
    ShapeMarker* m_rootMarker;
    Shape* m_shapeUpper;
    Shape* m_shapeLower;
    float m_thighLen;
    float m_shinLen;
    Entity* m_parent;

  protected:
    Vector3 GetLegRootPos();
    Vector3 CalcFootHomePos(float _targetHoverHeight);
    Vector3 CalcDesiredFootPos(float _targetHoverHeight);
    Vector3 CalcKneePos(const Vector3& _footPos, const Vector3& _rootPos, const Vector3& _CenterPos);
    Vector3 GetIdealSwingingFootPos(float _fractionComplete);

  public:
    EntityLeg(int _legNum, Entity* _parent, const char* _shapeNameUpper, const char* _shapeNameLower, const char* _rootMarkerName);

    float CalcFootsDesireToMove(float _targetHoverHeight);
    void LiftFoot(float _targetHoverHeight);
    void PlantFoot();

    bool Advance(); // Returns true if the foot was planted this frame
    void AdvanceSpiderPounce(float _fractionComplete);
    void Render(float _predictionTime, const Vector3& _predictedMovement);
    bool RenderPixelEffect(float _predictionTime, const Vector3& _predictedMovement);
};

#endif
