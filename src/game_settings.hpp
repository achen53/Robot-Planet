#pragma once

// Settings owned by the game, not by a particular menu or ECS entity.
// Kept header-only so no additional .cpp needs to be added to CMake.
#include "common.hpp"
#include <array>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <string>
#include <system_error>

// Escape, Enter, Space, F, F11, V and the debug F9 remain reserved.
// Shooting and abilities remain on the two mouse buttons for now.
enum class ControlAction : std::size_t {
    Up, Down, Left, Right, Interact, Map, Restart, SwapWeapon, Count
};

enum class SettingsPage { Home, Display, Controls };

class GameSettings {
public:
    static constexpr std::size_t action_count =
        static_cast<std::size_t>(ControlAction::Count);

    const std::array<int, action_count> defaults = {
        GLFW_KEY_W, GLFW_KEY_S, GLFW_KEY_A, GLFW_KEY_D,
        GLFW_KEY_E, GLFW_KEY_M, GLFW_KEY_R, GLFW_KEY_Q
    };

    std::array<int, action_count> keys = defaults;
    bool show_fps = true;
    bool vsync = true;
    bool fullscreen = false;
    int fps_limit = 0; // 0 means unlimited, subject to VSync.

    // Transient UI state. These are intentionally not saved.
    SettingsPage page = SettingsPage::Home;
    bool opened_from_pause = false;
    int control_page = 0;
    int awaiting_key = -1;
    std::string message;

    static constexpr std::array<int, 5> fps_options = {
        30, 60, 120, 144, 0
    };

    int key(ControlAction action) const {
        return keys[static_cast<std::size_t>(action)];
    }

    bool matches(ControlAction action, int key_code) const {
        return key(action) == key_code;
    }

    bool pressed(GLFWwindow* window, ControlAction action) const {
        return glfwGetKey(window, key(action)) == GLFW_PRESS;
    }

    static const char* actionName(std::size_t i) {
        static constexpr std::array<const char*, action_count> names = {
            "MOVE UP", "MOVE DOWN", "MOVE LEFT", "MOVE RIGHT",
            "INTERACT", "MAP", "RESTART", "SWAP WEAPON"
        };
        return i < action_count ? names[i] : "UNKNOWN";
    }

    static std::string keyName(int key_code) {
        if (key_code >= GLFW_KEY_A && key_code <= GLFW_KEY_Z)
            return std::string(1, static_cast<char>('A' + key_code - GLFW_KEY_A));
        if (key_code >= GLFW_KEY_0 && key_code <= GLFW_KEY_9)
            return std::string(1, static_cast<char>('0' + key_code - GLFW_KEY_0));
        if (key_code >= GLFW_KEY_F1 && key_code <= GLFW_KEY_F12)
            return "F" + std::to_string(1 + key_code - GLFW_KEY_F1);
        switch (key_code) {
        case GLFW_KEY_UP: return "UP";
        case GLFW_KEY_DOWN: return "DOWN";
        case GLFW_KEY_LEFT: return "LEFT";
        case GLFW_KEY_RIGHT: return "RIGHT";
        default: return "KEY";
        }
    }

    static bool validBindableKey(int k) {
        if (k == GLFW_KEY_ESCAPE || k == GLFW_KEY_ENTER ||
            k == GLFW_KEY_KP_ENTER || k == GLFW_KEY_SPACE ||
            k == GLFW_KEY_F || k == GLFW_KEY_V ||
            k == GLFW_KEY_F11 || k == GLFW_KEY_F9)
            return false;
        return (k >= GLFW_KEY_A && k <= GLFW_KEY_Z) ||
            (k >= GLFW_KEY_0 && k <= GLFW_KEY_9) ||
            (k >= GLFW_KEY_F1 && k <= GLFW_KEY_F12) ||
            k == GLFW_KEY_UP || k == GLFW_KEY_DOWN ||
            k == GLFW_KEY_LEFT || k == GLFW_KEY_RIGHT;
    }

    void open(bool from_pause) {
        opened_from_pause = from_pause;
        page = SettingsPage::Home;
        control_page = 0;
        awaiting_key = -1;
        message.clear();
    }

    bool bind(std::size_t index, int next_key) {
        if (index >= action_count || !validBindableKey(next_key)) {
            message = "KEY RESERVED";
            return false;
        }
        for (std::size_t i = 0; i < keys.size(); ++i) {
            if (i != index && keys[i] == next_key) {
                message = "KEY IN USE";
                return false;
            }
        }
        keys[index] = next_key;
        awaiting_key = -1;
        message = "SAVED";
        save();
        return true;
    }

    void resetKeys() {
        keys = defaults;
        awaiting_key = -1;
        message = "DEFAULTS RESTORED";
        save();
    }

    void cycleFpsLimit() {
        for (std::size_t i = 0; i < fps_options.size(); ++i) {
            if (fps_limit == fps_options[i]) {
                fps_limit = fps_options[(i + 1) % fps_options.size()];
                save();
                return;
            }
        }
        fps_limit = 0;
        save();
    }

    std::string fpsLimitName() const {
        return fps_limit == 0 ? "UNLIMITED" : std::to_string(fps_limit);
    }

    std::filesystem::path configPath() const {
        // APPDATA keeps user preferences out of the team Git repository.
        if (const char* app_data = std::getenv("APPDATA")) {
            if (*app_data)
                return std::filesystem::path(app_data) / "RobotPlanet" /
                    "settings.cfg";
        }
        if (const char* home = std::getenv("HOME")) {
            if (*home)
                return std::filesystem::path(home) / ".robot_planet_settings.cfg";
        }
        return "robot_planet_settings.cfg";
    }

    void save() const {
        const auto path = configPath();
        if (path.has_parent_path()) {
            std::error_code error;
            std::filesystem::create_directories(path.parent_path(), error);
            if (error) return;
        }
        std::ofstream out(path, std::ios::trunc);
        if (!out) return;
        out << "fullscreen " << static_cast<int>(fullscreen) << '\n';
        out << "vsync " << static_cast<int>(vsync) << '\n';
        out << "show_fps " << static_cast<int>(show_fps) << '\n';
        out << "fps_limit " << fps_limit << '\n';
        for (std::size_t i = 0; i < keys.size(); ++i)
            out << "key" << i << ' ' << keys[i] << '\n';
    }

    void load() {
        // Defaults are retained for settings absent from an older file.
        std::ifstream in(configPath());
        if (!in) return;
        auto candidate = defaults;
        bool next_fullscreen = fullscreen;
        bool next_vsync = vsync;
        bool next_show_fps = show_fps;
        int next_limit = fps_limit;
        std::string name;
        int value = 0;
        while (in >> name >> value) {
            if (name == "fullscreen") next_fullscreen = value != 0;
            else if (name == "vsync") next_vsync = value != 0;
            else if (name == "show_fps") next_show_fps = value != 0;
            else if (name == "fps_limit") next_limit = value;
            else if (name.size() == 4 && name.substr(0, 3) == "key" &&
                     name[3] >= '0' && name[3] <= '9') {
                const std::size_t i = static_cast<std::size_t>(name[3] - '0');
                if (i < action_count) candidate[i] = value;
            }
        }
        bool valid = true;
        for (std::size_t i = 0; i < candidate.size(); ++i) {
            if (!validBindableKey(candidate[i])) valid = false;
            for (std::size_t j = i + 1; j < candidate.size(); ++j)
                if (candidate[i] == candidate[j]) valid = false;
        }
        keys = valid ? candidate : defaults;
        fullscreen = next_fullscreen;
        vsync = next_vsync;
        show_fps = next_show_fps;
        fps_limit = 0;
        for (int choice : fps_options)
            if (choice == next_limit) fps_limit = choice;
    }
};

// One settings object shared by input, rendering and the frame limiter.
inline GameSettings& game_settings() {
    static GameSettings settings;
    return settings;
}
