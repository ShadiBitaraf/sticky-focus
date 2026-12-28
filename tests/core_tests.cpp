#include "task_store.h"
#include "focus_timer.h"
#include "test_harness.h"
#include <limits>
#include <random>

using namespace sticky;
namespace {
TaskId add(TaskStore& store, const std::string& name = "Apply to jobs", std::uint32_t target = 10,
           TaskId parent = 0, bool group = false) {
    TaskId id; std::string e; CHECK(store.add(name,target,parent,group,id,e)); return id;
}
std::string fingerprint(const TaskStore& s) {
    std::string out = std::to_string(s.nextId());
    for (const auto& t : s.all()) out += "|" + std::to_string(t.id) + ":" + t.title + ":" + std::to_string(t.parent) +
        ":" + std::to_string(t.progress) + ":" + std::to_string(t.target) + (t.group ? "G" : "T") + (t.collapsed ? "C" : "E");
    return out;
}
}
int main() {
    return runTests({
        {"new notebook is empty", [] { TaskStore s; CHECK(s.all().empty()); CHECK(s.nextId()==1); }},
        {"Unicode title and counter round trip", [] { TaskStore s; auto id=add(s,u8"درس 🌱",3); CHECK(s.find(id)->title==u8"درس 🌱"); CHECK(!s.complete(id)); }},
        {"title bounds and invalid UTF-8 rejected", [] {
            CHECK(!TaskStore::validTitle("")); CHECK(!TaskStore::validTitle("   "));
            CHECK(!TaskStore::validTitle("line\nbreak")); CHECK(!TaskStore::validTitle(std::string("a\0b",3)));
            CHECK(!TaskStore::validTitle(u8"\u2003\u2003")); CHECK(!TaskStore::validTitle(u8"line\u2028break"));
            CHECK(TaskStore::validTitle(std::string(200,'x'))); CHECK(!TaskStore::validTitle(std::string(201,'x')));
            CHECK(!TaskStore::validTitle(std::string("\xc0\xaf",2)));
            CHECK(!TaskStore::validTitle(std::string("\xed\xa0\x80",3)));
            CHECK(!TaskStore::validTitle(std::string("\xf4\x90\x80\x80",4)));
            CHECK(!TaskStore::validTitle(std::string("\xe2\x82",2)));
        }},
        {"invalid target add is transactional", [] { TaskStore s; TaskId id; std::string e;
            CHECK(!s.add("x",0,0,false,id,e)); CHECK(!s.add("x",10001,0,false,id,e)); CHECK(s.all().empty()); CHECK(s.nextId()==1);
        }},
        {"bounded repeated counter operations", [] { TaskStore s; auto id=add(s,"Job applications",2); std::string e;
            CHECK(s.adjust(id,-1,e)); CHECK(s.find(id)->progress==0);
            for(int i=0;i<10;++i) CHECK(s.adjust(id,1,e));
            CHECK(s.find(id)->progress==2); CHECK(s.complete(id));
            CHECK(!s.adjust(id,2,e)); CHECK(s.adjust(id,-1,e)); CHECK(!s.complete(id));
        }},
        {"completion and reopening do not create extra progress", [] { TaskStore s; auto id=add(s); std::string e;
            CHECK(s.setComplete(id,true,e)); CHECK(s.setComplete(id,true,e)); CHECK(s.find(id)->progress==10);
            CHECK(s.setComplete(id,false,e)); CHECK(s.find(id)->progress==0);
        }},
        {"empty group is not completed", [] { TaskStore s; auto id=add(s,"Course",1,0,true); CHECK(!s.complete(id)); }},
        {"group completion is derived", [] { TaskStore s; auto g=add(s,"Course",1,0,true);
            auto a=add(s,"Lecture",1,g); auto b=add(s,"Exercises",2,g); std::string e;
            CHECK(s.setComplete(a,true,e)); CHECK(!s.complete(g)); CHECK(s.setComplete(b,true,e)); CHECK(s.complete(g));
            CHECK(s.adjust(b,-1,e)); CHECK(!s.complete(g)); CHECK(!s.setComplete(g,true,e));
        }},
        {"reject missing parent and nested group", [] { TaskStore s; TaskId x; std::string e;
            CHECK(!s.add("x",1,999,false,x,e)); auto p=add(s,"Task",1);
            CHECK(!s.add("x",1,p,false,x,e)); auto g=add(s,"Group",1,0,true);
            CHECK(!s.add("Nested",1,g,true,x,e)); CHECK(!s.add("Bad group",2,0,true,x,e));
        }},
        {"group deletion cascades but preserves other tasks", [] { TaskStore s; auto g=add(s,"Group",1,0,true);
            add(s,"Child",1,g); auto other=add(s,"Other",1); std::string e; CHECK(s.remove(g,e));
            CHECK(s.all().size()==1); CHECK(s.find(other));
        }},
        {"deleting final child keeps valid empty group", [] { TaskStore s; auto g=add(s,"Group",1,0,true); auto c=add(s,"Child",1,g); std::string e;
            CHECK(s.remove(c,e)); CHECK(!s.complete(g)); CHECK(s.childCount(g)==0);
        }},
        {"stable IDs survive deleted maximum ID on restore", [] { TaskStore s; auto a=add(s); auto b=add(s); std::string e;
            CHECK(s.remove(b,e)); TaskStore restored; CHECK(restored.restore(s.all(),e,s.nextId()));
            auto c=add(restored); CHECK(c>b); CHECK(restored.find(a));
        }},
        {"edit invalid title and lowering target preserve original", [] { TaskStore s; auto id=add(s,"Original",5); std::string e;
            CHECK(s.adjust(id,1,e)); auto before=fingerprint(s); CHECK(!s.edit(id,"",5,e)); CHECK(fingerprint(s)==before);
            CHECK(s.setComplete(id,true,e)); before=fingerprint(s); CHECK(!s.edit(id,"Changed",4,e)); CHECK(fingerprint(s)==before);
            CHECK(s.edit(id,"Changed",6,e)); CHECK(s.find(id)->progress==5);
        }},
        {"missing task operations fail safely", [] { TaskStore s; std::string e;
            CHECK(!s.remove(100,e)); CHECK(!s.edit(100,"x",1,e)); CHECK(!s.adjust(100,1,e));
            CHECK(!s.setComplete(100,true,e)); CHECK(!s.setCollapsed(100,true,e)); CHECK(!s.complete(100));
        }},
        {"only groups can collapse", [] { TaskStore s; auto t=add(s); auto g=add(s,"Group",1,0,true); std::string e;
            CHECK(!s.setCollapsed(t,true,e)); CHECK(s.setCollapsed(g,true,e)); CHECK(s.find(g)->collapsed);
        }},
        {"task capacity enforced without consuming ID", [] { TaskStore s;
            for(std::size_t i=0;i<MaxTasks;++i) add(s,"Task",1);
            const auto before=s.nextId(); TaskId id; std::string e; CHECK(!s.add("Overflow",1,0,false,id,e)); CHECK(s.nextId()==before);
        }},
        {"invalid snapshot rejected without replacing live state", [] { TaskStore s; add(s,"Keep",1); const auto before=fingerprint(s); std::string e;
            auto v=s.all(); v.push_back(v[0]); CHECK(!s.restore(v,e)); CHECK(fingerprint(s)==before);
            v=s.all(); v[0].parent=999; CHECK(!s.restore(v,e)); CHECK(fingerprint(s)==before);
            v=s.all(); v[0].progress=20; CHECK(!s.restore(v,e)); CHECK(fingerprint(s)==before);
            v=s.all(); v[0].collapsed=true; CHECK(!s.restore(v,e)); CHECK(fingerprint(s)==before);
        }},
        {"restored groups cannot cycle", [] { TaskStore s; std::string e;
            CHECK(!s.restore({{1,2,"A",1,0,true,false},{2,1,"B",1,0,true,false}},e));
        }},
        {"snapshot child may precede parent", [] { TaskStore s; std::string e;
            CHECK(s.restore({{2,1,"Child",1,0,false,false},{1,0,"Group",1,0,true,false}},e)); CHECK(s.childCount(1)==1);
        }},
        {"ID exhaustion does not wrap", [] { TaskStore s; std::string e; TaskId id;
            CHECK(s.restore({},e,std::numeric_limits<TaskId>::max()));
            CHECK(!s.add("x",1,0,false,id,e)); CHECK(s.all().empty());
        }},
        {"random mutations preserve restore invariants", [] { TaskStore s; std::mt19937 random(20261227); std::string e;
            for(int i=0;i<10000;++i) {
                if(s.all().empty() || (random()%3==0 && s.all().size()<100)) add(s,"Synthetic",1+random()%20);
                else { const auto id=s.all()[random()%s.all().size()].id;
                    if(random()%4==0) CHECK(s.remove(id,e)); else CHECK(s.adjust(id,random()%2 ? 1 : -1,e)); }
                if(i%50==0) { TaskStore restored; CHECK(restored.restore(s.all(),e,s.nextId())); CHECK(fingerprint(restored)==fingerprint(s)); }
            }
        }},
        {"timer rejects invalid durations", [] { FocusTimer t; CHECK(!t.configure(0)); CHECK(!t.configure(999));
            CHECK(!t.configure(FocusTimer::MaxDurationMs+1)); CHECK(t.configure(1000)); CHECK(t.configure(FocusTimer::MaxDurationMs));
        }},
        {"timer initial and reset states", [] { FocusTimer t; CHECK(t.state()==TimerState::Idle); CHECK(t.remainingMs()==1500000);
            CHECK(t.configure(1000)); CHECK(t.start(0)); CHECK(!t.update(500)); t.reset(); CHECK(t.state()==TimerState::Idle); CHECK(t.remainingMs()==1000);
        }},
        {"elapsed time tolerates irregular callbacks", [] { FocusTimer t; CHECK(t.configure(10000)); CHECK(t.start(100));
            CHECK(!t.update(123)); CHECK(!t.update(4100)); CHECK(t.remainingMs()==6000);
            CHECK(t.update(15100)); CHECK(t.remainingMs()==0); CHECK(t.state()==TimerState::Completed);
        }},
        {"completion reported exactly once", [] { FocusTimer t; CHECK(t.configure(1000)); CHECK(t.start(0)); int n=0;
            for(int i=0;i<100;++i) { if(t.update(i*1000)) ++n; }
            CHECK(n==1);
        }},
        {"pause excludes paused time", [] { FocusTimer t; CHECK(t.configure(10000)); CHECK(t.start(0)); CHECK(t.pause(3000));
            CHECK(!t.update(900000)); CHECK(t.remainingMs()==7000); CHECK(t.start(900000));
            CHECK(!t.update(906999)); CHECK(t.remainingMs()==1); CHECK(t.update(907000));
        }},
        {"expired pause preserves completion state", [] { FocusTimer t; CHECK(t.configure(1000)); CHECK(t.start(0));
            CHECK(t.update(1000)); CHECK(!t.pause(1000)); CHECK(t.state()==TimerState::Completed);
        }},
        {"repeated start does not reset running timer", [] { FocusTimer t; CHECK(t.configure(1000)); CHECK(t.start(100));
            CHECK(!t.update(200)); CHECK(!t.start(300)); CHECK(t.remainingMs()==900); CHECK(t.update(1100));
        }},
        {"running timer cannot change duration", [] { FocusTimer t; CHECK(t.start(0)); CHECK(!t.configure(5000)); CHECK(t.pause(1)); CHECK(!t.configure(5000)); }},
        {"completed timer can start fresh", [] { FocusTimer t; CHECK(t.configure(1000)); CHECK(t.start(0)); CHECK(t.update(1000));
            CHECK(t.start(2000)); CHECK(t.remainingMs()==1000); CHECK(t.update(3000));
        }},
        {"backward time is ignored without duplicate elapsed subtraction", [] { FocusTimer t; CHECK(t.configure(10000)); CHECK(t.start(500));
            CHECK(!t.update(1000)); CHECK(!t.update(700)); CHECK(!t.pause(700)); CHECK(!t.update(1500)); CHECK(t.remainingMs()==9000);
        }},
        {"negative start rejected and extreme elapsed handled", [] { FocusTimer t; CHECK(!t.start(-1)); CHECK(t.start(0));
            CHECK(t.update(std::numeric_limits<std::int64_t>::max())); CHECK(t.remainingMs()==0);
        }},
        {"running snapshot restores paused", [] { FocusTimer t; CHECK(t.configure(10000)); CHECK(t.start(0)); CHECK(!t.update(4321));
            FocusTimer other; CHECK(other.restore(t.snapshot())); CHECK(other.state()==TimerState::Paused); CHECK(other.remainingMs()==5679);
            CHECK(!other.update(999999)); CHECK(other.remainingMs()==5679);
        }},
        {"invalid timer snapshots preserve live state", [] { FocusTimer t; CHECK(t.configure(5000));
            CHECK(!t.restore({TimerState::Idle,5000,4000})); CHECK(!t.restore({TimerState::Running,5000,0}));
            CHECK(!t.restore({TimerState::Completed,5000,100})); CHECK(!t.restore({static_cast<TimerState>(99),5000,100}));
            CHECK(t.remainingMs()==5000); CHECK(t.state()==TimerState::Idle);
        }},
        {"random callback partitions yield exact logical remainder", [] { std::mt19937 random(77);
            for(int run=0;run<1000;++run) { FocusTimer t; CHECK(t.configure(60000)); CHECK(t.start(0)); std::int64_t now=0; int completions=0;
                while(now<70000) { now+=1+random()%3000; if(t.update(now)) ++completions;
                    CHECK(t.remainingMs()==(now>=60000 ? 0 : 60000-now)); }
                CHECK(completions==1);
            }
        }}
    });
}
