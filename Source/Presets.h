#pragma once
#include <array>
namespace felino {
struct Preset { const char* name; float lowCut, highCut, comp, bright, width, ceiling; };
// Puntos de partida moderados; el usuario debe ajustarlos a cada mezcla.
inline constexpr std::array<Preset, 15> factory {{
    {"Music Master HD",     20, 18000, 40, 55, 70, -0.5f},
    {"Pop Master",          28, 19000, 42, 58, 66, -0.8f},
    {"Rock Master",         32, 17500, 48, 54, 62, -0.8f},
    {"Dance Master",        27, 19500, 52, 58, 68, -0.7f},
    {"Hip Hop Master",      22, 18000, 46, 52, 58, -0.8f},
    {"Latin Master",        30, 19000, 44, 59, 66, -0.8f},
    {"Vocal Master",        55, 18000, 34, 57, 52, -1.0f},
    {"Classical Master",    20, 22000, 10, 50, 55, -1.0f},
    {"Electronic Master",   24, 20000, 50, 57, 72, -0.7f},
    {"Acoustic Master",     35, 20000, 20, 54, 58, -1.0f},
    {"Warm Master",         28, 15000, 35, 43, 56, -0.8f},
    {"Bright Master",       30, 21000, 36, 66, 62, -0.8f},
    {"Punch Master",        30, 18500, 58, 54, 58, -0.8f},
    {"Smooth Master",       25, 16500, 26, 47, 56, -1.0f},
    {"Professional Master", 25, 20000, 32, 52, 56, -1.0f},
}};
}
