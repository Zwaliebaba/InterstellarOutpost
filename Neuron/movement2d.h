#ifndef INCLUDED_MOVEMENT3D_H
#define INCLUDED_MOVEMENT3D_H

#include <memory>

#include "control_types.h"

class Movement2D
{
  protected:
    int vX, vY;

  public:
    Movement2D()
      : vX(0),
        vY(0) {}

    virtual void Advance() = 0;

    virtual int velX();

    virtual int velY();

    int signX();

    int signY();
};

class Movement3D : public Movement2D
{
  protected:
    int vZ;

  public:
    Movement3D()
      : Movement2D(),
        vZ(0) {}

    int signZ();
};

class DPadMovement : public Movement3D
{
  ControlType north, south, east, west, up, down;
  int sensitivity;

  public:

    DPadMovement(ControlType north, ControlType south, ControlType east, ControlType west, ControlType up, ControlType down,
                 int sensitivity);

    void Advance() override;
};

class AnalogMovement2D : public Movement2D
{
  ControlType move;
  int sensitivity;

  public:

    void Advance() override;
};

class PriorityMovement2D : public Movement2D
{
  std::unique_ptr<Movement2D> first, second;

  public:

    void Advance() override;
};

#endif // INCLUDED_MOVEMENT2D_H
