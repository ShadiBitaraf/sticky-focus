#include "controller.h"
#include "persistence.h"
#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <utility>

Controller::Controller(QString directory, QObject* parent)
    : QObject(parent), model_(this), path_(QDir(directory).filePath("notebook.json")) {
    if (!QDir().mkpath(directory)) error_ = "Cannot create the notebook folder. Choose a writable --data-dir.";
    else {
        lock_ = std::make_unique<QLockFile>(path_ + ".lock");
        lock_->setStaleLockTime(0); // never expire a live lock merely because it is old
        ownsLock_ = lock_->tryLock(0);
        if (!ownsLock_) error_ = "Another app instance may be using this notebook, or its lock is unavailable. Editing is disabled. Close it and reopen this app.";
        QString loadError;
        if (!sticky::Persistence::load(path_, state_, loadError)) {
            loadFailed_ = true;
            if (ownsLock_) error_ = loadError + " Choose Recover to preserve the file and start a new notebook.";
        }
    }
    // A restored running timer is paused by the decoder; no background rewards on reopen.
    model_.refresh(state_.tasks);
    clock_.start(); refresh_.setInterval(200); checkpoint_.setInterval(5000);
    connect(&refresh_, &QTimer::timeout, this, &Controller::tick);
    connect(&checkpoint_, &QTimer::timeout, this, [this] {
        if (writable() && state_.timer.state() == sticky::TimerState::Running) { advance(); markDirty(); save(); }
    });
    positionSave_.setSingleShot(true); positionSave_.setInterval(700);
    connect(&positionSave_, &QTimer::timeout, this, [this] { if (dirty_) save(); });
    refresh_.start(); checkpoint_.start();
}
QString Controller::saveStatus() const {
    if (!writable()) return "Read-only";
    return dirty_ ? "Changes not saved" : "Saved on this device";
}
QString Controller::timerState() const {
    switch (state_.timer.state()) {
    case sticky::TimerState::Idle: return "idle";
    case sticky::TimerState::Running: return "running";
    case sticky::TimerState::Paused: return "paused";
    case sticky::TimerState::Completed: return "completed";
    }
    return "idle";
}
QString Controller::timeText() const {
    const auto seconds = (state_.timer.remainingMs() + 999)/1000;
    return QString("%1:%2").arg(seconds/60, 2, 10, QChar('0')).arg(seconds%60, 2, 10, QChar('0'));
}
sticky::TaskId Controller::parseId(const QString& id) {
    bool ok = false; const auto value = id.toULongLong(&ok); return ok ? value : 0;
}
bool Controller::permission() {
    if (writable()) return true;
    if (error_.isEmpty()) error_ = "This notebook is read-only.";
    emit statusChanged(); return false;
}
void Controller::markDirty() { dirty_ = true; emit statusChanged(); }
bool Controller::save() {
    if (!writable()) return false;
    QString e;
    if (!sticky::Persistence::save(path_, state_, e)) {
        error_ = e + " Your changes are still in memory. Retry before closing.";
        emit statusChanged(); return false;
    }
    dirty_ = false; error_.clear(); emit statusChanged(); return true;
}
bool Controller::finishMutation(bool ok, const std::string& error) {
    if (!ok) { error_ = QString::fromStdString(error); emit statusChanged(); return false; }
    model_.refresh(state_.tasks); emit tasksChanged(); markDirty(); save(); return true;
}
bool Controller::addTask(QString title, int target, QString parentId, bool group) {
    if (!permission()) return false;
    if (target < 1 || target > static_cast<int>(sticky::MaxTarget)) {
        error_ = "Choose a target between 1 and 10,000."; emit statusChanged(); return false;
    }
    // Empty means root; malformed nonempty IDs must never silently become root.
    const auto parent = parentId.isEmpty() ? 0 : parseId(parentId);
    if (!parentId.isEmpty() && !parent) { error_ = "That group no longer exists."; emit statusChanged(); return false; }
    std::string e; sticky::TaskId created;
    const bool ok = state_.tasks.add(title.trimmed().toStdString(), static_cast<std::uint32_t>(target), parent, group, created, e);
    return finishMutation(ok, e);
}
bool Controller::editTask(QString id, QString title, int target) {
    if (!permission()) return false;
    std::string e;
    if (target < 1 || target > static_cast<int>(sticky::MaxTarget)) {
        error_ = "Choose a target between 1 and 10,000."; emit statusChanged(); return false;
    }
    const bool ok = state_.tasks.edit(parseId(id), title.trimmed().toStdString(), static_cast<std::uint32_t>(target), e);
    return finishMutation(ok, e);
}
bool Controller::adjust(QString id, int delta) {
    if (!permission()) return false;
    std::string e; const bool ok = state_.tasks.adjust(parseId(id), delta, e); return finishMutation(ok, e);
}
bool Controller::setComplete(QString id, bool done) {
    if (!permission()) return false;
    std::string e; const bool ok = state_.tasks.setComplete(parseId(id), done, e); return finishMutation(ok, e);
}
bool Controller::removeTask(QString id) {
    if (!permission()) return false;
    std::string e; const bool ok = state_.tasks.remove(parseId(id), e); return finishMutation(ok, e);
}
bool Controller::collapseGroup(QString id, bool collapse) {
    if (!permission()) return false;
    std::string e; const bool ok = state_.tasks.setCollapsed(parseId(id), collapse, e); return finishMutation(ok, e);
}
QVariantMap Controller::taskInfo(QString id) const {
    const auto* t = state_.tasks.find(parseId(id)); if (!t) return {};
    return {{"title",QString::fromStdString(t->title)}, {"target",static_cast<int>(t->target)},
        {"isGroup",t->group}, {"children",static_cast<int>(state_.tasks.childCount(t->id))}};
}
void Controller::setCollapsed(bool v) {
    if (!permission() || state_.collapsed == v) return;
    state_.collapsed = v; emit settingsChanged(); markDirty(); save();
}
void Controller::setOnTop(bool v) {
    if (!permission() || state_.onTop == v) return;
    state_.onTop = v; emit settingsChanged(); markDirty(); save();
}
void Controller::setMuted(bool v) {
    if (!permission() || state_.muted == v) return;
    state_.muted = v; emit settingsChanged(); markDirty(); save();
}
void Controller::rememberPosition(int x, int y) {
    if (!writable() || x < -100000 || x > 100000 || y < -100000 || y > 100000) return;
    if (state_.hasPosition && state_.x == x && state_.y == y) return;
    state_.hasPosition = true; state_.x = x; state_.y = y; markDirty(); positionSave_.start();
}
bool Controller::advance(std::int64_t now) {
    if (!writable()) return false;
    if (!state_.timer.update(now < 0 ? clock_.elapsed() : now)) return false;
    if (state_.sessions < sticky::MaxSessions) ++state_.sessions;
    markDirty(); emit timerChanged(); emit sessionCompleted(); save(); return true;
}
void Controller::tick() {
    if (!writable() || state_.timer.state() != sticky::TimerState::Running) return;
    if (!advance()) emit timerChanged();
}
void Controller::startTimer() {
    if (!permission()) return;
    if (state_.timer.start(clock_.elapsed())) { emit timerChanged(); markDirty(); save(); }
}
void Controller::pauseTimer() {
    if (!permission()) return;
    const auto now = clock_.elapsed();
    advance(now);
    if (state_.timer.pause(now)) { emit timerChanged(); markDirty(); save(); }
}
void Controller::resetTimer() {
    if (!permission()) return;
    // User explicitly discards the current session; no completion/reward on reset.
    state_.timer.reset(); emit timerChanged(); markDirty(); save();
}
void Controller::setDurationMinutes(int minutes) {
    if (!permission()) return;
    if (minutes < 1 || minutes > 180 || !state_.timer.configure(static_cast<std::int64_t>(minutes)*60000)) {
        error_ = "Reset the timer before choosing a duration (1–180 minutes)."; emit statusChanged(); return;
    }
    emit timerChanged(); markDirty(); save();
}
bool Controller::retrySave() {
    if (!permission()) return false;
    advance(); return save();
}
bool Controller::backupAndReset() {
    if (!recoveryAvailable()) return false;
    const auto backup = path_ + ".recovered-" + QDateTime::currentDateTimeUtc().toString("yyyyMMdd-HHmmss-zzz");
    if (!QFile::rename(path_, backup)) {
        error_ = "Could not preserve the original file. No reset was performed. Check the folder permissions.";
        emit statusChanged(); return false;
    }
    state_ = {}; loadFailed_ = false; error_.clear();
    model_.refresh(state_.tasks); emit tasksChanged(); emit timerChanged(); emit settingsChanged();
    markDirty(); const bool saved = save();
    if (saved) { error_ = "Original notebook preserved at: " + backup; emit statusChanged(); }
    return saved;
}
bool Controller::prepareClose() {
    positionSave_.stop();
    if (!writable()) return true;
    const auto now = clock_.elapsed();
    advance(now);
    if (state_.timer.state() == sticky::TimerState::Running) {
        state_.timer.pause(now); emit timerChanged(); markDirty();
    }
    return !dirty_ || save();
}
