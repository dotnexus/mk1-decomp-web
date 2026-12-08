#include "emu.h"

const attotime attotime::zero(0, 0);
const attotime attotime::never(1000000000LL, 0);

std::string string_format(const char *fmt, ...) {
	char buf[512];
	va_list ap;
	va_start(ap, fmt);
	int n = std::vsnprintf(buf, sizeof(buf), fmt, ap);
	va_end(ap);
	if (n < 0) return {};
	if (size_t(n) < sizeof(buf)) return std::string(buf, size_t(n));
	std::string out(size_t(n) + 1, '\0');
	va_start(ap, fmt);
	std::vsnprintf(out.data(), out.size(), fmt, ap);
	va_end(ap);
	out.pop_back();
	return out;
}

void logerror(const char *, ...) {}

void fatalerror(const char *fmt, ...) {
	va_list ap;
	va_start(ap, fmt);
	std::vfprintf(stderr, fmt, ap);
	va_end(ap);
	std::abort();
}

void emu_timer::adjust(const attotime &duration, int32_t param) {
	m_param = param;
	if (duration == attotime::never) {
		m_enabled = false;
		m_expire = attotime::never;
		return;
	}
	m_enabled = true;
	m_expire = (duration <= attotime::zero) ? m_machine.time() : (m_machine.time() + duration);
	m_machine.scheduler().timer_scheduled(m_expire);
}

attotime emu_timer::remaining() const {
	if (!m_enabled) return attotime::never;
	attotime now = m_machine.time();
	return m_expire < now ? attotime::zero : (m_expire - now);
}

emu_timer *device_scheduler::alloc(running_machine &m, timer_expired_delegate cb) {
	m_timers.push_back(std::make_unique<emu_timer>(m, std::move(cb)));
	return m_timers.back().get();
}

void device_scheduler::synchronize(timer_expired_delegate cb, int32_t param) {
	m_syncs.push_back({ std::move(cb), param });
}

void device_scheduler::advance_to(const attotime &target) {
	while (true) {
		while (!m_syncs.empty()) {
			auto pending = std::move(m_syncs);
			m_syncs.clear();
			for (auto &s : pending) s.cb(s.param);
		}
		emu_timer *best = nullptr;
		for (auto &t : m_timers) {
			if (t->enabled() && t->expire() <= target) {
				if (!best || t->expire() < best->expire()) best = t.get();
			}
		}
		if (!best) break;
		m_time = best->expire();
		best->fire();
	}
	if (m_time < target) m_time = target;
}

attotime device_scheduler::next_timer_time() const {
	if (!m_syncs.empty()) return m_time;
	attotime earliest = attotime::never;
	for (const auto &t : m_timers) {
		if (t->enabled() && t->expire() < earliest) {
			earliest = t->expire();
		}
	}
	return earliest;
}

void device_scheduler::reset_timers() {
	m_syncs.clear();
	for (auto &t : m_timers) {
		t->reset();
	}
}
