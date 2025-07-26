#ifndef _included_tree_h
#define _included_tree_h

#include "building.h"

class Tree : public Building
{
  protected:
    int m_branchDisplayListId;
    int m_leafDisplayListId;
    void RenderBranch(Vector3 _from, Vector3 _to, int _iterations, bool _calcRadius, bool _renderBranch, bool _renderLeaf);

    void GenerateLeaves();
    void GenerateBranches();

    Vector3 m_hitcheckCentre;
    float m_hitcheckRadius;
    int m_numLeafs;

    float m_fireDamage;
    float m_onFire;
    bool m_burnSoundPlaying;

    float GetActualHeight(float _predictionTime);

    unsigned char m_leafColourArray[4];
    unsigned char m_branchColourArray[4];

  public:
    float m_height;
    float m_budsize;
    float m_pushUp;
    float m_pushOut;
    int m_iterations;
    int m_seed;
    int m_leafColour;
    int m_branchColour;
    int m_leafDropRate;
    int m_spiritDropRate;

    int m_spawnsRemaining;                       // Time to spread and create another tree
    float m_spawnTimer;
    bool m_destroyable;
    bool m_evil;
    float m_corruptCheckTimer;
    bool m_renderCorruptShadow;
    bool m_corrupted;

    Tree();
    ~Tree() override;

    void Initialise(Building* _template) override;
    void SetDetail(int _detail) override;
    void Clone(Tree* tree);

    bool Advance() override;

    void DeleteDisplayLists();
    void Generate();
    void Render(float _predictionTime) override;
    void RenderAlphas(float _predictionTime) override;
    void RenderHitCheck() override;

    bool PerformDepthSort(Vector3& _centrePos) override;

    void Damage(float _damage) override;
    void SetFireAmount(float _amount);
    float GetFireAmount();
    bool IsOnFire();
    float GetBurnRange();

    void CreateAnotherTree();

    bool DoesSphereHit(const Vector3& _pos, float _radius) override;
    bool DoesShapeHit(Shape* _shape, Matrix34 _transform) override;
    bool DoesRayHit(const Vector3& _rayStart, const Vector3& _rayDir, float _rayLen = 1e10, Vector3* _pos = nullptr,
                    Vector3* _norm = nullptr) override;        // pos/norm will not always be available

    void Read(TextReader* _in, bool _dynamic) override;
    void Write(TextWriter* _out) override;

    char* LogState(char* message = nullptr);

    bool IsInView() override;
};

#endif
