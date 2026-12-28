#pragma once
#include "task_store.h"
#include <QAbstractListModel>

class TaskModel : public QAbstractListModel {
    Q_OBJECT
public:
    enum Role { Id = Qt::UserRole + 1, Title, Target, Progress, Group, Collapsed, Depth, Done, Children };
    explicit TaskModel(QObject* parent = nullptr) : QAbstractListModel(parent) {}
    int rowCount(const QModelIndex& parent = {}) const override { return parent.isValid() ? 0 : static_cast<int>(rows_.size()); }
    QVariant data(const QModelIndex& index, int role) const override;
    QHash<int, QByteArray> roleNames() const override;
    void refresh(const sticky::TaskStore& store);
private:
    struct Row { sticky::Task task; std::uint32_t children; bool done; };
    std::vector<Row> rows_;
};
