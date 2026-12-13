#include "pch.h"

#include "SegmentSweep.h"

#include <array>

using namespace Microsoft::VisualStudio::CppUnitTestFramework;

namespace GameCommonTests
{

TEST_CLASS(SegmentSweepTests)
{
public:
  TEST_METHOD(SegmentsEnterAtTheNearFace)
  {
    const std::array<Neuron::WorldRect, 2> boxes = {Neuron::WorldRect{4.0f, 0.0f, 6.0f, 2.0f}, Neuron::WorldRect{2.0f, 0.0f, 3.0f, 2.0f}};
    const std::optional<float> entry = Game::FirstEntry({0.0f, 1.0f}, {10.0f, 1.0f}, boxes);
    Assert::AreEqual(0.2f, entry.value_or(-1.0f), 1.0e-6f); // the nearer box, whatever order they are listed in

    Assert::IsFalse(Game::FirstEntry({0.0f, 1.0f}, {1.5f, 1.0f}, boxes).has_value());  // stops short
    Assert::IsFalse(Game::FirstEntry({0.0f, 3.0f}, {10.0f, 3.0f}, boxes).has_value()); // passes beside
    Assert::IsFalse(Game::FirstEntry({0.0f, 2.0f}, {10.0f, 2.0f}, boxes).has_value()); // only grazes a face
    Assert::IsTrue(Game::FirstEntry({0.0f, 3.0f}, {5.0f, -2.0f}, boxes).has_value());  // diagonally, through a corner
  }
};

} // namespace GameCommonTests
