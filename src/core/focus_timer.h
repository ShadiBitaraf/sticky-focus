#pragma once
#include <cstdint>

namespace sticky {
enum class TimerState { Idle, Running, Paused, Completed };
struct TimerSnapshot {
    TimerState state = TimerState::Idle;
    std::int64_t durationMs = 25 * 60 * 1000;
    std::int64_t remainingMs = 25 * 60 * 1000;
};

class FocusTimer {
public:
    static constexpr std::int64_t MaxDurationMs = 180LL * 60 * 1000;
    static constexpr std::int64_t MinDurationMs = 1000;
    bool configure(std::int64_t durationMs) noexcept; // only idle/completed
    bool start(std::int64_t nowMs) noexcept; // idle, paused or completed
    bool pause(std::int64_t nowMs) noexcept; // may complete; inspect return from update first
    bool update(std::int64_t nowMs) noexcept; // true exactly once on completion
    void reset() noexcept;
    bool restore(TimerSnapshot saved) noexcept; // running restored paused
    TimerSnapshot snapshot() const noexcept { return {state_, durationMs_, remainingMs_}; }
    TimerState state() const noexcept { return state_; }
    std::int64_t remainingMs() const noexcept { return remainingMs_; }
    std::int64_t durationMs() const noexcept { return durationMs_; }
private:
    TimerState state_ = TimerState::Idle;
    std::int64_t durationMs_ = 25 * 60 * 1000;
    std::int64_t remainingMs_ = 25 * 60 * 1000;
    std::int64_t lastMs_ = 0;
};
}
