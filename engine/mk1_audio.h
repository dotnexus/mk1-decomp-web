#pragma once

#include "emu.h"
#include "mk1_rom.h"
#include "sound/okiadpcm.h"
#include "ymfm_opm.h"

#include <array>
#include <cstdint>
#include <memory>
#include <vector>

class mc6809e_device;

namespace mk1 {

/// Midway/Williams ADPCM sound board (MC6809E @ 2 MHz + YM2151 + OKIM6295 + 8-bit DAC).
class Mk1Audio final : public ymfm::ymfm_interface {
public:
	static constexpr uint32_t kMasterClock = 8000000;
	static constexpr uint32_t kCpuClock    = kMasterClock / 4; // 2.000 MHz
	static constexpr uint32_t kFmClock     = 3579545;          // YM2151 3.579545 MHz
	static constexpr uint32_t kOkiClock    = kMasterClock / 8; // 1.000 MHz, PIN7=HIGH -> /132

	Mk1Audio();
	~Mk1Audio() override;

	Mk1Audio(const Mk1Audio &) = delete;
	Mk1Audio &operator=(const Mk1Audio &) = delete;

	void init(const Mk1RomSet &roms);
	void reset();

	void write_reset(bool asserted);
	void write_command(uint8_t cmd);
	void generate_samples(float *out_mono, int count, int sample_rate = 48000);

protected:
	void ymfm_set_timer(uint32_t tnum, int32_t duration_in_clocks) override;
	void ymfm_set_busy_end(uint32_t clocks) override;
	bool ymfm_is_busy() override;
	void ymfm_update_irq(bool asserted) override;

private:
	struct OkiVoice {
		bool playing = false;
		uint32_t base_offset = 0;
		uint32_t sample = 0;
		uint32_t count = 0;
		float volume = 1.0f;
		oki_adpcm_state adpcm;
	};

	uint8_t cpu_read(offs_t addr);
	void cpu_write(offs_t addr, uint8_t data);

	uint8_t oki_read_rom(uint32_t addr) const;
	uint8_t oki_status_read() const;
	void oki_command_write(uint8_t data);
	float step_oki();

	void step_ym_clocks(int clocks);

	running_machine m_machine;
	std::unique_ptr<mc6809e_device> m_cpu;
	std::unique_ptr<ymfm::ym2151> m_ym2151;

	std::vector<uint8_t> m_cpu_rom;
	std::vector<uint8_t> m_oki_rom;
	std::array<uint8_t, 0x2000> m_ram{};       // 8 KB work RAM ($0000-$1fff)
	std::array<uint8_t, 43>     m_hidden_ram{}; // MK1 hidden RAM protection ($fb9c-$fbc6)

	std::array<OkiVoice, 4> m_oki_voices{};
	int m_oki_cmd = -1;
	uint8_t m_oki_bank = 0;
	uint8_t m_rom_bank = 0;
	uint8_t m_latch = 0;
	uint8_t m_talkback = 0;
	bool m_halted = false;

	float m_dac_sample = 0.0f;
	float m_ym_last_mono = 0.0f;

	std::array<int32_t, 2> m_ym_timer_clocks{-1, -1};
	int32_t m_ym_busy_clocks = 0;
	int32_t m_ym_sample_div = 0;

	double m_cpu_cycle_accum = 0.0;
	double m_ym_clock_accum = 0.0;
	double m_oki_step_accum = 0.0;
	float m_oki_prev = 0.0f;
	float m_oki_cur = 0.0f;
	float m_ym_sum = 0.0f;
	int m_ym_count = 0;
};

} // namespace mk1
