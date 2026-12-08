#include "mk1_board.h"

#include <algorithm>
#include <cstdio>
#include <cstring>

namespace mk1 {

namespace {

// MK1 T-Unit security LFSR lookup table (matches MAME midtunit_m.cpp).
constexpr uint8_t kMkProtValues[] = {
	0x13, 0x27, 0x0F, 0x1F, 0x3E, 0x3D, 0x3B, 0x37,
	0x2E, 0x1C, 0x38, 0x31, 0x22, 0x05, 0x0A, 0x15,
	0x2B, 0x16, 0x2D, 0x1A, 0x34, 0x28, 0x10, 0x21,
	0x03, 0x06, 0x0C, 0x19, 0x32, 0x24, 0x09, 0x13,
	0x27, 0x0F, 0x1F, 0x3E, 0x3D, 0x3B, 0x37, 0x2E,
	0x1C, 0x38, 0x31, 0x22, 0x05, 0x0A, 0x15, 0x2B,
	0x16, 0x2D, 0x1A, 0x34, 0x28, 0x10, 0x21, 0x03,
	0xFF
};

constexpr size_t kDramWords = 0x40000; // 512 KB DRAM as 262,144 x 16-bit words

} // namespace

Mk1Board::Mk1Board() = default;
Mk1Board::~Mk1Board() = default;

void Mk1Board::init(const Mk1RomSet &roms) {
	m_main_rom = roms.main_cpu;
	m_dram.assign(kDramWords, 0);
	m_cmos.fill(0);

	m_screen.set_scheduler(&m_machine.scheduler());
	m_screen.configure(506, 289, rectangle(100, 499, 20, 273),
	                   attotime::from_ticks(506ULL * 289ULL, 8000000u));

	machine_config mconfig;
	m_cpu = std::make_unique<tms34010_device>(mconfig, "maincpu", nullptr, kMainClock);
	m_cpu->set_machine(m_machine);
	m_cpu->set_screen(&m_screen);
	m_cpu->set_halt_on_reset(false);
	m_cpu->set_pixel_clock(kPixelClock);
	m_cpu->set_pixels_per_clock(kPixelsPerClk);

	m_video.init(m_machine, roms, [this](int state) {
		if (m_cpu) m_cpu->set_input_line(INPUT_LINE_IRQ0, state);
	});
	m_audio.init(roms);

	m_cpu->set_scanline_ind16_callback([this](screen_device &scr, bitmap_ind16 &bmp, int scanline,
	                                          const tms340x0_device::display_params *params) {
		m_video.scanline_update(scr, bmp, scanline, params);
	});
	m_cpu->set_shiftreg_in_callback([this](offs_t address, uint16_t *shiftreg) {
		m_video.to_shiftreg(address, shiftreg);
	});
	m_cpu->set_shiftreg_out_callback([this](offs_t address, uint16_t *shiftreg) {
		m_video.from_shiftreg(address, shiftreg);
	});

	m_screen.set_scan_callback([this](screen_device &scr, bitmap_ind16 &bmp, const rectangle &clip) {
		return m_cpu->tms340x0_ind16(scr, bmp, clip);
	});

	auto &space = m_cpu->space(AS_PROGRAM);
	space.r16 = [this](offs_t bit_addr) { return mem_read16(bit_addr); };
	space.w16 = [this](offs_t bit_addr, uint16_t data, uint16_t mask) { mem_write16(bit_addr, data, mask); };

	m_cpu->start();
	reset();
}

void Mk1Board::reset() {
	std::fill(m_dram.begin(), m_dram.end(), 0);
	m_screen.set_frame_start(m_machine.scheduler().time());

	m_prot_index = 0;
	m_fake_sound_state = 0;
	m_cmos_write_enable = false;
	m_cpu_cycle_accum = 0.0;

	m_video.reset();
	m_audio.reset();
	m_audio.write_reset(true);
	m_audio.write_reset(false);

	if (m_cpu) {
		m_cpu->reset();
	}
}

void Mk1Board::set_inputs(uint16_t in0_active_high, uint16_t in1_active_high) {
	m_in0 = static_cast<uint16_t>(~in0_active_high);
	uint16_t in1 = static_cast<uint16_t>(~in1_active_high);
	m_in1 = in1;
}

void Mk1Board::set_dip(const std::string &name, bool on) {
	if (name == "blood") {
		if (on) m_dsw |= 0x4000u; else m_dsw &= static_cast<uint16_t>(~0x4000u);
	} else if (name == "violence") {
		if (on) m_dsw |= 0x8000u; else m_dsw &= static_cast<uint16_t>(~0x8000u);
	} else if (name == "low_blows") {
		if (on) m_dsw |= 0x2000u; else m_dsw &= static_cast<uint16_t>(~0x2000u);
	} else if (name == "attract_sound") {
		if (on) m_dsw |= 0x1000u; else m_dsw &= static_cast<uint16_t>(~0x1000u);
	} else if (name == "free_play") {
		// Coinage bits 0x007C + source bit 0x0080 (Dipswitch USA Free Play = 0x008C, USA-1 = 0x007C).
		m_dsw = static_cast<uint16_t>((m_dsw & ~0x00FCu) | (on ? 0x008Cu : 0x007Cu));
	}
}

bool Mk1Board::get_dip(const std::string &name) const {
	if (name == "blood")         return (m_dsw & 0x4000u) != 0;
	if (name == "violence")      return (m_dsw & 0x8000u) != 0;
	if (name == "low_blows")     return (m_dsw & 0x2000u) != 0;
	if (name == "attract_sound") return (m_dsw & 0x1000u) != 0;
	if (name == "free_play")     return (m_dsw & 0x00FCu) == 0x008Cu;
	return false;
}

void Mk1Board::set_cheat(const std::string &id, bool on) {
	if (id == "energy1")      m_cheat_energy1 = on;
	else if (id == "energy2") m_cheat_energy2 = on;
	else if (id == "pit")     m_cheat_pit = on;
}

bool Mk1Board::get_cheat(const std::string &id) const {
	if (id == "energy1") return m_cheat_energy1;
	if (id == "energy2") return m_cheat_energy2;
	if (id == "pit")     return m_cheat_pit;
	return false;
}

bool Mk1Board::save_nvram(const std::string &path) {
	std::FILE *f = std::fopen(path.c_str(), "wb");
	if (!f) return false;
	const size_t written = std::fwrite(m_cmos.data(), sizeof(uint16_t), m_cmos.size(), f);
	std::fclose(f);
	if (written == m_cmos.size()) {
		m_nvram_dirty = false;
		return true;
	}
	return false;
}

bool Mk1Board::load_nvram(const std::string &path) {
	std::FILE *f = std::fopen(path.c_str(), "rb");
	if (!f) return false;
	const size_t read_words = std::fread(m_cmos.data(), sizeof(uint16_t), m_cmos.size(), f);
	std::fclose(f);
	m_nvram_dirty = false;
	return read_words == m_cmos.size();
}

uint16_t Mk1Board::prot_read() {
	if (m_prot_index >= sizeof(kMkProtValues)) {
		m_prot_index = 0;
	}
	const uint16_t result = static_cast<uint16_t>(kMkProtValues[m_prot_index]) << 9;
	++m_prot_index;
	return result;
}

void Mk1Board::prot_write(uint16_t data, uint16_t mem_mask) {
	if (!ACCESSING_BITS_8_15) return;
	const uint8_t target = static_cast<uint8_t>((data >> 9) & 0x3Fu);
	for (size_t i = 0; i < sizeof(kMkProtValues); ++i) {
		if (kMkProtValues[i] == target) {
			m_prot_index = static_cast<uint32_t>(i);
			return;
		}
	}
	m_prot_index = 0;
}

uint16_t Mk1Board::sound_state_read() {
	if (m_fake_sound_state > 0) {
		--m_fake_sound_state;
		return 0;
	}
	return 0xFFFFu;
}

void Mk1Board::sound_write(uint32_t word_offset, uint16_t data, uint16_t mem_mask) {
	if (word_offset == 0) return;
	if (ACCESSING_BITS_0_7 && ACCESSING_BITS_8_15) {
		m_audio.write_reset((~data & 0x0100u) != 0);
		m_audio.write_command(static_cast<uint8_t>(data & 0x00FFu));
		m_fake_sound_state = 128;
	}
}

uint16_t Mk1Board::mem_read16(offs_t bit_addr) {
	if (bit_addr <= 0x003FFFFFu) {
		return m_video.vram_r(bit_addr >> 4);
	}
	if (bit_addr >= 0x01000000u && bit_addr <= 0x013FFFFFu) {
		return m_dram[((bit_addr - 0x01000000u) >> 4) & 0x3FFFFu];
	}
	if (bit_addr >= 0x01400000u && bit_addr <= 0x0141FFFFu) {
		return m_cmos[((bit_addr - 0x01400000u) >> 4) & 0x1FFFu];
	}
	if (bit_addr >= 0x01600000u && bit_addr <= 0x0160000Fu) return m_in0;
	if (bit_addr >= 0x01600010u && bit_addr <= 0x0160001Fu) return m_in1;
	if (bit_addr >= 0x01600020u && bit_addr <= 0x0160002Fu) return m_in2;
	if (bit_addr >= 0x01600030u && bit_addr <= 0x0160003Fu) return m_dsw;

	if (bit_addr >= 0x01800000u && bit_addr <= 0x0187FFFFu) {
		return m_video.palette_r((bit_addr - 0x01800000u) >> 4);
	}
	if (bit_addr >= 0x01A80000u && bit_addr <= 0x01A800FFu) {
		return m_video.dma_r((bit_addr - 0x01A80000u) >> 4);
	}
	if (bit_addr >= 0x01B00000u && bit_addr <= 0x01B6FFFFu) {
		return prot_read();
	}
	if (bit_addr >= 0x01D00000u && bit_addr <= 0x01D0001Fu) {
		return sound_state_read();
	}
	if (bit_addr >= 0x01D01020u && bit_addr <= 0x01D0103Fu) {
		return 0xFFFFu;
	}
	if (bit_addr >= 0x02000000u && bit_addr <= 0x07FFFFFFu) {
		return m_video.gfxrom_r((bit_addr - 0x02000000u) >> 4);
	}
	if ((bit_addr >= 0x1F800000u && bit_addr <= 0x1FFFFFFFu) || bit_addr >= 0xFF800000u) {
		const size_t byte_off = ((bit_addr & 0x007FFFFFu) >> 3) & 0xFFFFEu;
		if (byte_off + 1u < m_main_rom.size()) {
			return uint16_t(m_main_rom[byte_off]) | (uint16_t(m_main_rom[byte_off + 1u]) << 8);
		}
		return 0xFFFFu;
	}
	if (bit_addr >= 0xC0000000u && bit_addr <= 0xC00001FFu) {
		return m_cpu->io_register_r((bit_addr - 0xC0000000u) >> 4);
	}
	return 0xFFFFu;
}

void Mk1Board::mem_write16(offs_t bit_addr, uint16_t data, uint16_t mem_mask) {
	if (bit_addr <= 0x003FFFFFu) {
		m_video.vram_w(bit_addr >> 4, data, mem_mask);
		return;
	}
	if (bit_addr >= 0x01000000u && bit_addr <= 0x013FFFFFu) {
		COMBINE_DATA(&m_dram[((bit_addr - 0x01000000u) >> 4) & 0x3FFFFu]);
		return;
	}
	if (bit_addr >= 0x01400000u && bit_addr <= 0x0141FFFFu) {
		const uint32_t idx = ((bit_addr - 0x01400000u) >> 4) & 0x1FFFu;
		const uint16_t prev = m_cmos[idx];
		COMBINE_DATA(&m_cmos[idx]);
		if (m_cmos[idx] != prev) m_nvram_dirty = true;
		m_cmos_write_enable = false;
		return;
	}
	if (bit_addr >= 0x01480000u && bit_addr <= 0x014FFFFFu) {
		m_cmos_write_enable = true;
		return;
	}
	if (bit_addr >= 0x01800000u && bit_addr <= 0x0187FFFFu) {
		m_video.palette_w((bit_addr - 0x01800000u) >> 4, data, mem_mask);
		return;
	}
	if (bit_addr >= 0x01A80000u && bit_addr <= 0x01A800FFu) {
		m_video.dma_w((bit_addr - 0x01A80000u) >> 4, data, mem_mask);
		return;
	}
	if (bit_addr >= 0x01B00000u && bit_addr <= 0x01B6FFFFu) {
		prot_write(data, mem_mask);
		return;
	}
	if (bit_addr >= 0x01D01020u && bit_addr <= 0x01D0103Fu) {
		sound_write((bit_addr - 0x01D01020u) >> 4, data, mem_mask);
		return;
	}
	if (bit_addr >= 0x01D81060u && bit_addr <= 0x01D8107Fu) {
		// Hardware watchdog reset.
		return;
	}
	if (bit_addr >= 0x01F00000u && bit_addr <= 0x01F0001Fu) {
		m_video.control_w(data, mem_mask);
		return;
	}
	if (bit_addr >= 0xC0000000u && bit_addr <= 0xC00001FFu) {
		m_cpu->io_register_w((bit_addr - 0xC0000000u) >> 4, data, mem_mask);
		return;
	}
}

void Mk1Board::apply_cheats() {
	// DRAM is mapped at CPU byte address 0x00200000 (bit 0x01000000).
	if (m_cheat_energy1) m_dram[0x5130u] = (m_dram[0x5130u] & 0xFF00u) | 0x00A1u;
	if (m_cheat_energy2) m_dram[0x515Eu] = (m_dram[0x515Eu] & 0xFF00u) | 0x00A1u;
	// Stage index lives at bit address 0x01051820 (0=Courtyard ... 3=The Pit, 5=Goro's Lair).
	if (m_cheat_pit)     m_dram[0x5182u] = 0x0003u;
}

void Mk1Board::run_frame(float *audio_out, int audio_samples, int sample_rate) {
	auto &sched = m_machine.scheduler();
	const attotime frame_start = sched.time();
	m_screen.set_frame_start(frame_start);

	const attotime frame_end = frame_start + m_screen.refresh_period();
	const attotime max_slice = attotime::from_usec(65);
	constexpr double kCpuCyclesPerSec = static_cast<double>(kMainClock) / 8.0;
	const double frame_secs = (frame_end - frame_start).as_double();

	// The sound board runs interleaved with the main CPU (one chunk of samples per slice), so the
	// commands the game sends during a frame are picked up close to when they were written.
	int samples_done = 0;
	auto generate_audio_until = [&](const attotime &t) {
		if (!audio_out || audio_samples <= 0) return;
		const double frac = std::clamp((t - frame_start).as_double() / frame_secs, 0.0, 1.0);
		const int due = std::min(audio_samples, static_cast<int>(frac * audio_samples));
		if (due > samples_done) {
			m_audio.generate_samples(audio_out + samples_done, due - samples_done, sample_rate);
			samples_done = due;
		}
	};

	while (sched.time() < frame_end) {
		const attotime now = sched.time();
		attotime target = std::min(frame_end, sched.next_timer_time());
		const attotime slice_cap = now + max_slice;
		if (slice_cap < target) target = slice_cap;

		if (target > now) {
			m_cpu_cycle_accum += (target - now).as_double() * kCpuCyclesPerSec;
			const int cycles = static_cast<int>(m_cpu_cycle_accum);
			if (cycles > 0) {
				constexpr uint32_t kCycleHz = kMainClock / 8u;
				const uint64_t start_cycles = m_cpu->total_cycles();
				tms34010_device *const cpu = m_cpu.get();
				sched.begin_execute(
					target,
					[cpu, now, start_cycles] { return now + attotime::from_ticks(cpu->total_cycles() - start_cycles, kCycleHz); },
					[cpu] { cpu->abort_timeslice(); });
				const int ran = m_cpu->run_cycles(cycles);
				sched.end_execute();
				if (ran < cycles) {
					// The slice was cut short by a timer that is now due: only advance by what ran.
					m_cpu_cycle_accum = 0.0;
					const attotime reached = now + attotime::from_ticks(uint64_t(std::max(ran, 1)), kCycleHz);
					if (reached < target) target = reached;
				} else {
					m_cpu_cycle_accum -= cycles;
				}
			}
		}
		sched.advance_to(target);
		generate_audio_until(sched.time());
	}

	apply_cheats();
	m_video.present_framebuffer(m_screen.bitmap(), m_screen.visible_area());

	if (audio_out && audio_samples > samples_done) {
		m_audio.generate_samples(audio_out + samples_done, audio_samples - samples_done, sample_rate);
	}
}

} // namespace mk1
