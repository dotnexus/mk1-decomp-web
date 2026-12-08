#include "mk1_audio.h"

#include "cpu/m6809/m6809.h"

#include <algorithm>
#include <cmath>

namespace mk1 {

namespace {

constexpr float kOkiVolumeTable[16] = {
	32.0f / 32.0f, 22.0f / 32.0f, 16.0f / 32.0f, 11.0f / 32.0f,
	 8.0f / 32.0f,  6.0f / 32.0f,  4.0f / 32.0f,  3.0f / 32.0f,
	 2.0f / 32.0f,  0.0f,          0.0f,          0.0f,
	 0.0f,          0.0f,          0.0f,          0.0f
};

// Matches MAME Williams ADPCM OKIM6295 bank wiring (U12 @ 0x00000, U13 @ 0x80000).
constexpr uint32_t kOkiBankOffsets[8] = {
	0x40000, 0x40000, 0x20000, 0x00000,
	0xE0000, 0xC0000, 0xA0000, 0x80000
};

constexpr uint16_t kHiddenRamStart = 0xFB9C;
constexpr uint16_t kHiddenRamEnd   = 0xFBC6;

} // namespace

Mk1Audio::Mk1Audio() = default;
Mk1Audio::~Mk1Audio() = default;

void Mk1Audio::init(const Mk1RomSet &roms) {
	m_cpu_rom = roms.sound_cpu;
	m_oki_rom = roms.oki_rom;

	machine_config mconfig;
	m_cpu = std::make_unique<mc6809e_device>(mconfig, "soundcpu", nullptr, kCpuClock);
	m_cpu->set_machine(m_machine);

	auto &space = m_cpu->space(AS_PROGRAM);
	space.r8 = [this](offs_t addr) { return cpu_read(addr); };
	space.w8 = [this](offs_t addr, uint8_t val) { cpu_write(addr, val); };

	m_cpu->start();
	m_ym2151 = std::make_unique<ymfm::ym2151>(*this);

	reset();
}

void Mk1Audio::reset() {
	m_ram.fill(0);
	m_hidden_ram.fill(0);
	for (auto &v : m_oki_voices) {
		v = OkiVoice{};
		v.adpcm.reset();
	}
	m_oki_cmd = -1;
	m_oki_bank = 0;
	m_rom_bank = 0;
	m_latch = 0;
	m_talkback = 0;
	m_halted = false;
	m_dac_sample = 0.0f;
	m_ym_last_mono = 0.0f;
	m_ym_timer_clocks = {-1, -1};
	m_ym_busy_clocks = 0;
	m_ym_sample_div = 0;
	m_cpu_cycle_accum = 0.0;
	m_ym_clock_accum = 0.0;
	m_oki_step_accum = 0.0;
	m_oki_prev = m_oki_cur = 0.0f;
	m_ym_sum = 0.0f;
	m_ym_count = 0;

	if (m_ym2151) m_ym2151->reset();
	if (m_cpu) {
		m_cpu->set_input_line(M6809_FIRQ_LINE, CLEAR_LINE);
		m_cpu->set_input_line(M6809_IRQ_LINE, CLEAR_LINE);
		m_cpu->set_input_line(INPUT_LINE_NMI, CLEAR_LINE);
		m_cpu->reset();
	}
}

void Mk1Audio::write_reset(bool asserted) {
	if (asserted) {
		m_halted = true;
		m_rom_bank = 0;
		m_oki_bank = 0;
		m_oki_cmd = -1;
		for (auto &v : m_oki_voices) {
			v.playing = false;
			v.adpcm.reset();
		}
		m_ym_timer_clocks = {-1, -1};
		m_ym_busy_clocks = 0;
		if (m_ym2151) m_ym2151->reset();
		if (m_cpu) {
			m_cpu->set_input_line(M6809_FIRQ_LINE, CLEAR_LINE);
			m_cpu->set_input_line(M6809_IRQ_LINE, CLEAR_LINE);
			m_cpu->set_input_line(INPUT_LINE_NMI, CLEAR_LINE);
		}
	} else if (m_halted) {
		m_halted = false;
		if (m_cpu) {
			m_cpu->set_input_line(M6809_FIRQ_LINE, CLEAR_LINE);
			m_cpu->set_input_line(M6809_IRQ_LINE, CLEAR_LINE);
			m_cpu->set_input_line(INPUT_LINE_NMI, CLEAR_LINE);
			m_cpu->reset();
		}
	}
}

void Mk1Audio::write_command(uint8_t cmd) {
	m_latch = cmd;
	if (!m_cpu || m_halted) return;
	m_cpu->set_input_line(M6809_IRQ_LINE, ASSERT_LINE);
	// Run a brief burst so the 6809 latches rapid consecutive commands before the next write.
	m_cpu->run_cycles(250);
}

void Mk1Audio::ymfm_set_timer(uint32_t tnum, int32_t duration_in_clocks) {
	if (tnum < 2) {
		m_ym_timer_clocks[tnum] = duration_in_clocks;
	}
}

void Mk1Audio::ymfm_set_busy_end(uint32_t clocks) {
	m_ym_busy_clocks = static_cast<int32_t>(clocks);
}

bool Mk1Audio::ymfm_is_busy() {
	return m_ym_busy_clocks > 0;
}

void Mk1Audio::ymfm_update_irq(bool asserted) {
	if (m_cpu) {
		m_cpu->set_input_line(M6809_FIRQ_LINE, asserted ? ASSERT_LINE : CLEAR_LINE);
	}
}

uint8_t Mk1Audio::oki_read_rom(uint32_t addr) const {
	addr &= 0x3FFFFu;
	if (m_oki_rom.empty()) return 0xFF;
	uint32_t phys = 0;
	if (addr < 0x20000u) {
		phys = kOkiBankOffsets[m_oki_bank & 7u] + addr;
	} else {
		phys = 0x60000u + (addr - 0x20000u);
	}
	if (phys < m_oki_rom.size()) return m_oki_rom[phys];
	return 0xFF;
}

uint8_t Mk1Audio::oki_status_read() const {
	uint8_t result = 0xF0;
	for (size_t i = 0; i < m_oki_voices.size(); ++i) {
		if (m_oki_voices[i].playing) {
			result |= static_cast<uint8_t>(1u << i);
		}
	}
	return result;
}

void Mk1Audio::oki_command_write(uint8_t data) {
	if (m_oki_cmd != -1) {
		const int voice_mask = data >> 4;
		const float volume = kOkiVolumeTable[data & 0x0F];
		const uint32_t phrase_base = static_cast<uint32_t>(m_oki_cmd) * 8u;

		for (size_t i = 0; i < m_oki_voices.size(); ++i) {
			if ((voice_mask & (1 << i)) == 0) continue;
			auto &voice = m_oki_voices[i];
			if (voice.playing) continue;

			uint32_t start = (uint32_t(oki_read_rom(phrase_base + 0)) << 16) |
			                 (uint32_t(oki_read_rom(phrase_base + 1)) << 8) |
			                  uint32_t(oki_read_rom(phrase_base + 2));
			start &= 0x3FFFFu;

			uint32_t stop = (uint32_t(oki_read_rom(phrase_base + 3)) << 16) |
			                (uint32_t(oki_read_rom(phrase_base + 4)) << 8) |
			                 uint32_t(oki_read_rom(phrase_base + 5));
			stop &= 0x3FFFFu;

			if (start < stop) {
				voice.playing = true;
				voice.base_offset = start;
				voice.sample = 0;
				voice.count = 2u * (stop - start + 1u);
				voice.adpcm.reset();
				voice.volume = volume;
			}
		}
		m_oki_cmd = -1;
	} else if (data & 0x80u) {
		m_oki_cmd = data & 0x7Fu;
	} else {
		int voice_mask = data >> 3;
		for (auto &voice : m_oki_voices) {
			if (voice_mask & 1) voice.playing = false;
			voice_mask >>= 1;
		}
	}
}

float Mk1Audio::step_oki() {
	float mix = 0.0f;
	for (auto &voice : m_oki_voices) {
		if (!voice.playing) continue;
		const uint8_t byte = oki_read_rom(voice.base_offset + (voice.sample >> 1));
		const uint8_t nibble = static_cast<uint8_t>((byte >> (((voice.sample & 1u) << 2) ^ 4u)) & 0x0Fu);
		const int16_t pcm = voice.adpcm.clock(nibble);
		mix += (static_cast<float>(pcm) / 2048.0f) * voice.volume;
		if (++voice.sample >= voice.count) {
			voice.playing = false;
		}
	}
	return mix;
}

uint8_t Mk1Audio::cpu_read(offs_t addr) {
	const uint16_t a = static_cast<uint16_t>(addr & 0xFFFFu);
	if (a < 0x2000u) {
		return m_ram[a];
	}
	if (a >= 0x2400u && a < 0x2800u) {
		return m_ym2151 ? m_ym2151->read(a & 1u) : 0xFF;
	}
	if (a >= 0x2C00u && a < 0x3000u) {
		return oki_status_read();
	}
	if (a >= 0x3000u && a < 0x3400u) {
		if (m_cpu) m_cpu->set_input_line(M6809_IRQ_LINE, CLEAR_LINE);
		return m_latch;
	}
	if (a >= 0x4000u && a < 0xC000u) {
		const size_t phys = 0x10000u + size_t(m_rom_bank & 7u) * 0x8000u + (a - 0x4000u);
		return phys < m_cpu_rom.size() ? m_cpu_rom[phys] : 0xFF;
	}
	if (a >= 0xC000u) {
		if (a >= kHiddenRamStart && a <= kHiddenRamEnd) {
			return m_hidden_ram[a - kHiddenRamStart];
		}
		const size_t phys = 0x4C000u + (a - 0xC000u);
		return phys < m_cpu_rom.size() ? m_cpu_rom[phys] : 0xFF;
	}
	return 0xFF;
}

void Mk1Audio::cpu_write(offs_t addr, uint8_t data) {
	const uint16_t a = static_cast<uint16_t>(addr & 0xFFFFu);
	if (a < 0x2000u) {
		m_ram[a] = data;
		return;
	}
	if (a >= 0x2000u && a < 0x2400u) {
		m_rom_bank = data & 7u;
		return;
	}
	if (a >= 0x2400u && a < 0x2800u) {
		if (m_ym2151) m_ym2151->write(a & 1u, data);
		return;
	}
	if (a >= 0x2800u && a < 0x2C00u) {
		m_dac_sample = static_cast<float>(int(data) - 128) / 128.0f;
		return;
	}
	if (a >= 0x2C00u && a < 0x3000u) {
		oki_command_write(data);
		return;
	}
	if (a >= 0x3400u && a < 0x3800u) {
		m_oki_bank = data & 7u;
		return;
	}
	if (a >= 0x3C00u && a < 0x4000u) {
		m_talkback = data;
		return;
	}
	if (a >= kHiddenRamStart && a <= kHiddenRamEnd) {
		m_hidden_ram[a - kHiddenRamStart] = data;
	}
}

void Mk1Audio::step_ym_clocks(int clocks) {
	if (!m_ym2151 || clocks <= 0) return;

	if (m_ym_busy_clocks > 0) {
		m_ym_busy_clocks = std::max(0, m_ym_busy_clocks - clocks);
	}
	for (uint32_t t = 0; t < 2; ++t) {
		if (m_ym_timer_clocks[t] >= 0) {
			m_ym_timer_clocks[t] -= clocks;
			if (m_ym_timer_clocks[t] <= 0) {
				m_ym_timer_clocks[t] = -1;
				m_engine->engine_timer_expired(t);
			}
		}
	}

	m_ym_sample_div += clocks;
	while (m_ym_sample_div >= 64) {
		m_ym_sample_div -= 64;
		ymfm::ym2151::output_data out;
		m_ym2151->generate(&out, 1);
		m_ym_last_mono = static_cast<float>(out.data[0] + out.data[1]) * (0.5f / 32768.0f);
		m_ym_sum += m_ym_last_mono;
		++m_ym_count;
	}
}

void Mk1Audio::generate_samples(float *out_mono, int count, int sample_rate) {
	if (!out_mono || count <= 0 || sample_rate <= 0) return;

	const double sr = static_cast<double>(sample_rate);
	const double cpu_per_sample = static_cast<double>(kCpuClock) / sr;
	const double ym_per_sample  = static_cast<double>(kFmClock) / sr;
	const double oki_rate       = static_cast<double>(kOkiClock) / 132.0;
	const double oki_per_sample = oki_rate / sr;

	for (int i = 0; i < count; ++i) {
		m_cpu_cycle_accum += cpu_per_sample;
		const int cpu_cycles = static_cast<int>(m_cpu_cycle_accum);
		if (cpu_cycles > 0) {
			m_cpu_cycle_accum -= cpu_cycles;
			if (m_cpu && !m_halted) {
				m_cpu->run_cycles(cpu_cycles);
			}
		}

		m_ym_clock_accum += ym_per_sample;
		const int ym_clocks = static_cast<int>(m_ym_clock_accum);
		if (ym_clocks > 0) {
			m_ym_clock_accum -= ym_clocks;
			step_ym_clocks(ym_clocks);
		}
		// YM2151 runs at ~55.9 kHz: average the chip samples that fell inside this
		// output sample (box filter) instead of picking one, which aliased.
		const float ym = m_ym_count > 0 ? m_ym_sum / static_cast<float>(m_ym_count) : m_ym_last_mono;
		m_ym_sum = 0.0f;
		m_ym_count = 0;

		// OKI runs at ~7.6 kHz: linearly interpolate between its last two outputs
		// instead of holding each one, which produced harsh stair-step imaging.
		m_oki_step_accum += oki_per_sample;
		const int oki_steps = static_cast<int>(m_oki_step_accum);
		if (oki_steps > 0) {
			m_oki_step_accum -= oki_steps;
			for (int s = 0; s < oki_steps; ++s) {
				m_oki_prev = m_oki_cur;
				m_oki_cur = step_oki();
			}
		}
		const float frac = static_cast<float>(m_oki_step_accum);
		const float oki_sum = m_oki_prev + (m_oki_cur - m_oki_prev) * frac;

		// Plain linear mix (no saturation curve, which audibly compressed and distorted the output).
		const float mixed = ym * 0.20f + oki_sum * 0.30f + m_dac_sample * 0.20f;
		out_mono[i] = std::clamp(mixed, -1.0f, 1.0f);
	}
}

} // namespace mk1
