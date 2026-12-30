#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include "Rig.hpp"

// Leg motion of the Claude Bug. Included by the native CatPhysics.hpp after Pt and KeyboardLayout.
// Sources/CatPhysics.swift mirrors it (ClaudeBugLegs); keep both in step.
namespace claude_bug {

// Critically damped follower solved exactly: never overshoots and is stable at any frame rate.
struct Glide {
    float value = 0.0f;
    float velocity = 0.0f;

    void step(float target, float speed, float dt) {
        const float offset = value - target;
        const float push = velocity + speed * offset;
        const float decay = std::exp(-speed * dt);
        value = target + (offset + push * dt) * decay;
        velocity = (velocity - speed * push * dt) * decay;
    }
    void snap(float target) { value = target; velocity = 0.0f; }
};

inline std::array<float, 4> legRoots() {
    using namespace kurorig;
    return {-ClaudeBugLegOuterX, -ClaudeBugLegInnerX, ClaudeBugLegInnerX, ClaudeBugLegOuterX};
}

struct Legs {
    struct Leg {
        Glide reach;  // 0: standing, 1: foot on its target
        Glide x, y;   // target in canvas coordinates
    };
    std::array<Leg, 4> legs;
    Glide typing;

    // KeyGlow maps a physical key to 0...1; `mouse` is the paw spot on the mouse, or null.
    template <class KeyGlow>
    void step(float dt, const KeyGlow& keyGlow, const Pt* mouse) {
        using namespace kurorig;
        // A released key keeps its foot this long, so that a short tap still lands.
        constexpr float HoldGlow = 0.35f;
        const auto roots = legRoots();
        std::array<Pt, 4> targets{};
        std::array<float, 4> glows{};
        // Each foot owns a quarter of the physical keyboard; chords can engage all four.
        for (const auto& entry : keyGlow) {
            const float glow = std::clamp((float)entry.second, 0.0f, 1.0f);
            if (glow < HoldGlow) continue;
            const Pt point = KeyboardLayout::canvasPointForKey(entry.first);
            const float offset = point.x - SeatX;
            size_t index = 0;
            for (size_t i = 1; i < roots.size(); ++i) {
                if (std::abs(offset - roots[i]) < std::abs(offset - roots[index])) index = i;
            }
            const Pt old = targets[index];
            if (glow > glows[index] || (glow == glows[index] &&
                (point.y < old.y || (point.y == old.y && point.x < old.x)))) {
                targets[index] = point;
                glows[index] = glow;
            }
        }

        bool anyKey = false;
        for (size_t i = 0; i < legs.size(); ++i) {
            Leg& leg = legs[i];
            const bool onKey = glows[i] > 0.0f;
            const bool onMouse = !onKey && i == 0 && mouse;
            anyKey = anyKey || onKey;
            if (onKey || onMouse) {
                const Pt target = onKey ? targets[i] : *mouse;
                const float speed = onKey ? ClaudeBugLegKeySpeed : ClaudeBugLegMouseSpeed;
                if (leg.reach.value < 0.02f) {  // still standing: aim without a visible jump
                    leg.x.snap(target.x);
                    leg.y.snap(target.y);
                }
                leg.x.step(target.x, speed, dt);
                leg.y.step(target.y, speed, dt);
                leg.reach.step(1.0f, speed, dt);
            } else {
                leg.reach.step(0.0f, ClaudeBugLegReleaseSpeed, dt);
            }
        }
        typing.step(anyKey ? 1.0f : 0.0f, ClaudeBugLegReleaseSpeed, dt);
    }
};

struct LegPose {
    float rootX;
    float tipX;
    float tipY;
};

template <class Physics>
std::array<LegPose, 4> legPoses(const Physics& physics, float cx, float cy) {
    using namespace kurorig;
    const auto roots = legRoots();
    const float sleep = std::clamp(physics.lieIntensity.value, 0.0f, 1.0f);
    const float lift = std::clamp(physics.scruffDrag.value, 0.0f, 1.0f);
    const float awake = (1 - sleep) * (1 - lift);
    auto hop = [](float phase) { const float s = std::sin(phase); return s * s; };
    std::array<LegPose, 4> poses{};
    for (size_t i = 0; i < poses.size(); ++i) {
        const auto& leg = physics.bugLegs.legs[i];
        const float root = roots[i];
        const float phase = (float)i * 1.5707963f;
        const float reach = std::clamp(leg.reach.value, 0.0f, 1.0f) * awake;
        // Only standing feet bob; a foot on a key or on the mouse stays planted.
        const float bob = ClaudeBugLegIdleBob * (0.5f + 0.5f * std::sin(physics.time * 3.0f + phase))
                        + ClaudeBugLegTypingBob * physics.bugLegs.typing.value * hop(physics.time * 6.0f + phase)
                        + ClaudeBugLegMusicBob * physics.musicIntensity * hop(physics.musicPhase + phase);
        const float dragWave = std::sin(physics.time * 7.0f + phase);
        const float restY = ClaudeBugLegRestY - ClaudeBugLegSleepShorten * sleep + ClaudeBugLegDragStretch * lift;
        const float x = root + (leg.x.value - cx - root) * reach
                      - lift * ClaudeBugLegDragSway * (physics.scruffSwing.value + dragWave * 0.5f);
        const float y = restY + (leg.y.value - cy - restY) * reach - bob * awake * (1 - reach)
                      + lift * (physics.scruffSwingY.value * 5 + dragWave * 4);
        poses[i] = {root, x, std::max(ClaudeBugLegRootY + ClaudeBugLegWidth / 2, y)};
    }
    return poses;
}

} // namespace claude_bug
