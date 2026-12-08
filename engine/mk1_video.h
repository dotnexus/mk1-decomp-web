#pragma once

#include "emu.h"
#include "cpu/tms34010/tms34010.h"
#include "mk1_rom.h"

#include <array>
#include <cstdint>
#include <functional>
#include <vector>

namespace mk1 {

/// Midway T-Unit video subsystem: 1 MB VRAM, 32K xRGB555 palette, and hardware DMA blitter.
class Mk1Video {
public:
	static constexpr int kScreenWidth    = 400;
	static constexpr int kScreenHeight   = 254;
	static constexpr int kVramWords      = 0x100000 / 2; // 524,288 16-bit words
	static constexpr int kPaletteEntries = 32768;

	void init(running_machine &machine, const Mk1RomSet &roms, std::function<void(int)> dma_irq_cb);
	void reset();

	uint16_t vram_r(uint32_t word_offset) const;
	void vram_w(uint32_t word_offset, uint16_t data, uint16_t mem_mask);

	void to_shiftreg(uint32_t address, uint16_t *shiftreg) const;
	void from_shiftreg(uint32_t address, const uint16_t *shiftreg);

	uint16_t gfxrom_r(uint32_t word_offset) const;
	void control_w(uint16_t data, uint16_t mem_mask);

	uint16_t palette_r(uint32_t index) const;
	void palette_w(uint32_t index, uint16_t data, uint16_t mem_mask);

	uint16_t dma_r(uint32_t reg_offset) const;
	void dma_w(uint32_t reg_offset, uint16_t data, uint16_t mem_mask);

	void scanline_update(screen_device &screen, bitmap_ind16 &bitmap, int scanline,
	                     const tms340x0_device::display_params *params);

	void present_framebuffer(const bitmap_ind16 &bitmap, const rectangle &visarea);

	const uint32_t *framebuffer() const { return m_framebuffer.data(); }

private:
	enum class PixelOp { Skip, Color, Copy };

	enum DmaReg {
		DMA_LRSKIP = 0,
		DMA_COMMAND,
		DMA_OFFSETLO,
		DMA_OFFSETHI,
		DMA_XSTART,
		DMA_YSTART,
		DMA_WIDTH,
		DMA_HEIGHT,
		DMA_PALETTE,
		DMA_COLOR,
		DMA_SCALE_X,
		DMA_SCALE_Y,
		DMA_TOPCLIP,
		DMA_BOTCLIP,
		DMA_UNKNOWN_E,
		DMA_CONFIG,
		DMA_LEFTCLIP,
		DMA_RIGHTCLIP
	};

	struct DmaState {
		const uint8_t *gfxrom = nullptr;
		uint32_t offset = 0;
		int32_t xpos = 0;
		int32_t ypos = 0;
		int32_t width = 0;
		int32_t height = 0;
		uint16_t palette = 0;
		uint16_t color = 0;
		uint8_t yflip = 0;
		uint8_t preskip = 0;
		uint8_t postskip = 0;
		int32_t topclip = 0;
		int32_t botclip = 0;
		int32_t leftclip = 0;
		int32_t rightclip = 0;
		int32_t startskip = 0;
		int32_t endskip = 0;
		uint16_t xstep = 0x100;
		uint16_t ystep = 0x100;
	};

	void on_dma_done(int32_t param);

	template <int BitsPerPixel, bool XFlip, bool Skip, bool Scale, PixelOp Zero, PixelOp NonZero>
	void dma_draw();

	template <int BitsPerPixel, bool Skip, bool Scale>
	void dispatch_dma_op(int cmd);

	template <bool Skip, bool Scale>
	void dispatch_dma_bpp(int cmd, int bpp);

	static constexpr uint32_t kXPosMask = 0x3FFu;
	static constexpr uint32_t kYPosMask = 0x1FFu;

	std::vector<uint8_t>  m_gfxrom;
	std::vector<uint16_t> m_vram;
	std::array<uint16_t, kPaletteEntries> m_pal_raw{};
	std::array<uint32_t, kPaletteEntries> m_pal_rgba{};
	std::vector<uint32_t> m_framebuffer;

	std::array<uint16_t, 18> m_dma_reg{};
	DmaState m_dma_state{};

	uint16_t m_control = 0;
	uint8_t  m_videobank_select = 0;
	uint32_t m_gfxbank_offset[2]{0x000000u, 0x400000u};

	emu_timer *m_dma_timer = nullptr;
	std::function<void(int)> m_dma_irq_cb;
};

} // namespace mk1
