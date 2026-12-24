#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include "Rig.hpp"

// Included by the native C++ renderers after their CatPhysics and KeyboardLayout definitions.
namespace claude_bug {

struct LegPose {
    float rootX;
    float tipX;
    float tipY;
};

inline std::array<LegPose, 4> legPoses(const CatPhysics& physics, float cx, float cy) {
    using namespace kurorig;
    const std::array<float, 4> roots = {-ClaudeBugLegOuterX, -ClaudeBugLegInnerX,
                                        ClaudeBugLegInnerX, ClaudeBugLegOuterX};
    std::array<Pt, 4> targets{};
    std::array<float, 4> strengths{};
    // Each foot owns a quarter of the physical keyboard; chords can engage all four.
    for (const auto& entry : physics.keyGlow) {
        const Pt point = KeyboardLayout::canvasPointForKey(entry.first);
        const float glow = std::clamp(entry.second, 0.0f, 1.0f);
        const float offset = point.x - SeatX;
        size_t index = 0;
        for (size_t i = 1; i < roots.size(); ++i) {
            if (std::abs(offset - roots[i]) < std::abs(offset - roots[index])) index = i;
        }
        const Pt old = targets[index];
        if (glow > strengths[index] || (glow == strengths[index] &&
            (point.y < old.y || (point.y == old.y && point.x < old.x)))) {
            targets[index] = point;
            strengths[index] = glow;
        }
    }
    if (physics.leftPawOnMouse && strengths[0] < 0.05f) {
        targets[0] = physics.leftPaw.point();
        strengths[0] = 1.0f;
    }

    const float sleep = std::clamp(physics.lieIntensity.value, 0.0f, 1.0f);
    const float lift = std::clamp(physics.scruffDrag.value, 0.0f, 1.0f);
    const float awake = (1 - sleep) * (1 - lift);
    const float activity = std::max(*std::max_element(strengths.begin(), strengths.end()), physics.musicIntensity);
    std::array<LegPose, 4> poses{};
    for (size_t i = 0; i < poses.size(); ++i) {
        const float root = roots[i];
        const float phase = (float)i * 1.5707963f;
        const float reach = strengths[i] * awake;
        const float bob = ClaudeBugLegIdleBob * (0.5f + 0.5f * std::sin(physics.time * 3.0f + phase))
                        + ClaudeBugLegTypingBob * activity * std::max(0.0f, std::sin(physics.time * 12.0f + phase));
        const float dragWave = std::sin(physics.time * 7.0f + phase);
        const float restY = ClaudeBugLegRestY - ClaudeBugLegSleepShorten * sleep + ClaudeBugLegDragStretch * lift;
        const float x = root + (targets[i].x - cx - root) * reach
                      - lift * ClaudeBugLegDragSway * (physics.scruffSwing.value + dragWave * 0.5f);
        const float y = restY + (targets[i].y - cy - restY) * reach - bob * awake * (1 - reach * 0.75f)
                      + lift * (physics.scruffSwingY.value * 5 + dragWave * 4);
        poses[i] = {root, root + std::round((x - root) / ClaudeBugLegGrid) * ClaudeBugLegGrid,
                    std::max(ClaudeBugLegRootY + ClaudeBugLegWidth / 2,
                             std::round(y / ClaudeBugLegGrid) * ClaudeBugLegGrid)};
    }
    return poses;
}

} // namespace claude_bug
