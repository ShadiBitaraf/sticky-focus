#include "task_store.h"
#include <algorithm>
#include <limits>
#include <unordered_set>
#include <utility>

namespace sticky {
bool TaskStore::validTitle(const std::string& s) noexcept {
    // Strict UTF-8, 1..200 Unicode scalar values, no ASCII controls/NUL.
    std::size_t count = 0;
    bool visible = false;
    for (std::size_t i = 0; i < s.size();) {
        const auto c = static_cast<unsigned char>(s[i++]);
        std::uint32_t cp = 0;
        int extra = 0;
        if (c < 0x80) cp = c;
        else if (c >= 0xc2 && c <= 0xdf) { cp = c & 0x1f; extra = 1; }
        else if (c >= 0xe0 && c <= 0xef) { cp = c & 0x0f; extra = 2; }
        else if (c >= 0xf0 && c <= 0xf4) { cp = c & 7; extra = 3; }
        else return false;
        if (i + static_cast<std::size_t>(extra) > s.size()) return false;
        for (int j = 0; j < extra; ++j) {
            const auto d = static_cast<unsigned char>(s[i++]);
            if ((d & 0xc0) != 0x80) return false;
            cp = (cp << 6) | (d & 0x3f);
        }
        if ((extra == 1 && cp < 0x80) || (extra == 2 && cp < 0x800) ||
            (extra == 3 && cp < 0x10000) || cp > 0x10ffff ||
            (cp >= 0xd800 && cp <= 0xdfff) || cp < 32 || (cp >= 127 && cp <= 159) ||
            cp == 0x2028 || cp == 0x2029) return false;
        const bool whitespace = cp == 32 || cp == 0xa0 || cp == 0x1680 ||
            (cp >= 0x2000 && cp <= 0x200a) || cp == 0x202f || cp == 0x205f || cp == 0x3000;
        visible = visible || !whitespace;
        if (++count > 200) return false;
    }
    return count > 0 && visible;
}
const Task* TaskStore::find(TaskId id) const noexcept {
    const auto it = std::find_if(tasks_.begin(), tasks_.end(), [id](const Task& t){return t.id == id;});
    return it == tasks_.end() ? nullptr : &*it;
}
Task* TaskStore::mutableFind(TaskId id) noexcept {
    return const_cast<Task*>(static_cast<const TaskStore*>(this)->find(id));
}
bool TaskStore::add(std::string title, std::uint32_t target, TaskId parent, bool group,
                    TaskId& created, std::string& error) {
    error.clear(); created = 0;
    if (tasks_.size() >= MaxTasks) { error = "This notebook supports up to 1,000 tasks."; return false; }
    if (!validTitle(title)) { error = "Use a title of 1–200 characters without line breaks."; return false; }
    if (target < 1 || target > MaxTarget || (group && target != 1)) {
        error = "Choose a target from 1 to 10,000; groups have no independent target."; return false;
    }
    if (parent) {
        const auto* p = find(parent);
        if (!p || !p->group || p->parent || group) {
            error = "Subtasks must belong to a top-level group."; return false;
        }
    }
    if (nextId_ == std::numeric_limits<TaskId>::max()) { error = "Task ID space exhausted."; return false; }
    const auto id = nextId_;
    tasks_.push_back({id, parent, std::move(title), target, 0, group, false});
    ++nextId_; created = id; return true;
}
bool TaskStore::edit(TaskId id, std::string title, std::uint32_t target, std::string& error) {
    error.clear(); auto* t = mutableFind(id);
    if (!t) { error = "That task no longer exists."; return false; }
    if (!validTitle(title) || target < 1 || target > MaxTarget || (t->group && target != 1)) {
        error = "Check the title and target (1–10,000)."; return false;
    }
    if (target < t->progress) { error = "Reduce progress before lowering the target below it."; return false; }
    t->title = std::move(title); t->target = target; return true;
}
bool TaskStore::adjust(TaskId id, int delta, std::string& error) {
    error.clear(); auto* t = mutableFind(id);
    if (!t || t->group) { error = "Choose a regular task to change progress."; return false; }
    if (delta != 1 && delta != -1) { error = "Progress changes one step at a time."; return false; }
    if ((delta == 1 && t->progress == t->target) || (delta == -1 && !t->progress)) return true;
    if (delta == 1) ++t->progress; else --t->progress;
    return true;
}
bool TaskStore::setComplete(TaskId id, bool done, std::string& error) {
    error.clear(); auto* t = mutableFind(id);
    if (!t || t->group) { error = "Groups are completed by finishing their subtasks."; return false; }
    t->progress = done ? t->target : 0; return true;
}
bool TaskStore::setCollapsed(TaskId id, bool collapsed, std::string& error) {
    error.clear(); auto* t = mutableFind(id);
    if (!t || !t->group) { error = "Choose a group to collapse."; return false; }
    t->collapsed = collapsed; return true;
}
bool TaskStore::remove(TaskId id, std::string& error) {
    error.clear();
    if (!find(id)) { error = "That task no longer exists."; return false; }
    tasks_.erase(std::remove_if(tasks_.begin(), tasks_.end(), [id](const Task& t){
        return t.id == id || t.parent == id;
    }), tasks_.end());
    return true;
}
std::uint32_t TaskStore::childCount(TaskId id) const noexcept {
    std::uint32_t n = 0; for (const auto& t : tasks_) if (t.parent == id) ++n; return n;
}
std::uint32_t TaskStore::completedChildren(TaskId id) const noexcept {
    std::uint32_t n = 0;
    for (const auto& t : tasks_) if (t.parent == id && t.progress == t.target) ++n;
    return n;
}
bool TaskStore::complete(TaskId id) const noexcept {
    const auto* t = find(id); if (!t) return false;
    return t->group ? childCount(id) > 0 && childCount(id) == completedChildren(id)
                    : t->progress == t->target;
}
bool TaskStore::restore(std::vector<Task> tasks, std::string& error, TaskId nextId) {
    error.clear();
    if (tasks.size() > MaxTasks) { error = "Too many saved tasks."; return false; }
    std::unordered_set<TaskId> ids;
    TaskId largest = 0;
    for (const auto& t : tasks) {
        if (!t.id || t.id == std::numeric_limits<TaskId>::max() || !ids.insert(t.id).second ||
            !validTitle(t.title) || t.target < 1 || t.target > MaxTarget || t.progress > t.target ||
            (t.group && (t.parent || t.target != 1 || t.progress != 0)) || (!t.group && t.collapsed)) {
            error = "Saved tasks contain invalid fields or duplicate IDs."; return false;
        }
        largest = std::max(largest, t.id);
    }
    for (const auto& t : tasks) if (t.parent) {
        const auto p = std::find_if(tasks.begin(), tasks.end(), [&t](const Task& x){return x.id == t.parent;});
        if (p == tasks.end() || !p->group || p->parent || p->id == t.id) {
            error = "Saved subtasks have an invalid parent."; return false;
        }
    }
    if (nextId && nextId <= largest) { error = "Saved ID sequence is invalid."; return false; }
    tasks_.swap(tasks); nextId_ = nextId ? nextId : largest + 1; return true;
}
}
