// Minimal standalone MAME compatibility shim for upstream CPU and sound cores.
#pragma once

#include <algorithm>
#include <array>
#include <bit>
#include <cassert>
#include <cmath>
#include <cstdarg>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <functional>
#include <memory>
#include <ostream>
#include <sstream>
#include <string>
#include <utility>
#include <vector>
#include "input.h"

#ifndef LSB_FIRST
#define LSB_FIRST 1
#endif

#define ATTR_COLD
#define ATTR_FORCE_INLINE __attribute__((always_inline))
#define EXPECTED(exp)   __builtin_expect(!!(exp), 1)
#define UNEXPECTED(exp) __builtin_expect(!!(exp), 0)

using u8  = uint8_t;
using u16 = uint16_t;
using u32 = uint32_t;
using u64 = uint64_t;
using s8  = int8_t;
using s16 = int16_t;
using s32 = int32_t;
using s64 = int64_t;

using offs_t = uint32_t;
using pen_t  = uint32_t;

enum endianness_t { ENDIANNESS_LITTLE, ENDIANNESS_BIG };

enum { AS_PROGRAM = 0, AS_DATA = 1, AS_IO = 2, AS_OPCODES = 3 };

enum { CLEAR_LINE = 0, ASSERT_LINE = 1, HOLD_LINE = 2, PULSE_LINE = 3 };

enum {
	INPUT_LINE_IRQ0 = 0,
	INPUT_LINE_IRQ1 = 1,
	INPUT_LINE_RESET = 100,
	INPUT_LINE_NMI = 101,
	INPUT_LINE_HALT = 102
};

enum {
	STATE_GENPC = -1,
	STATE_GENPCBASE = -2,
	STATE_GENFLAGS = -3
};

#define ACCESSING_BITS_0_7   ((mem_mask & 0x00ff) != 0)
#define ACCESSING_BITS_8_15  ((mem_mask & 0xff00) != 0)
#define COMBINE_DATA(varptr) (*(varptr) = (*(varptr) & ~mem_mask) | (data & mem_mask))

template <typename T, typename U>
constexpr bool BIT(T x, U n) { return ((x >> n) & 1) != 0; }

union PAIR16 {
	struct { uint8_t l, h; } b;
	struct { int8_t l, h; } sb;
	uint16_t w;
	int16_t sw;
};

union PAIR {
	struct { uint8_t l, h, h2, h3; } b;
	struct { uint16_t l, h; } w;
	uint32_t d;
	int32_t sd;
};

struct XTAL {
	uint32_t m_val;
	constexpr explicit XTAL(uint32_t v) : m_val(v) {}
	constexpr uint32_t value() const { return m_val; }
	constexpr XTAL operator/(uint32_t d) const { return XTAL(m_val / d); }
	constexpr XTAL operator*(uint32_t m) const { return XTAL(m_val * m); }
};

struct rgb_t {
	static constexpr uint32_t black() { return 0xff000000u; }
};

struct rectangle {
	int32_t min_x = 0, max_x = 0, min_y = 0, max_y = 0;
	rectangle() = default;
	rectangle(int32_t x0, int32_t x1, int32_t y0, int32_t y1)
		: min_x(x0), max_x(x1), min_y(y0), max_y(y1) {}
	int32_t width() const { return max_x - min_x + 1; }
	int32_t height() const { return max_y - min_y + 1; }
};

template <typename Pixel>
class bitmap_t {
public:
	void resize(int w, int h) {
		m_width = std::max(1, w);
		m_height = std::max(1, h);
		m_data.assign(size_t(m_width) * m_height, Pixel{});
	}
	Pixel &pix(int y, int x = 0) {
		int cy = std::clamp(y, 0, m_height - 1);
		int cx = std::clamp(x, 0, m_width - 1);
		return m_data[size_t(cy) * m_width + cx];
	}
	const Pixel &pix(int y, int x = 0) const {
		int cy = std::clamp(y, 0, m_height - 1);
		int cx = std::clamp(x, 0, m_width - 1);
		return m_data[size_t(cy) * m_width + cx];
	}
	int width() const { return m_width; }
	int height() const { return m_height; }

private:
	int m_width = 1;
	int m_height = 1;
	std::vector<Pixel> m_data{1};
};

using bitmap_ind16 = bitmap_t<uint16_t>;
using bitmap_rgb32 = bitmap_t<uint32_t>;

static constexpr int64_t ATTOSECONDS_PER_SECOND = 1000000000000000000LL;

struct attotime {
	int64_t m_seconds = 0;
	int64_t m_attoseconds = 0;

	static const attotime zero;
	static const attotime never;

	constexpr attotime() = default;
	constexpr attotime(int64_t s, int64_t a) : m_seconds(s), m_attoseconds(a) { normalize(); }

	constexpr void normalize() {
		if (m_attoseconds >= ATTOSECONDS_PER_SECOND) {
			m_seconds += m_attoseconds / ATTOSECONDS_PER_SECOND;
			m_attoseconds %= ATTOSECONDS_PER_SECOND;
		} else if (m_attoseconds < 0) {
			int64_t borrow = (-m_attoseconds + ATTOSECONDS_PER_SECOND - 1) / ATTOSECONDS_PER_SECOND;
			m_seconds -= borrow;
			m_attoseconds += borrow * ATTOSECONDS_PER_SECOND;
		}
	}

	static constexpr attotime from_ticks(uint64_t ticks, uint32_t freq) {
		if (freq == 0) return never;
		uint64_t sec = ticks / freq;
		uint64_t rem = ticks % freq;
		int64_t atto = int64_t((__uint128_t(rem) * ATTOSECONDS_PER_SECOND) / freq);
		return attotime(int64_t(sec), atto);
	}
	static constexpr attotime from_hz(uint32_t hz) {
		return hz ? from_ticks(1, hz) : never;
	}
	static constexpr attotime from_usec(int64_t us) {
		return attotime(us / 1000000, (us % 1000000) * 1000000000000LL);
	}
	static constexpr attotime from_nsec(int64_t ns) {
		return attotime(ns / 1000000000LL, (ns % 1000000000LL) * 1000000000LL);
	}

	double as_double() const {
		return double(m_seconds) + double(m_attoseconds) / double(ATTOSECONDS_PER_SECOND);
	}
	double as_hz() const {
		double d = as_double();
		return d > 0.0 ? 1.0 / d : 0.0;
	}
	uint64_t as_ticks(uint32_t freq) const {
		__uint128_t total_atto = __uint128_t(std::max<int64_t>(0, m_seconds)) * ATTOSECONDS_PER_SECOND + uint64_t(m_attoseconds);
		return uint64_t((total_atto * freq) / ATTOSECONDS_PER_SECOND);
	}

	attotime operator+(const attotime &o) const {
		return attotime(m_seconds + o.m_seconds, m_attoseconds + o.m_attoseconds);
	}
	attotime operator-(const attotime &o) const {
		return attotime(m_seconds - o.m_seconds, m_attoseconds - o.m_attoseconds);
	}
	bool operator<(const attotime &o) const {
		return m_seconds != o.m_seconds ? m_seconds < o.m_seconds : m_attoseconds < o.m_attoseconds;
	}
	bool operator<=(const attotime &o) const { return !(o < *this); }
	bool operator>(const attotime &o) const { return o < *this; }
	bool operator==(const attotime &o) const { return m_seconds == o.m_seconds && m_attoseconds == o.m_attoseconds; }
	bool operator!=(const attotime &o) const { return !(*this == o); }
};

inline uint64_t attotime_to_clocks(const attotime &t, uint32_t clock = 1000000) {
	return t.as_ticks(clock);
}

std::string string_format(const char *fmt, ...);
void logerror(const char *fmt, ...);
inline void osd_printf_debug(const char *, ...) {}
[[noreturn]] void fatalerror(const char *fmt, ...);

constexpr int64_t mul_32x32(int32_t a, int32_t b) { return int64_t(a) * int64_t(b); }
constexpr uint64_t mulu_32x32(uint32_t a, uint32_t b) { return uint64_t(a) * uint64_t(b); }

namespace util {
template <typename T>
constexpr int32_t sext(T value, int width) {
	uint32_t mask = (width >= 32) ? 0xffffffffu : ((1u << width) - 1u);
	uint32_t sign = 1u << (width - 1);
	uint32_t v = uint32_t(value) & mask;
	return int32_t((v ^ sign) - sign);
}

template <typename... Args>
inline void stream_format(std::ostream &os, const char *fmt, Args &&... args) {
	os << string_format(fmt, std::forward<Args>(args)...);
}

class disasm_interface {
public:
	static constexpr u32 SUPPORTED = 0;
	static constexpr u32 STEP_OUT = 0x40000000u;
	static constexpr u32 STEP_OVER = 0x20000000u;
	static constexpr u32 STEP_COND = 0x10000000u;

	struct data_buffer {
		std::function<u64(offs_t, int)> reader;
		u8  r8(offs_t pc) const  { return reader ? u8(reader(pc, 8)) : 0; }
		u16 r16(offs_t pc) const { return reader ? u16(reader(pc, 16)) : 0; }
		u32 r32(offs_t pc) const { return reader ? u32(reader(pc, 32)) : 0; }
		u64 r64(offs_t pc) const { return reader ? reader(pc, 64) : 0; }
		s8  s8_(offs_t pc) const { return s8(r8(pc)); }
	};

	virtual ~disasm_interface() = default;
	virtual u32 interface_flags() const { return 0; }
	virtual u32 opcode_alignment() const = 0;
	virtual offs_t disassemble(std::ostream &stream, offs_t pc, const data_buffer &opcodes, const data_buffer &params) = 0;
};
} // namespace util

// Forward declarations
class device_t;
class screen_device;
class running_machine;

struct device_type {
	const char *shortname;
	const char *fullname;
};

#define DECLARE_DEVICE_TYPE(Type, Class) extern const device_type Type;
#define DEFINE_DEVICE_TYPE(Type, Class, Short, Full) const device_type Type{ Short, Full };

struct machine_config {};

// Timer support
#define TIMER_CALLBACK_MEMBER(name) void name(int32_t param)
#define FUNC(fn) &fn

struct timer_expired_delegate {
	std::function<void(int32_t)> fn;
	timer_expired_delegate() = default;
	template <typename T, typename U>
	timer_expired_delegate(void (T::*m)(int32_t), U *obj) : fn([obj, m](int32_t p) { (obj->*m)(p); }) {}
	void operator()(int32_t p) const { if (fn) fn(p); }
};

class emu_timer {
public:
	emu_timer(running_machine &m, timer_expired_delegate cb) : m_machine(m), m_cb(std::move(cb)) {}
	void adjust(const attotime &duration, int32_t param = 0);
	void reset() { m_expire = attotime::never; m_enabled = false; }
	attotime remaining() const;
	bool enabled() const { return m_enabled; }
	attotime expire() const { return m_expire; }
	int32_t param() const { return m_param; }
	void fire() { m_enabled = false; m_expire = attotime::never; m_cb(m_param); }

private:
	running_machine &m_machine;
	timer_expired_delegate m_cb;
	attotime m_expire = attotime::never;
	int32_t m_param = 0;
	bool m_enabled = false;
};

class device_scheduler {
public:
	// While a CPU is executing a slice, time() is that CPU's local time, so timers it schedules
	// start from "now" rather than from the start of the slice (as in MAME).
	attotime time() const { return m_executing ? m_local_time() : m_time; }

	// Execution context of the CPU currently running a slice. A timer scheduled to expire before
	// the end of that slice aborts it, so the event (e.g. DMA completion) is not delayed until the
	// slice ends. Without this, every busy-wait on such an event burns the rest of the slice.
	void begin_execute(const attotime &slice_end, std::function<attotime()> local_time, std::function<void()> abort) {
		m_slice_end = slice_end;
		m_local_time = std::move(local_time);
		m_abort = std::move(abort);
		m_executing = true;
	}
	void end_execute() { m_executing = false; }
	void timer_scheduled(const attotime &expire) {
		if (m_executing && expire < m_slice_end) m_abort();
	}
	emu_timer *alloc(running_machine &m, timer_expired_delegate cb);
	void synchronize(timer_expired_delegate cb, int32_t param = 0);
	void advance_to(const attotime &target);
	attotime next_timer_time() const;
	void reset_timers();
	void reset_time() { m_time = attotime::zero; }

private:
	attotime m_time = attotime::zero;
	bool m_executing = false;
	attotime m_slice_end = attotime::zero;
	std::function<attotime()> m_local_time;
	std::function<void()> m_abort;
	std::vector<std::unique_ptr<emu_timer>> m_timers;
	struct sync_item { timer_expired_delegate cb; int32_t param; };
	std::vector<sync_item> m_syncs;
};

class running_machine {
public:
	device_scheduler &scheduler() { return m_scheduler; }
	attotime time() const { return m_scheduler.time(); }
	input_manager &input() { return m_input; }
	bool side_effects_disabled() const { return false; }
	void debug_break() {}
	const char *describe_context() const { return "mk1"; }

private:
	device_scheduler m_scheduler;
	input_manager m_input;
};

// Memory access & address maps
template <int AddrBits, int DataWidth, int AddrShift, endianness_t Endian>
struct memory_access {
	struct access {
		std::function<uint8_t(offs_t)> r8;
		std::function<void(offs_t, uint8_t)> w8;
		std::function<uint16_t(offs_t)> r16;
		std::function<void(offs_t, uint16_t, uint16_t)> w16;

		uint8_t read_byte(offs_t a) const { return r8 ? r8(a) : 0xff; }
		void write_byte(offs_t a, uint8_t v) const { if (w8) w8(a, v); }
		uint16_t read_word(offs_t a) const { return r16 ? r16(a) : 0xffff; }
		void write_word(offs_t a, uint16_t v, uint16_t mask = 0xffff) const { if (w16) w16(a, v, mask); }
		uint32_t read_dword_unaligned(offs_t a) const {
			return uint32_t(read_word(a)) | (uint32_t(read_word(a + 16)) << 16);
		}
		void write_dword(offs_t a, uint32_t v, uint32_t mask = 0xffffffffu) const {
			if (mask & 0xffffu) write_word(a, uint16_t(v), uint16_t(mask));
			if (mask >> 16) write_word(a + 16, uint16_t(v >> 16), uint16_t(mask >> 16));
		}
	};
	using cache = access;
	using specific = access;
};

class address_map;

struct address_map_constructor {
	std::function<void(address_map &)> fn;
	address_map_constructor() = default;
	address_map_constructor(std::nullptr_t) {}
	template <typename T>
	address_map_constructor(void (T::*m)(address_map &), T *obj)
		: fn([obj, m](address_map &map) { (obj->*m)(map); }) {}
};

class address_space_config {
public:
	address_space_config(const char *name, endianness_t, uint8_t, uint8_t,
	                     int8_t = 0, address_map_constructor = nullptr)
		: m_name(name) {}
	const char *name() const { return m_name; }

private:
	const char *m_name;
};

class address_map {
public:
	struct range_builder {
		template <typename R, typename W> range_builder &rw(R, W) { return *this; }
	};
	range_builder operator()(offs_t, offs_t) { return {}; }
};

class address_space {
public:
	std::function<uint8_t(offs_t)> r8;
	std::function<void(offs_t, uint8_t)> w8;
	std::function<uint16_t(offs_t)> r16;
	std::function<void(offs_t, uint16_t, uint16_t)> w16;

	template <typename Access>
	void cache(Access &out) { out = { r8, w8, r16, w16 }; }
	template <typename Access>
	void specific(Access &out) { out = { r8, w8, r16, w16 }; }
};

// Callbacks and device delegates
template <typename Sig>
class device_delegate;

template <typename R, typename... Args>
class device_delegate<R(Args...)> {
public:
	device_delegate() = default;
	explicit device_delegate(device_t &) {}

	template <typename Obj, typename Method>
	void set(Obj *obj, Method m) {
		m_fn = [obj, m](Args... args) -> R { return (obj->*m)(std::forward<Args>(args)...); };
	}
	template <typename Method, typename Obj>
	void set(Method m, Obj *obj) { set(obj, m); }
	template <typename F>
	void set(F &&fn) { m_fn = std::forward<F>(fn); }

	bool isnull() const { return !m_fn; }
	void resolve() {}
	R operator()(Args... args) const {
		if (m_fn) return m_fn(std::forward<Args>(args)...);
		return R();
	}

private:
	std::function<R(Args...)> m_fn;
};

template <typename T>
class devcb_base {
public:
	explicit devcb_base(device_t &, T def = T{}) : m_def(def) {}
	struct binder {
		devcb_base &target;
		template <typename F> void set(F &&f) { target.m_fn = std::forward<F>(f); }
	};
	binder bind() { return { *this }; }
	void resolve_safe(T def) { m_def = def; }
	template <typename... Args> T operator()(Args... args) const {
		if (m_fn) return m_fn(std::forward<Args>(args)...);
		return m_def;
	}
	void set(std::function<T(int)> f) { m_fn = std::move(f); }

protected:
	T m_def{};
	std::function<T(int)> m_fn;
};

struct devcb_write_line {
	explicit devcb_write_line(device_t &) {}
	std::function<void(int)> m_fn;
	struct binder {
		devcb_write_line &t;
		template <typename F> void set(F &&f) { t.m_fn = std::forward<F>(f); }
	};
	binder bind() { return { *this }; }
	void set(std::function<void(int)> f) { m_fn = std::move(f); }
	void operator()(int state) const { if (m_fn) m_fn(state); }
};

struct devcb_write16 {
	explicit devcb_write16(device_t &) {}
	std::function<void(offs_t, uint16_t, uint16_t)> m_fn;
	struct binder {
		devcb_write16 &t;
		template <typename F> void set(F &&f) { t.m_fn = std::forward<F>(f); }
	};
	binder bind() { return { *this }; }
	bool isunset() const { return !m_fn; }
	void operator()(offs_t o, uint16_t d, uint16_t m) const { if (m_fn) m_fn(o, d, m); }
};

struct devcb_read8 {
	explicit devcb_read8(device_t &, uint8_t def = 0) : m_def(def) {}
	uint8_t m_def;
	std::function<uint8_t(offs_t)> m_fn;
	struct binder {
		devcb_read8 &t;
		template <typename F> void set(F &&f) { t.m_fn = std::forward<F>(f); }
	};
	binder bind() { return { *this }; }
	bool isunset() const { return !m_fn; }
	uint8_t operator()(offs_t o = 0) const { return m_fn ? m_fn(o) : m_def; }
};

class device_state_entry {
public:
	device_state_entry(int idx = 0) : m_index(idx) {}
	int index() const { return m_index; }
	device_state_entry &noshow() { return *this; }
	device_state_entry &callimport() { return *this; }
	device_state_entry &formatstr(const char *) { return *this; }
	device_state_entry &mask(uint32_t) { return *this; }

private:
	int m_index;
};

#define NAME(x) #x

class device_t {
public:
	using space_config_vector = std::vector<std::pair<int, const address_space_config *>>;

	device_t(const machine_config &, device_type type, const char *tag, device_t *, uint32_t clock)
		: m_type(type), m_tag(tag ? tag : ""), m_clock(clock) {}
	virtual ~device_t() = default;

	void set_machine(running_machine &m) { m_machine = &m; }
	running_machine &machine() const { return *m_machine; }
	uint32_t clock() const { return m_clock; }
	const char *tag() const { return m_tag.c_str(); }
	address_space &space(int idx = AS_PROGRAM) { return idx == AS_OPCODES && m_has_opcodes ? m_opcode_space : m_program_space; }
	bool has_space(int idx) const { return idx == AS_PROGRAM || (idx == AS_OPCODES && m_has_opcodes); }
	bool has_configured_map(int idx) const { return has_space(idx); }
	void enable_opcode_space() { m_has_opcodes = true; }

	void start() { device_start(); }
	void reset() { device_reset(); }

protected:
	virtual void device_start() = 0;
	virtual void device_reset() {}
	virtual void device_pre_save() {}
	virtual void device_post_load() {}

	template <typename... Args> void save_item(Args &&...) {}
	template <typename... Args> void save_pointer(Args &&...) {}

	template <typename T>
	emu_timer *timer_alloc(void (T::*fn)(int32_t), T *obj) {
		return machine().scheduler().alloc(machine(), timer_expired_delegate(fn, obj));
	}

	device_type m_type;
	std::string m_tag;
	uint32_t m_clock = 0;
	running_machine *m_machine = nullptr;
	address_space m_program_space;
	address_space m_opcode_space;
	bool m_has_opcodes = false;
};

class device_memory_interface {
public:
	using space_config_vector = device_t::space_config_vector;
	virtual space_config_vector memory_space_config() const = 0;
};

class device_execute_interface {
public:
	virtual uint32_t execute_min_cycles() const noexcept = 0;
	virtual uint32_t execute_max_cycles() const noexcept = 0;
	virtual void execute_run() = 0;
	virtual void execute_set_input(int inputnum, int state) = 0;
	virtual bool execute_input_edge_triggered(int) const noexcept { return false; }
	virtual uint64_t execute_clocks_to_cycles(uint64_t clocks) const noexcept = 0;
	virtual uint64_t execute_cycles_to_clocks(uint64_t cycles) const noexcept = 0;
};

class device_state_interface {
public:
	virtual void state_import(const device_state_entry &) {}
	virtual void state_string_export(const device_state_entry &, std::string &) const {}
	template <typename T> device_state_entry state_add(int idx, const std::string &, T &) { return device_state_entry(idx); }
};

class device_disasm_interface {
public:
	virtual std::unique_ptr<util::disasm_interface> create_disassembler() = 0;
};

class cpu_device : public device_t,
                   public device_memory_interface,
                   public device_execute_interface,
                   public device_state_interface,
                   public device_disasm_interface {
public:
	using device_t::device_t;

	void set_icountptr(int *p) { m_icount_ptr = p; }
	void set_icountptr(int &r) { m_icount_ptr = &r; }
	int run_cycles(int cycles) {
		if (!m_icount_ptr) return 0;
		m_slice_cycles = cycles;
		m_stolen_cycles = 0;
		*m_icount_ptr = cycles;
		execute_run();
		int ran = cycles - *m_icount_ptr - m_stolen_cycles;
		m_total_cycles += uint64_t(std::max(0, ran));
		m_slice_cycles = 0;
		m_stolen_cycles = 0;
		return ran;
	}
	// Ends the running slice after the current instruction (MAME's abort_timeslice).
	void abort_timeslice() {
		if (m_slice_cycles <= 0 || !m_icount_ptr || *m_icount_ptr <= 0) return;
		m_stolen_cycles += *m_icount_ptr;
		*m_icount_ptr = 0;
	}
	uint64_t total_cycles() const {
		if (m_slice_cycles > 0 && m_icount_ptr) {
			return m_total_cycles + uint64_t(std::max(0, m_slice_cycles - *m_icount_ptr - m_stolen_cycles));
		}
		return m_total_cycles;
	}
	void set_input_line(int line, int state) { execute_set_input(line, state); }
	void standard_irq_callback(int, uint16_t = 0) {}

protected:
	uint32_t pc() const { return 0; }
	void signal_interrupt_trigger() {}
	bool debugger_enabled() const { return false; }
	void debugger_instruction_hook(offs_t) {}
	void debugger_exception_hook(int) {}
	void debugger_wait_hook() {}

	int *m_icount_ptr = nullptr;
	int m_slice_cycles = 0;
	int m_stolen_cycles = 0;
	uint64_t m_total_cycles = 0;
};

class device_video_interface {
public:
	device_video_interface(const machine_config &, device_t &) {}
	void set_screen(screen_device *s) { m_screen = s; }
	screen_device &screen() const { return *m_screen; }

private:
	screen_device *m_screen = nullptr;
};

#include "screen.h"
