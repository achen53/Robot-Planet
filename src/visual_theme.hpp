#pragma once
#include "common.hpp"

// The theme is a session-only visual preference, not part of a run.
enum class VisualTheme {
    Classic,
    FoodPlanet
};

namespace visual_theme {
    inline VisualTheme active = VisualTheme::Classic;

    inline bool isFoodPlanet() {
        return active == VisualTheme::FoodPlanet;
    }

    // Text colours for menu panels in both visual themes.
    inline vec3 panelInk() {
        return isFoodPlanet()
            ? vec3(0.30f, 0.20f, 0.12f)
            : vec3(0.90f, 0.94f, 1.f);
    }

    // Text colours for illustrated and Classic buttons.
    inline vec3 buttonInk() {
        return isFoodPlanet()
            ? vec3(0.08f, 0.10f, 0.13f)
            : vec3(0.95f, 0.97f, 1.f);
    }

    // Keep Settings feedback readable against either panel.
    inline vec3 warningInk() {
        return isFoodPlanet()
            ? vec3(0.75f, 0.18f, 0.12f)
            : vec3(1.f, 0.45f, 0.40f);
    }

    inline vec3 successInk() {
        return isFoodPlanet()
            ? vec3(0.18f, 0.50f, 0.28f)
            : vec3(0.40f, 0.90f, 0.60f);
    }

    inline void toggle() {
        active = isFoodPlanet()
            ? VisualTheme::Classic
            : VisualTheme::FoodPlanet;
    }
}