#pragma once

#include "common.hpp"

// Shared screen-space coordinates for Settings rendering and mouse input.
// Keep these positions synchronized so visible buttons match click areas.
namespace settings_ui {

    inline vec2 center() {
        return { window_width_px / 2.f, window_height_px / 2.f };
    }

    // Larger wooden panel, preserving the original artwork proportions.
    inline vec2 panelSize() {
        return { 1160.f, 532.f };
    }

    // Main Settings menu: Display, Controls, Back.
    inline vec2 homeCenter(int index) {
        return center() + vec2(0.f, -58.f + 100.f * index);
    }

    // Four settings or key-binding rows.
    inline vec2 rowCenter(int index) {
        return center() + vec2(0.f, -85.f + 58.f * index);
    }

    inline vec2 valueCenter(int index) {
        return rowCenter(index) + vec2(177.f, 0.f);
    }

    // Controls navigation and Display back button.
    inline vec2 footerCenter(int index) {
        return center() + vec2((index - 1.5f) * 207.f, 172.f);
    }

    inline vec2 backCenter() {
        return center() + vec2(0.f, 172.f);
    }

    // Shared rectangular hit testing.
    inline bool inside(vec2 c, vec2 size, double x, double y) {
        return x >= c.x - size.x / 2.f &&
            x <= c.x + size.x / 2.f &&
            y >= c.y - size.y / 2.f &&
            y <= c.y + size.y / 2.f;
    }

    inline bool homeClick(int i, double x, double y) {
        return i >= 0 && i < 3 &&
            inside(homeCenter(i), vec2(270.f, 78.f), x, y);
    }

    inline bool valueClick(int i, double x, double y) {
        return i >= 0 && i < 4 &&
            inside(valueCenter(i), vec2(198.f, 59.f), x, y);
    }

    inline bool footerClick(int i, double x, double y) {
        return i >= 0 && i < 4 &&
            inside(footerCenter(i), vec2(155.f, 46.f), x, y);
    }

    inline bool backClick(double x, double y) {
        return inside(backCenter(), vec2(180.f, 53.f), x, y);
    }
}

namespace pause_ui {

    // Three blue buttons inside the pause dialog's pale paper area.
    inline vec2 buttonCenter(int index) {
        return vec2(window_width_px / 2.f, window_height_px / 2.f) +
            vec2((index - 1.f) * 206.f, 55.f);
    }

    inline vec2 spriteSize() {
        return { 191.f, 57.f };
    }

    inline bool containsButton(int index, double x, double y) {
        return index >= 0 && index < 3 &&
            settings_ui::inside(
                buttonCenter(index), vec2(190.f, 55.f), x, y);
    }
}