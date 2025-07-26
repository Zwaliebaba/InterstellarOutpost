#include "pch.h"
#include "obstruction_grid.h"
#include "app.h"
#include "hi_res_time.h"
#include "location.h"

ObstructionGrid::ObstructionGrid(float _cellSizeX, float _cellSizeZ)
{
  float sizeX = g_app->m_location->m_landscape.GetWorldSizeX();
  float sizeZ = g_app->m_location->m_landscape.GetWorldSizeZ();

  ObstructionGridCell outSideValue;
  m_cells.Initialise(sizeX, sizeZ, 0.0, 0.0, _cellSizeX, _cellSizeZ, outSideValue);

  CalculateAll();
}

void ObstructionGrid::AddBuildingToCell(int _cellX, int _cellY, int _buildingId)
{
  if (ObstructionGridCell* cell = m_cells.GetPointer(_cellX, _cellY))
    AddBuildingToCell(cell, _buildingId);
}

void ObstructionGrid::AddBuildingToCell(ObstructionGridCell* _cell, int _buildingId)
{
  bool found = false;
  if (Building* building = g_app->m_location->GetBuilding(_buildingId))
  {
    for (auto bIndex : _cell->m_buildings)
    {
      if (bIndex == building->m_id.GetUniqueId())
        found = true;
    }

    if (!found)
      _cell->m_buildings.emplace_back(_buildingId);
  }
}

void ObstructionGrid::CalculateBuildingArea(int _buildingId)
{
  Building* building = g_app->m_location->GetBuilding(_buildingId);
  if (building)
  {
    int buildingCellX = m_cells.GetMapIndexX(building->m_centrePos.x);
    int buildingCellZ = m_cells.GetMapIndexY(building->m_centrePos.z);
    int range = ceil(building->m_radius / m_cells.m_cellSizeX);

    int minX = max(buildingCellX - range, 0);
    int minZ = max(buildingCellZ - range, 0);
    int maxX = min(buildingCellX + range, static_cast<int>(m_cells.GetNumRows()));
    int maxZ = min(buildingCellZ + range, static_cast<int>(m_cells.GetNumColumns()));

    for (int x = minX; x <= maxX; ++x)
    {
      for (int z = minZ; z <= maxZ; ++z)
      {
        ObstructionGridCell* cell = m_cells.GetPointer(x, z);
        float cellCentreX = static_cast<float>(x) * m_cells.m_cellSizeX + m_cells.m_cellSizeX / 2.0;
        float cellCentreZ = static_cast<float>(z) * m_cells.m_cellSizeY + m_cells.m_cellSizeY / 2.0;
        float cellRadius = m_cells.m_cellSizeX * 0.5;

        Vector3 cellPos(cellCentreX, 0.0, cellCentreZ);
        cellPos.y = g_app->m_location->m_landscape.m_heightMap->GetValue(cellPos.x, cellPos.z);

        if (building->DoesSphereHit(cellPos, cellRadius))
          cell->m_buildings.emplace_back(_buildingId);
      }
    }

    if (building->m_type == Building::TypeLaserFence)
    {
      if (building->GetBuildingLink() != -1)
      {
        Building* link = g_app->m_location->GetBuilding(building->GetBuildingLink());

        Vector3 direction = (link->m_pos - building->m_pos);

        int numCells = (link->m_pos - building->m_pos).Mag() + 1;

        int oldCellX = -1;
        int oldCellY = -1;

        for (int i = 0; i < numCells; ++i)
        {
          Vector3 pos = building->m_pos + (direction / numCells) * i;
          int cellX = m_cells.GetMapIndexX(pos.x);
          int cellY = m_cells.GetMapIndexY(pos.z);

          ObstructionGridCell* cell = m_cells.GetPointer(cellX, cellY);
          AddBuildingToCell(cell, _buildingId);

          if (cellX + 1 != oldCellX && cellX - 1 != oldCellX && cellX != oldCellX && cellY + 1 != oldCellY && cellY - 1 !=
            oldCellY && cellY != oldCellY)
          {
            // due to distance calculations, we have skipped diagonally over a cell
            // this could mean we are just skimming the corner of that cell, or
            // we've some how skipped over a large chunk of the corner and landed on the edge of 
            // the adjacent cells
            // this can cause gaps in the grid which let darwinians through the laser fences, 
            // so we have to fill all the surrounding cells now to ensure this gap is filled

            AddBuildingToCell(cellX + 1, cellY, _buildingId);
            AddBuildingToCell(cellX - 1, cellY, _buildingId);
            AddBuildingToCell(cellX, cellY + 1, _buildingId);
            AddBuildingToCell(cellX, cellY - 1, _buildingId);
          }
        }
      }
    }
  }
}

void ObstructionGrid::CalculateAll()
{
  float startTime = GetHighResTime();

  //
  // Clear the obstruction grid

  for (int x = 0; x < m_cells.GetNumColumns(); ++x)
  {
    for (int z = 0; z < m_cells.GetNumRows(); ++z)
    {
      ObstructionGridCell* cell = m_cells.GetPointer(x, z);
      cell->m_buildings.clear();
    }
  }

  //
  // Add each building to the grid

  for (int i = 0; i < g_app->m_location->m_buildings.Size(); ++i)
  {
    if (g_app->m_location->m_buildings.ValidIndex(i))
    {
      Building* building = g_app->m_location->m_buildings[i];
      CalculateBuildingArea(building->m_id.GetUniqueId());
    }
  }

  float totalTime = GetHighResTime() - startTime;
  DebugTrace("ObstructionGrid took %dms to generate\n", static_cast<int>(totalTime * 1000));
}

std::vector<int> ObstructionGrid::GetBuildings(float _locationX, float _locationZ)
{
  return m_cells.GetValueNearest(_locationX, _locationZ).m_buildings;
}

void ObstructionGrid::Render()
{
  glLineWidth(2.0f);
  glDisable(GL_CULL_FACE);
  glEnable(GL_BLEND);
  glDepthMask(false);

  float height = 150.0;

  glBegin(GL_QUADS);

  for (int x = 0; x < m_cells.GetNumColumns(); ++x)
  {
    for (int z = 0; z < m_cells.GetNumRows(); ++z)
    {
      float worldX = static_cast<float>(x) * m_cells.m_cellSizeX;
      float worldZ = static_cast<float>(z) * m_cells.m_cellSizeY;
      float w = m_cells.m_cellSizeX;
      float h = m_cells.m_cellSizeY;

      size_t numBuildings = GetBuildings(worldX, worldZ).size();
      glColor4f(1.0f, 1.0f, 1.0f, static_cast<float>(numBuildings) / 3.0f);

      glVertex3f(worldX, height, worldZ);
      glVertex3f(worldX + w, height, worldZ);
      glVertex3f(worldX + w, height, worldZ + h);
      glVertex3f(worldX, height, worldZ + h);
    }
  }

  glEnd();

  glDepthMask(true);
  glDisable(GL_BLEND);
  glEnable(GL_CULL_FACE);
}
