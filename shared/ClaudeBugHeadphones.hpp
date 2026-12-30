#pragma once
#include <algorithm>
#include <cmath>
#include "Rig.hpp"

// Pixel headphones and notes of the Claude Bug, as rectangles relative to the shell centre.
// Sources/CatRenderer.swift mirrors them (drawClaudeBugHeadphones); keep both in step.
namespace claude_bug {

enum class HeadphoneInk { Cushion, Body, Light, Accent };

// fill(x, y, width, height, ink, alpha)
template <class Fill>
void drawHeadphones(float musicIntensity, float musicPhase, Fill fill) {
    using namespace kurorig;
    const float t = std::clamp(musicIntensity, 0.0f, 1.0f);
    const float pop = t * t * (3 - 2 * t);
    if (pop < 0.01f) return;
    const float px = ClaudeBugHeadphonePixel;
    const float drop = (pop - 1) * ClaudeBugHeadphoneDrop;
    const float side = ClaudeBugShellHalfWidth;
    const float top = -ClaudeBugShellHalfHeight;
    const float cupTop = ClaudeBugHeadphoneCupTop, cupW = ClaudeBugHeadphoneCupWidth, cupH = ClaudeBugHeadphoneCupHeight;
    auto part = [&](float x, float y, float w, float h, HeadphoneInk ink, float alpha = 1.0f) {
        fill(x, y + drop, w, h, ink, alpha * pop);
    };
    auto mirrored = [&](float x, float y, float w, float h, HeadphoneInk ink, float alpha = 1.0f) {
        part(x, y, w, h, ink, alpha);
        part(-x - w, y, w, h, ink, alpha);
    };

    // Band: a flat bar over the shell that steps down to the cups. Parts overlap to hide scaling seams.
    part(-side + 2 * px, top - 4 * px, 2 * side - 4 * px, 2 * px, HeadphoneInk::Body);
    part(-side + 2 * px, top - 4 * px, 2 * side - 4 * px, px, HeadphoneInk::Light);
    mirrored(side - 3 * px, top - 3 * px, 4 * px, 2 * px, HeadphoneInk::Body);
    mirrored(side, top - 2 * px, 2 * px, cupTop - top + 3 * px, HeadphoneInk::Body);
    // Cups: cushion against the shell, housing, and a light that pulses with the beat.
    mirrored(side - px, cupTop + px, 2 * px, cupH - 2 * px, HeadphoneInk::Cushion);
    mirrored(side, cupTop, cupW, cupH, HeadphoneInk::Body);
    mirrored(side, cupTop, cupW, px, HeadphoneInk::Light);
    const float beat = std::sin(musicPhase);
    mirrored(side + cupW / 2 - px / 2, cupTop + 2 * px, px, cupH - 4 * px, HeadphoneInk::Accent, 0.6f + 0.4f * beat * beat);

    // Notes drifting up from the cups.
    struct Note { float side, offset; bool twin; };
    for (const Note& note : {Note{-1, 0.0f, false}, Note{1, 0.36f, true}, Note{-1, 0.68f, true}}) {
        const float raw = std::fmod(musicPhase * 0.14f + note.offset, 1.0f);
        const float cycle = raw < 0 ? raw + 1 : raw;
        const float alpha = std::min(1.0f, cycle / 0.18f) * std::min(1.0f, (1 - cycle) / 0.26f);
        if (alpha < 0.03f) continue;
        const float dot = px * 0.625f;
        const float x = note.side * (side + cupW + 3 * px) + std::sin(cycle * 6.2832f + note.offset * 4) * 5.5f
                      - (note.twin ? 3.5f : 2.0f) * dot;
        const float y = cupTop - 2 * px - cycle * 44.0f;
        auto dots = [&](float col, float row, float cols, float rows) {
            part(x + col * dot, y + row * dot, cols * dot, rows * dot, HeadphoneInk::Accent, alpha);
        };
        dots(0, 3, 3, 2);                          // head
        dots(2, 0.5f, 1, 3);                       // stem
        dots(2, 0, note.twin ? 5.0f : 2.0f, 1);    // beam or flag
        if (note.twin) {
            dots(4, 3, 3, 2);
            dots(6, 0.5f, 1, 3);
        }
    }
}

inline unsigned headphoneColor(HeadphoneInk ink) {
    return ink == HeadphoneInk::Cushion ? 0xA9573D : ink == HeadphoneInk::Light ? 0x6B5F57 : 0x3A322D;
}

} // namespace claude_bug
