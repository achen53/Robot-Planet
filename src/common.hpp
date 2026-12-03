#pragma once

// standard libs
#include <algorithm>
#include <cmath>
#include <string>
#include <tuple>
#include <vector>

// glfw (OpenGL)
#define NOMINMAX
#include <gl3w.h>
#include <GLFW/glfw3.h>

// The glm library provides vector and matrix operations as in GLSL
#include <glm/vec2.hpp>				// vec2
#include <glm/ext/vector_int2.hpp>  // ivec2
#include <glm/vec3.hpp>             // vec3
#include <glm/mat3x3.hpp>           // mat3
using namespace glm;

#include "tiny_ecs.hpp"

// Simple utility functions to avoid mistyping directory name
// audio_path("audio.ogg") -> data/audio/audio.ogg
// Get defintion of PROJECT_SOURCE_DIR from:
#include "../ext/project_path.hpp"
inline std::string data_path() { return std::string(PROJECT_SOURCE_DIR) + "data"; };
inline std::string shader_path(const std::string& name) {return std::string(PROJECT_SOURCE_DIR) + "/shaders/" + name;};
inline std::string textures_path(const std::string& name) {return data_path() + "/textures/" + std::string(name);};
inline std::string audio_path(const std::string& name) {return data_path() + "/audio/" + std::string(name);};
inline std::string mesh_path(const std::string& name) {return data_path() + "/meshes/" + std::string(name);};

const int window_width_px = 1600;
const int window_height_px = 900;

// The game is rendered at a fixed window_width_px x window_height_px logical size.
// In fullscreen the image is scaled uniformly and letterboxed, so this returns the
// scale and the offset (in window screen coordinates) of the logical area.
inline void get_game_view_transform(GLFWwindow* window, double& scale, double& offset_x, double& offset_y) {
	int ww = 0, wh = 0;
	glfwGetWindowSize(window, &ww, &wh);
	if (ww <= 0 || wh <= 0) { scale = 1.0; offset_x = offset_y = 0.0; return; }
	scale = std::min((double)ww / window_width_px, (double)wh / window_height_px);
	offset_x = (ww - window_width_px * scale) / 2.0;
	offset_y = (wh - window_height_px * scale) / 2.0;
}

// Size of the offscreen render target: the logical aspect ratio at the largest size that
// fits the framebuffer, so it is drawn 1:1 (sharp) and letterboxed by drawToScreen.
inline void get_offscreen_size(int fb_w, int fb_h, int& w, int& h) {
	const double s = std::min((double)fb_w / window_width_px, (double)fb_h / window_height_px);
	w = std::max(1, (int)std::lround(window_width_px * s));
	h = std::max(1, (int)std::lround(window_height_px * s));
}

// Cursor position in game (logical window_width_px x window_height_px) coordinates.
inline void get_game_cursor_pos(GLFWwindow* window, double* x, double* y) {
	double cx, cy;
	glfwGetCursorPos(window, &cx, &cy);
	double scale, ox, oy;
	get_game_view_transform(window, scale, ox, oy);
	*x = (cx - ox) / scale;
	*y = (cy - oy) / scale;
}

#ifndef M_PI
#define M_PI 3.14159265358979323846f
#endif

// The 'Transform' component handles transformations passed to the Vertex shader
// (similar to the gl Immediate mode equivalent, e.g., glTranslate()...)
// We recomment making all components non-copyable by derving from ComponentNonCopyable
struct Transform {
	mat3 mat = { { 1.f, 0.f, 0.f }, { 0.f, 1.f, 0.f}, { 0.f, 0.f, 1.f} }; // start with the identity
	void scale(vec2 scale);
	void rotate(float radians);
	void translate(vec2 offset);
};

bool gl_has_errors();

// Check individual rendering operations in Debug builds.
inline void debug_gl_check()
{
#ifndef NDEBUG
	gl_has_errors();
#endif
}

float getAngle(vec2 v1, vec2 v2);
