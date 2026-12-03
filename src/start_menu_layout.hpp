#pragma once

#include <array>
#include <cassert>

#include "common.hpp"
#include "visual_theme.hpp"

// The complete start-menu image is 2048 x 1152.
// Store its button positions in source pixels so drawing and input agree.
namespace start_menu_ui {
    constexpr float ARTWORK_WIDTH = 2048.f;
    constexpr float ARTWORK_HEIGHT = 1152.f;

    struct ButtonLayout {
        float left;
        float top;
        float right;
        float bottom;
        float label_x;
        float label_y;
    };

    // Click bounds sit just inside the blue frames.
    // Label centres sit in the pale writing areas, below the blue headers.
    constexpr std::array<ButtonLayout, 3> BUTTONS = { {
        { 310.f, 562.f, 622.f, 648.f, 465.5f, 612.5f }, // Start
        { 310.f, 670.f, 622.f, 756.f, 465.5f, 721.f },   // Settings
        { 310.f, 782.f, 622.f, 868.f, 465.5f, 833.f }    // Quit
    } };

    inline vec2 fromArtwork(vec2 point)
    {
        return {
            point.x * window_width_px / ARTWORK_WIDTH,
            point.y * window_height_px / ARTWORK_HEIGHT
        };
    }

    // The image fills the logical game window.
    // The artwork and logical game canvas share a 16:9 aspect ratio.
    inline vec2 panelCenter()
    {
        return { window_width_px / 2.f, window_height_px / 2.f };
    }

    inline vec2 panelSize()
    {
        return { float(window_width_px), float(window_height_px) };
    }

    // Keep the original M4 menu geometry in logical screen coordinates.
    inline vec2 classicButtonCenter(int index) {
        return panelCenter() + vec2(0.f, -45.f + 90.f * index);
    }

    inline vec2 classicButtonSize() {
        return { 300.f, 70.f };
    }

    // The Easter egg sits outside the menu buttons in both themes.
    inline vec2 themeIconCenter() {
        return { window_width_px - 48.f, window_height_px - 48.f };
    }

    // Hide the lower half of the icon below the screen.
    inline vec2 themeIconHiddenCenter() {
        return { window_width_px - 48.f, (float)window_height_px };
    }

    inline vec2 themeIconSize() {
        return { 64.f, 64.f };
    }

    // Keep a fixed hover area covering both icon positions.
    // This prevents flickering when the icon moves under the cursor.
    inline bool containsThemeIcon(double x, double y) {
        const vec2 center = themeIconCenter();
        const vec2 half = themeIconSize() * 0.5f;

        return x >= center.x - half.x &&
            x <= center.x + half.x &&
            y >= center.y - half.y &&
            y <= window_height_px;
    }

    inline vec2 labelCenter(int index)
    {
        assert(index >= 0 && index < static_cast<int>(BUTTONS.size()));

        const ButtonLayout& button = BUTTONS[index];
        return fromArtwork({ button.label_x, button.label_y });
    }

    inline bool containsButton(int index, double x, double y)
    {
        if (index < 0 || index >= static_cast<int>(BUTTONS.size()))
            return false;

        // Classic buttons use M4 bounds; Food Planet uses artwork bounds.
        if (!visual_theme::isFoodPlanet()) {
            const vec2 center = classicButtonCenter(index);
            const vec2 half = classicButtonSize() * 0.5f;

            return x >= center.x - half.x &&
                x <= center.x + half.x &&
                y >= center.y - half.y &&
                y <= center.y + half.y;
        }

        const ButtonLayout& button = BUTTONS[index];
        const vec2 top_left = fromArtwork({ button.left, button.top });
        const vec2 bottom_right = fromArtwork({ button.right, button.bottom });

        return x >= top_left.x && x <= bottom_right.x &&
            y >= top_left.y && y <= bottom_right.y;
    }
}