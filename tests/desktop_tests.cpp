#include "controller.h"
#include "persistence.h"
#include "test_harness.h"
#include <QCoreApplication>
#include <QDir>
#include <QEventLoop>
#include <QFile>
#include <QJsonDocument>
#include <QJsonObject>
#include <QTemporaryDir>
#include <QTimer>

using namespace sticky;
namespace {
SessionState sample() {
    SessionState s; TaskId g,c; std::string e;
    CHECK(s.tasks.add("Course",1,0,true,g,e)); CHECK(s.tasks.add(u8"درس 🌱",10,g,false,c,e));
    CHECK(s.tasks.adjust(c,1,e)); CHECK(s.tasks.setCollapsed(g,true,e));
    s.sessions=12; s.onTop=true; s.hasPosition=true; s.x=-300; s.y=24;
    CHECK(s.timer.configure(10000)); CHECK(s.timer.start(0)); CHECK(!s.timer.update(500)); return s;
}
QByteArray read(const QString& path) { QFile f(path); CHECK(f.open(QIODevice::ReadOnly)); return f.readAll(); }
void write(const QString& path, const QByteArray& bytes) { QFile f(path); CHECK(f.open(QIODevice::WriteOnly)); CHECK(f.write(bytes)==bytes.size()); }
}
int main(int argc, char** argv) {
    QCoreApplication app(argc,argv);
    return runTests({
        {"JSON round trip preserves tasks/settings and pauses restored timer", [] { auto s=sample(); SessionState out; QString e;
            CHECK(Persistence::decode(Persistence::encode(s),out,e)); CHECK(out.tasks.all().size()==2);
            CHECK(out.tasks.all()[1].title==u8"درس 🌱"); CHECK(out.tasks.all()[1].progress==1);
            CHECK(out.tasks.all()[0].collapsed); CHECK(out.timer.state()==TimerState::Paused); CHECK(out.timer.remainingMs()==9500);
            CHECK(out.sessions==12); CHECK(out.onTop); CHECK(out.x==-300); CHECK(out.tasks.nextId()==s.tasks.nextId());
        }},
        {"truncated and wrong-schema JSON rejected transactionally", [] { auto s=sample(); const auto before=Persistence::encode(s); QString e;
            CHECK(!Persistence::decode("{",s,e)); CHECK(Persistence::encode(s)==before);
            auto o=QJsonDocument::fromJson(before).object(); o["schema"]=2;
            CHECK(!Persistence::decode(QJsonDocument(o).toJson(),s,e)); CHECK(Persistence::encode(s)==before);
        }},
        {"missing fields and fractional integers rejected", [] { auto s=sample(); auto original=QJsonDocument::fromJson(Persistence::encode(s)).object(); QString e;
            auto o=original; o.remove("sessions"); CHECK(!Persistence::decode(QJsonDocument(o).toJson(),s,e));
            o=original; o["sessions"]=1.5; CHECK(!Persistence::decode(QJsonDocument(o).toJson(),s,e));
            o=original; o["nextId"]=3; CHECK(!Persistence::decode(QJsonDocument(o).toJson(),s,e));
        }},
        {"oversize input rejected", [] { SessionState s; QString e; CHECK(!Persistence::decode(QByteArray(Persistence::MaxBytes+1,' '),s,e)); }},
        {"save/load and absent file", [] { QTemporaryDir dir; CHECK(dir.isValid()); SessionState s=sample(),out; QString e;
            CHECK(Persistence::load(dir.filePath("missing.json"),out,e)); CHECK(out.tasks.all().empty());
            CHECK(Persistence::save(dir.filePath("notebook.json"),s,e)); CHECK(Persistence::load(dir.filePath("notebook.json"),out,e));
            CHECK(out.sessions==12); CHECK(out.tasks.all().size()==2);
        }},
        {"unavailable destination reports a save error", [] { QTemporaryDir dir; CHECK(dir.isValid()); auto s=sample(); QString e;
            CHECK(!Persistence::save(dir.filePath("nonexistent/other.json"),s,e)); CHECK(!e.isEmpty());
        }},
        {"invalid candidate cannot replace existing committed notebook", [] { QTemporaryDir dir; auto s=sample(); QString e;
            const auto path=dir.filePath("keep.json"); CHECK(Persistence::save(path,s,e)); const auto before=read(path);
            s.sessions=MaxSessions+1; CHECK(!Persistence::save(path,s,e)); CHECK(read(path)==before);
        }},
        {"failed load preserves corrupt bytes and current session", [] { QTemporaryDir dir; auto path=dir.filePath("broken.json"); write(path,"broken");
            auto s=sample(); const auto before=Persistence::encode(s); QString e; CHECK(!Persistence::load(path,s,e));
            CHECK(read(path)=="broken"); CHECK(Persistence::encode(s)==before);
        }},
        {"second instance cannot mutate same notebook", [] { QTemporaryDir dir; Controller a(dir.path()); Controller b(dir.path());
            CHECK(a.writable()); CHECK(!b.writable()); CHECK(!b.addTask("Blocked",1,"",false)); CHECK(b.taskCount()==0);
            CHECK(a.addTask("Allowed",1,"",false)); CHECK(a.taskCount()==1);
        }},
        {"corrupt notebook blocks autosave until explicit recovery", [] { QTemporaryDir dir; const auto path=dir.filePath("notebook.json"); write(path,"corrupt");
            Controller c(dir.path()); CHECK(!c.writable()); CHECK(c.recoveryAvailable());
            CHECK(!c.addTask("Blocked",1,"",false)); CHECK(read(path)=="corrupt"); CHECK(c.prepareClose()); CHECK(read(path)=="corrupt");
            CHECK(c.backupAndReset()); CHECK(c.writable());
            const auto copies=QDir(dir.path()).entryList({"notebook.json.recovered-*"},QDir::Files); CHECK(copies.size()==1);
            CHECK(read(dir.filePath(copies.first()))=="corrupt"); CHECK(c.addTask("New",1,"",false));
        }},
        {"controller rejects malformed parent instead of creating root", [] { QTemporaryDir dir; Controller c(dir.path());
            CHECK(!c.addTask("x",1,"oops",false)); CHECK(c.taskCount()==0); CHECK(!c.addTask("x",-1,"",false));
        }},
        {"model counter update retains row identity", [] { QTemporaryDir dir; Controller c(dir.path()); CHECK(c.addTask("Apply",10,"",false));
            int resets=0; QObject::connect(c.tasks(),&QAbstractItemModel::modelReset,[&]{++resets;});
            CHECK(c.adjust("1",1)); CHECK(resets==0); CHECK(c.tasks()->rowCount()==1);
            CHECK(c.tasks()->data(c.tasks()->index(0,0),TaskModel::Progress).toInt()==1);
        }},
        {"timer completion emits once and persists session count", [] { QTemporaryDir dir; SessionState s; QString e;
            CHECK(s.timer.configure(1000)); CHECK(Persistence::save(dir.filePath("notebook.json"),s,e));
            Controller c(dir.path()); int count=0; QObject::connect(&c,&Controller::sessionCompleted,[&]{++count;}); c.startTimer();
            QEventLoop loop; QTimer::singleShot(1500,&loop,&QEventLoop::quit); loop.exec();
            CHECK(count==1); CHECK(c.sessions()==1); CHECK(c.timerState()=="completed"); c.pauseTimer(); CHECK(count==1);
            SessionState out; CHECK(Persistence::load(dir.filePath("notebook.json"),out,e)); CHECK(out.sessions==1);
        }},
        {"transition save and close restore paused", [] { QTemporaryDir dir;
            { Controller c(dir.path()); CHECK(c.addTask("Persist",2,"",false)); c.startTimer(); CHECK(c.prepareClose()); }
            Controller reopened(dir.path()); CHECK(reopened.taskCount()==1); CHECK(reopened.timerState()=="paused");
        }}
    });
}
