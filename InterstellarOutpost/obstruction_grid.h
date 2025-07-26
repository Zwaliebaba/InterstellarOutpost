#ifndef _included_obstructiongrid_h
#define _included_obstructiongrid_h

#include "2d_surface_map.h"

class ObstructionGridCell
{
  public:
    std::vector<int> m_buildings;
};

class ObstructionGrid
{
  protected:
    SurfaceMap2D<ObstructionGridCell> m_cells;

    void CalculateBuildingArea(int _buildingId);              // This cannot be called once on its own
    // It must be called as part of a complete recalc

    void AddBuildingToCell(ObstructionGridCell* _cell, int _buildingId);
    void AddBuildingToCell(int _cellX, int _cellY, int _buildingId);

  public:
    ObstructionGrid(float _cellSizeX, float _cellSizeZ);

    void CalculateAll();

    std::vector<int> GetBuildings(float _locationX, float _locationZ);

    void Render();
};

#endif
