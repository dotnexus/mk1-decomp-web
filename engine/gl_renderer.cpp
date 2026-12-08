#include "gl_renderer.h"

#include <algorithm>
#include <cstdio>

namespace mk1 {

namespace {

constexpr const char *kVertexShader = R"(
attribute vec2 a_pos;
attribute vec2 a_uv;
varying vec2 v_uv;
void main() {
    gl_Position = vec4(a_pos, 0.0, 1.0);
    v_uv = a_uv;
}
)";

// 0: Sharp / 1: Smooth passthrough
constexpr const char *kFragPassthrough = R"(
precision mediump float;
varying vec2 v_uv;
uniform sampler2D u_tex;
void main() {
    gl_FragColor = texture2D(u_tex, v_uv);
}
)";

// 2: Scanlines
constexpr const char *kFragScanlines = R"(
precision mediump float;
varying vec2 v_uv;
uniform sampler2D u_tex;
uniform vec2 u_tex_size;
void main() {
    vec3 col = texture2D(u_tex, v_uv).rgb;
    float scan = sin(v_uv.y * u_tex_size.y * 3.14159265 * 2.0);
    float factor = 0.86 + 0.14 * scan;
    // Divide by the mask's mean (0.86) so scanlines add texture without dimming.
    gl_FragColor = vec4(min(col * factor / 0.86, 1.0), 1.0);
}
)";

// 3: Classic CRT (scanlines + aperture grille + gentle vignette)
constexpr const char *kFragCrt = R"(
precision mediump float;
varying vec2 v_uv;
uniform sampler2D u_tex;
uniform vec2 u_tex_size;
void main() {
    vec3 col = texture2D(u_tex, v_uv).rgb;
    float scan = sin(v_uv.y * u_tex_size.y * 3.14159265 * 2.0);
    float scan_mask = 0.84 + 0.16 * scan;
    float grille = 0.94 + 0.06 * sin(v_uv.x * u_tex_size.x * 3.14159265 * 2.0);
    vec2 d = v_uv - 0.5;
    float vig = clamp(1.03 - dot(d, d) * 0.25, 0.86, 1.0);
    // Compensate the mean of the scanline (0.84) and grille (0.94) masks so the
    // CRT look keeps the original brightness instead of darkening the picture.
    gl_FragColor = vec4(min(col * scan_mask * grille * vig / (0.84 * 0.94), 1.0), 1.0);
}
)";

// 4: Curved CRT (barrel warp + rounded mask + scanlines + grille)
constexpr const char *kFragCrtCurved = R"(
precision mediump float;
varying vec2 v_uv;
uniform sampler2D u_tex;
uniform vec2 u_tex_size;
void main() {
    vec2 cc = v_uv * 2.0 - 1.0;
    float r2 = dot(cc, cc);
    vec2 warped = cc * (1.0 + 0.065 * r2);
    vec2 uv = warped * 0.5 + 0.5;

    if (uv.x < 0.0 || uv.x > 1.0 || uv.y < 0.0 || uv.y > 1.0) {
        gl_FragColor = vec4(0.0, 0.0, 0.0, 1.0);
        return;
    }

    vec3 col = texture2D(u_tex, uv).rgb;
    float scan = sin(uv.y * u_tex_size.y * 3.14159265 * 2.0);
    float scan_mask = 0.83 + 0.17 * scan;
    float grille = 0.94 + 0.06 * sin(uv.x * u_tex_size.x * 3.14159265 * 2.0);

    vec2 edge = abs(warped);
    float border = smoothstep(1.0, 0.965, max(edge.x, edge.y));
    float vig = clamp(1.03 - r2 * 0.10, 0.82, 1.0);
    gl_FragColor = vec4(min(col * scan_mask * grille * vig * border / (0.83 * 0.94), 1.0), 1.0);
}
)";

GLuint compile_shader(GLenum type, const char *src) {
	const GLuint s = glCreateShader(type);
	if (!s) return 0;
	glShaderSource(s, 1, &src, nullptr);
	glCompileShader(s);
	GLint ok = 0;
	glGetShaderiv(s, GL_COMPILE_STATUS, &ok);
	if (!ok) {
		char log[512];
		glGetShaderInfoLog(s, sizeof(log), nullptr, log);
		std::fprintf(stderr, "GLES2 shader compile error: %s\n", log);
		glDeleteShader(s);
		return 0;
	}
	return s;
}

} // namespace

GlRenderer::~GlRenderer() {
	shutdown();
}

bool GlRenderer::build_shader_program(int index, const char *frag_src) {
	const GLuint vs = compile_shader(GL_VERTEX_SHADER, kVertexShader);
	const GLuint fs = compile_shader(GL_FRAGMENT_SHADER, frag_src);
	if (!vs || !fs) {
		if (vs) glDeleteShader(vs);
		if (fs) glDeleteShader(fs);
		return false;
	}

	const GLuint prog = glCreateProgram();
	glAttachShader(prog, vs);
	glAttachShader(prog, fs);
	glLinkProgram(prog);
	glDeleteShader(vs);
	glDeleteShader(fs);

	GLint linked = 0;
	glGetProgramiv(prog, GL_LINK_STATUS, &linked);
	if (!linked) {
		char log[512];
		glGetProgramInfoLog(prog, sizeof(log), nullptr, log);
		std::fprintf(stderr, "GLES2 link error: %s\n", log);
		glDeleteProgram(prog);
		return false;
	}

	ProgramInfo &info = m_programs[index];
	info.program    = prog;
	info.a_pos      = glGetAttribLocation(prog, "a_pos");
	info.a_uv       = glGetAttribLocation(prog, "a_uv");
	info.u_tex      = glGetUniformLocation(prog, "u_tex");
	info.u_tex_size = glGetUniformLocation(prog, "u_tex_size");
	return true;
}

bool GlRenderer::init() {
	const char *frag_sources[kNumShaders] = {
		kFragPassthrough,
		kFragPassthrough,
		kFragScanlines,
		kFragCrt,
		kFragCrtCurved
	};

	for (int i = 0; i < kNumShaders; ++i) {
		if (!build_shader_program(i, frag_sources[i])) return false;
	}

	// Triangle strip quad: pos(x,y), uv(u,v). Texture row 0 is top of image (v=0).
	static constexpr GLfloat kQuadVertices[16] = {
		-1.0f, -1.0f, 0.0f, 1.0f,
		 1.0f, -1.0f, 1.0f, 1.0f,
		-1.0f,  1.0f, 0.0f, 0.0f,
		 1.0f,  1.0f, 1.0f, 0.0f,
	};

	glGenBuffers(1, &m_vbo);
	glBindBuffer(GL_ARRAY_BUFFER, m_vbo);
	glBufferData(GL_ARRAY_BUFFER, sizeof(kQuadVertices), kQuadVertices, GL_STATIC_DRAW);

	glGenTextures(1, &m_tex);
	glBindTexture(GL_TEXTURE_2D, m_tex);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
	glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, kTexWidth, kTexHeight, 0, GL_RGBA, GL_UNSIGNED_BYTE, nullptr);

	return true;
}

void GlRenderer::shutdown() {
	for (auto &p : m_programs) {
		if (p.program) {
			glDeleteProgram(p.program);
			p = ProgramInfo{};
		}
	}
	if (m_tex) {
		glDeleteTextures(1, &m_tex);
		m_tex = 0;
	}
	if (m_vbo) {
		glDeleteBuffers(1, &m_vbo);
		m_vbo = 0;
	}
}

void GlRenderer::set_shader(int index) {
	m_shader = std::clamp(index, 0, kNumShaders - 1);
}

void GlRenderer::render(const uint32_t *rgba_pixels, int drawable_w, int drawable_h) {
	if (drawable_w <= 0 || drawable_h <= 0) return;

	glViewport(0, 0, drawable_w, drawable_h);
	glClearColor(0.0f, 0.0f, 0.0f, 1.0f);
	glClear(GL_COLOR_BUFFER_BIT);

	if (!rgba_pixels) return;

	// Compute 4:3 fitted viewport inside drawable canvas.
	int vp_w = drawable_w;
	int vp_h = (drawable_w * 3) / 4;
	if (vp_h > drawable_h) {
		vp_h = drawable_h;
		vp_w = (drawable_h * 4) / 3;
	}
	const int vp_x = (drawable_w - vp_w) / 2;
	const int vp_y = (drawable_h - vp_h) / 2;
	glViewport(vp_x, vp_y, vp_w, vp_h);

	const ProgramInfo &info = m_programs[m_shader];
	if (!info.program) return;

	glUseProgram(info.program);

	glActiveTexture(GL_TEXTURE0);
	glBindTexture(GL_TEXTURE_2D, m_tex);
	const GLint filter = (m_shader == 0) ? GL_NEAREST : GL_LINEAR;
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, filter);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, filter);
	glTexSubImage2D(GL_TEXTURE_2D, 0, 0, 0, kTexWidth, kTexHeight, GL_RGBA, GL_UNSIGNED_BYTE, rgba_pixels);

	if (info.u_tex >= 0) glUniform1i(info.u_tex, 0);
	if (info.u_tex_size >= 0) glUniform2f(info.u_tex_size, float(kTexWidth), float(kTexHeight));

	glBindBuffer(GL_ARRAY_BUFFER, m_vbo);
	const GLsizei stride = 4 * sizeof(GLfloat);
	if (info.a_pos >= 0) {
		glEnableVertexAttribArray(static_cast<GLuint>(info.a_pos));
		glVertexAttribPointer(static_cast<GLuint>(info.a_pos), 2, GL_FLOAT, GL_FALSE, stride, reinterpret_cast<const void *>(0));
	}
	if (info.a_uv >= 0) {
		glEnableVertexAttribArray(static_cast<GLuint>(info.a_uv));
		glVertexAttribPointer(static_cast<GLuint>(info.a_uv), 2, GL_FLOAT, GL_FALSE, stride,
		                      reinterpret_cast<const void *>(2 * sizeof(GLfloat)));
	}

	glDrawArrays(GL_TRIANGLE_STRIP, 0, 4);

	if (info.a_pos >= 0) glDisableVertexAttribArray(static_cast<GLuint>(info.a_pos));
	if (info.a_uv >= 0) glDisableVertexAttribArray(static_cast<GLuint>(info.a_uv));
}

} // namespace mk1
