#pragma once

#include "common.hpp"

// Shared artwork placement and mouse bounds for the two-button dialogs.
namespace dialog_ui {
    inline vec2 panelCenter()
    {
        return { window_width_px / 2.f, window_height_px / 2.f };
    }

    inline vec2 panelSize()
    {
        // The visible wood is 1024 x 468, with 2 transparent pixels per edge.
        return vec2(1028.f, 472.f) * (800.f / 1024.f);
    }

    inline vec2 buttonCenter(int index)
    {
        // Keep both buttons inside the pale panel and above its corner screws.
        return panelCenter() + vec2(index == 0 ? -160.f : 160.f, 50.f);
    }

    inline vec2 buttonSize()
    {
        // Only the visible button is clickable; exclude the transparent border.
        return vec2(512.f, 149.f) * (270.f / 512.f);
    }

    inline vec2 buttonSpriteSize()
    {
        // Draw the full PNG while preserving the artwork's proportions.
        return vec2(516.f, 153.f) * (270.f / 512.f);
    }

    inline bool containsButton(int index, double x, double y)
    {
        const vec2 center = buttonCenter(index);
        const vec2 half = buttonSize() * 0.5f;
        return x >= center.x - half.x && x <= center.x + half.x &&
               y >= center.y - half.y && y <= center.y + half.y;
    }
}
