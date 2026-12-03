#pragma once

#include <algorithm>
#include "common.hpp"
#include "visual_theme.hpp"

namespace preparation_ui {
    constexpr float artwork_scale = 0.42f;

    inline vec2 panelSize()
    {
        return vec2(2552.f, 1854.f) * artwork_scale;
    }

    inline vec2 panelCenter()
    {
        const vec2 window_center = { window_width_px / 2.f, window_height_px / 2.f };
        return window_center + vec2(-8.5f, -26.5f) * artwork_scale;
    }

    inline vec2 fromArtwork(vec2 point)
    {
        return panelCenter() - panelSize() * 0.5f + point * artwork_scale;
    }

    struct SpritePlacement {
        vec2 position;
        vec2 size;
    };

    // Fit the visible art while preserving its aspect ratio and original canvas.
    inline SpritePlacement fitArtwork(vec2 canvas_size, vec2 art_min, vec2 art_max,
        vec2 target_center, vec2 target_size)
    {
        const vec2 art_size = art_max - art_min;
        const float scale = std::min(target_size.x / art_size.x,
                                     target_size.y / art_size.y);
        const vec2 art_center = (art_min + art_max) * 0.5f;
        return {
            target_center + (canvas_size * 0.5f - art_center) * scale,
            canvas_size * scale
        };
    }

    // Center the playable robot in the left section.
    inline vec2 robotCardCenter()
    {
        return fromArtwork({ 820.f, 970.f });
    }

    // Fit the wooden card within the available space.
    inline SpritePlacement robotCard()
    {
        return fitArtwork(
            { 1276.f, 927.f },
            { 268.f, 176.f },
            { 960.f, 765.f },
            robotCardCenter(),
            vec2(600.f, 510.f) * artwork_scale
        );
    }

    // Leave enough padding around the robot portrait.
    inline SpritePlacement robotPortrait()
    {
        return fitArtwork(
            { 1300.f, 1273.f },
            { 84.f, 149.f },
            { 1219.f, 1065.f },
            robotCardCenter(),
            vec2(450.f, 360.f) * artwork_scale
        );
    }

    // Center the status label below the portrait.
    inline vec2 robotLabelCenter()
    {
        return fromArtwork({ 820.f, 1300.f });
    }

    // Each theme uses its own Begin Run button layout.
    inline vec2 beginRunCenter()
    {
        if (visual_theme::isFoodPlanet())
            return fromArtwork({ 1584.f, 1201.f });

        // Original M4 button position.
        return {
            window_width_px / 2.f,
            window_height_px / 2.f + 178.f
        };
    }

    inline vec2 beginRunSize()
    {
        if (visual_theme::isFoodPlanet()) {
            // Dimensions of the illustrated green button.
            return vec2(616.f, 122.f) * artwork_scale;
        }

        // Original M4 rectangular button.
        return { 300.f, 65.f };
    }
    inline bool containsBeginRun(double x, double y)
    {
        const vec2 center = beginRunCenter();
        const vec2 half_size = beginRunSize() * 0.5f;
        return x >= center.x - half_size.x && x <= center.x + half_size.x &&
               y >= center.y - half_size.y && y <= center.y + half_size.y;
    }
}
