// internal
#include "render_system.hpp"

#include <array>
#include <fstream>
#include <map>

#include "../ext/stb_image/stb_image.h"

// This creates circular header inclusion, that is quite bad.
#include "tiny_ecs_registry.hpp"

// stlib
#include <iostream>
#include <sstream>

void RenderSystem::setVsync(bool enabled)
{
	vsync_enabled = enabled;
	if (!enabled) {
		glfwSwapInterval(0);
		printf("VSync: OFF\n");
		return;
	}
	// Adaptive vsync (interval -1) needs the swap_control_tear extension.
	if (glfwExtensionSupported("WGL_EXT_swap_control_tear") || glfwExtensionSupported("GLX_EXT_swap_control_tear")) {
		glfwSwapInterval(-1);
		printf("VSync: ON (adaptive)\n");
	} else {
		glfwSwapInterval(1);
		printf("VSync: ON (standard, adaptive not supported)\n");
	}
}

// Fullscreen at the primary monitor's desktop mode (no display mode switch).
void RenderSystem::toggleFullscreen()
{
	static int saved_x = 0, saved_y = 0, saved_w = window_width_px, saved_h = window_height_px;

	if (!fullscreen) {
		glfwGetWindowPos(window, &saved_x, &saved_y);
		glfwGetWindowSize(window, &saved_w, &saved_h);

		GLFWmonitor* monitor = glfwGetPrimaryMonitor();
		const GLFWvidmode* mode = monitor ? glfwGetVideoMode(monitor) : nullptr;
		if (!mode) return;

		// Use the monitor's current video mode so GLFW has no display mode to switch.
		glfwSetWindowMonitor(window, monitor, 0, 0, mode->width, mode->height, mode->refreshRate);
		fullscreen = true;
		setVsync(vsync_enabled); // swap interval must be re-applied after the window mode changes
		printf("Fullscreen: ON (%dx%d)\n", mode->width, mode->height);
	} else {
		glfwSetWindowMonitor(window, nullptr, saved_x, saved_y, saved_w, saved_h, 0);
		fullscreen = false;
		setVsync(vsync_enabled);
		printf("Fullscreen: OFF\n");
	}

	// Save the current window mode for the next launch.
	game_settings().fullscreen = fullscreen;
	game_settings().save();
}

// World initialization
bool RenderSystem::init(GLFWwindow* window_arg)
{
	this->window = window_arg;

	glfwMakeContextCurrent(window);
	// Restore the saved VSync and FPS counter preferences.
	setVsync(game_settings().vsync);
	show_fps_counter = game_settings().show_fps;

	// Load OpenGL function pointers.
	const int is_fine = gl3w_init();
	if (is_fine != 0) {
		fprintf(stderr, "Failed to initialize OpenGL.\n");
		return false;
	}

	// OpenGL resources guard.
	gl_initialized = true;

	// Create a frame buffer
	frame_buffer = 0;
	glGenFramebuffers(1, &frame_buffer);
	glBindFramebuffer(GL_FRAMEBUFFER, frame_buffer);
	gl_has_errors();

	// For some high DPI displays (ex. Retina Display on Macbooks)
	// https://stackoverflow.com/questions/36672935/why-retina-screen-coordinate-value-is-twice-the-value-of-pixel-value
	int frame_buffer_width_px, frame_buffer_height_px;
	glfwGetFramebufferSize(window, &frame_buffer_width_px, &frame_buffer_height_px);  // Note, this will be 2x the resolution given to glfwCreateWindow on retina displays
	if (frame_buffer_width_px != window_width_px)
	{
		printf("WARNING: retina display! https://stackoverflow.com/questions/36672935/why-retina-screen-coordinate-value-is-twice-the-value-of-pixel-value\n");
		printf("glfwGetFramebufferSize = %d,%d\n", frame_buffer_width_px, frame_buffer_height_px);
		printf("window width_height = %d,%d\n", window_width_px, window_height_px);
	}

	// Hint: Ask your TA for how to setup pretty OpenGL error callbacks. 
	// This can not be done in macOS, so do not enable
	// it unless you are on Linux or Windows. You will need to change the window creation
	// code to use OpenGL 4.3 (not suported in macOS) and add additional .h and .cpp
	// glDebugMessageCallback((GLDEBUGPROC)errorCallback, nullptr);

	// Create and bind the shared vertex array object.
	glGenVertexArrays(1, &vao);
	glBindVertexArray(vao);
	gl_has_errors();

	// Stop initialization if any required rendering resource fails to load.
	if (!initScreenTexture() ||
		!initializeGlTextures() ||
		!initializeGlEffects()) {
		return false;
	}

	initializeGlGeometryBuffers();

	// Apply the saved fullscreen preference after initialization.
	if (game_settings().fullscreen)
		toggleFullscreen();

	return true;
}

bool RenderSystem::uploadTexture(uint i, bool use_mipmaps)
{
	const std::string& path = texture_paths[i];
	ivec2& dimensions = texture_dimensions[i];

	stbi_uc* data;
	data = stbi_load(
		path.c_str(),
		&dimensions.x,
		&dimensions.y,
		NULL,
		4
	);

	// Stop loading if the texture cannot be decoded.
	if (data == nullptr)
	{
		fprintf(stderr, "Could not load texture: %s\n", path.c_str());
		return false;
	}

	// Allocate and record ownership of the GPU texture.
	glGenTextures(1, &owned_texture_gl_handles[i]);
	texture_gl_handles[i] = owned_texture_gl_handles[i];

	// Upload the decoded image to GPU memory.
	glBindTexture(GL_TEXTURE_2D, texture_gl_handles[i]);

	glTexImage2D(
		GL_TEXTURE_2D, 0, GL_RGBA,
		dimensions.x, dimensions.y,
		0, GL_RGBA, GL_UNSIGNED_BYTE, data
	);

	glTexParameteri(
		GL_TEXTURE_2D,
		GL_TEXTURE_MAG_FILTER,
		GL_LINEAR
	);

	// Generate mipmaps for environment textures.
	if (use_mipmaps)
		glGenerateMipmap(GL_TEXTURE_2D);

	glTexParameteri(
		GL_TEXTURE_2D,
		GL_TEXTURE_MIN_FILTER,
		use_mipmaps ? GL_LINEAR_MIPMAP_LINEAR : GL_LINEAR
	);

	// Release decoded CPU image memory after uploading.
	stbi_image_free(data);

	if (gl_has_errors())
		return false;

	return true;
}

bool RenderSystem::initializeGlTextures()
{
	// Cache textures by file path and mipmap settings.
	std::map<std::pair<std::string, bool>, uint> loaded_textures;

	for (uint i = 0; i < texture_paths.size(); i++)
	{
		const std::string& path = texture_paths[i];
		ivec2& dimensions = texture_dimensions[i];

		// Use mipmaps for environment textures in both visual themes.
		const bool use_mipmaps =
			(i >= static_cast<uint>(TEXTURE_ASSET_ID::FLOOR_SAND) &&
				i <= static_cast<uint>(TEXTURE_ASSET_ID::BOUNDARY_CORNER_SW)) ||
			i == static_cast<uint>(TEXTURE_ASSET_ID::CLASSIC_FLOOR_SAND) ||
			i == static_cast<uint>(TEXTURE_ASSET_ID::FOOD_BOUNDARY_HORIZONTAL) ||
			i == static_cast<uint>(TEXTURE_ASSET_ID::FOOD_BOUNDARY_VERTICAL);

		// Reuse textures with identical paths and filtering settings.
		const auto cache_key = std::make_pair(path, use_mipmaps);
		const auto cached = loaded_textures.find(cache_key);

		if (cached != loaded_textures.end())
		{
			texture_gl_handles[i] = texture_gl_handles[cached->second];
			dimensions = texture_dimensions[cached->second];
			continue;
		}

		// Upload artwork that is not already cached.
		if (!uploadTexture(i, use_mipmaps))
			return false;

		// Cache the successfully uploaded texture.
		loaded_textures.emplace(cache_key, i);
	}

	// Report unique and shared textures for debugging and performance analysis. :)
	printf("Unique textures loaded: %zu\n",
		loaded_textures.size());
	printf("Duplicate texture uploads avoided: %zu\n",
		texture_paths.size() - loaded_textures.size());

	return true;
}

bool RenderSystem::initializeGlEffects()
{
	for (uint i = 0; i < effect_paths.size(); i++)
	{
		const std::string vertex_shader_name = effect_paths[i] + ".vs.glsl";
		const std::string fragment_shader_name = effect_paths[i] + ".fs.glsl";

		// Stop initialization if a shader program fails to load.
		if (!loadEffectFromFile(vertex_shader_name, fragment_shader_name, effects[i]))
			return false;

		// Cache shader locations after successful linking.
		const GLuint program = effects[i];
		ShaderLocations& loc = shader_locations[i];

		loc.transform = glGetUniformLocation(program, "transform");
		loc.projection = glGetUniformLocation(program, "projection");
		loc.color = glGetUniformLocation(program, "color");
		loc.fcolor = glGetUniformLocation(program, "fcolor");
		loc.sampler0 = glGetUniformLocation(program, "sampler0");
		loc.uv_repeat = glGetUniformLocation(program, "uv_repeat");
		loc.sprite_opacity = glGetUniformLocation(program, "sprite_opacity");

		// Ability and particle effects.
		loc.fade = glGetUniformLocation(program, "fade");
		loc.ring_radius = glGetUniformLocation(program, "ring_radius");
		loc.ring_thickness = glGetUniformLocation(program, "ring_thickness");
		loc.ring_color = glGetUniformLocation(program, "ring_color");
		loc.opacity = glGetUniformLocation(program, "opacity");
		loc.particle_color = glGetUniformLocation(program, "particleColor");
		loc.edge_softness = glGetUniformLocation(program, "edge_softness");

		// Screen effects.
		loc.time = glGetUniformLocation(program, "time");
		loc.darken_screen_factor = glGetUniformLocation(program, "darken_screen_factor");

		// Vertex attributes.
		loc.in_position = glGetAttribLocation(program, "in_position");
		loc.in_texcoord = glGetAttribLocation(program, "in_texcoord");
		loc.in_color = glGetAttribLocation(program, "in_color");
	}

	return true;
}

// One could merge the following two functions as a template function...
template <class T>
void RenderSystem::bindVBOandIBO(GEOMETRY_BUFFER_ID gid,
	const std::vector<T>& vertices,
	const std::vector<uint16_t>& indices)
{
	glBindBuffer(GL_ARRAY_BUFFER, vertex_buffers[(uint)gid]);
	glBufferData(GL_ARRAY_BUFFER,
		sizeof(vertices[0]) * vertices.size(), vertices.data(), GL_STATIC_DRAW);
	gl_has_errors();

	glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, index_buffers[(uint)gid]);
	glBufferData(GL_ELEMENT_ARRAY_BUFFER,
		sizeof(indices[0]) * indices.size(), indices.data(), GL_STATIC_DRAW);
	gl_has_errors();

	// Store the index count for future draw calls.
	geometry_index_counts[(uint)gid] =
		static_cast<GLsizei>(indices.size());
}

#if 0 // Reserved for future OBJ-based assets.
void RenderSystem::initializeGlMeshes()
{
	for (uint i = 0; i < mesh_paths.size(); i++)
	{
		// Initialize meshes
		GEOMETRY_BUFFER_ID geom_index = mesh_paths[i].first;
		std::string name = mesh_paths[i].second;
		Mesh::loadFromOBJFile(name, 
			meshes[(int)geom_index].vertices,
			meshes[(int)geom_index].vertex_indices,
			meshes[(int)geom_index].original_size);

		bindVBOandIBO(geom_index,
			meshes[(int)geom_index].vertices, 
			meshes[(int)geom_index].vertex_indices);
	}
}
#endif

void RenderSystem::initializeGlGeometryBuffers()
{
	// Vertex Buffer creation.
	glGenBuffers((GLsizei)vertex_buffers.size(), vertex_buffers.data());
	// Index Buffer creation.
	glGenBuffers((GLsizei)index_buffers.size(), index_buffers.data());

	// initializeGlMeshes();

	//////////////////////////
	// Initialize sprite
	// The position corresponds to the center of the texture.
	std::vector<TexturedVertex> textured_vertices(4);
	textured_vertices[0].position = { -1.f/2, +1.f/2, 0.f };
	textured_vertices[1].position = { +1.f/2, +1.f/2, 0.f };
	textured_vertices[2].position = { +1.f/2, -1.f/2, 0.f };
	textured_vertices[3].position = { -1.f/2, -1.f/2, 0.f };
	textured_vertices[0].texcoord = { 0.f, 1.f };
	textured_vertices[1].texcoord = { 1.f, 1.f };
	textured_vertices[2].texcoord = { 1.f, 0.f };
	textured_vertices[3].texcoord = { 0.f, 0.f };

	// Counterclockwise as it's the default opengl front winding direction.
	const std::vector<uint16_t> textured_indices = { 0, 3, 1, 1, 3, 2 };
	bindVBOandIBO(GEOMETRY_BUFFER_ID::SPRITE, textured_vertices, textured_indices);

	////////////////////////
	// Initialize circle
	std::vector<ColoredVertex> circle_vertices;
	std::vector<uint16_t> circle_indices;
	constexpr float z = -0.1f;
	constexpr int NUM_TRIANGLES = 62;

	for (int i = 0; i < NUM_TRIANGLES; i++) {
		const float t = float(i) * M_PI * 2.f / float(NUM_TRIANGLES - 1);
		circle_vertices.push_back({});
		circle_vertices.back().position = { 0.5 * cos(t), 0.5 * sin(t), z };
		circle_vertices.back().color = { 0.8, 0.8, 0.8 };
	}
	circle_vertices.push_back({});
	circle_vertices.back().position = { 0, 0, 0 };
	circle_vertices.back().color = { 1, 1, 1 };
	for (int i = 0; i < NUM_TRIANGLES; i++) {
		circle_indices.push_back((uint16_t)i);
		circle_indices.push_back((uint16_t)((i + 1) % NUM_TRIANGLES));
		circle_indices.push_back((uint16_t)NUM_TRIANGLES);
	}
	bindVBOandIBO(GEOMETRY_BUFFER_ID::CIRCLE, circle_vertices, circle_indices);

	//////////////////////////////////
	// Initialize rectangle
	std::vector<ColoredVertex> rectangle_vertices;
	std::vector<uint16_t> rectangle_indices;

	constexpr float depth = 0.5f;
	constexpr vec3 red = { 0.8,0.1,0.1 };

	// Corner points
	rectangle_vertices = {
		{{-0.5,-0.5, depth}, red},
		{{-0.5, 0.5, depth}, red},
		{{ 0.5, 0.5, depth}, red},
		{{ 0.5,-0.5, depth}, red},
	};

	// Two triangles
	rectangle_indices = {0, 1, 3, 1, 2, 3};
	
	bindVBOandIBO(GEOMETRY_BUFFER_ID::RECTANGLE, rectangle_vertices, rectangle_indices);

	///////////////////////////////////////////////////////
	// Initialize screen triangle (yes, triangle, not quad; its more efficient).
	std::vector<vec3> screen_vertices(3);
	screen_vertices[0] = { -1, -6, 0.f };
	screen_vertices[1] = { 6, -1, 0.f };
	screen_vertices[2] = { -1, 6, 0.f };

	// Counterclockwise as it's the default opengl front winding direction.
	const std::vector<uint16_t> screen_indices = { 0, 1, 2 };
	bindVBOandIBO(GEOMETRY_BUFFER_ID::SCREEN_TRIANGLE, screen_vertices, screen_indices);
}

RenderSystem::~RenderSystem()
{
	// Release OpenGL resources only if initialization succeeded.
	if (gl_initialized) {
		glfwMakeContextCurrent(window);

		// Unbind active rendering resources.
		glUseProgram(0);
		glBindFramebuffer(GL_FRAMEBUFFER, 0);
		glBindVertexArray(0);

		// Release geometry buffers.
		glDeleteVertexArrays(1, &vao);
		glDeleteBuffers((GLsizei)vertex_buffers.size(), vertex_buffers.data());
		glDeleteBuffers((GLsizei)index_buffers.size(), index_buffers.data());

		// Release each owned GPU texture exactly once.
		glDeleteTextures(
			(GLsizei)owned_texture_gl_handles.size(),
			owned_texture_gl_handles.data());
		glDeleteTextures(1, &off_screen_render_buffer_color);
		glDeleteRenderbuffers(1, &off_screen_render_buffer_depth);
		glDeleteFramebuffers(1, &frame_buffer);

		// Release shader programs.
		for (GLuint effect : effects) {
			if (effect != 0)
				glDeleteProgram(effect);
		}

		gl_has_errors();
	}

	// Remove entities created by the renderer.
	while (!registry.renderRequests.entities.empty())
		registry.remove_all_components_of(registry.renderRequests.entities.back());
}

// Initialize the screen texture from a standard sprite
bool RenderSystem::initScreenTexture()
{
	registry.screenStates.emplace(screen_state_entity);

	int framebuffer_width, framebuffer_height;
	glfwGetFramebufferSize(const_cast<GLFWwindow*>(window), &framebuffer_width, &framebuffer_height);  // Note, this will be 2x the resolution given to glfwCreateWindow on retina displays

	get_offscreen_size(framebuffer_width, framebuffer_height, offscreen_w, offscreen_h);

	glGenTextures(1, &off_screen_render_buffer_color);
	glBindTexture(GL_TEXTURE_2D, off_screen_render_buffer_color);
	glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, offscreen_w, offscreen_h, 0, GL_RGBA, GL_UNSIGNED_BYTE, 0);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
	gl_has_errors();

	glGenRenderbuffers(1, &off_screen_render_buffer_depth);
	glBindRenderbuffer(GL_RENDERBUFFER, off_screen_render_buffer_depth);
	glFramebufferTexture(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, off_screen_render_buffer_color, 0);
	glRenderbufferStorage(GL_RENDERBUFFER, GL_DEPTH_COMPONENT, offscreen_w, offscreen_h);
	glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_RENDERBUFFER, off_screen_render_buffer_depth);
	gl_has_errors();

	// Verify that the offscreen framebuffer is complete.
	if (glCheckFramebufferStatus(GL_FRAMEBUFFER) != GL_FRAMEBUFFER_COMPLETE)
	{
		fprintf(stderr, "Failed to initialize framebuffer.\n");
		return false;
	}

	return true;
}

bool gl_compile_shader(GLuint shader)
{
	glCompileShader(shader);
	gl_has_errors();
	GLint success = 0;
	glGetShaderiv(shader, GL_COMPILE_STATUS, &success);
	if (success == GL_FALSE)
	{
		GLint log_len;
		glGetShaderiv(shader, GL_INFO_LOG_LENGTH, &log_len);
		std::vector<char> log(log_len);
		glGetShaderInfoLog(shader, log_len, &log_len, log.data());

		gl_has_errors();

		fprintf(stderr, "GLSL: %s", log.data());
		return false;
	}

	return true;
}

bool loadEffectFromFile(
	const std::string& vs_path, const std::string& fs_path, GLuint& out_program)
{
	// Opening files
	std::ifstream vs_is(vs_path);
	std::ifstream fs_is(fs_path);
	if (!vs_is.good() || !fs_is.good())
	{
		fprintf(stderr, "Failed to load shader files %s, %s\n",
			vs_path.c_str(), fs_path.c_str());
		return false;
	}

	// Reading sources
	std::stringstream vs_ss, fs_ss;
	vs_ss << vs_is.rdbuf();
	fs_ss << fs_is.rdbuf();
	std::string vs_str = vs_ss.str();
	std::string fs_str = fs_ss.str();
	const char* vs_src = vs_str.c_str();
	const char* fs_src = fs_str.c_str();
	GLsizei vs_len = (GLsizei)vs_str.size();
	GLsizei fs_len = (GLsizei)fs_str.size();

	GLuint vertex = glCreateShader(GL_VERTEX_SHADER);
	glShaderSource(vertex, 1, &vs_src, &vs_len);
	GLuint fragment = glCreateShader(GL_FRAGMENT_SHADER);
	glShaderSource(fragment, 1, &fs_src, &fs_len);
	gl_has_errors();

	// Release both shader objects if compilation fails.
	if (!gl_compile_shader(vertex))
	{
		fprintf(stderr, "Vertex compilation failed: %s\n", vs_path.c_str());
		glDeleteShader(vertex);
		glDeleteShader(fragment);
		return false;
	}

	if (!gl_compile_shader(fragment))
	{
		fprintf(stderr, "Fragment compilation failed: %s\n", fs_path.c_str());
		glDeleteShader(vertex);
		glDeleteShader(fragment);
		return false;
	}

	// Linking
	out_program = glCreateProgram();
	glAttachShader(out_program, vertex);
	glAttachShader(out_program, fragment);
	glLinkProgram(out_program);
	gl_has_errors();

	{
		GLint is_linked = GL_FALSE;
		glGetProgramiv(out_program, GL_LINK_STATUS, &is_linked);
		if (is_linked == GL_FALSE)
		{
			GLint log_len;
			glGetProgramiv(out_program, GL_INFO_LOG_LENGTH, &log_len);
			std::vector<char> log(log_len);
			glGetProgramInfoLog(out_program, log_len, &log_len, log.data());
			gl_has_errors();

			fprintf(stderr, "Link error: %s\n", log.data());

			// Release the failed program and its shader objects.
			glDeleteProgram(out_program);
			out_program = 0;
			glDeleteShader(vertex);
			glDeleteShader(fragment);

			return false;
		}
	}

	// No need to carry this around. Keeping these objects is only useful if we recycle
	// the same shaders over and over, which we don't, so no need and this is simpler.
	glDetachShader(out_program, vertex);
	glDetachShader(out_program, fragment);
	glDeleteShader(vertex);
	glDeleteShader(fragment);
	gl_has_errors();

	return true;
}

