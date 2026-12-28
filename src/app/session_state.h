#pragma once
#include "focus_timer.h"
#include "task_store.h"

namespace sticky {
struct SessionState {
    TaskStore tasks;
    FocusTimer timer;
    std::uint32_t sessions = 0;
    bool collapsed = false;
    bool onTop = false;
    bool muted = false;
    bool hasPosition = false;
    int x = 0;
    int y = 0;
};
constexpr std::uint32_t MaxSessions = 1000000;
}
