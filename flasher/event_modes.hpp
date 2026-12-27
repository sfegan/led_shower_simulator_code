#pragma once

// Choices offered by the menus for each type of event. The values are saved in
// flash so should not be changed.

enum class PixelMode {
    FIXED    = 0,
    RANDOM   = 1,
    SEQUENCE = 2,  // All pixels that are fitted, in order of cell number, repeatedly
    NEIGHBOR = 3   // One of the eight around the first pixel, for second pixel only
};

// Short form, shown in the menus in place of a fixed pixel
inline const char* short_name(PixelMode mode)
{
    switch(mode) {
    case PixelMode::RANDOM:   return "RND";
    case PixelMode::SEQUENCE: return "SEQ";
    case PixelMode::NEIGHBOR: return "NBR";
    default:                  return "FIX";
    }
}

enum class IntensityMode {
    FIXED  = 0,
    RANDOM = 1,
    SAME   = 2     // As the first pixel, for second pixel only
};

// Short form, shown in the menus in place of a fixed intensity
inline const char* short_name(IntensityMode mode)
{
    switch(mode) {
    case IntensityMode::RANDOM: return "RND";
    case IntensityMode::SAME:   return "SAME";
    default:                    return "FIX";
    }
}
