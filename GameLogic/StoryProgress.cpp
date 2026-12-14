#include "pch.h"

#include "StoryProgress.h"

namespace Game
{

StoryProgress StoryProgress::Tutorial() noexcept
{
  StoryRecord record;
  record.step = StoryStep::Contact;
  return StoryProgress(record);
}

bool StoryProgress::IsNewcomer() const noexcept
{
  return m_record.step != StoryStep::Done && !m_record.deliveredOre;
}

bool StoryProgress::StarbaseLit() const noexcept
{
  return m_record.step == StoryStep::Done || m_record.deliveredOre;
}

void StoryProgress::NoteOutsideSafeZone() noexcept
{
  m_record.leftSafeZone = m_record.leftSafeZone || m_record.step != StoryStep::Done;
}

void StoryProgress::NoteSentryDestroyed() noexcept
{
  m_record.destroyedSentry = m_record.destroyedSentry || m_record.step != StoryStep::Done;
}

void StoryProgress::NoteMinerSent(std::size_t _minerIndex) noexcept
{
  if (_minerIndex < m_record.minerSent.size() && m_record.step != StoryStep::Done)
  {
    m_record.minerSent[_minerIndex] = true;
  }
}

void StoryProgress::NoteDelivery() noexcept
{
  m_record.deliveredOre = m_record.deliveredOre || m_record.step != StoryStep::Done;
}

bool StoryProgress::Choose(StoryChoice _choice) noexcept
{
  if (m_record.step != StoryStep::Contact)
  {
    return false;
  }
  m_record.step = _choice == StoryChoice::Skip ? StoryStep::Done : StoryStep::FlyToStarbase;
  return true;
}

bool StoryProgress::Advance(const StoryView& _view) noexcept
{
  const StoryStep before = m_record.step;
  while (m_record.step != StoryStep::Done && IsMet(m_record.step, _view))
  {
    m_record.step = static_cast<StoryStep>(static_cast<std::uint8_t>(m_record.step) + 1);
  }
  return m_record.step != before;
}

bool StoryProgress::IsMet(StoryStep _step, const StoryView& _view) const noexcept
{
  const auto anySent = [this] { return std::ranges::any_of(m_record.minerSent, [](bool _sent) { return _sent; }); };
  const auto allSent = [this] { return std::ranges::all_of(m_record.minerSent, [](bool _sent) { return _sent; }); };
  switch (_step)
  {
  case StoryStep::Contact:
    return _view.hasFrigate && _view.frigateSetSpeedTilesPerSecond > 0.0f;
  case StoryStep::FlyToStarbase:
    return _view.hasFrigate && _view.frigateToStarbaseTiles <= STORY_NEAR_STARBASE_TILES;
  case StoryStep::StopAlongside:
    return _view.hasFrigate && _view.frigateSetSpeedTilesPerSecond == 0.0f && _view.frigateToStarbaseTiles <= STORY_ALONGSIDE_TILES;
  case StoryStep::LeaveSafeZone:
    return m_record.leftSafeZone;
  case StoryStep::DestroySentry:
    return m_record.destroyedSentry;
  case StoryStep::SendMiner:
    return anySent();
  case StoryStep::SendSecondMiner:
    return allSent();
  case StoryStep::DeliverOre:
    return m_record.deliveredOre;
  case StoryStep::Done:
    return false;
  }
  return false;
}

} // namespace Game
