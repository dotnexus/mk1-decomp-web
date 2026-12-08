#pragma once

#include <cstdint>
#include <string>
#include <vector>

namespace mk1 {

struct Mk1RomSet {
	static constexpr size_t kMainCpuSize  = 0x100000; // 1 MB (16-bit LE interleaved)
	static constexpr size_t kSoundCpuSize = 0x050000; // 320 KB (U3 at 0x10000..0x4ffff)
	static constexpr size_t kOkiRomSize   = 0x100000; // 1 MB (U12 + U13 mirrored)
	static constexpr size_t kVideoGfxSize = 0xC00000; // 12 MB T-Unit GFX space

	std::vector<uint8_t> main_cpu;
	std::vector<uint8_t> sound_cpu;
	std::vector<uint8_t> oki_rom;
	std::vector<uint8_t> video_gfx;
	std::string revision;
};

/// Returns true if a valid MK1 rev 5.0 or rev 4.0 ROM set exists in `roms_dir` (zip or loose files).
bool has_mk1_roms(const std::string &roms_dir);

/// Loads and CRC32-verifies MK1 ROM chips from `.zip` archives or loose files in `roms_dir`.
bool load_mk1_roms(const std::string &roms_dir, Mk1RomSet &out, std::string &err);

} // namespace mk1
