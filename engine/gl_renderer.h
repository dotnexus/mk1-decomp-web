#pragma once

#include <GLES2/gl2.h>
#include <cstdint>

namespace mk1 {

/// OpenGL ES 2.0 quad renderer with 5 live post-processing shaders and 4:3 aspect preservation.
class GlRenderer {
public:
	static constexpr int kTexWidth  = 400;
	static constexpr int kTexHeight = 254;
	static constexpr int kNumShaders = 5;

	GlRenderer() = default;
	~GlRenderer();

	GlRenderer(const GlRenderer &) = delete;
	GlRenderer &operator=(const GlRenderer &) = delete;

	bool init();
	void shutdown();

	void set_shader(int index);
	int shader() const { return m_shader; }

	void render(const uint32_t *rgba_pixels, int drawable_w, int drawable_h);

private:
	struct ProgramInfo {
		GLuint program = 0;
		GLint a_pos = -1;
		GLint a_uv = -1;
		GLint u_tex = -1;
		GLint u_tex_size = -1;
	};

	bool build_shader_program(int index, const char *frag_src);

	GLuint m_vbo = 0;
	GLuint m_tex = 0;
	int m_shader = 3; // Default: CRT
	ProgramInfo m_programs[kNumShaders]{};
};

} // namespace mk1
