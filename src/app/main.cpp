#include "controller.h"
#include "ui_theme.h"
#include <QCommandLineParser>
#include <QGuiApplication>
#include <QQmlApplicationEngine>
#include <QQmlContext>
#include <QQmlError>
#include <QQuickWindow>
#include <QQuickStyle>
#include <QScreen>
#include <QStandardPaths>
#include <QTemporaryDir>
#include <QTimer>
#include <cstdio>
#include <memory>

int main(int argc, char* argv[]) {
    QGuiApplication app(argc, argv);
    // Select a palette-aware style before any QML controls are created.
    QQuickStyle::setStyle("Basic");
    QGuiApplication::setPalette(StickyTheme::palette());
    QCoreApplication::setOrganizationName("StickyFocus");
    QCoreApplication::setApplicationName("Sticky Focus");
    QCoreApplication::setApplicationVersion("0.1.0-batch1");
    QCommandLineParser parser;
    parser.setApplicationDescription("A small local notebook for incremental goals and focus sessions.");
    parser.addHelpOption(); parser.addVersionOption();
    QCommandLineOption dataOption("data-dir", "Use a separate notebook folder.", "directory");
    QCommandLineOption smokeOption("smoke-test", "Load the UI in a temporary notebook and exit after one second.");
    parser.addOption(dataOption); parser.addOption(smokeOption); parser.process(app);
    QString directory = parser.value(dataOption);
    std::unique_ptr<QTemporaryDir> temp;
    if (parser.isSet(smokeOption)) {
        temp = std::make_unique<QTemporaryDir>();
        if (!temp->isValid()) return 2;
        directory = temp->path();
    } else if (directory.isEmpty()) directory = QStandardPaths::writableLocation(QStandardPaths::AppLocalDataLocation);
    if (directory.isEmpty()) { std::fprintf(stderr,"No writable application data location. Use --data-dir.\n"); return 2; }
    Controller controller(directory);
    QQmlApplicationEngine engine;
    bool qmlWarnings = false;
    QObject::connect(&engine, &QQmlEngine::warnings, &app, [&](const QList<QQmlError>&) { qmlWarnings = true; });
    engine.rootContext()->setContextProperty("appController", &controller);
    QObject::connect(&engine, &QQmlApplicationEngine::objectCreated, &app,
        [](QObject* object, const QUrl&) { if (!object) QCoreApplication::exit(1); }, Qt::QueuedConnection);
    engine.load(QUrl(QStringLiteral("qrc:/qml/Main.qml")));
    if (engine.rootObjects().isEmpty()) return 1;
    auto* window = qobject_cast<QQuickWindow*>(engine.rootObjects().first());
    if (!window) return 1;
    QPoint position(controller.state().x, controller.state().y);
    bool visible = false;
    if (controller.state().hasPosition) for (const auto* screen : QGuiApplication::screens()) {
        // Require a reachable title/header area after a monitor is disconnected.
        const auto overlap = QRect(position, QSize(window->width(), 60)).intersected(screen->availableGeometry());
        if (overlap.width() >= 120 && overlap.height() >= 30) { visible = true; break; }
    }
    if (!visible && QGuiApplication::primaryScreen()) {
        const auto bounds = QGuiApplication::primaryScreen()->availableGeometry();
        position = QPoint(bounds.center().x()-window->width()/2, bounds.top()+40);
    }
    window->setPosition(position);
    QObject::connect(window, &QWindow::xChanged, &controller, [&] { controller.rememberPosition(window->x(), window->y()); });
    QObject::connect(window, &QWindow::yChanged, &controller, [&] { controller.rememberPosition(window->x(), window->y()); });
    if (parser.isSet(smokeOption)) QTimer::singleShot(1000, &app, [&] { QCoreApplication::exit(qmlWarnings ? 3 : 0); });
    return app.exec();
}
