#pragma once
#include "session_state.h"
#include <QByteArray>
#include <QString>

namespace sticky {
class Persistence {
public:
    static constexpr qint64 MaxBytes = 5 * 1024 * 1024;
    static QByteArray encode(const SessionState& state);
    static bool decode(const QByteArray& data, SessionState& state, QString& error);
    static bool load(const QString& path, SessionState& state, QString& error);
    static bool save(const QString& path, const SessionState& state, QString& error);
};
}
