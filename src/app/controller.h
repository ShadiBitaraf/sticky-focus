#pragma once
#include "session_state.h"
#include "task_model.h"
#include <QElapsedTimer>
#include <QLockFile>
#include <QObject>
#include <QTimer>
#include <QVariantMap>
#include <memory>

class Controller : public QObject {
    Q_OBJECT
    Q_PROPERTY(QAbstractItemModel* tasks READ tasks CONSTANT)
    Q_PROPERTY(QString error READ error NOTIFY statusChanged)
    Q_PROPERTY(QString saveStatus READ saveStatus NOTIFY statusChanged)
    Q_PROPERTY(bool writable READ writable NOTIFY statusChanged)
    Q_PROPERTY(bool recoveryAvailable READ recoveryAvailable NOTIFY statusChanged)
    Q_PROPERTY(bool dirty READ dirty NOTIFY statusChanged)
    Q_PROPERTY(bool collapsed READ collapsed NOTIFY settingsChanged)
    Q_PROPERTY(bool onTop READ onTop NOTIFY settingsChanged)
    Q_PROPERTY(bool muted READ muted NOTIFY settingsChanged)
    Q_PROPERTY(QString timerState READ timerState NOTIFY timerChanged)
    Q_PROPERTY(QString timeText READ timeText NOTIFY timerChanged)
    Q_PROPERTY(int durationMinutes READ durationMinutes NOTIFY timerChanged)
    Q_PROPERTY(int sessions READ sessions NOTIFY timerChanged)
    Q_PROPERTY(int taskCount READ taskCount NOTIFY tasksChanged)
    Q_PROPERTY(QString dataPath READ dataPath CONSTANT)
public:
    explicit Controller(QString directory, QObject* parent = nullptr);
    QAbstractItemModel* tasks() { return &model_; }
    QString error() const { return error_; }
    QString saveStatus() const;
    bool writable() const { return ownsLock_ && !loadFailed_; }
    bool recoveryAvailable() const { return ownsLock_ && loadFailed_; }
    bool dirty() const { return dirty_; }
    bool collapsed() const { return state_.collapsed; }
    bool onTop() const { return state_.onTop; }
    bool muted() const { return state_.muted; }
    QString timerState() const;
    QString timeText() const;
    int durationMinutes() const { return static_cast<int>(state_.timer.durationMs()/60000); }
    int sessions() const { return static_cast<int>(state_.sessions); }
    int taskCount() const { return static_cast<int>(state_.tasks.all().size()); }
    QString dataPath() const { return path_; }
    const sticky::SessionState& state() const { return state_; }
    Q_INVOKABLE bool addTask(QString title, int target, QString parentId, bool group);
    Q_INVOKABLE bool editTask(QString id, QString title, int target);
    Q_INVOKABLE bool adjust(QString id, int delta);
    Q_INVOKABLE bool setComplete(QString id, bool complete);
    Q_INVOKABLE bool removeTask(QString id);
    Q_INVOKABLE bool collapseGroup(QString id, bool collapse);
    Q_INVOKABLE QVariantMap taskInfo(QString id) const;
    Q_INVOKABLE void setCollapsed(bool value);
    Q_INVOKABLE void setOnTop(bool value);
    Q_INVOKABLE void setMuted(bool value);
    Q_INVOKABLE void rememberPosition(int x, int y);
    Q_INVOKABLE void startTimer();
    Q_INVOKABLE void pauseTimer();
    Q_INVOKABLE void resetTimer();
    Q_INVOKABLE void setDurationMinutes(int minutes);
    Q_INVOKABLE bool retrySave();
    Q_INVOKABLE bool backupAndReset();
    Q_INVOKABLE bool prepareClose();
signals:
    void tasksChanged();
    void timerChanged();
    void settingsChanged();
    void statusChanged();
    void sessionCompleted();
private:
    bool permission();
    bool finishMutation(bool ok, const std::string& error);
    void markDirty();
    bool save();
    bool advance(std::int64_t now = -1);
    void tick();
    static sticky::TaskId parseId(const QString& id);
    sticky::SessionState state_;
    TaskModel model_;
    QString path_, error_;
    std::unique_ptr<QLockFile> lock_;
    bool ownsLock_ = false, loadFailed_ = false, dirty_ = false;
    QElapsedTimer clock_;
    QTimer refresh_, checkpoint_, positionSave_;
};
