#pragma once

#include <cstdint>
#include <string>
#include <vector>

namespace sticky {
using TaskId = std::uint64_t;
constexpr std::size_t MaxTasks = 1000;
constexpr std::uint32_t MaxTarget = 10000;

struct Task {
    TaskId id = 0;
    TaskId parent = 0; // 0 means a root task. IDs, never owning pointers.
    std::string title;
    std::uint32_t target = 1;
    std::uint32_t progress = 0;
    bool group = false;
    bool collapsed = false;
};

// No Qt dependencies; mutation returns false with a user-displayable error.
// Returned const pointers are for immediate reads only and may be invalidated by mutation.
class TaskStore {
public:
    const std::vector<Task>& all() const noexcept { return tasks_; }
    const Task* find(TaskId id) const noexcept;
    bool add(std::string title, std::uint32_t target, TaskId parent, bool group,
             TaskId& created, std::string& error);
    bool edit(TaskId id, std::string title, std::uint32_t target, std::string& error);
    bool adjust(TaskId id, int delta, std::string& error);
    bool setComplete(TaskId id, bool complete, std::string& error);
    bool setCollapsed(TaskId id, bool collapsed, std::string& error);
    bool remove(TaskId id, std::string& error); // includes children
    bool restore(std::vector<Task> tasks, std::string& error, TaskId nextId = 0); // transactional
    TaskId nextId() const noexcept { return nextId_; }
    std::uint32_t childCount(TaskId id) const noexcept;
    std::uint32_t completedChildren(TaskId id) const noexcept;
    bool complete(TaskId id) const noexcept;
    static bool validTitle(const std::string& title) noexcept;
private:
    Task* mutableFind(TaskId id) noexcept;
    std::vector<Task> tasks_;
    TaskId nextId_ = 1;
};
}
