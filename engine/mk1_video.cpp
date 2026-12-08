#include "mk1_video.h"

#include <algorithm>
#include <cstring>

namespace mk1 {

namespace {

constexpr uint32_t rgb555_to_rgba8888(uint16_t raw) {
	const uint32_t r5 = (raw >> 10) & 0x1Fu;
	const uint32_t g5 = (raw >>  5) & 0x1Fu;
	const uint32_t b5 =  raw        & 0x1Fu;
	const uint32_t r8 = (r5 << 3) | (r5 >> 2);
	const uint32_t g8 = (g5 << 3) | (g5 >> 2);
	const uint32_t b8 = (b5 << 3) | (b5 >> 2);
	return r8 | (g8 << 8) | (b8 << 16) | 0xFF000000u;
}

inline uint16_t extract_bits(const uint8_t *base, uint32_t bit_offset, uint16_t mask) {
	const uint32_t byte_off = bit_offset >> 3;
	const uint16_t word = uint16_t(base[byte_off]) | (uint16_t(base[byte_off + 1]) << 8);
	return (word >> (bit_offset & 7u)) & mask;
}

} // namespace

void Mk1Video::init(running_machine &machine, const Mk1RomSet &roms, std::function<void(int)> dma_irq_cb) {
	m_dma_irq_cb = std::move(dma_irq_cb);
	m_gfxrom = roms.video_gfx;
	// Pad a tiny tail so unaligned 16-bit bit-window reads near end of GFX ROM never overrun.
	m_gfxrom.resize(Mk1RomSet::kVideoGfxSize + 16, 0);

	m_vram.assign(kVramWords, 0);
	m_framebuffer.assign(size_t(kScreenWidth) * kScreenHeight, 0xFF000000u);
	m_dma_timer = machine.scheduler().alloc(machine, timer_expired_delegate(&Mk1Video::on_dma_done, this));

	reset();
}

void Mk1Video::reset() {
	std::fill(m_vram.begin(), m_vram.end(), 0);
	m_pal_raw.fill(0);
	m_pal_rgba.fill(0xFF000000u);
	std::fill(m_framebuffer.begin(), m_framebuffer.end(), 0xFF000000u);
	m_dma_reg.fill(0);
	m_dma_state = DmaState{};
	m_dma_state.gfxrom = m_gfxrom.data();
	m_control = 0;
	m_videobank_select = 0;
	m_gfxbank_offset[0] = 0x000000u;
	m_gfxbank_offset[1] = 0x400000u;
	if (m_dma_timer) m_dma_timer->reset();
}

uint16_t Mk1Video::gfxrom_r(uint32_t word_offset) const {
	const uint32_t bank_base = m_gfxbank_offset[(word_offset >> 21) & 1u];
	const uint32_t byte_off = bank_base + ((word_offset & 0x01FFFFFu) * 2u);
	if (byte_off + 1u < m_gfxrom.size()) {
		return uint16_t(m_gfxrom[byte_off]) | (uint16_t(m_gfxrom[byte_off + 1u]) << 8);
	}
	return 0;
}

uint16_t Mk1Video::vram_r(uint32_t word_offset) const {
	const uint32_t idx = (word_offset * 2u) & 0x7FFFEu;
	if (m_videobank_select) {
		return (m_vram[idx] & 0x00FFu) | (m_vram[idx + 1u] << 8);
	}
	return (m_vram[idx] >> 8) | (m_vram[idx + 1u] & 0xFF00u);
}

void Mk1Video::vram_w(uint32_t word_offset, uint16_t data, uint16_t mem_mask) {
	const uint32_t idx = (word_offset * 2u) & 0x7FFFEu;
	if (m_videobank_select) {
		if (ACCESSING_BITS_0_7) {
			m_vram[idx] = (data & 0x00FFu) | ((m_dma_reg[DMA_PALETTE] & 0x00FFu) << 8);
		}
		if (ACCESSING_BITS_8_15) {
			m_vram[idx + 1u] = ((data >> 8) & 0x00FFu) | (m_dma_reg[DMA_PALETTE] & 0xFF00u);
		}
	} else {
		if (ACCESSING_BITS_0_7) {
			m_vram[idx] = (m_vram[idx] & 0x00FFu) | ((data & 0x00FFu) << 8);
		}
		if (ACCESSING_BITS_8_15) {
			m_vram[idx + 1u] = (m_vram[idx + 1u] & 0x00FFu) | (data & 0xFF00u);
		}
	}
}

void Mk1Video::to_shiftreg(uint32_t address, uint16_t *shiftreg) const {
	const uint32_t start = (address >> 3) & 0x7FE00u;
	std::memcpy(shiftreg, &m_vram[start], 2u * 512u * sizeof(uint16_t));
}

void Mk1Video::from_shiftreg(uint32_t address, const uint16_t *shiftreg) {
	const uint32_t start = (address >> 3) & 0x7FE00u;
	std::memcpy(&m_vram[start], shiftreg, 2u * 512u * sizeof(uint16_t));
}

void Mk1Video::control_w(uint16_t data, uint16_t mem_mask) {
	COMBINE_DATA(&m_control);
	// Standard T-Unit has <= 8 MB GFX ROM, so bank 0 stays anchored at 0x000000.
	m_gfxbank_offset[0] = 0x000000u;
	m_videobank_select = static_cast<uint8_t>((m_control >> 5) & 1u);
}

uint16_t Mk1Video::palette_r(uint32_t index) const {
	return m_pal_raw[index & 0x7FFFu];
}

void Mk1Video::palette_w(uint32_t index, uint16_t data, uint16_t mem_mask) {
	const uint32_t idx = index & 0x7FFFu;
	COMBINE_DATA(&m_pal_raw[idx]);
	m_pal_rgba[idx] = rgb555_to_rgba8888(m_pal_raw[idx]);
}

uint16_t Mk1Video::dma_r(uint32_t reg_offset) const {
	uint32_t idx = reg_offset & 15u;
	if (idx == 0) idx = 1;
	return m_dma_reg[idx];
}

void Mk1Video::on_dma_done(int32_t) {
	m_dma_reg[DMA_COMMAND] &= static_cast<uint16_t>(~0x8000u);
	if (m_dma_irq_cb) m_dma_irq_cb(ASSERT_LINE);
}

template <int BitsPerPixel, bool XFlip, bool Skip, bool Scale, Mk1Video::PixelOp Zero, Mk1Video::PixelOp NonZero>
void Mk1Video::dma_draw() {
	const int height = m_dma_state.height << 8;
	const uint8_t *const base = m_dma_state.gfxrom;
	uint32_t offset = m_dma_state.offset;
	const uint16_t pal = m_dma_state.palette;
	const uint16_t color = static_cast<uint16_t>(pal | m_dma_state.color);
	int sy = m_dma_state.ypos;
	int iy = 0;
	const uint16_t mask = static_cast<uint16_t>((1u << BitsPerPixel) - 1u);
	const int xstep = Scale ? m_dma_state.xstep : 0x100;
	const uint32_t gfx_bit_limit = static_cast<uint32_t>(m_gfxrom.size() - 4u) * 8u;

	while (iy < height) {
		const int startskip = m_dma_state.startskip << 8;
		int width = m_dma_state.width << 8;
		int sx = m_dma_state.xpos;
		int ix = 0;
		uint32_t o = offset;
		int pre = 0;
		int post = 0;

		if constexpr (Skip) {
			const uint8_t value = (o < gfx_bit_limit) ? static_cast<uint8_t>(extract_bits(base, o, 0xFFu)) : 0u;
			o += 8u;

			pre = (value & 0x0Fu) << (m_dma_state.preskip + 8);
			const int tx = pre / xstep;
			if constexpr (XFlip) {
				sx = (sx - tx) & static_cast<int>(kXPosMask);
			} else {
				sx = (sx + tx) & static_cast<int>(kXPosMask);
			}
			ix += tx * xstep;

			post = ((value >> 4) & 0x0Fu) << (m_dma_state.postskip + 8);
			width -= post;
		}

		if (sy >= m_dma_state.topclip && sy <= m_dma_state.botclip) {
			if (ix < startskip) {
				const int tx = ((startskip - ix) / xstep) * xstep;
				ix += tx;
				o += static_cast<uint32_t>((tx >> 8) * BitsPerPixel);
			}

			if ((width >> 8) > (m_dma_state.width - m_dma_state.endskip)) {
				width = (m_dma_state.width - m_dma_state.endskip) << 8;
			}

			uint16_t *const dst = &m_vram[size_t(sy) * 512u];

			while (ix < width) {
				if (sx >= m_dma_state.leftclip && sx <= m_dma_state.rightclip && o < gfx_bit_limit) {
					if constexpr (Zero == NonZero) {
						if constexpr (Zero == PixelOp::Color) {
							dst[sx] = color;
						} else if constexpr (Zero == PixelOp::Copy) {
							dst[sx] = extract_bits(base, o, mask) | pal;
						}
					} else {
						const uint16_t pixel = extract_bits(base, o, mask);
						if (pixel) {
							if constexpr (NonZero == PixelOp::Color) {
								dst[sx] = color;
							} else if constexpr (NonZero == PixelOp::Copy) {
								dst[sx] = pixel | pal;
							}
						} else {
							if constexpr (Zero == PixelOp::Color) {
								dst[sx] = color;
							} else if constexpr (Zero == PixelOp::Copy) {
								dst[sx] = pal;
							}
						}
					}
				}

				if constexpr (XFlip) {
					sx = (sx - 1) & static_cast<int>(kXPosMask);
				} else {
					sx = (sx + 1) & static_cast<int>(kXPosMask);
				}

				if constexpr (!Scale) {
					ix += 0x100;
					o += static_cast<uint32_t>(BitsPerPixel);
				} else {
					const int prev = ix >> 8;
					ix += xstep;
					const int adv = (ix >> 8) - prev;
					o += static_cast<uint32_t>(BitsPerPixel * adv);
				}
			}
		}

		if (m_dma_state.yflip) {
			sy = (sy - 1) & static_cast<int>(kYPosMask);
		} else {
			sy = (sy + 1) & static_cast<int>(kYPosMask);
		}

		if constexpr (!Scale) {
			iy += 0x100;
			int row_w = m_dma_state.width;
			if constexpr (Skip) {
				offset += 8u;
				row_w -= (pre + post) >> 8;
				if (row_w > 0) offset += static_cast<uint32_t>(row_w * BitsPerPixel);
			} else {
				offset += static_cast<uint32_t>(row_w * BitsPerPixel);
			}
		} else {
			const int prev_y = iy >> 8;
			iy += m_dma_state.ystep;
			int ty = (iy >> 8) - prev_y;
			if constexpr (!Skip) {
				offset += static_cast<uint32_t>(ty * m_dma_state.width * BitsPerPixel);
			} else if (ty-- > 0) {
				o = offset + 8u;
				int row_w = m_dma_state.width - ((pre + post) >> 8);
				if (row_w > 0) o += static_cast<uint32_t>(row_w * BitsPerPixel);
				while (ty-- > 0) {
					const uint8_t value = (o < gfx_bit_limit) ? static_cast<uint8_t>(extract_bits(base, o, 0xFFu)) : 0u;
					o += 8u;
					const int p_pre = (value & 0x0Fu) << m_dma_state.preskip;
					const int p_post = ((value >> 4) & 0x0Fu) << m_dma_state.postskip;
					row_w = m_dma_state.width - p_pre - p_post;
					if (row_w > 0) o += static_cast<uint32_t>(row_w * BitsPerPixel);
				}
				offset = o;
			}
		}
	}
}

template <int BitsPerPixel, bool Skip, bool Scale>
void Mk1Video::dispatch_dma_op(int cmd) {
	const bool xflip = (cmd & 0x10) != 0;
	switch (cmd & 0x0F) {
		case 0:  return;
		case 1:  xflip ? dma_draw<BitsPerPixel, true,  Skip, Scale, PixelOp::Copy,  PixelOp::Skip>()
		               : dma_draw<BitsPerPixel, false, Skip, Scale, PixelOp::Copy,  PixelOp::Skip>();  break;
		case 2:  xflip ? dma_draw<BitsPerPixel, true,  Skip, Scale, PixelOp::Skip,  PixelOp::Copy>()
		               : dma_draw<BitsPerPixel, false, Skip, Scale, PixelOp::Skip,  PixelOp::Copy>();  break;
		case 3:  xflip ? dma_draw<BitsPerPixel, true,  Skip, Scale, PixelOp::Copy,  PixelOp::Copy>()
		               : dma_draw<BitsPerPixel, false, Skip, Scale, PixelOp::Copy,  PixelOp::Copy>();  break;
		case 4:
		case 5:  xflip ? dma_draw<BitsPerPixel, true,  Skip, Scale, PixelOp::Color, PixelOp::Skip>()
		               : dma_draw<BitsPerPixel, false, Skip, Scale, PixelOp::Color, PixelOp::Skip>();  break;
		case 6:
		case 7:  xflip ? dma_draw<BitsPerPixel, true,  Skip, Scale, PixelOp::Color, PixelOp::Copy>()
		               : dma_draw<BitsPerPixel, false, Skip, Scale, PixelOp::Color, PixelOp::Copy>();  break;
		case 8:
		case 10: xflip ? dma_draw<BitsPerPixel, true,  Skip, Scale, PixelOp::Skip,  PixelOp::Color>()
		               : dma_draw<BitsPerPixel, false, Skip, Scale, PixelOp::Skip,  PixelOp::Color>(); break;
		case 9:
		case 11: xflip ? dma_draw<BitsPerPixel, true,  Skip, Scale, PixelOp::Copy,  PixelOp::Color>()
		               : dma_draw<BitsPerPixel, false, Skip, Scale, PixelOp::Copy,  PixelOp::Color>(); break;
		default: xflip ? dma_draw<BitsPerPixel, true,  Skip, Scale, PixelOp::Color, PixelOp::Color>()
		               : dma_draw<BitsPerPixel, false, Skip, Scale, PixelOp::Color, PixelOp::Color>(); break;
	}
}

template <bool Skip, bool Scale>
void Mk1Video::dispatch_dma_bpp(int cmd, int bpp) {
	switch (bpp & 7) {
		case 0: dispatch_dma_op<8, Skip, Scale>(cmd); break;
		case 1: dispatch_dma_op<1, Skip, Scale>(cmd); break;
		case 2: dispatch_dma_op<2, Skip, Scale>(cmd); break;
		case 3: dispatch_dma_op<3, Skip, Scale>(cmd); break;
		case 4: dispatch_dma_op<4, Skip, Scale>(cmd); break;
		case 5: dispatch_dma_op<5, Skip, Scale>(cmd); break;
		case 6: dispatch_dma_op<6, Skip, Scale>(cmd); break;
		case 7: dispatch_dma_op<7, Skip, Scale>(cmd); break;
	}
}

void Mk1Video::dma_w(uint32_t reg_offset, uint16_t data, uint16_t mem_mask) {
	static constexpr uint8_t kRegisterMap[2][16] = {
		{0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 16, 17, 14, 15},
		{0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15}
	};

	const int regbank = (m_dma_reg[DMA_CONFIG] >> 5) & 1;
	const uint8_t regnum = kRegisterMap[regbank][reg_offset & 15u];
	COMBINE_DATA(&m_dma_reg[regnum]);

	if (regnum != DMA_COMMAND) return;

	const uint16_t command = m_dma_reg[DMA_COMMAND];
	if (m_dma_irq_cb) m_dma_irq_cb(CLEAR_LINE);
	if ((command & 0x8000u) == 0) return;

	const int bpp = (command >> 12) & 7;
	m_dma_state.xpos      = m_dma_reg[DMA_XSTART] & kXPosMask;
	m_dma_state.ypos      = m_dma_reg[DMA_YSTART] & kYPosMask;
	m_dma_state.width     = m_dma_reg[DMA_WIDTH] & 0x3FF;
	m_dma_state.height    = m_dma_reg[DMA_HEIGHT] & 0x3FF;
	m_dma_state.palette   = m_dma_reg[DMA_PALETTE] & 0x7F00u;
	m_dma_state.color     = m_dma_reg[DMA_COLOR] & 0x00FFu;
	m_dma_state.yflip     = static_cast<uint8_t>((command >> 5) & 1u);
	m_dma_state.preskip   = static_cast<uint8_t>((command >> 8) & 3u);
	m_dma_state.postskip  = static_cast<uint8_t>((command >> 10) & 3u);
	m_dma_state.xstep     = m_dma_reg[DMA_SCALE_X] ? m_dma_reg[DMA_SCALE_X] : 0x100u;
	m_dma_state.ystep     = m_dma_reg[DMA_SCALE_Y] ? m_dma_reg[DMA_SCALE_Y] : 0x100u;
	m_dma_state.topclip   = m_dma_reg[DMA_TOPCLIP] & 0x1FF;
	m_dma_state.botclip   = m_dma_reg[DMA_BOTCLIP] & 0x1FF;
	m_dma_state.leftclip  = m_dma_reg[DMA_LEFTCLIP] & 0x3FF;
	m_dma_state.rightclip = m_dma_reg[DMA_RIGHTCLIP] & 0x3FF;

	uint32_t gfxoffset = uint32_t(m_dma_reg[DMA_OFFSETLO]) | (uint32_t(m_dma_reg[DMA_OFFSETHI]) << 16);
	if ((command & 0x0F) == 0x0C) {
		gfxoffset = 0;
	}
	if (gfxoffset >= 0x02000000u) gfxoffset -= 0x02000000u;
	if (gfxoffset >= 0xF8000000u) gfxoffset -= 0xF8000000u;

	int pixels = 0;
	if (gfxoffset < 0x10000000u) {
		m_dma_state.offset = gfxoffset;
		if (command & 0x40u) {
			m_dma_state.startskip = m_dma_reg[DMA_LRSKIP] & 0x00FF;
			m_dma_state.endskip   = (m_dma_reg[DMA_LRSKIP] >> 8) & 0x00FF;
		} else {
			m_dma_state.startskip = 0;
			m_dma_state.endskip   = m_dma_reg[DMA_LRSKIP];
		}

		const bool skip = (command & 0x80u) != 0;
		const bool scale = (m_dma_state.xstep != 0x100u) || (m_dma_state.ystep != 0x100u);

		if (!scale) {
			skip ? dispatch_dma_bpp<true, false>(command, bpp)
			     : dispatch_dma_bpp<false, false>(command, bpp);
			pixels = m_dma_state.width * m_dma_state.height;
		} else {
			skip ? dispatch_dma_bpp<true, true>(command, bpp)
			     : dispatch_dma_bpp<false, true>(command, bpp);
			if (m_dma_state.xstep && m_dma_state.ystep) {
				pixels = ((m_dma_state.width << 8) / m_dma_state.xstep) *
				         ((m_dma_state.height << 8) / m_dma_state.ystep);
			}
		}
	}

	if (m_dma_timer) {
		m_dma_timer->adjust(attotime::from_nsec(int64_t(41) * pixels));
	}
}

void Mk1Video::scanline_update(screen_device &, bitmap_ind16 &bitmap, int scanline,
                               const tms340x0_device::display_params *params) {
	const uint16_t *const src = &m_vram[(params->rowaddr << 9) & 0x3FE00u];
	uint16_t *const dst = &bitmap.pix(scanline);
	int coladdr = params->coladdr << 1;

	const int x_end = std::min<int>(params->hsblnk, bitmap.width());
	for (int x = std::max<int>(params->heblnk, 0); x < x_end; ++x) {
		dst[x] = src[coladdr++ & 0x1FF] & 0x7FFFu;
	}
}

void Mk1Video::present_framebuffer(const bitmap_ind16 &bitmap, const rectangle &visarea) {
	const int src_x0 = std::max(0, visarea.min_x);
	const int src_y0 = std::max(0, visarea.min_y);
	const int copy_w = std::min(kScreenWidth, std::max(0, bitmap.width() - src_x0));
	const int copy_h = std::min(kScreenHeight, std::max(0, bitmap.height() - src_y0));

	for (int y = 0; y < kScreenHeight; ++y) {
		uint32_t *const dst = &m_framebuffer[size_t(y) * kScreenWidth];
		if (y >= copy_h) {
			std::fill(dst, dst + kScreenWidth, 0xFF000000u);
			continue;
		}
		const uint16_t *const src = &bitmap.pix(src_y0 + y, src_x0);
		for (int x = 0; x < copy_w; ++x) {
			dst[x] = m_pal_rgba[src[x] & 0x7FFFu];
		}
		for (int x = copy_w; x < kScreenWidth; ++x) {
			dst[x] = 0xFF000000u;
		}
	}
}

} // namespace mk1
