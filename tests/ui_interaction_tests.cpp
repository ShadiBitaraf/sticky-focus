#include "controller.h"
#include "ui_theme.h"
#include "test_harness.h"
#include <QGuiApplication>
#include <QQmlApplicationEngine>
#include <QQmlContext>
#include <QQmlError>
#include <QQuickItem>
#include <QQuickStyle>
#include <QQuickWindow>
#include <QTemporaryDir>
#include <QTest>
#include <cmath>

namespace {
struct Ui {
    QTemporaryDir directory;
    Controller controller{directory.path()};
    QStringList warnings;
    QQmlApplicationEngine engine;
    QQuickWindow* window = nullptr;
    Ui() {
        CHECK(directory.isValid());
        CHECK(controller.writable());
        engine.rootContext()->setContextProperty("appController", &controller);
        QObject::connect(&engine, &QQmlEngine::warnings, &engine, [this](const QList<QQmlError>& errors) {
            for (const auto& error : errors) warnings << error.toString();
        });
        engine.load(QUrl("qrc:/qml/Main.qml"));
        CHECK(!engine.rootObjects().isEmpty());
        window = qobject_cast<QQuickWindow*>(engine.rootObjects().first());
        CHECK(window);
        window->requestActivate();
        QTest::qWait(80);
    }
    QQuickItem* item(const char* name) {
        auto* result = window->findChild<QQuickItem*>(QString::fromUtf8(name));
        CHECK(result);
        return result;
    }
    QObject* object(const char* name) {
        auto* result = window->findChild<QObject*>(QString::fromUtf8(name));
        CHECK(result);
        return result;
    }
    void click(QQuickItem* target) {
        CHECK(target->isVisible()); CHECK(target->isEnabled());
        CHECK(target->width() > 0 && target->height() > 0);
        const auto point = target->mapToScene(QPointF(target->width()/2, target->height()/2)).toPoint();
        CHECK(window->contentItem()->contains(point));
        QTest::mouseClick(window, Qt::LeftButton, Qt::NoModifier, point);
        QTest::qWait(40);
    }
    void noWarnings() const {
        if (!warnings.isEmpty()) throw std::runtime_error(warnings.join('\n').toStdString());
    }
};
double luminance(const QColor& c) {
    const auto linear = [](double channel) { return channel <= 0.04045 ? channel/12.92 : std::pow((channel+0.055)/1.055,2.4); };
    return 0.2126*linear(c.redF())+0.7152*linear(c.greenF())+0.0722*linear(c.blueF());
}
double contrast(const QColor& a, const QColor& b) {
    auto x=luminance(a), y=luminance(b); if(x<y) std::swap(x,y);
    return (x+0.05)/(y+0.05);
}
}
int main(int argc,char** argv) {
    QGuiApplication app(argc,argv);
    QQuickStyle::setStyle("Basic");
    // Simulate an inherited dark system palette before applying the app theme.
    QPalette dark;
    dark.setColor(QPalette::Window,Qt::black);
    dark.setColor(QPalette::Text,Qt::white);
    QGuiApplication::setPalette(dark);
    QGuiApplication::setPalette(StickyTheme::palette());
    return runTests({
        {"task button opens editor and saves a typed counter goal", [] {
            Ui ui;
            ui.click(ui.item("addTaskButton"));
            CHECK(ui.object("taskEditor")->property("visible").toBool());
            ui.click(ui.item("taskTitleField"));
            for (char c : std::string("Apply to jobs")) QTest::keyClick(ui.window,c);
            CHECK(ui.item("taskTitleField")->property("text").toString()=="Apply to jobs");
            CHECK(ui.item("taskTargetInput")->setProperty("value",10));
            ui.click(ui.item("saveTaskButton"));
            CHECK(ui.controller.taskCount()==1);
            CHECK(ui.controller.state().tasks.all().front().title=="Apply to jobs");
            CHECK(ui.controller.state().tasks.all().front().target==10);
            CHECK(!ui.object("taskEditor")->property("visible").toBool());
            ui.noWarnings();
        }},
        {"session length responds to keyboard and locks only during active session", [] {
            Ui ui;
            auto* duration=ui.item("durationInput");
            CHECK(duration->isEnabled());
            duration->forceActiveFocus();
            const int before=ui.controller.durationMinutes();
            QTest::keyClick(ui.window,Qt::Key_Up);
            QTest::qWait(40);
            CHECK(ui.controller.durationMinutes()==before+1);
            ui.controller.startTimer(); QTest::qWait(20); CHECK(!duration->isEnabled());
            ui.controller.pauseTimer(); QTest::qWait(20); CHECK(!duration->isEnabled());
            ui.controller.resetTimer(); QTest::qWait(20); CHECK(duration->isEnabled());
            ui.noWarnings();
        }},
        {"primary task action uses explicit readable foreground and background", [] {
            Ui ui;
            auto* button=ui.item("addTaskButton");
            auto* text=button->property("contentItem").value<QQuickItem*>();
            auto* background=button->property("background").value<QQuickItem*>();
            CHECK(text && background);
            CHECK(contrast(text->property("color").value<QColor>(),background->property("color").value<QColor>())>=4.5);
            CHECK(contrast(ui.item("timerDigits")->property("color").value<QColor>(),ui.item("focusPanel")->property("color").value<QColor>())>=4.5);
            const auto p=QGuiApplication::palette();
            CHECK(contrast(p.color(QPalette::Text),p.color(QPalette::Base))>=4.5);
            ui.noWarnings();
        }}
    });
}
