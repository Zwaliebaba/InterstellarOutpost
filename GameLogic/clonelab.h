#ifndef _included_clonelab_h
#define _included_clonelab_h

#include "ai.h"
#include "building.h"
#include "incubator.h"

class CloneLab : public Incubator
{
  public:
    AITarget* m_aiTarget;
    int m_startingSpirits;

    CloneLab();
    ~CloneLab() override;

    void Initialize(Building* _template) override;
    void InitializeAITarget();

    bool Advance() override;

    void RenderPorts() override;

    void Read(TextReader* _in, bool _dynamic) override;
    void Write(TextWriter* _out) override;

    void RecalculateOwnership();
};

#endif
