// Storyboard of the idle-grooming timeline (offscreen Cairo, no window, no clock).
//   g++ -std=c++17 -O2 -DKUROCAT_SKINSPEC -I linux/src tests/linux-render/render_groom.cpp
//       $(pkg-config --cflags --libs gtk+-3.0 cairo) -o render_groom
//   ./render_groom OUT_DIR   -> groom-black.png, groom-orangeWhite.png
// Each sheet is 7 x 4 cells of 360 x 320 showing t = 0.0 .. 5.2 s in 0.2 s steps.
#include <cstdio>
#include <string>
#include "CatRenderer.hpp"

static constexpr int kCellW = 360, kCellH = 320;
static constexpr int kCols = 7, kRows = 4;
static constexpr int kFrames = 27;

static void drawFrame(cairo_t* cr, float t, const CatSettings& settings, const SkinSpec& skin) {
    GroomFrame f = CatPhysics::groomFrameAt(t);
    CatPhysics p;
    p.time = 0.7f;
    p.tailPhase = 0.9f;
    p.groomAmount = f.amount;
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
    CatRenderer::draw(cr, p, settings, skin);
}

static bool renderSheet(const std::string& path, const CatSettings& settings, const SkinSpec& skin) {
    const int w = kCols * kCellW, h = kRows * kCellH;
    cairo_surface_t* s = cairo_image_surface_create(CAIRO_FORMAT_ARGB32, w, h);
    cairo_t* cr = cairo_create(s);
    cairo_set_source_rgb(cr, 0.82, 0.82, 0.82);
    cairo_paint(cr);
    cairo_select_font_face(cr, "sans", CAIRO_FONT_SLANT_NORMAL, CAIRO_FONT_WEIGHT_NORMAL);
    cairo_set_font_size(cr, 12.0);
    for (int i = 0; i < kFrames; ++i) {
        const double t = i * 0.2; // from the integer index to avoid float drift
        const int col = i % kCols, row = i / kCols;
        const double x0 = col * kCellW, y0 = row * kCellH;
        cairo_save(cr);
        cairo_translate(cr, x0, y0);
        cairo_rectangle(cr, 0, 0, kCellW, kCellH);
        cairo_clip(cr);
        drawFrame(cr, (float)t, settings, skin);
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

int main(int argc, char** argv) {
    if (argc < 2) { std::fprintf(stderr, "usage: %s OUT_DIR\n", argv[0]); return 2; }
    std::string out = argv[1];

    CatSettings settings;
    settings.showKeyLegends = false;

    // Black coat with its built-in eye colour (same mapping as render_poses.cpp).
    settings.coatTheme = CatCoatTheme::ClassicBlack;
    settings.eyeTheme = EyeColorTheme::NeonChartreuse;
    if (!renderSheet(out + "/groom-black.png", settings, builtInSkin(CatCoatTheme::ClassicBlack))) return 1;

    settings.coatTheme = CatCoatTheme::OrangeWhite;
    settings.eyeTheme = EyeColorTheme::ReferenceHazel;
    if (!renderSheet(out + "/groom-orangeWhite.png", settings, builtInSkin(CatCoatTheme::OrangeWhite))) return 1;

    std::printf("rendered %d frames x 2 sheets into %s\n", kFrames, out.c_str());
    return 0;
}
