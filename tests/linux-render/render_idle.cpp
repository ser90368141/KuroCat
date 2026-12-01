// Storyboard of the idle actions timeline (offscreen Cairo, no window, no clock).
//   g++ -std=c++17 -O2 -DKUROCAT_SKINSPEC -I linux/src tests/linux-render/render_idle.cpp
//       $(pkg-config --cflags --libs gtk+-3.0 cairo) -o render_idle
//   ./render_idle OUT_DIR [skin.kurocat ...]
//     built-in coats -> groom-black.png, look-black.png, knead-black.png, sneeze-black.png,
//                       wake-black.png, play-black.png, and the same six for orangeWhite
//     each skin      -> <name>-groom.png, <name>-look.png, <name>-knead.png, <name>-sneeze.png,
//                       <name>-wake.png, <name>-play.png
//     dream storyboard -> dream-black.png, dream-orangeWhite.png and <name>-dream.png
//                       (6 dreams x 6 moments grid, t = 0.3 .. 6.6)
// Each sheet is 7 columns of 360 x 320 cells showing t = 0.0 .. in steps:
// groom sheets 27 frames (0.2 s steps, t = 0.0 .. 5.2), look-around sheets 14 frames (0.2 s),
// knead sheets 23 frames (0.2 s, t = 0.0 .. 4.4), sneeze sheets 19 frames (0.1 s, t = 0.0 .. 1.8),
// wake-up grump sheets 28 frames (0.1 s, t = 0.0 .. 2.7), mouse-play sheets 24 frames
// (0.2 s, t = 0.0 .. 4.6).
#include <cstdio>
#include <string>
#include "CatRenderer.hpp"

static constexpr int kCellW = 360, kCellH = 320;
static constexpr int kCols = 7;
static constexpr int kGroomFrames = 27;
static constexpr int kLookFrames = 14;
static constexpr int kKneadFrames = 23;
static constexpr int kSneezeFrames = 19;
static constexpr int kWakeFrames = 28;
static constexpr int kPlayFrames = 24;

// Sets the per-frame state of `p` for time `t`; the common fields are already filled in.
using FrameSetup = void (*)(CatPhysics& p, float t);

static void setupGroom(CatPhysics& p, float t) {
    GroomFrame f = CatPhysics::groomFrameAt(t);
    p.idlePose = CatPhysics::groomPose(f);
    p.groomTongue = f.tongue;
    p.groomEyeCloseNear = f.eyeCloseNear;
    p.groomEyeCloseFar = f.eyeCloseFar;
    p.rightPawGrooming = f.pawLift > 0.001f;
    Pt paw = p.groomPawTarget(f);
    p.rightPaw.x.value = paw.x;
    p.rightPaw.y.value = paw.y;
    p.headYaw.value = f.headYaw * f.amount;
    p.headPitch.value = f.headPitch * f.amount;
    p.headTilt.value = f.headTilt * f.amount;
    p.eyeGaze.x.value = 0.25f * f.amount;
    p.eyeGaze.y.value = 0.80f * f.amount;
}

static void setupLookAround(CatPhysics& p, float t) {
    IdlePose pose = CatPhysics::lookAroundAt(t, 1.0f);
    p.idlePose = pose;
    p.headYaw.value = pose.headYaw * pose.amount;
    p.headPitch.value = pose.headPitch * pose.amount;
    p.headTilt.value = pose.headTilt * pose.amount;
    p.eyeGaze.x.value = pose.gazeX * pose.amount;
    p.eyeGaze.y.value = pose.gazeY * pose.amount;
    p.earFold.value = pose.earFold * pose.amount;
    p.pupilScale.value = 1.0f + (pose.pupil - 1.0f) * pose.amount;
}

static void setupKnead(CatPhysics& p, float t) {
    KneadFrame f = CatPhysics::kneadFrameAt(t);
    IdlePose pose = CatPhysics::kneadPose(f);
    p.idlePose = pose;
    p.headPitch.value = pose.headPitch * pose.amount;
    p.eyeGaze.x.value = pose.gazeX * pose.amount;
    p.eyeGaze.y.value = pose.gazeY * pose.amount;
    p.earFold.value = pose.earFold * pose.amount;
    p.headOffsetY.value = 3.5f * pose.amount;   // typing-pose head drop
    p.leftPaw.x.value = f.leftPaw.x;
    p.leftPaw.y.value = f.leftPaw.y;
    p.rightPaw.x.value = f.rightPaw.x;
    p.rightPaw.y.value = f.rightPaw.y;
    p.leftPawTyping = p.rightPawTyping = pose.amount > 0.01f;
    if (f.leftKey != PhysicalKey::None) p.keyGlow[f.leftKey] = 1.0f;
    if (f.rightKey != PhysicalKey::None) p.keyGlow[f.rightKey] = 1.0f;
}

static void setupSneeze(CatPhysics& p, float t) {
    IdlePose pose = CatPhysics::sneezePose(t);
    p.idlePose = pose;
    p.headYaw.value = pose.headYaw * pose.amount;
    p.headPitch.value = pose.headPitch * pose.amount;
    p.headTilt.value = pose.headTilt * pose.amount;
    p.eyeGaze.y.value = pose.gazeY * pose.amount;
    p.earFold.value = pose.earFold * pose.amount;
    p.yawnAmount = CatPhysics::sneezeMouth(t);
}

static void setupWakeGrump(CatPhysics& p, float t) {
    WakeGrumpFrame g = CatPhysics::wakeGrumpAt(t);
    const IdlePose& pose = g.pose;
    p.idlePose = pose;
    p.headPitch.value = pose.headPitch * pose.amount;
    p.earFold.value = pose.earFold * pose.amount;
    p.pupilScale.value = 1.0f + (pose.pupil - 1.0f) * pose.amount;
    p.angerIntensity.value = pose.amount;
    p.tailFlick.x.value = g.tail.x;
    p.tailFlick.y.value = g.tail.y;
    p.tailThumpFlash = g.flash;
}

static void setupPlayMouse(CatPhysics& p, float t) {
    PlayMouseFrame f = CatPhysics::playMouseAt(t);
    const IdlePose& pose = f.pose;
    p.idlePose = pose;
    p.headYaw.value = pose.headYaw * pose.amount;
    p.headPitch.value = pose.headPitch * pose.amount;
    p.eyeGaze.x.value = pose.gazeX * pose.amount;
    p.eyeGaze.y.value = pose.gazeY * pose.amount;
    p.earFold.value = pose.earFold * pose.amount;
    p.pupilScale.value = 1.0f + (pose.pupil - 1.0f) * pose.amount;
    p.mouseOffset.x.value = f.mouse.x;
    p.mouseOffset.y.value = f.mouse.y;
    Pt mouse = { CatPhysics::MouseBaseCenter.x + f.mouse.x, CatPhysics::MouseBaseCenter.y + f.mouse.y };
    Pt onMouse = { mouse.x + 2.0f, mouse.y - 3.0f - f.hover };
    p.leftPaw.x.value = CatPhysics::LeftPawRest.x + (onMouse.x - CatPhysics::LeftPawRest.x) * f.reach;
    p.leftPaw.y.value = CatPhysics::LeftPawRest.y + (onMouse.y - CatPhysics::LeftPawRest.y) * f.reach;
    p.leftPawOnMouse = f.reach > 0.5f;
    p.mousePressLeft.value = f.tap >= 0 ? 1.0f : 0.0f;
}

static void drawFrame(cairo_t* cr, float t, FrameSetup setup, const CatSettings& settings, const SkinSpec& skin) {
    CatPhysics p;
    p.time = 0.7f;
    p.tailPhase = 0.9f;
    setup(p, t);
    CatRenderer::draw(cr, p, settings, skin);
}

static bool renderSheet(const std::string& path, int frames, FrameSetup setup,
                        const CatSettings& settings, const SkinSpec& skin, double step = 0.2) {
    const int rows = (frames + kCols - 1) / kCols;
    const int w = kCols * kCellW, h = rows * kCellH;
    cairo_surface_t* s = cairo_image_surface_create(CAIRO_FORMAT_ARGB32, w, h);
    cairo_t* cr = cairo_create(s);
    cairo_set_source_rgb(cr, 0.82, 0.82, 0.82);
    cairo_paint(cr);
    cairo_select_font_face(cr, "sans", CAIRO_FONT_SLANT_NORMAL, CAIRO_FONT_WEIGHT_NORMAL);
    cairo_set_font_size(cr, 12.0);
    for (int i = 0; i < frames; ++i) {
        const double t = i * step; // from the integer index to avoid float drift
        const int col = i % kCols, row = i / kCols;
        const double x0 = col * kCellW, y0 = row * kCellH;
        cairo_save(cr);
        cairo_translate(cr, x0, y0);
        cairo_rectangle(cr, 0, 0, kCellW, kCellH);
        cairo_clip(cr);
        drawFrame(cr, (float)t, setup, settings, skin);
        cairo_restore(cr);

        char label[16];
        std::snprintf(label, sizeof label, "t=%.1f", t);
        cairo_set_source_rgb(cr, 0.10, 0.10, 0.10);
        cairo_move_to(cr, x0 + 6.0, y0 + 14.0);
        cairo_show_text(cr, label);
    }
    cairo_destroy(cr);
    cairo_surface_flush(s);
    cairo_status_t st = cairo_surface_write_to_png(s, path.c_str());
    cairo_surface_destroy(s);
    return st == CAIRO_STATUS_SUCCESS;
}

// Dream storyboard: rows are dreams, columns are moments of the dream.
static constexpr int kDreamCols = 6;
static constexpr double kDreamTimes[kDreamCols] = {0.3, 0.9, 2.0, 3.5, 5.0, 6.6};
static const DreamKind kDreamKinds[] = {DreamKind::Fish, DreamKind::Mouse, DreamKind::Butterfly,
                                        DreamKind::Yarn, DreamKind::Food, DreamKind::Vacuum};
static const char* const kDreamNames[] = {"fish", "mouse", "butterfly", "yarn", "food", "vacuum"};

static void setupDream(CatPhysics& p, DreamKind kind, float t) {
    DreamFrame f = CatPhysics::dreamAt(kind, t);
    p.sleepiness = 1.0f;
    p.lieIntensity.value = 1.0f;
    p.headPitch.value = 0.3f;
    p.earFold.value = 0.25f + f.earFold;
    p.earTwitch.value = f.earTwitch;
    p.dreamKind = kind;
    p.dreamTime = t;
    p.yawnAmount = f.mouth;
    p.groomTongue = f.tongue;
    p.sleepTailTwitch = f.tailTwitch;
    p.droolAmount = f.drool;
}

static bool renderDreamSheet(const std::string& path, const CatSettings& settings, const SkinSpec& skin) {
    constexpr int rows = (int)(sizeof kDreamKinds / sizeof kDreamKinds[0]);
    const int w = kDreamCols * kCellW, h = rows * kCellH;
    cairo_surface_t* s = cairo_image_surface_create(CAIRO_FORMAT_ARGB32, w, h);
    cairo_t* cr = cairo_create(s);
    cairo_set_source_rgb(cr, 0.82, 0.82, 0.82);
    cairo_paint(cr);
    cairo_select_font_face(cr, "sans", CAIRO_FONT_SLANT_NORMAL, CAIRO_FONT_WEIGHT_NORMAL);
    cairo_set_font_size(cr, 12.0);
    for (int row = 0; row < rows; ++row) {
        for (int col = 0; col < kDreamCols; ++col) {
            const double t = kDreamTimes[col];
            const double x0 = col * kCellW, y0 = row * kCellH;
            cairo_save(cr);
            cairo_translate(cr, x0, y0);
            cairo_rectangle(cr, 0, 0, kCellW, kCellH);
            cairo_clip(cr);
            CatPhysics p;
            p.time = 0.7f;
            p.tailPhase = 0.9f;
            setupDream(p, kDreamKinds[row], (float)t);
            CatRenderer::draw(cr, p, settings, skin);
            cairo_restore(cr);

            char label[32];
            std::snprintf(label, sizeof label, "%s t=%.1f", kDreamNames[row], t);
            cairo_set_source_rgb(cr, 0.10, 0.10, 0.10);
            cairo_move_to(cr, x0 + 6.0, y0 + 14.0);
            cairo_show_text(cr, label);
        }
    }
    cairo_destroy(cr);
    cairo_surface_flush(s);
    cairo_status_t st = cairo_surface_write_to_png(s, path.c_str());
    cairo_surface_destroy(s);
    return st == CAIRO_STATUS_SUCCESS;
}

// File-name stem of a skin path: "dir/siamese.kurocat" -> "siamese".
static std::string skinName(const std::string& path) {
    std::string name = path.substr(path.find_last_of('/') == std::string::npos ? 0 : path.find_last_of('/') + 1);
    const std::string ext = ".kurocat";
    if (name.size() > ext.size() && name.compare(name.size() - ext.size(), ext.size(), ext) == 0)
        name.resize(name.size() - ext.size());
    return name;
}

int main(int argc, char** argv) {
    if (argc < 2) { std::fprintf(stderr, "usage: %s OUT_DIR [skin.kurocat ...]\n", argv[0]); return 2; }
    std::string out = argv[1];

    CatSettings settings;
    settings.showKeyLegends = false;

    // Black coat with its built-in eye colour (same mapping as render_poses.cpp).
    settings.coatTheme = CatCoatTheme::ClassicBlack;
    settings.eyeTheme = EyeColorTheme::NeonChartreuse;
    if (!renderSheet(out + "/groom-black.png", kGroomFrames, setupGroom, settings, builtInSkin(CatCoatTheme::ClassicBlack))) return 1;
    if (!renderSheet(out + "/look-black.png", kLookFrames, setupLookAround, settings, builtInSkin(CatCoatTheme::ClassicBlack))) return 1;
    if (!renderSheet(out + "/knead-black.png", kKneadFrames, setupKnead, settings, builtInSkin(CatCoatTheme::ClassicBlack))) return 1;
    if (!renderSheet(out + "/sneeze-black.png", kSneezeFrames, setupSneeze, settings, builtInSkin(CatCoatTheme::ClassicBlack), 0.1)) return 1;
    if (!renderSheet(out + "/wake-black.png", kWakeFrames, setupWakeGrump, settings, builtInSkin(CatCoatTheme::ClassicBlack), 0.1)) return 1;
    if (!renderSheet(out + "/play-black.png", kPlayFrames, setupPlayMouse, settings, builtInSkin(CatCoatTheme::ClassicBlack))) return 1;

    settings.coatTheme = CatCoatTheme::OrangeWhite;
    settings.eyeTheme = EyeColorTheme::ReferenceHazel;
    if (!renderSheet(out + "/groom-orangeWhite.png", kGroomFrames, setupGroom, settings, builtInSkin(CatCoatTheme::OrangeWhite))) return 1;
    if (!renderSheet(out + "/look-orangeWhite.png", kLookFrames, setupLookAround, settings, builtInSkin(CatCoatTheme::OrangeWhite))) return 1;
    if (!renderSheet(out + "/knead-orangeWhite.png", kKneadFrames, setupKnead, settings, builtInSkin(CatCoatTheme::OrangeWhite))) return 1;
    if (!renderSheet(out + "/sneeze-orangeWhite.png", kSneezeFrames, setupSneeze, settings, builtInSkin(CatCoatTheme::OrangeWhite), 0.1)) return 1;
    if (!renderSheet(out + "/wake-orangeWhite.png", kWakeFrames, setupWakeGrump, settings, builtInSkin(CatCoatTheme::OrangeWhite), 0.1)) return 1;
    if (!renderSheet(out + "/play-orangeWhite.png", kPlayFrames, setupPlayMouse, settings, builtInSkin(CatCoatTheme::OrangeWhite))) return 1;

    // Dream storyboards: black coat, then orange-white (same settings as above).
    settings.coatTheme = CatCoatTheme::ClassicBlack;
    settings.eyeTheme = EyeColorTheme::NeonChartreuse;
    if (!renderDreamSheet(out + "/dream-black.png", settings, builtInSkin(CatCoatTheme::ClassicBlack))) return 1;
    settings.coatTheme = CatCoatTheme::OrangeWhite;
    settings.eyeTheme = EyeColorTheme::ReferenceHazel;
    if (!renderDreamSheet(out + "/dream-orangeWhite.png", settings, builtInSkin(CatCoatTheme::OrangeWhite))) return 1;

    // Extra skins from the command line, all with soft amber eyes.
    for (int i = 2; i < argc; ++i) {
        SkinSpec skin;
        std::string error;
        if (!SkinSpec::loadFile(argv[i], skin, error)) {
            std::fprintf(stderr, "skin rejected: %s: %s\n", argv[i], error.c_str());
            return 1;
        }
        const std::string name = skinName(argv[i]);
        CatSettings skinSettings;
        skinSettings.showKeyLegends = false;
        skinSettings.eyeTheme = EyeColorTheme::SoftAmber;
        if (!renderSheet(out + "/" + name + "-groom.png", kGroomFrames, setupGroom, skinSettings, skin)) return 1;
        if (!renderSheet(out + "/" + name + "-look.png", kLookFrames, setupLookAround, skinSettings, skin)) return 1;
        if (!renderSheet(out + "/" + name + "-knead.png", kKneadFrames, setupKnead, skinSettings, skin)) return 1;
        if (!renderSheet(out + "/" + name + "-sneeze.png", kSneezeFrames, setupSneeze, skinSettings, skin, 0.1)) return 1;
        if (!renderSheet(out + "/" + name + "-wake.png", kWakeFrames, setupWakeGrump, skinSettings, skin, 0.1)) return 1;
        if (!renderSheet(out + "/" + name + "-play.png", kPlayFrames, setupPlayMouse, skinSettings, skin)) return 1;
        if (!renderDreamSheet(out + "/" + name + "-dream.png", skinSettings, skin)) return 1;
    }

    std::printf("rendered groom (%d frames), look-around (%d frames), knead (%d frames), sneeze (%d frames), "
                "wake-up grump (%d frames) and mouse-play (%d frames) sheets into %s, plus %d custom skin(s)\n",
                kGroomFrames, kLookFrames, kKneadFrames, kSneezeFrames, kWakeFrames, kPlayFrames, out.c_str(), argc - 2);
    return 0;
}
