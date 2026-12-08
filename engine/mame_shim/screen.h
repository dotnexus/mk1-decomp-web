#pragma once

struct palette_device {
	pen_t black_pen() const { return 0; }
};

class screen_device {
public:
	using scan_cb_t = std::function<uint32_t(screen_device &, bitmap_ind16 &, const rectangle &)>;

	void set_scan_callback(scan_cb_t cb) { m_scan_cb = std::move(cb); }
	void set_scheduler(device_scheduler *sched) { m_sched = sched; }
	void set_frame_start(const attotime &t) { m_frame_start = t; }

	void configure(int width, int height, const rectangle &visarea, const attotime &refresh) {
		m_width = std::max(1, width);
		m_height = std::max(1, height);
		m_visarea = visarea;
		m_refresh = refresh;
		if (m_bitmap.width() != m_width || m_bitmap.height() != m_height) {
			m_bitmap.resize(m_width, m_height);
		}
	}

	int width() const { return m_width; }
	int height() const { return m_height; }
	const rectangle &visible_area() const { return m_visarea; }
	const attotime &refresh_period() const { return m_refresh; }
	palette_device &palette() { return m_palette; }
	const bitmap_ind16 &bitmap() const { return m_bitmap; }

	int vpos() const {
		if (!m_sched || m_refresh == attotime::zero) return 0;
		double elapsed = (m_sched->time() - m_frame_start).as_double();
		double period = m_refresh.as_double();
		if (period <= 0.0) return 0;
		double frac = elapsed / period;
		int y = int(frac * m_height);
		return std::clamp(y, 0, m_height - 1);
	}

	int hpos() const {
		if (!m_sched || m_refresh == attotime::zero) return 0;
		double elapsed = (m_sched->time() - m_frame_start).as_double();
		double period = m_refresh.as_double();
		if (period <= 0.0) return 0;
		double line_frac = (elapsed / period) * m_height;
		double x_frac = line_frac - std::floor(line_frac);
		return std::clamp(int(x_frac * m_width), 0, m_width - 1);
	}

	attotime time_until_pos(int vcount, int = 0) const {
		if (!m_sched || m_refresh == attotime::zero || m_height <= 0) return attotime::from_usec(60);
		// Absolute scanline timing in exact integer attoseconds. Deriving the current line from a
		// floating-point vpos() can round down and skip a line (e.g. the display-interrupt line),
		// which silently drops that frame's DI.
		const __int128 period = __int128(m_refresh.m_seconds) * ATTOSECONDS_PER_SECOND + m_refresh.m_attoseconds;
		const __int128 line_atto = period / m_height;
		if (line_atto <= 0) return attotime::from_usec(60);
		const attotime since = m_sched->time() - m_frame_start;
		const __int128 elapsed = __int128(since.m_seconds) * ATTOSECONDS_PER_SECOND + since.m_attoseconds;
		__int128 delta = __int128(vcount % m_height) * line_atto - elapsed;
		delta %= period;
		if (delta <= 0) delta += period; // strictly in the future: the next occurrence of that line
		return attotime(0, int64_t(delta));
	}

	void update_partial(int scanline) {
		if (!m_scan_cb) return;
		if (scanline < 0 || scanline >= m_bitmap.height()) return;
		rectangle clip(m_visarea.min_x, m_visarea.max_x, scanline, scanline);
		m_scan_cb(*this, m_bitmap, clip);
	}

private:
	int m_width = 506;
	int m_height = 289;
	rectangle m_visarea{100, 499, 20, 273};
	attotime m_refresh = attotime::from_hz(55);
	attotime m_frame_start = attotime::zero;
	device_scheduler *m_sched = nullptr;
	palette_device m_palette;
	bitmap_ind16 m_bitmap;
	scan_cb_t m_scan_cb;
};
