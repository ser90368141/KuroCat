// Idle action scheduler test (Linux): steps CatPhysics on a simulated clock (one frame per step,
// no sleeping), with no window and no input devices.
//   g++ -std=c++17 -O2 -Wall -Wextra -I linux/src tests/idle-scheduler/idle_test.cpp
//       $(pkg-config --cflags --libs gtk+-3.0 cairo x11 xi) -lpthread -o idle_test && ./idle_test
#include <cmath>
#include <cstdio>
#include <vector>
#include "CatPhysics.hpp"

static int failures = 0;
#define CHECK(cond, ...) do { if (!(cond)) { std::printf("FAIL line %d: ", __LINE__); \
    std::printf(__VA_ARGS__); std::printf("\n"); ++failures; } } while (0)

static constexpr float kDt = 1.0f / 30.0f;

static const char* nameOf(IdleAction a) {
    switch (a) {
    case IdleAction::Groom: return "groom";
    case IdleAction::LookAround: return "look";
    case IdleAction::Knead: return "knead";
    case IdleAction::Sneeze: return "sneeze";
    case IdleAction::PlayMouse: return "play";
    default: return "none";
    }
}

struct Sim {
    InputEngine engine;
    CatSettings settings;
    CatPhysics physics;
    SkinRenderStyle style = SkinRenderStyle::Standard;
    double t0 = nowSeconds();

    double t() const { return nowSeconds() - t0; }
    void input() { engine.lastKeyActivityTime = engine.lastMouseMoveTime = nowSeconds(); }
    void step() {
        nowSecondsOffset() += kDt;
        physics.step(kDt, 0.0f, 0.0f, 360.0f, engine, settings, SkinTypingStyle::Standard, style);
    }
    void run(double seconds) { double end = t() + seconds; while (t() < end) step(); }
};

// Must run first: no input since launch, so idle time counts from the clock's epoch.
static void testStartsWithoutAnyInput() {
    Sim s;
    s.physics.idleDebugFast = true;
    s.physics.idleDebugOnly = IdleAction::LookAround;
    double startedAt = -1.0;
    while (s.t() < 6.0 && startedAt < 0.0) {
        s.step();
        if (s.physics.idleAction() != IdleAction::None) startedAt = s.t();
    }
    CHECK(startedAt > 0.0, "no idle action without any input since launch");
    CHECK(startedAt < 0.0 || (startedAt > 2.5 && startedAt < 3.6), "first action at %.2f s, expected ~3 s", startedAt);
}

// Debug-only mode: the action starts ~3 s after input and runs for its own duration.
static void testDebugOnly(IdleAction a) {
    Sim s;
    s.physics.idleDebugFast = true;
    s.physics.idleDebugOnly = a;
    s.input();
    double startedAt = -1.0, endedAt = -1.0;
    bool sawGlow = false, sawKeycap = false, sawGroomPaw = false;
    size_t maxSparkles = 0;
    float maxMouseShift = 0.0f;
    bool sawPawOnMouse = false;
    while (s.t() < 12.0 && endedAt < 0.0) {
        s.step();
        bool on = s.physics.idleAction() == a;
        if (on && startedAt < 0.0) startedAt = s.t();
        if (!on && startedAt >= 0.0) endedAt = s.t();
        sawGlow |= !s.physics.keyGlow.empty();
        sawKeycap |= !s.physics.floatingKeycaps.empty();
        sawGroomPaw |= s.physics.rightPawGrooming;
        maxSparkles = std::max(maxSparkles, s.physics.sparkles.size());
        maxMouseShift = std::max(maxMouseShift, std::fabs(s.physics.mouseOffset.point().x));
        sawPawOnMouse |= s.physics.leftPawOnMouse;
    }
    CHECK(startedAt > 2.9 && startedAt < 3.2, "%s started at %.2f s, expected ~3 s", nameOf(a), startedAt);
    double expected = CatPhysics::idleActionDuration(a);
    CHECK(endedAt > 0.0 && std::fabs((endedAt - startedAt) - expected) < 0.1,
          "%s ran %.2f s, expected %.2f s", nameOf(a), endedAt - startedAt, expected);
    CHECK(!sawKeycap, "%s spawned floating keycaps (must be visual only)", nameOf(a));
    if (a == IdleAction::Knead) CHECK(sawGlow, "knead never lit a key");
    else CHECK(!sawGlow, "%s lit a key", nameOf(a));
    if (a == IdleAction::Groom) CHECK(sawGroomPaw, "groom never raised the grooming paw");
    if (a == IdleAction::Sneeze || a == IdleAction::Knead) CHECK(maxSparkles > 0, "%s made no sparkles", nameOf(a));
    if (a == IdleAction::PlayMouse) {
        CHECK(maxMouseShift > 8.0f, "play never swatted the desk mouse away (max shift %.1f)", maxMouseShift);
        CHECK(sawPawOnMouse, "play never put the paw on the mouse");
        s.run(1.0);
        CHECK(std::fabs(s.physics.mouseOffset.point().x) < 1.5f, "desk mouse not back home after play");
    }
}

// Random mode: timing windows, at most one groom per idle stretch, every action gets picked.
static void testRandomSchedule() {
    int counts[6] = {};
    for (int episode = 0; episode < 150; ++episode) {
        Sim s;
        s.input();
        IdleAction prev = IdleAction::None;
        double lastEnd = -1.0;
        int grooms = 0;
        while (s.t() < 40.0) {
            s.step();
            IdleAction cur = s.physics.idleAction();
            if (cur == prev) continue;
            double at = s.t();
            if (cur != IdleAction::None) {
                ++counts[(int)cur];
                if (cur == IdleAction::Groom) ++grooms;
                CHECK(at < 36.1, "%s started at %.2f s (window ends at 36 s)", nameOf(cur), at);
                if (lastEnd < 0.0) CHECK(at > 7.9 && at < 16.2, "first action at %.2f s, expected 8..16 s", at);
                else CHECK(at - lastEnd > 5.9 && at - lastEnd < 12.2, "gap %.2f s, expected 6..12 s", at - lastEnd);
            } else {
                lastEnd = at;
            }
            prev = cur;
        }
        CHECK(grooms <= 1, "%d grooms in one idle stretch", grooms);
    }
    for (IdleAction a : { IdleAction::Groom, IdleAction::LookAround, IdleAction::Knead, IdleAction::Sneeze, IdleAction::PlayMouse })
        CHECK(counts[(int)a] > 0, "%s was never picked", nameOf(a));
    std::printf("picks over 150 idle stretches: groom %d, look %d, knead %d, sneeze %d, play %d\n",
                counts[(int)IdleAction::Groom], counts[(int)IdleAction::LookAround],
                counts[(int)IdleAction::Knead], counts[(int)IdleAction::Sneeze],
                counts[(int)IdleAction::PlayMouse]);
}

// Input interrupts the running action, the pose eases back and the grooming paw leaves the face.
static void testInputInterrupts(IdleAction a) {
    Sim s;
    s.physics.idleDebugFast = true;
    s.physics.idleDebugOnly = a;
    s.input();
    s.run(3.6);
    CHECK(s.physics.idleAction() == a, "%s not running at 3.6 s", nameOf(a));
    s.input();
    s.step();
    CHECK(s.physics.idleAction() == IdleAction::None, "input did not interrupt %s", nameOf(a));
    s.run(0.4);
    CHECK(s.physics.idlePose.amount < 0.01f, "%s pose did not ease back (amount %.3f)", nameOf(a), s.physics.idlePose.amount);
    s.run(1.0);
    CHECK(!s.physics.rightPawGrooming, "grooming paw still in front after interrupting %s", nameOf(a));
}

// Nothing starts when every action is switched off or on a non-standard render style.
static void testDisabled() {
    Sim off;
    off.settings.idleGrooming = off.settings.idleLookAround = off.settings.idleKnead = off.settings.idleSneeze = off.settings.idlePlayMouse = false;
    off.input();
    bool any = false;
    while (off.t() < 40.0) { off.step(); any |= off.physics.idleAction() != IdleAction::None; }
    CHECK(!any, "an idle action started with every action switched off");
    for (SkinRenderStyle style : { SkinRenderStyle::Douni, SkinRenderStyle::Beagle, SkinRenderStyle::Dazed }) {
        Sim s;
        s.style = style;
        s.input();
        bool started = false;
        while (s.t() < 40.0) { s.step(); started |= s.physics.idleAction() != IdleAction::None; }
        CHECK(!started, "an idle action started on render style %d", (int)style);
    }
}

// Woken from deep sleep: grumpy for its duration with three tail impacts; off when disabled.
static int countImpacts(Sim& s, double seconds, bool* sawAnger) {
    int impacts = 0;
    float prevFlash = 0.0f;
    double end = s.t() + seconds;
    while (s.t() < end) {
        s.step();
        if (s.physics.tailThumpFlash > 0.5f && prevFlash <= 0.5f) ++impacts;
        prevFlash = s.physics.tailThumpFlash;
        if (sawAnger && s.physics.angerIntensity.value > 0.3f) *sawAnger = true;
    }
    return impacts;
}

static void testWakeGrump() {
    Sim s;
    s.input();
    s.run(100.0);
    CHECK(s.physics.sleepiness > 0.8f, "cat not asleep after 100 s idle (sleepiness %.2f)", s.physics.sleepiness);
    s.input();
    s.run(0.3);
    CHECK(s.physics.wakeGrumpActive(), "no grump right after waking from deep sleep");
    bool sawAnger = false;
    int impacts = countImpacts(s, 3.0, &sawAnger);
    CHECK(impacts == CatPhysics::WakeThumps, "%d tail impacts, expected %d", impacts, CatPhysics::WakeThumps);
    CHECK(sawAnger, "no anger vein while grumpy");
    CHECK(!s.physics.wakeGrumpActive(), "still grumpy 3.3 s after waking");

    Sim off;
    off.settings.wakeGrump = false;
    off.input();
    off.run(100.0);
    off.input();
    off.run(0.3);
    CHECK(!off.physics.wakeGrumpActive(), "grump started with wakeGrump off");

    Sim light;               // dozing but not deeply asleep: no grump
    light.input();
    light.run(50.0);
    CHECK(light.physics.sleepiness < 0.8f, "sleepiness %.2f at 50 s", light.physics.sleepiness);
    light.input();
    light.run(0.3);
    CHECK(!light.physics.wakeGrumpActive(), "grump after a light doze");
}

// A cursor creeping slowly near the head gets stalked, then pounced at when it stops.
static void moveCursor(Sim& s, Pt pos, Pt vel) {
    s.engine.lastCursorPos = pos;
    s.engine.mouseVelocity = vel;
    s.engine.lastMouseMoveTime = nowSeconds();
}

static void testCursorPounce() {
    Sim s;                                   // window at (0,0), 360 wide: screen px == canvas px
    s.input();
    s.run(0.5);
    double angle = -2.4;                     // ends up and to the right of the head
    int maxStage = 0;
    double end = s.t() + 1.6;
    while (s.t() < end) {                    // circle 100 px from the head at ~100 px/s
        angle += kDt * 1.0;
        Pt pos = { 184.0f + 100.0f * (float)std::cos(angle), 124.0f + 100.0f * (float)std::sin(angle) };
        Pt vel = { -100.0f * (float)std::sin(angle), 100.0f * (float)std::cos(angle) };
        moveCursor(s, pos, vel);
        s.step();
        maxStage = std::max(maxStage, s.physics.pounceStage());
    }
    CHECK(maxStage >= 1, "a creeping cursor was not stalked");
    Pt still = s.engine.lastCursorPos;
    float startDist = std::hypot(s.physics.rightPaw.point().x - still.x, s.physics.rightPaw.point().y - still.y);
    float minDist = startDist;
    bool sawFrontPaw = false;
    end = s.t() + 2.0;
    while (s.t() < end) {                    // the cursor freezes: wiggle, then pounce
        moveCursor(s, still, { 0.0f, 0.0f });
        s.step();
        maxStage = std::max(maxStage, s.physics.pounceStage());
        sawFrontPaw |= s.physics.rightPawGrooming;
        minDist = std::min(minDist, std::hypot(s.physics.rightPaw.point().x - still.x, s.physics.rightPaw.point().y - still.y));
    }
    CHECK(maxStage >= 3, "no pounce after the cursor froze (max stage %d)", maxStage);
    CHECK(sawFrontPaw, "the pounce did not bring the paw to the front layer");
    CHECK(minDist < startDist - 20.0f, "the paw did not lunge at the cursor (%.1f -> %.1f)", startDist, minDist);
    CHECK(s.physics.pounceStage() == 0, "still hunting 2 s after the pounce started (stage %d)", s.physics.pounceStage());

    Sim shake;                               // fast shaking is the old hunt mode, not stalking
    shake.input();
    shake.run(0.5);
    int shakeStage = 0;
    end = shake.t() + 1.6;
    while (shake.t() < end) {
        moveCursor(shake, { 284.0f, 124.0f }, { 2500.0f, 0.0f });
        shake.step();
        shakeStage = std::max(shakeStage, shake.physics.pounceStage());
    }
    CHECK(shakeStage == 0, "fast shaking started a stalk");

    Sim off;
    off.settings.cursorHunt = false;
    off.input();
    off.run(0.5);
    int offStage = 0;
    angle = 0.0;
    end = off.t() + 1.6;
    while (off.t() < end) {
        angle += kDt * 1.0;
        moveCursor(off, { 184.0f + 100.0f * (float)std::cos(angle), 124.0f + 100.0f * (float)std::sin(angle) },
                   { -100.0f * (float)std::sin(angle), 100.0f * (float)std::cos(angle) });
        off.step();
        offStage = std::max(offStage, off.physics.pounceStage());
    }
    CHECK(offStage == 0, "stalked with cursorHunt off");
}

// Deep sleep brings dreams (several kinds, no Z while one shows); waking ends them; the toggle works.
static size_t countSleepZ(const CatPhysics& p) {
    size_t n = 0;
    for (const auto& sp : p.sparkles) n += sp.isSleepZ ? 1 : 0;
    return n;
}

static void testDreams() {
    Sim s;
    s.input();
    s.run(100.0);
    CHECK(s.physics.sleepiness > 0.9f, "not in deep sleep after 100 s (sleepiness %.2f)", s.physics.sleepiness);
    bool seen[7] = {};
    bool sawBubble = false, zDuringDream = false;
    double end = s.t() + 120.0;
    while (s.t() < end) {
        size_t zBefore = countSleepZ(s.physics);
        s.step();
        if (s.physics.dreamKind != DreamKind::None) {
            seen[(int)s.physics.dreamKind] = true;
            if (countSleepZ(s.physics) > zBefore) zDuringDream = true;
            sawBubble |= CatPhysics::dreamAt(s.physics.dreamKind, s.physics.dreamTime).bubble > 0.9f;
        }
    }
    int distinct = 0;
    for (int i = 1; i < 7; ++i) distinct += seen[i] ? 1 : 0;
    CHECK(sawBubble, "no dream bubble in 120 s of deep sleep");
    CHECK(distinct >= 3, "only %d kinds of dream in 120 s", distinct);
    CHECK(!zDuringDream, "sleep Z appeared while a dream bubble was showing");
    s.input();
    s.run(0.3);
    CHECK(s.physics.dreamKind == DreamKind::None, "still dreaming after waking up");

    Sim off;
    off.settings.sleepDreams = false;
    off.input();
    bool dreamt = false;
    double offEnd = off.t() + 160.0;
    while (off.t() < offEnd) { off.step(); dreamt |= off.physics.dreamKind != DreamKind::None; }
    CHECK(!dreamt, "dreamt with sleepDreams off");
}

int main() {
    testStartsWithoutAnyInput();   // first: relies on the clock's epoch
    for (IdleAction a : { IdleAction::Groom, IdleAction::LookAround, IdleAction::Knead, IdleAction::Sneeze, IdleAction::PlayMouse }) {
        testDebugOnly(a);
        testInputInterrupts(a);
    }
    testRandomSchedule();
    testDisabled();
    testWakeGrump();
    testCursorPounce();
    testDreams();
    if (failures) { std::printf("idle scheduler: %d failure(s)\n", failures); return 1; }
    std::printf("PASS: idle scheduler — launch start, per-action timing, random schedule, interrupts, toggles, wake grump, mouse play, cursor pounce, dreams\n");
    return 0;
}
