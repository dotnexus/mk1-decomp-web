#pragma once

#include "emu.h"
#include "cpu/tms34010/tms34010.h"
#include "mk1_audio.h"
#include "mk1_rom.h"
#include "mk1_video.h"

#include <array>
#include <cstdint>
#include <memory>
#include <string>
#include <vector>

namespace mk1 {

/// Complete Midway T-Unit Mortal Kombat 1 (1992) arcade board.
class Mk1Board {
public:
	static constexpr uint32_t kMainClock     = 50000000u; // 50 MHz XTAL (/8 = 6.25 MHz cycles)
	static constexpr uint32_t kPixelClock    = 4000000u;  // 8 MHz XTAL / 2
	static constexpr int      kPixelsPerClk  = 2;
	static constexpr double   kFrameRateHz   = 8000000.0 / (506.0 * 289.0); // ~54.70684 Hz
	static constexpr uint16_t kDefaultDsw    = 0xF68Du;   // Free Play ON (coinage 0x008C), Comic Offer OFF (0x0800=0), Skip POST ON, Blood/Violence ON

	Mk1Board();
	~Mk1Board();

	Mk1Board(const Mk1Board &) = delete;
	Mk1Board &operator=(const Mk1Board &) = delete;

	void init(const Mk1RomSet &roms);
	void reset();

	/// Sets active-high P1/P2/coin/start bits (internally inverted to arcade active-low).
	void set_inputs(uint16_t in0_active_high, uint16_t in1_active_high);

	void set_dip(const std::string &name, bool on);
	bool get_dip(const std::string &name) const;
	uint16_t dips() const { return m_dsw; }
	void set_dips_raw(uint16_t dsw) { m_dsw = dsw; }

	void set_cheat(const std::string &id, bool on);
	bool get_cheat(const std::string &id) const;

	bool save_nvram(const std::string &path);
	bool load_nvram(const std::string &path);
	bool nvram_dirty() const { return m_nvram_dirty; }

	void run_frame(float *audio_out, int audio_samples, int sample_rate = 48000);

	const uint32_t *framebuffer() const { return m_video.framebuffer(); }

private:
	uint16_t mem_read16(offs_t bit_addr);
	void mem_write16(offs_t bit_addr, uint16_t data, uint16_t mem_mask);

	uint16_t prot_read();
	void prot_write(uint16_t data, uint16_t mem_mask);

	uint16_t sound_state_read();
	void sound_write(uint32_t word_offset, uint16_t data, uint16_t mem_mask);

	void apply_cheats();

	running_machine m_machine;
	screen_device m_screen;
	std::unique_ptr<tms34010_device> m_cpu;
	Mk1Video m_video;
	Mk1Audio m_audio;

	std::vector<uint8_t>  m_main_rom;
	std::vector<uint16_t> m_dram;         // 512 KB DRAM (262,144 words)
	std::array<uint16_t, 8192> m_cmos{};  // 16 KB battery-backed CMOS NVRAM

	uint16_t m_in0 = 0xFFFFu;
	uint16_t m_in1 = 0xFFFFu;
	uint16_t m_in2 = 0xFFFFu;
	uint16_t m_dsw = kDefaultDsw;

	uint32_t m_prot_index = 0;
	int      m_fake_sound_state = 0;
	bool     m_cmos_write_enable = false;
	bool     m_nvram_dirty = false;

	bool m_cheat_energy1 = false;
	bool m_cheat_energy2 = false;
	bool m_cheat_pit     = false;

	double m_cpu_cycle_accum = 0.0;
};

} // namespace mk1
