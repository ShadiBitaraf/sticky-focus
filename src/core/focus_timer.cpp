#include "focus_timer.h"
namespace sticky {
bool FocusTimer::configure(std::int64_t duration) noexcept {
    if (duration < MinDurationMs || duration > MaxDurationMs ||
        state_ == TimerState::Running || state_ == TimerState::Paused) return false;
    durationMs_ = duration; reset(); return true;
}
bool FocusTimer::start(std::int64_t now) noexcept {
    if (now < 0 || state_ == TimerState::Running) return false;
    if (state_ == TimerState::Completed) remainingMs_ = durationMs_;
    lastMs_ = now; state_ = TimerState::Running; return true;
}
bool FocusTimer::update(std::int64_t now) noexcept {
    if (state_ != TimerState::Running || now < lastMs_) return false;
    // Both nonnegative, ordered, signed timestamps: subtraction cannot overflow.
    const auto delta = now - lastMs_; lastMs_ = now;
    if (delta >= remainingMs_) { remainingMs_ = 0; state_ = TimerState::Completed; return true; }
    remainingMs_ -= delta; return false;
}
bool FocusTimer::pause(std::int64_t now) noexcept {
    if (state_ != TimerState::Running || now < lastMs_) return false;
    update(now);
    if (state_ == TimerState::Completed) return false;
    state_ = TimerState::Paused; return true;
}
void FocusTimer::reset() noexcept {
    state_ = TimerState::Idle; remainingMs_ = durationMs_; lastMs_ = 0;
}
bool FocusTimer::restore(TimerSnapshot saved) noexcept {
    if (saved.durationMs < MinDurationMs || saved.durationMs > MaxDurationMs ||
        saved.remainingMs < 0 || saved.remainingMs > saved.durationMs) return false;
    switch (saved.state) {
    case TimerState::Idle: if (saved.remainingMs != saved.durationMs) return false; break;
    case TimerState::Running: case TimerState::Paused: if (saved.remainingMs == 0) return false; break;
    case TimerState::Completed: if (saved.remainingMs != 0) return false; break;
    default: return false;
    }
    durationMs_ = saved.durationMs; remainingMs_ = saved.remainingMs;
    state_ = saved.state == TimerState::Running ? TimerState::Paused : saved.state;
    lastMs_ = 0; return true;
}
}
