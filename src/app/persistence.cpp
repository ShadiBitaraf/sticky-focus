#include "persistence.h"
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonParseError>
#include <QSaveFile>
#include <cmath>
#include <limits>

namespace sticky {
namespace {
bool integer(const QJsonValue& value, double low, double high) {
    return value.isDouble() && std::isfinite(value.toDouble()) &&
        value.toDouble() >= low && value.toDouble() <= high &&
        std::floor(value.toDouble()) == value.toDouble();
}
bool idValue(const QJsonValue& v, TaskId& id) {
    if (!v.isString()) return false;
    const auto s = v.toString();
    if (s.isEmpty() || s.size() > 20 || (s.size() > 1 && s.startsWith('0'))) return false;
    for (const auto c : s) if (c < QChar('0') || c > QChar('9')) return false;
    bool ok = false; const auto x = s.toULongLong(&ok); if (ok) id = x; return ok;
}
QString stateName(TimerState s) {
    switch (s) {
    case TimerState::Idle: return "idle";
    case TimerState::Running: return "running";
    case TimerState::Paused: return "paused";
    case TimerState::Completed: return "completed";
    }
    return {};
}
}
QByteArray Persistence::encode(const SessionState& s) {
    QJsonArray tasks;
    for (const auto& t : s.tasks.all()) tasks.append(QJsonObject{
        {"id", QString::number(t.id)}, {"parent", QString::number(t.parent)},
        {"title", QString::fromStdString(t.title)}, {"target", static_cast<int>(t.target)},
        {"progress", static_cast<int>(t.progress)}, {"group", t.group}, {"collapsed", t.collapsed}});
    const auto timer = s.timer.snapshot();
    return QJsonDocument(QJsonObject{
        {"schema", 1}, {"nextId", QString::number(s.tasks.nextId())}, {"tasks", tasks},
        {"timer", QJsonObject{{"state", stateName(timer.state)},
            {"durationMs", static_cast<double>(timer.durationMs)},
            {"remainingMs", static_cast<double>(timer.remainingMs)}}},
        {"sessions", static_cast<int>(s.sessions)},
        {"window", QJsonObject{{"collapsed", s.collapsed}, {"onTop", s.onTop},
            {"muted", s.muted}, {"hasPosition", s.hasPosition}, {"x", s.x}, {"y", s.y}}}
    }).toJson(QJsonDocument::Indented);
}
bool Persistence::decode(const QByteArray& bytes, SessionState& state, QString& error) {
    error.clear();
    const auto fail = [&error](const QString& why) { error = why; return false; };
    if (bytes.size() > MaxBytes) return fail("The saved notebook exceeds the 5 MiB limit.");
    QJsonParseError parse;
    const auto doc = QJsonDocument::fromJson(bytes, &parse);
    if (parse.error != QJsonParseError::NoError || !doc.isObject())
        return fail("The saved notebook is not valid JSON. Its original file has been preserved.");
    const auto root = doc.object();
    if (!integer(root["schema"], 1, 1)) return fail("Unsupported notebook version. Use the app version that created it.");
    if (!root["tasks"].isArray() || root["tasks"].toArray().size() > static_cast<int>(MaxTasks))
        return fail("The saved task list is invalid or too large.");
    SessionState candidate;
    std::vector<Task> tasks;
    for (const auto item : root["tasks"].toArray()) {
        if (!item.isObject()) return fail("A saved task is invalid.");
        const auto o = item.toObject(); Task t;
        if (!idValue(o["id"], t.id) || !idValue(o["parent"], t.parent) || !o["title"].isString() ||
            !integer(o["target"], 1, MaxTarget) || !integer(o["progress"], 0, MaxTarget) ||
            !o["group"].isBool() || !o["collapsed"].isBool()) return fail("A saved task has invalid fields.");
        t.title = o["title"].toString().toStdString();
        t.target = static_cast<std::uint32_t>(o["target"].toInt());
        t.progress = static_cast<std::uint32_t>(o["progress"].toInt());
        t.group = o["group"].toBool(); t.collapsed = o["collapsed"].toBool(); tasks.push_back(std::move(t));
    }
    TaskId next = 0;
    if (!idValue(root["nextId"], next) || !next) return fail("The saved task ID sequence is invalid.");
    std::string coreError;
    if (!candidate.tasks.restore(std::move(tasks), coreError, next)) return fail(QString::fromStdString(coreError));
    if (!root["timer"].isObject()) return fail("The saved timer is invalid.");
    const auto timer = root["timer"].toObject(); TimerSnapshot saved;
    if (!timer["state"].isString() ||
        !integer(timer["durationMs"], FocusTimer::MinDurationMs, FocusTimer::MaxDurationMs) ||
        !integer(timer["remainingMs"], 0, FocusTimer::MaxDurationMs)) return fail("The saved timer has invalid fields.");
    const auto name = timer["state"].toString();
    if (name == "idle") saved.state = TimerState::Idle;
    else if (name == "running") saved.state = TimerState::Running;
    else if (name == "paused") saved.state = TimerState::Paused;
    else if (name == "completed") saved.state = TimerState::Completed;
    else return fail("Unknown saved timer state.");
    saved.durationMs = static_cast<std::int64_t>(timer["durationMs"].toDouble());
    saved.remainingMs = static_cast<std::int64_t>(timer["remainingMs"].toDouble());
    if (!candidate.timer.restore(saved)) return fail("The saved timer state is inconsistent.");
    if (!integer(root["sessions"], 0, MaxSessions) || !root["window"].isObject()) return fail("Saved settings are invalid.");
    candidate.sessions = static_cast<std::uint32_t>(root["sessions"].toInt());
    const auto w = root["window"].toObject();
    for (const auto* key : {"collapsed", "onTop", "muted", "hasPosition"})
        if (!w[key].isBool()) return fail("Saved window settings are invalid.");
    if (!integer(w["x"], -100000, 100000) || !integer(w["y"], -100000, 100000)) return fail("Saved window position is invalid.");
    candidate.collapsed = w["collapsed"].toBool(); candidate.onTop = w["onTop"].toBool();
    candidate.muted = w["muted"].toBool(); candidate.hasPosition = w["hasPosition"].toBool();
    candidate.x = w["x"].toInt(); candidate.y = w["y"].toInt();
    state = std::move(candidate); return true;
}
bool Persistence::load(const QString& path, SessionState& state, QString& error) {
    error.clear();
    if (!QFileInfo::exists(path)) { state = SessionState{}; return true; }
    QFile f(path);
    if (!f.open(QIODevice::ReadOnly)) { error = "Cannot open saved notebook: " + f.errorString(); return false; }
    const auto bytes = f.read(MaxBytes + 1);
    if (f.error() != QFileDevice::NoError) { error = "Cannot read saved notebook: " + f.errorString(); return false; }
    return decode(bytes, state, error);
}
bool Persistence::save(const QString& path, const SessionState& state, QString& error) {
    error.clear();
    const auto bytes = encode(state);
    SessionState check;
    if (!decode(bytes, check, error)) return false;
    QSaveFile f(path); f.setDirectWriteFallback(false);
    if (!f.open(QIODevice::WriteOnly)) { error = "Cannot save notebook: " + f.errorString(); return false; }
    if (f.write(bytes) != bytes.size()) {
        error = "Notebook write failed: " + f.errorString(); f.cancelWriting(); return false;
    }
    if (!f.commit()) { error = "Notebook replacement failed: " + f.errorString(); return false; }
    return true;
}
}
