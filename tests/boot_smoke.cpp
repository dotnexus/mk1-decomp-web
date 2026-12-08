// Headless boot smoke test for the MK1 engine.
//
// Mirrors the web startup flow (blank CMOS -> factory init -> reset) and then checks that the
// game reaches its attract screen with video and audio. It needs the user's own ROM set, which is
// not part of the repository, so it reports SKIP (exit 0) when the ROMs are missing.
//
// Regression guard for: the display interrupt (DI) being generated on only a handful of frames,
// which made the game's frame-based timing run ~20x slow and ended in an endless soft-reboot loop.

#include "mk1_board.h"
#include "mk1_rom.h"

#include <cmath>
#include <cstdio>
#include <string>
#include <vector>

namespace {

constexpr int kSampleRate = 48000;
constexpr int kSamplesPerFrame = 878; // 48000 / 54.7 Hz
constexpr int kWarmupFrames = 80;
constexpr int kRunFrames = 300;
constexpr int kMinLitPixels = 20000; // the attract screen lights up ~100k of 101,600 pixels

int lit_pixels(const uint32_t *fb) {
	int n = 0;
	for (int i = 0; i < mk1::Mk1Video::kScreenWidth * mk1::Mk1Video::kScreenHeight; ++i) {
		if ((fb[i] & 0x00FFFFFFu) != 0) ++n;
	}
	return n;
}

} // namespace

int main(int argc, char **argv) {
	const std::string roms_dir = argc > 1 ? argv[1] : "web/roms";
	const std::string nv_path = "boot_smoke_cmos.nv";

	if (!mk1::has_mk1_roms(roms_dir)) {
		std::printf("SKIP: no MK1 ROM set found in '%s'\n", roms_dir.c_str());
		return 0;
	}

	mk1::Mk1RomSet roms;
	std::string err;
	if (!mk1::load_mk1_roms(roms_dir, roms, err)) {
		std::printf("FAIL: %s\n", err.c_str());
		return 1;
	}

	std::remove(nv_path.c_str());

	mk1::Mk1Board board;
	board.init(roms);
	for (int i = 0; i < kWarmupFrames; ++i) board.run_frame(nullptr, 0, kSampleRate);
	if (!board.save_nvram(nv_path)) {
		std::printf("FAIL: could not write NVRAM\n");
		return 1;
	}
	board.reset();
	board.load_nvram(nv_path);

	std::vector<float> audio(kSamplesPerFrame + 64);
	long audible_samples = 0;
	int lit_at_end = 0;
	for (int f = 0; f < kRunFrames; ++f) {
		board.run_frame(audio.data(), kSamplesPerFrame, kSampleRate);
		for (int i = 0; i < kSamplesPerFrame; ++i) {
			if (std::fabs(audio[i]) > 1e-4f) ++audible_samples;
		}
		if (f == kRunFrames - 1) lit_at_end = lit_pixels(board.framebuffer());
	}
	std::remove(nv_path.c_str());

	std::printf("lit pixels at frame %d: %d (min %d)\n", kRunFrames, lit_at_end, kMinLitPixels);
	std::printf("audible samples: %ld\n", audible_samples);

	if (lit_at_end < kMinLitPixels) {
		std::printf("FAIL: game did not reach the attract screen\n");
		return 1;
	}
	if (audible_samples == 0) {
		std::printf("FAIL: no audio produced\n");
		return 1;
	}
	std::printf("PASS\n");
	return 0;
}
