#ifndef _selection_h
#define _selection_h

using SELECTION_CLASS = enum _selection_class
{
  DS_ALL_UNITS,
  DS_BY_TYPE
};

using SELECTIONTYPE = enum _selectiontype
{
  DST_UNUSED,
  DST_VTOL,
  DST_HOVER,
  DST_WHEELED,
  DST_TRACKED,
  DST_HALF_TRACKED,
  DST_ALL_COMBAT,
  DST_ALL_DAMAGED,
  DST_ALL_SAME
};

// ---------------------------------------------------------------------
// EXTERNALLY REFERENCED FUNCTIONS
uint32_t selDroidSelection(uint32_t player, SELECTION_CLASS droidClass, SELECTIONTYPE droidType, bool bOnScreen);
uint32_t selDroidDeselect(uint32_t player);
uint32_t selNumSelected(uint32_t player);
void selNextRepairUnit(void);
void selNextUnassignedUnit(void);
void selNextSpecifiedBuilding(uint32_t structType);
void selNextSpecifiedUnit(uint32_t unitType);
// select the n'th command droid
void selCommander(int32_t n);

// ---------------------------------------------------------------------

#endif
