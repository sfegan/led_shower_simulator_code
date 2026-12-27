#pragma once

// Choices offered by the menus for each type of event. The values are saved in
// flash so should not be changed.

enum class PixelMode {
    FIXED    = 0,
    RANDOM   = 1,
    SEQUENCE = 2,  // All pixels that are fitted, in order of cell number, repeatedly
    NEIGHBOR = 3   // One of the eight around the first pixel, for second pixel only
};

inline const char* mode_name(PixelMode mode)
{
    switch(mode) {
    case PixelMode::RANDOM:   return "random";
    case PixelMode::SEQUENCE: return "sequence";
    case PixelMode::NEIGHBOR: return "neighbor";
    default:                  return "fixed";
    }
}

enum class IntensityMode {
    FIXED  = 0,
    RANDOM = 1,
    SAME   = 2     // As the first pixel, for second pixel only
};

inline const char* mode_name(IntensityMode mode)
{
    switch(mode) {
    case IntensityMode::RANDOM: return "random";
    case IntensityMode::SAME:   return "same";
    default:                    return "fixed";
    }
}
