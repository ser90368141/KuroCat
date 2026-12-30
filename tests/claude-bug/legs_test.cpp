// Claude Bug leg motion test (Linux): steps CatPhysics on a simulated clock, with no window and no input devices.
//   g++ -std=c++17 -O2 -Wall -Wextra -I linux/src tests/claude-bug/legs_test.cpp
//       $(pkg-config --cflags --libs gtk+-3.0 cairo x11 xi) -lpthread -o legs_test && ./legs_test
#include <array>
#include <cmath>
#include <cstdio>
#include "CatPhysics.hpp"

static int failures = 0;
#define CHECK(cond, ...) do { if (!(cond)) { std::printf("FAIL line %d: ", __LINE__); \
    std::printf(__VA_ARGS__); std::printf("\n"); ++failures; } } while (0)

struct Sim {
    float dt;
    InputEngine engine;
    CatSettings settings;
    CatPhysics physics;
    std::array<Pt, 4> tips{}, speeds{};
    int frames = 0;
    float maxStep = 0, maxJerk = 0;  // px per frame, over all feet since resetStats()

    explicit Sim(float fps) : dt(1.0f / fps) {
        engine.lastMouseMoveTime = engine.lastKeyActivityTime = nowSeconds() - 5.0;
        run(1.0f);
        resetStats();
    }
    void resetStats() { maxStep = maxJerk = 0; }
    void step() {
        nowSecondsOffset() += dt;
        physics.step(dt, 0.0f, 0.0f, 360.0f, engine, settings, SkinTypingStyle::Standard, SkinRenderStyle::ClaudeBug);
        const float cx = kurorig::SeatX + physics.bodyShiftX.value;
        const float cy = kurorig::ClaudeBugCenterY;
        const auto poses = claude_bug::legPoses(physics, cx, cy);
        for (size_t i = 0; i < poses.size(); ++i) {
            const Pt tip = { cx + poses[i].tipX, cy + poses[i].tipY };
            const Pt speed = { tip.x - tips[i].x, tip.y - tips[i].y };
            if (frames > 1) {
                maxStep = std::max(maxStep, std::hypot(speed.x, speed.y));
                maxJerk = std::max(maxJerk, std::hypot(speed.x - speeds[i].x, speed.y - speeds[i].y));
            }
            tips[i] = tip;
            speeds[i] = speed;
        }
        ++frames;
    }
    void run(float seconds) { for (int i = 0, n = (int)std::lround(seconds / dt); i < n; ++i) step(); }
    void moveMouse(float seconds) {
        for (int i = 0, n = (int)std::lround(seconds / dt); i < n; ++i) {
            const float t = (float)i * dt;
            engine.lastMouseMoveTime = nowSeconds();
            engine.mouseVelocity = { 900 * std::sin(t * 9) + 500 * std::sin(t * 31), 700 * std::cos(t * 7) };
            step();
        }
        engine.mouseVelocity = { 0, 0 };
    }
};

static float distance(Pt a, Pt b) { return std::hypot(a.x - b.x, a.y - b.y); }

static void testMouse(float fps) {
    Sim s(fps);
    s.moveMouse(1.0f);
    CHECK(s.physics.leftPawOnMouse, "mouse is not held at %.0f fps", fps);
    const Pt mouse = { s.physics.leftPaw.x.target, s.physics.leftPaw.y.target };
    CHECK(distance(s.tips[0], mouse) < 8.0f, "foot is %.1f px off the mouse", distance(s.tips[0], mouse));
    s.resetStats();
    s.moveMouse(4.0f);
    CHECK(s.maxStep * fps < 60.0f, "feet move %.0f px/s while the mouse is in use", s.maxStep * fps);
    CHECK(s.maxJerk < 0.6f, "feet jerk by %.2f px at %.0f fps while the mouse is in use", s.maxJerk, fps);
}

static void testKeyTap(float fps) {
    Sim s(fps);
    const Pt key = KeyboardLayout::canvasPointForKey(PhysicalKey::K);
    float nearest = 1e9f;
    s.engine.activeKeys.insert(PhysicalKey::K);
    s.engine.pressedOrder.push_back(PhysicalKey::K);
    s.engine.lastKeyActivityTime = nowSeconds();
    for (float t = 0; t < 0.4f; t += s.dt) {
        if (t >= 0.08f) { s.engine.activeKeys.clear(); s.engine.pressedOrder.clear(); }
        s.step();
        for (Pt tip : s.tips) nearest = std::min(nearest, distance(tip, key));
    }
    CHECK(nearest < 4.0f, "a short tap leaves the foot %.1f px short of the key at %.0f fps", nearest, fps);
    CHECK(s.maxStep * fps < 1100.0f, "foot teleports: %.0f px/s at %.0f fps", s.maxStep * fps, fps);
    s.run(1.5f);
    for (const auto& leg : s.physics.bugLegs.legs) CHECK(leg.reach.value < 0.01f, "foot did not return: %.3f", leg.reach.value);
}

int main() {
    for (float fps : { 30.0f, 60.0f, 144.0f }) {
        testMouse(fps);
        testKeyTap(fps);
    }
    if (failures) return 1;
    std::printf("PASS: Claude Bug feet reach the mouse and keys without jumps at 30, 60 and 144 fps\n");
    return 0;
}
