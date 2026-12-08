#include "gl_renderer.h"
#include "mk1_board.h"
#include "mk1_rom.h"

#include <SDL.h>
#include <emscripten.h>
#include <emscripten/html5.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <string>

namespace fs = std::filesystem;

namespace {

constexpr int kSampleRate = 48000;
constexpr size_t kAudioRingCap = 16384; // ~340 ms at 48 kHz
constexpr size_t kAudioTargetSamples = 3072; // ~64 ms queued: enough to ride out frame hiccups
constexpr const char *kRomsDir = "/roms";
constexpr const char *kSavesDir = "/saves";
constexpr const char *kNvramPath = "/saves/mk.nv";
constexpr const char *kIniPath = "/saves/mk1.ini";

enum State {
	STATE_STOPPED = 0,
	STATE_RUNNING = 1,
	STATE_PAUSED  = 2
};

enum TouchBit {
	TOUCH_UP = 0,
	TOUCH_DOWN,
	TOUCH_LEFT,
	TOUCH_RIGHT,
	TOUCH_HP,
	TOUCH_BL,
	TOUCH_HK,
	TOUCH_LP,
	TOUCH_LK,
	TOUCH_B6,
	TOUCH_START,
	TOUCH_COIN
};

struct AppContext {
	SDL_Window *window = nullptr;
	SDL_GLContext gl_ctx = nullptr;
	SDL_AudioDeviceID audio_dev = 0;
	SDL_GameController *pad = nullptr;

	mk1::GlRenderer renderer;
	mk1::Mk1Board board;
	bool board_initialized = false;
	bool roms_available = false;

	int state = STATE_STOPPED;
	int fps = 0;
	int fps_frames = 0;
	double fps_timer_ms = 0.0;
	double last_tick_ms = 0.0;
	double frame_accum_ms = 0.0;
	double sample_accum = 0.0;
	double last_audio_cb_ms = -1e9;
	int nvram_sync_counter = 0;

	uint32_t touch_mask = 0;
	float volume = 0.85f;
	uint16_t saved_dsw = mk1::Mk1Board::kDefaultDsw;

	std::array<float, kAudioRingCap> audio_ring{};
	size_t ring_read = 0;
	size_t ring_write = 0;
	size_t ring_count = 0;
};

AppContext g_app;

void notify_fs_sync() {
	EM_ASM({
		if (typeof window !== "undefined" && typeof window.syncMkFs === "function") {
			window.syncMkFs();
		}
	});
}

void save_ini() {
	std::FILE *f = std::fopen(kIniPath, "w");
	if (!f) return;
	const int shader = g_app.renderer.shader();
	const float vol = g_app.volume;
	const unsigned dsw = g_app.board_initialized ? g_app.board.dips() : g_app.saved_dsw;
	std::fprintf(f, "shader=%d\nvolume=%.3f\ndsw2=%u\n", shader, vol, dsw);
	std::fclose(f);
	notify_fs_sync();
}

void load_ini() {
	std::FILE *f = std::fopen(kIniPath, "r");
	if (!f) return;
	char line[128];
	while (std::fgets(line, sizeof(line), f)) {
		int sh = 0;
		float vol = 0.85f;
		unsigned dsw = mk1::Mk1Board::kDefaultDsw;
		if (std::sscanf(line, "shader=%d", &sh) == 1) {
			g_app.renderer.set_shader(sh);
		} else if (std::sscanf(line, "volume=%f", &vol) == 1) {
			g_app.volume = std::clamp(vol, 0.0f, 1.0f);
		} else if (std::sscanf(line, "dsw2=%u", &dsw) == 1) {
			// "dsw2": older saves ("dsw") predate Free Play being the default and are ignored.
			// Ensure 1993 Midway Comic Book Offer (0x0800) stays disabled unless desired.
			g_app.saved_dsw = static_cast<uint16_t>(dsw & ~0x0800u);
		}
	}
	std::fclose(f);
}

void audio_callback(void *, Uint8 *stream, int len) {
	float *out = reinterpret_cast<float *>(stream);
	const int count = len / static_cast<int>(sizeof(float));

	g_app.last_audio_cb_ms = emscripten_get_now();
	if (g_app.state != STATE_RUNNING) {
		std::fill(out, out + count, 0.0f);
		g_app.ring_read = g_app.ring_write = 0;
		g_app.ring_count = 0;
		return;
	}

	const float vol = g_app.volume;
	for (int i = 0; i < count; ++i) {
		if (g_app.ring_count > 0) {
			out[i] = g_app.audio_ring[g_app.ring_read] * vol;
			g_app.ring_read = (g_app.ring_read + 1u) % kAudioRingCap;
			--g_app.ring_count;
		} else {
			out[i] = 0.0f;
		}
	}
}

void push_audio_samples(const float *samples, int count) {
	if (!g_app.audio_dev || count <= 0) return;
	SDL_LockAudioDevice(g_app.audio_dev);
	for (int i = 0; i < count; ++i) {
		if (g_app.ring_count >= kAudioRingCap) {
			// Drop oldest sample to stay low-latency.
			g_app.ring_read = (g_app.ring_read + 1u) % kAudioRingCap;
			--g_app.ring_count;
		}
		g_app.audio_ring[g_app.ring_write] = samples[i];
		g_app.ring_write = (g_app.ring_write + 1u) % kAudioRingCap;
		++g_app.ring_count;
	}
	SDL_UnlockAudioDevice(g_app.audio_dev);
}

// Very short taps (key down and up between two ticks) would never be seen by
// SDL_GetKeyboardState, so every keydown also counts as held for a few ticks.
std::array<uint8_t, SDL_NUM_SCANCODES> g_key_latch{};
constexpr uint8_t kKeyLatchTicks = 3;

void poll_inputs() {
	int num_keys = 0;
	const Uint8 *keys = SDL_GetKeyboardState(&num_keys);

	uint16_t in0 = 0;
	uint16_t in1 = 0;

	auto key = [&](SDL_Scancode sc) -> bool {
		return (sc < num_keys && keys[sc] != 0) || g_key_latch[sc] != 0;
	};

	// Player 1 keyboard
	if (key(SDL_SCANCODE_UP))     in0 |= 0x0001u;
	if (key(SDL_SCANCODE_DOWN))   in0 |= 0x0002u;
	if (key(SDL_SCANCODE_LEFT))   in0 |= 0x0004u;
	if (key(SDL_SCANCODE_RIGHT))  in0 |= 0x0008u;
	if (key(SDL_SCANCODE_A))      in0 |= 0x0010u; // HP
	if (key(SDL_SCANCODE_S))      in0 |= 0x0020u; // BL
	if (key(SDL_SCANCODE_D))      in0 |= 0x0040u; // HK
	if (key(SDL_SCANCODE_Z))      in1 |= 0x1000u; // LP
	if (key(SDL_SCANCODE_X))      in1 |= 0x2000u; // LK
	if (key(SDL_SCANCODE_C))      in1 |= 0x8000u; // BL2
	if (key(SDL_SCANCODE_1) || key(SDL_SCANCODE_RETURN) || key(SDL_SCANCODE_KP_ENTER)) in1 |= 0x0004u; // Start 1 (1 / Enter)
	if (key(SDL_SCANCODE_5))      in1 |= 0x0001u; // Coin 1

	// Player 2 keyboard
	if (key(SDL_SCANCODE_I))      in0 |= 0x0100u;
	if (key(SDL_SCANCODE_K))      in0 |= 0x0200u;
	if (key(SDL_SCANCODE_J))      in0 |= 0x0400u;
	if (key(SDL_SCANCODE_L))      in0 |= 0x0800u;
	if (key(SDL_SCANCODE_U))      in0 |= 0x1000u; // HP2
	if (key(SDL_SCANCODE_O))      in0 |= 0x2000u; // BL2
	if (key(SDL_SCANCODE_P))      in0 |= 0x4000u; // HK2
	if (key(SDL_SCANCODE_N))      in1 |= 0x0200u; // LP2
	if (key(SDL_SCANCODE_M))      in1 |= 0x0400u; // LK2
	if (key(SDL_SCANCODE_COMMA))  in1 |= 0x0800u; // B6-2
	if (key(SDL_SCANCODE_2))      in1 |= 0x0020u; // Start 2
	if (key(SDL_SCANCODE_6))      in1 |= 0x0002u; // Coin 2

	// Touch / Virtual Pad overlay (P1)
	const uint32_t tm = g_app.touch_mask;
	if (tm & (1u << TOUCH_UP))    in0 |= 0x0001u;
	if (tm & (1u << TOUCH_DOWN))  in0 |= 0x0002u;
	if (tm & (1u << TOUCH_LEFT))  in0 |= 0x0004u;
	if (tm & (1u << TOUCH_RIGHT)) in0 |= 0x0008u;
	if (tm & (1u << TOUCH_HP))    in0 |= 0x0010u;
	if (tm & (1u << TOUCH_BL))    in0 |= 0x0020u;
	if (tm & (1u << TOUCH_HK))    in0 |= 0x0040u;
	if (tm & (1u << TOUCH_LP))    in1 |= 0x1000u;
	if (tm & (1u << TOUCH_LK))    in1 |= 0x2000u;
	if (tm & (1u << TOUCH_B6))    in1 |= 0x8000u;
	if (tm & (1u << TOUCH_START)) in1 |= 0x0004u;
	if (tm & (1u << TOUCH_COIN))  in1 |= 0x0001u;

	// SDL GameController (mapped to Player 1)
	if (g_app.pad && SDL_GameControllerGetAttached(g_app.pad)) {
		auto btn = [&](SDL_GameControllerButton b) {
			return SDL_GameControllerGetButton(g_app.pad, b) != 0;
		};
		const int ax_x = SDL_GameControllerGetAxis(g_app.pad, SDL_CONTROLLER_AXIS_LEFTX);
		const int ax_y = SDL_GameControllerGetAxis(g_app.pad, SDL_CONTROLLER_AXIS_LEFTY);
		constexpr int kDeadzone = 10000;

		if (btn(SDL_CONTROLLER_BUTTON_DPAD_UP)    || ax_y < -kDeadzone) in0 |= 0x0001u;
		if (btn(SDL_CONTROLLER_BUTTON_DPAD_DOWN)  || ax_y >  kDeadzone) in0 |= 0x0002u;
		if (btn(SDL_CONTROLLER_BUTTON_DPAD_LEFT)  || ax_x < -kDeadzone) in0 |= 0x0004u;
		if (btn(SDL_CONTROLLER_BUTTON_DPAD_RIGHT) || ax_x >  kDeadzone) in0 |= 0x0008u;

		if (btn(SDL_CONTROLLER_BUTTON_X))             in0 |= 0x0010u; // HP
		if (btn(SDL_CONTROLLER_BUTTON_RIGHTSHOULDER) || btn(SDL_CONTROLLER_BUTTON_LEFTSHOULDER)) in0 |= 0x0020u; // BL
		if (btn(SDL_CONTROLLER_BUTTON_Y))             in0 |= 0x0040u; // HK
		if (btn(SDL_CONTROLLER_BUTTON_A))             in1 |= 0x1000u; // LP
		if (btn(SDL_CONTROLLER_BUTTON_B))             in1 |= 0x2000u; // LK
		if (btn(SDL_CONTROLLER_BUTTON_START))         in1 |= 0x0004u; // Start 1
		if (btn(SDL_CONTROLLER_BUTTON_BACK))          in1 |= 0x0001u; // Coin 1
	}

	if (g_app.board_initialized) {
		g_app.board.set_inputs(in0, in1);
	}
	for (auto &l : g_key_latch) if (l) --l;
}

void process_sdl_events() {
	SDL_Event ev;
	while (SDL_PollEvent(&ev)) {
		switch (ev.type) {
			case SDL_CONTROLLERDEVICEADDED:
				if (!g_app.pad && SDL_IsGameController(ev.cdevice.which)) {
					g_app.pad = SDL_GameControllerOpen(ev.cdevice.which);
				}
				break;
			case SDL_CONTROLLERDEVICEREMOVED:
				if (g_app.pad) {
					const SDL_JoystickID id = SDL_JoystickInstanceID(SDL_GameControllerGetJoystick(g_app.pad));
					if (id == ev.cdevice.which) {
						SDL_GameControllerClose(g_app.pad);
						g_app.pad = nullptr;
					}
				}
				break;
			case SDL_KEYDOWN:
				if (ev.key.repeat) break;
				if (ev.key.keysym.scancode < SDL_NUM_SCANCODES) g_key_latch[ev.key.keysym.scancode] = kKeyLatchTicks;
				if (ev.key.keysym.sym == SDLK_ESCAPE) {
					if (g_app.state == STATE_RUNNING) {
						g_app.state = STATE_PAUSED;
					} else if (g_app.state == STATE_PAUSED) {
						g_app.state = STATE_RUNNING;
						g_app.last_tick_ms = emscripten_get_now();
						g_app.frame_accum_ms = 0.0;
					}
				} else if (ev.key.keysym.sym == SDLK_F3 && g_app.board_initialized) {
					g_app.board.reset();
				}
				break;
			default:
				break;
		}
	}
}

void main_tick() {
	process_sdl_events();

	const double now_ms = emscripten_get_now();
	double dt_ms = now_ms - g_app.last_tick_ms;
	g_app.last_tick_ms = now_ms;
	dt_ms = std::clamp(dt_ms, 0.0, 50.0);

	constexpr double kFramePeriodMs = 1000.0 / mk1::Mk1Board::kFrameRateHz;
	constexpr double kSamplesPerFrame = static_cast<double>(kSampleRate) / mk1::Mk1Board::kFrameRateHz;

	if (g_app.state == STATE_RUNNING && g_app.board_initialized) {
		poll_inputs();
		g_app.frame_accum_ms += dt_ms;
		std::array<float, 1024> audio_buf{};
		auto step_frame = [&] {
			g_app.sample_accum += kSamplesPerFrame;
			const int n_samples = std::clamp(static_cast<int>(g_app.sample_accum), 1, static_cast<int>(audio_buf.size()));
			g_app.sample_accum -= n_samples;

			g_app.board.run_frame(audio_buf.data(), n_samples, kSampleRate);
			push_audio_samples(audio_buf.data(), n_samples);
			++g_app.fps_frames;

			if (++g_app.nvram_sync_counter >= 300) {
				g_app.nvram_sync_counter = 0;
				if (g_app.board.nvram_dirty() && g_app.board.save_nvram(kNvramPath)) {
					notify_fs_sync();
				}
			}
		};

		// While the audio device is consuming samples, pace the emulation by the audio buffer level:
		// the sound card clock and the display refresh drift apart, and pacing by the display left the
		// buffer running dry (audible gaps / "lag"). Otherwise (audio still locked by the browser),
		// fall back to wall-clock pacing.
		const bool audio_live = g_app.audio_dev && (now_ms - g_app.last_audio_cb_ms) < 250.0;
		if (audio_live) {
			for (int steps = 0; steps < 4; ++steps) {
				SDL_LockAudioDevice(g_app.audio_dev);
				const size_t queued = g_app.ring_count;
				SDL_UnlockAudioDevice(g_app.audio_dev);
				if (queued >= kAudioTargetSamples) break;
				step_frame();
			}
			g_app.frame_accum_ms = 0.0;
		} else {
			int max_steps = 2;
			while (g_app.frame_accum_ms >= kFramePeriodMs && max_steps-- > 0) {
				g_app.frame_accum_ms -= kFramePeriodMs;
				step_frame();
			}
		}
		if (g_app.frame_accum_ms > kFramePeriodMs * 2.0) {
			g_app.frame_accum_ms = 0.0;
		}
	}

	g_app.fps_timer_ms += dt_ms;
	if (g_app.fps_timer_ms >= 500.0) {
		g_app.fps = static_cast<int>(std::lround((g_app.fps_frames * 1000.0) / g_app.fps_timer_ms));
		g_app.fps_frames = 0;
		g_app.fps_timer_ms = 0.0;
	}

	int css_w = 800;
	int css_h = 600;
	double css_wd = 0.0, css_hd = 0.0;
	if (emscripten_get_element_css_size("#canvas", &css_wd, &css_hd) == EMSCRIPTEN_RESULT_SUCCESS &&
	    css_wd >= 1.0 && css_hd >= 1.0) {
		const double dpr = std::clamp(emscripten_get_device_pixel_ratio(), 1.0, 2.0);
		css_w = static_cast<int>(css_wd * dpr);
		css_h = static_cast<int>(css_hd * dpr);
		int cur_w = 0, cur_h = 0;
		SDL_GL_GetDrawableSize(g_app.window, &cur_w, &cur_h);
		if (cur_w != css_w || cur_h != css_h) {
			SDL_SetWindowSize(g_app.window, css_w, css_h);
		}
	}

	int draw_w = 0, draw_h = 0;
	SDL_GL_GetDrawableSize(g_app.window, &draw_w, &draw_h);

	const uint32_t *fb = g_app.board_initialized ? g_app.board.framebuffer() : nullptr;
	g_app.renderer.render(fb, draw_w, draw_h);
	SDL_GL_SwapWindow(g_app.window);
}

bool start_mk1_internal() {
	mk1::Mk1RomSet roms;
	std::string err;
	if (!mk1::load_mk1_roms(kRomsDir, roms, err)) {
		std::fprintf(stderr, "%s\n", err.c_str());
		return false;
	}

	g_app.board.init(roms);
	g_app.board.set_dips_raw(g_app.saved_dsw);
	if (!g_app.board.load_nvram(kNvramPath)) {
		// First boot: let the ROM initialize factory CMOS defaults, persist them, and reboot straight into gameplay.
		for (int i = 0; i < 80; ++i) {
			g_app.board.run_frame(nullptr, 0, kSampleRate);
		}
		if (g_app.board.save_nvram(kNvramPath)) {
			notify_fs_sync();
		}
		g_app.board.reset();
	}
	g_app.board_initialized = true;
	g_app.state = STATE_RUNNING;
	g_app.last_tick_ms = emscripten_get_now();
	g_app.frame_accum_ms = 0.0;
	g_app.sample_accum = 0.0;

	if (g_app.audio_dev) {
		SDL_PauseAudioDevice(g_app.audio_dev, 0);
	}
	std::printf("Mortal Kombat 1 (%s) iniciado.\n", roms.revision.c_str());
	return true;
}

} // namespace

extern "C" {

EMSCRIPTEN_KEEPALIVE void web_refresh_roms() {
	g_app.roms_available = mk1::has_mk1_roms(kRomsDir);
}

EMSCRIPTEN_KEEPALIVE void web_set_input_mask(uint32_t mask) {
	g_app.touch_mask = mask;
}

EMSCRIPTEN_KEEPALIVE int web_start_game(const char *id) {
	if (id && std::strcmp(id, "mk") != 0) return 0;
	return start_mk1_internal() ? 1 : 0;
}

EMSCRIPTEN_KEEPALIVE void web_set_shader(int idx) {
	g_app.renderer.set_shader(idx);
	save_ini();
}

EMSCRIPTEN_KEEPALIVE int web_get_shader() {
	return g_app.renderer.shader();
}

EMSCRIPTEN_KEEPALIVE void web_set_volume(float vol) {
	g_app.volume = std::clamp(vol, 0.0f, 1.0f);
	save_ini();
}

EMSCRIPTEN_KEEPALIVE float web_get_volume() {
	return g_app.volume;
}

EMSCRIPTEN_KEEPALIVE int web_set_cheat(const char *id, int on) {
	if (!id || !g_app.board_initialized) return 0;
	g_app.board.set_cheat(id, on != 0);
	return 1;
}

EMSCRIPTEN_KEEPALIVE int web_get_cheat(const char *id) {
	if (!id || !g_app.board_initialized) return 0;
	return g_app.board.get_cheat(id) ? 1 : 0;
}

EMSCRIPTEN_KEEPALIVE int web_set_dip(const char *name, int on) {
	if (!name || !g_app.board_initialized) return 0;
	g_app.board.set_dip(name, on != 0);
	g_app.saved_dsw = g_app.board.dips();
	save_ini();
	return 1;
}

EMSCRIPTEN_KEEPALIVE int web_get_dip(const char *name) {
	if (!name || !g_app.board_initialized) return 0;
	return g_app.board.get_dip(name) ? 1 : 0;
}

EMSCRIPTEN_KEEPALIVE void web_action(const char *act) {
	if (!act) return;
	if (std::strcmp(act, "reset") == 0 && g_app.board_initialized) {
		g_app.board.reset();
		g_app.state = STATE_RUNNING;
		g_app.last_tick_ms = emscripten_get_now();
		g_app.frame_accum_ms = 0.0;
	} else if (std::strcmp(act, "menu") == 0) {
		if (g_app.state == STATE_RUNNING) {
			g_app.state = STATE_PAUSED;
		} else if (g_app.state == STATE_PAUSED) {
			g_app.state = STATE_RUNNING;
			g_app.last_tick_ms = emscripten_get_now();
			g_app.frame_accum_ms = 0.0;
		}
	} else if (std::strcmp(act, "launcher") == 0) {
		if (g_app.board_initialized && g_app.board.save_nvram(kNvramPath)) notify_fs_sync();
		g_app.state = STATE_STOPPED;
	} else if (std::strcmp(act, "save_nvram") == 0 && g_app.board_initialized) {
		if (g_app.board.save_nvram(kNvramPath)) notify_fs_sync();
	}
}

EMSCRIPTEN_KEEPALIVE int web_get_state() {
	return g_app.state;
}

EMSCRIPTEN_KEEPALIVE int web_get_fps() {
	return g_app.fps;
}

} // extern "C"

int main(int, char **) {
	std::error_code ec;
	fs::create_directories(kRomsDir, ec);
	fs::create_directories(kSavesDir, ec);

	if (SDL_Init(SDL_INIT_VIDEO | SDL_INIT_AUDIO | SDL_INIT_GAMECONTROLLER) != 0) {
		std::fprintf(stderr, "SDL_Init failed: %s\n", SDL_GetError());
		return 1;
	}

	SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK, SDL_GL_CONTEXT_PROFILE_ES);
	SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, 2);
	SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, 0);
	SDL_GL_SetAttribute(SDL_GL_DOUBLEBUFFER, 1);

	g_app.window = SDL_CreateWindow(
		"MK 1 - 1992",
		SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED,
		800, 600,
		SDL_WINDOW_OPENGL | SDL_WINDOW_RESIZABLE
	);
	if (!g_app.window) {
		std::fprintf(stderr, "SDL_CreateWindow failed: %s\n", SDL_GetError());
		return 1;
	}

	g_app.gl_ctx = SDL_GL_CreateContext(g_app.window);
	if (!g_app.gl_ctx) {
		std::fprintf(stderr, "SDL_GL_CreateContext failed: %s\n", SDL_GetError());
		return 1;
	}

	if (!g_app.renderer.init()) {
		std::fprintf(stderr, "GlRenderer init failed\n");
		return 1;
	}

	load_ini();

	SDL_AudioSpec want{};
	want.freq = kSampleRate;
	want.format = AUDIO_F32SYS;
	want.channels = 1;
	want.samples = 1024;
	want.callback = audio_callback;
	g_app.audio_dev = SDL_OpenAudioDevice(nullptr, 0, &want, nullptr, 0);

	for (int i = 0; i < SDL_NumJoysticks(); ++i) {
		if (SDL_IsGameController(i)) {
			g_app.pad = SDL_GameControllerOpen(i);
			break;
		}
	}

	g_app.last_tick_ms = emscripten_get_now();
	web_refresh_roms();
	if (g_app.roms_available) {
		start_mk1_internal();
	}

	emscripten_set_main_loop(main_tick, 0, 0);
	return 0;
}
