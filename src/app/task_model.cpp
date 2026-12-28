#include "task_model.h"
#include <QString>

QVariant TaskModel::data(const QModelIndex& index, int role) const {
    if (!index.isValid() || index.row() < 0 || index.row() >= rowCount()) return {};
    const auto& r = rows_[static_cast<std::size_t>(index.row())];
    switch (role) {
    case Id: return QString::number(r.task.id);
    case Title: return QString::fromStdString(r.task.title);
    case Target: return static_cast<int>(r.task.group ? r.children : r.task.target);
    case Progress: return static_cast<int>(r.task.progress);
    case Group: return r.task.group;
    case Collapsed: return r.task.collapsed;
    case Depth: return r.task.parent ? 1 : 0;
    case Done: return r.done;
    case Children: return static_cast<int>(r.children);
    }
    return {};
}
QHash<int, QByteArray> TaskModel::roleNames() const {
    return {{Id,"taskId"},{Title,"title"},{Target,"target"},{Progress,"progress"},
        {Group,"isGroup"},{Collapsed,"isCollapsed"},{Depth,"depth"},{Done,"done"},{Children,"childrenCount"}};
}
void TaskModel::refresh(const sticky::TaskStore& store) {
    std::vector<Row> next;
    for (const auto& t : store.all()) if (!t.parent) {
        next.push_back({t, store.childCount(t.id), store.complete(t.id)});
        if (t.group && !t.collapsed) for (const auto& child : store.all()) if (child.parent == t.id)
            next.push_back({child, 0, store.complete(child.id)});
    }
    bool sameIds = rows_.size() == next.size();
    if (sameIds) for (std::size_t i = 0; i < next.size(); ++i)
        if (next[i].task.id != rows_[i].task.id) { sameIds = false; break; }
    if (!sameIds) { beginResetModel(); rows_ = std::move(next); endResetModel(); }
    else {
        rows_ = std::move(next);
        if (!rows_.empty()) emit dataChanged(index(0), index(rowCount()-1));
    }
}
