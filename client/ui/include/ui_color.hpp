#pragma once

#include "raylib.h"

namespace UIColors {
    // Global
    inline constexpr Color Background  = {247, 244, 235, 255};
    inline constexpr Color Text        = {51, 67, 74, 255};

    // Buttons
    inline constexpr Color ButtonText  = {36, 54, 59, 255};
    inline constexpr Color RedButtonText = {51, 47, 49, 255};

    // Input
    inline constexpr Color Placeholder = {139, 158, 160, 255};

    // Characters
    inline constexpr Color Coral = {217, 130, 123, 255};
    inline constexpr Color Honey = {221, 187, 112, 255};
    inline constexpr Color Sage = {144, 185, 141, 255};
    inline constexpr Color Mist = {120, 172, 188, 255};
    inline constexpr Color CoralBackground = {250, 240, 237, 255}; // #FAF0ED
    inline constexpr Color HoneyBackground = {250, 245, 231, 255}; // #FAF5E7
    inline constexpr Color SageBackground = {240, 245, 235, 255};  // #F0F5EB
    inline constexpr Color MistBackground = {237, 245, 247, 255};  // #EDF5F7

    // Minimap: character colors above; hidden remote players have no marker.
    inline constexpr Color MinimapGrass = {184, 195, 147, 255};
    inline constexpr Color MinimapWall = {156, 172, 177, 255};
    inline constexpr Color MinimapBox = {201, 157, 121, 255};

    // Status
    inline constexpr Color LocalPlayer = {240, 212, 128, 255}; // #F0D480
    inline constexpr Color Ready       = {143, 182, 139, 255};
    inline constexpr Color TimerWarning = {200, 169, 87, 255}; // #C8A957
    inline constexpr Color TimerExpired = {184, 94, 91, 255}; // #B85E5B
    inline constexpr Color NotReady    = {230, 193, 188, 255};
    inline constexpr Color PlayerTag = {185, 211, 212, 255}; // #B9D3D4
    inline constexpr Color Unconfirmed = {216, 228, 212, 255}; // #D8E4D4
    inline constexpr Color Empty       = {204, 219, 216, 255};
    inline constexpr Color Panel       = {228, 238, 238, 255};
    inline constexpr Color SecondaryText = {82, 113, 118, 255};
    inline constexpr Color WaitingText = {99, 119, 122, 255}; // #63777A
    inline constexpr Color Error       = {152, 63, 62, 255};
}
