#include "pch.h"

#include "Selection.h"

#include <algorithm>

namespace Game
{

namespace
{

/// A piece by slice name, in texels of the sheet's first frame.
bool ReadPiece(const Neuron::SpriteSheet& _sheet, std::string_view _name, bool _needsCenter, Neuron::PixelRect& _outTexels,
               Neuron::PixelRect& _outCenter, std::string& _outError)
{
  const Neuron::SpriteSlice* slice = _sheet.FindSlice(_name);
  if (slice == nullptr)
  {
    _outError = std::string(SELECTION_SPRITE) + " has no slice " + std::string(_name);
    return false;
  }
  if (_needsCenter && !slice->centerPixels.has_value())
  {
    _outError = std::string(SELECTION_SPRITE) + ": slice " + std::string(_name) + " needs a nine-patch centre";
    return false;
  }
  if (_sheet.Frames().empty() || _sheet.Frames().front().cellIndex < 0)
  {
    _outError = std::string(SELECTION_SPRITE) + "'s first frame is empty";
    return false;
  }
  // The frame was trimmed to its opaque pixels; a piece has to lie inside what was kept.
  const Neuron::SpriteFrame& frame = _sheet.Frames().front();
  const Neuron::PixelRect& cell = _sheet.Cells()[static_cast<std::size_t>(frame.cellIndex)];
  const Neuron::PixelRect& bounds = slice->boundsPixels;
  const int left = bounds.x - frame.offsetPixels.x;
  const int top = bounds.y - frame.offsetPixels.y;
  if (left < 0 || top < 0 || left + bounds.width > cell.width || top + bounds.height > cell.height)
  {
    _outError = std::string(SELECTION_SPRITE) + ": slice " + std::string(_name) + " reaches outside the frame's opaque pixels";
    return false;
  }
  _outTexels = {cell.x + left, cell.y + top, bounds.width, bounds.height};
  _outCenter = slice->centerPixels.value_or(Neuron::PixelRect{});
  return true;
}

} // namespace

void Selection::Select(EntityId _shipId)
{
  m_shipIds.assign(1, _shipId);
}

void Selection::Toggle(EntityId _shipId)
{
  const auto selected = std::ranges::find(m_shipIds, _shipId);
  if (selected != m_shipIds.end())
  {
    m_shipIds.erase(selected);
    return;
  }
  m_shipIds.push_back(_shipId);
}

bool Selection::IsSelected(EntityId _shipId) const noexcept
{
  return std::ranges::find(m_shipIds, _shipId) != m_shipIds.end();
}

void Selection::Click(EntityId _minerId, bool _shift)
{
  if (_minerId == 0)
  {
    if (!_shift)
    {
      Clear();
    }
    return;
  }
  if (_shift)
  {
    Toggle(_minerId);
    return;
  }
  Select(_minerId);
}

void Selection::DropMissing(std::span<const EntityId> _ownMinerIds)
{
  std::erase_if(m_shipIds, [_ownMinerIds](EntityId _shipId) { return std::ranges::find(_ownMinerIds, _shipId) == _ownMinerIds.end(); });
}

std::vector<OrderRequest> OrdersFor(const Selection& _selection, const PickTarget& _target)
{
  std::optional<RequestedOrder> order;
  if (_target.kind == PickKind::Rock)
  {
    order = RequestedOrder{OrderKind::Mine, _target.id};
  }
  else if (_target.kind == PickKind::Starbase)
  {
    order = RequestedOrder{OrderKind::Dock, 0};
  }
  std::vector<OrderRequest> orders;
  if (!order.has_value())
  {
    return orders;
  }
  orders.reserve(_selection.Selected().size());
  for (const EntityId shipId : _selection.Selected())
  {
    orders.push_back({shipId, *order});
  }
  return orders;
}

ClickOutcome RouteClick(Selection& _selection, Neuron::MouseButton _button, bool _shift, std::span<const DrawnSprite> _drawn,
                        std::span<const std::size_t> _backToFront, Neuron::PixelPoint _cursorWindowPixels,
                        const Neuron::ViewLayout& _layout)
{
  ClickOutcome outcome;
  if (_button == Neuron::MouseButton::Left)
  {
    outcome.picked = Pick(_drawn, _backToFront, _cursorWindowPixels, _layout, LEFT_CLICK_KINDS);
    const bool onMiner = outcome.picked.has_value() && outcome.picked->kind == PickKind::OwnMiner;
    _selection.Click(onMiner ? outcome.picked->id : EntityId{0}, _shift);
    return outcome;
  }
  outcome.picked = Pick(_drawn, _backToFront, _cursorWindowPixels, _layout, RIGHT_CLICK_KINDS);
  if (outcome.picked.has_value())
  {
    outcome.orders = OrdersFor(_selection, *outcome.picked);
  }
  return outcome;
}

bool ReadSelectionArt(const Neuron::SpriteSheet& _sheet, SelectionArt& _outArt, std::string& _outError)
{
  SelectionArt art;
  Neuron::PixelRect noCenter;
  if (!ReadPiece(_sheet, "SelectionBracket", true, art.bracketTexels, art.bracketCenterPixels, _outError) ||
      !ReadPiece(_sheet, "OrderMarker", false, art.markerTexels, noCenter, _outError))
  {
    return false;
  }
  _outArt = art;
  return true;
}

std::array<BracketPiece, 4> BracketPieces(const SelectionArt& _art, Neuron::PixelRect _boundsPixels) noexcept
{
  const Neuron::PixelRect& whole = _art.bracketTexels;
  const Neuron::PixelRect& center = _art.bracketCenterPixels;
  // The corners' sizes: what lies left of, right of, above and below the centre.
  const int leftWidth = center.x;
  const int rightWidth = whole.width - center.x - center.width;
  const int topHeight = center.y;
  const int bottomHeight = whole.height - center.y - center.height;
  // The rectangle the lines run along: the bounds, grown by the gap and by the line itself.
  const int grow = BRACKET_GAP_PIXELS + 1;
  const int left = _boundsPixels.x - grow;
  const int top = _boundsPixels.y - grow;
  const int right = _boundsPixels.x + _boundsPixels.width + grow;
  const int bottom = _boundsPixels.y + _boundsPixels.height + grow;
  const int rightTexel = whole.x + center.x + center.width;
  const int bottomTexel = whole.y + center.y + center.height;
  return {{
    {{whole.x, whole.y, leftWidth, topHeight}, {left, top}},
    {{rightTexel, whole.y, rightWidth, topHeight}, {right - rightWidth, top}},
    {{whole.x, bottomTexel, leftWidth, bottomHeight}, {left, bottom - bottomHeight}},
    {{rightTexel, bottomTexel, rightWidth, bottomHeight}, {right - rightWidth, bottom - bottomHeight}},
  }};
}

Neuron::PixelPoint MarkerOriginPixels(const SelectionArt& _art, Neuron::PixelPoint _centerPixels) noexcept
{
  return {_centerPixels.x - _art.markerTexels.width / 2, _centerPixels.y - _art.markerTexels.height / 2};
}

} // namespace Game
