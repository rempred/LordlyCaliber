#include "engine/event_flag_links.h"
#include "engine/event_flow.h"
#include "engine/project.h"
#include "engine/scene_actions.h"
#include <QElapsedTimer>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QtTest>
using namespace lordly;
class EventFlagLinksTests:public QObject {
    Q_OBJECT
    static QVector<EventFlagWriter> actions(const QVector<EventFlagWriter> &writers) {
        QVector<EventFlagWriter> result;for(const auto &writer:writers)if(!writer.programReset)result<<writer;return result;
    }
    static QSet<int> offsets(const QVector<EventFlagWriter> &writers) {
        QSet<int> result;for(const auto &writer:writers)result.insert(writer.offset);return result;
    }
  private slots:
    void kerikovLocalWritersAndCurrentEdits() {
        const auto path=qEnvironmentVariable("LORDLY_TEST_ROM");if(path.isEmpty())QSKIP("Private ROM required");
        try {
            auto project=Project::fromRom(Rom::open(path));project.loadSceneEvents();auto events=*project.sceneEvents();const auto &scenes=*project.scenePrograms();
            auto writers=EventFlagLinks::writers(project.rom(),events,scenes,30,200);auto explicitWriters=actions(writers);
            QCOMPARE(explicitWriters.size(),2);QCOMPARE(offsets(explicitWriters),(QSet<int>{0x1cc,0x1f4}));
            // An ON backlink needs no reset scan: disabling lifecycle results
            // preserves every explicit writer and returns no reset records.
            const auto onlyActions=EventFlagLinks::writers(project.rom(),events,scenes,30,200,false);
            QCOMPARE(onlyActions.size(),explicitWriters.size());QCOMPARE(offsets(onlyActions),offsets(explicitWriters));
            for(const auto &writer:onlyActions)QVERIFY(!writer.programReset);
            const auto flow=EventFlow::read(project.rom(),events,scenes,30);
            for(const auto &writer:explicitWriters) {
                QCOMPARE(writer.row,30);QCOMPARE(writer.state,1);QVERIFY(writer.detail.contains("Kerikov"));
                bool navigable=false;for(const auto &event:flow)if(event.entry==writer.entry)
                    for(const auto &action:event.actions)navigable|=action.instructions.contains(writer.offset);
                QVERIFY(navigable);
            }
            bool incomingReset=false;
            for(const auto &writer:writers)if(writer.programReset) {
                QCOMPARE(writer.state,0);QVERIFY(writer.detail.contains("program-reset"));
                if(writer.row!=30){QCOMPARE(u8(events.program(writer.row),writer.offset+1),quint8(30));incomingReset=true;}
            }
            QVERIFY(incomingReset);
            const auto other=actions(EventFlagLinks::writers(project.rom(),events,scenes,31,200));
            QCOMPARE(other.size(),1);QCOMPARE(other.first().row,31);QCOMPARE(other.first().offset,0x110);
            // Retargeting and clearing an existing action must immediately
            // change its backlinks; original research labels cannot override it.
            events.editParameter(30,0x1c8,"value",201,scenes);
            events.editParameter(30,0x1ca,"value",0,scenes);
            explicitWriters=actions(EventFlagLinks::writers(project.rom(),events,scenes,30,200));
            QCOMPARE(offsets(explicitWriters),(QSet<int>{0x1f4}));
            const auto redirected=actions(EventFlagLinks::writers(project.rom(),events,scenes,30,201));bool cleared=false;
            for(const auto &writer:redirected)if(writer.offset==0x1cc){QCOMPARE(writer.state,0);cleared=true;QVERIFY(!writer.title.contains("Kerikov"));}
            QVERIFY(cleared);
            // The current OFF branch now ends the handler before its old
            // setter. The old literal bytes remain present but are unreachable.
            events.editParameter(31,0x104,"destination",0x106,scenes);
            QVERIFY(actions(EventFlagLinks::writers(project.rom(),events,scenes,31,200)).isEmpty());
        }catch(const std::exception &error){QFAIL(error.what());}
    }
    void globalAndNestedAuthoredWriters() {
        const auto path=qEnvironmentVariable("LORDLY_TEST_ROM");if(path.isEmpty())QSKIP("Private ROM required");
        try {
            auto project=Project::fromRom(Rom::open(path));project.loadSceneEvents();auto events=*project.sceneEvents();const auto &scenes=*project.scenePrograms();
            QElapsedTimer timer;timer.start();const auto global=actions(EventFlagLinks::writers(project.rom(),events,scenes,30,179));
            qInfo()<<"Global native flag writer lookup ms"<<timer.elapsed();QSet<int> rows;bool set=false,clear=false;
            for(const auto &writer:global){rows.insert(writer.row);set|=writer.state==1;clear|=writer.state==0;}
            QVERIFY(rows.contains(4));QVERIFY(rows.contains(5));QVERIFY(set);QVERIFY(clear);
            const int flag=events.createFlag("Kerikov rescued by my story");
            const QJsonObject condition{{"type","flag"},{"flag",200},{"value",1}};
            const QJsonObject node{{"type","if"},{"condition",condition},
                {"then",QJsonArray{QJsonObject{{"type","flag"},{"flag",flag},{"value",1}}}},
                {"else",QJsonArray{QJsonObject{{"type","flag"},{"flag",flag},{"value",0}}}}};
            QJsonObject tree{{"id","kerikov-custom"},{"name","Rescue Kerikov"},{"group",0},{"nodes",QJsonArray{node}}};
            events.setTrees(10,{tree},scenes);
            auto custom=actions(EventFlagLinks::writers(project.rom(),events,scenes,30,flag));
            QCOMPARE(custom.size(),2);set=false;clear=false;
            for(const auto &writer:custom) {
                QCOMPARE(writer.row,10);QCOMPARE(writer.authoredId,QString("kerikov-custom"));QCOMPARE(writer.title,QString("Rescue Kerikov"));
                QVERIFY(writer.entry<=writer.offset);QCOMPARE(u16(events.program(10),writer.offset),quint16(0x7160));
                QVERIFY(writer.detail.contains("Kerikov rescued by my story"));set|=writer.state==1;clear|=writer.state==0;
            }
            QVERIFY(set);QVERIFY(clear);
            // Renaming and moving the authored action changes the same lookup.
            events.renameFlag(flag,"Kerikov safe");tree["name"]="Kerikov refuge";
            tree["nodes"]=QJsonArray{QJsonObject{{"type","flag"},{"flag",flag},{"value",0}}};
            events.setTrees(10,{tree},scenes);custom=actions(EventFlagLinks::writers(project.rom(),events,scenes,4,flag));
            QCOMPARE(custom.size(),1);QCOMPARE(custom.first().state,0);QCOMPARE(custom.first().title,QString("Kerikov refuge"));
            QVERIFY(custom.first().detail.contains("Kerikov safe"));
            events.setTrees(10,{},scenes);QVERIFY(EventFlagLinks::writers(project.rom(),events,scenes,30,flag).isEmpty());
        }catch(const std::exception &error){QFAIL(error.what());}
    }
    void originalKnownWriterCensus() {
        const auto path=qEnvironmentVariable("LORDLY_TEST_ROM");if(path.isEmpty())QSKIP("Private ROM required");
        auto censusPath=qEnvironmentVariable("LORDLY_FLAG_CENSUS");
        if(censusPath.isEmpty())censusPath=QFINDTESTDATA("../../../docs/event-semantics/flag-index.json");
        if(censusPath.isEmpty()||!QFile::exists(censusPath))QSKIP("Optional parent research census unavailable");
        try {
            QFile file(censusPath);QVERIFY(file.open(QIODevice::ReadOnly));
            const auto census=QJsonDocument::fromJson(file.readAll()).object();QVERIFY(census["flags"].isArray());
            auto project=Project::fromRom(Rom::open(path));project.loadSceneEvents();const auto &events=*project.sceneEvents();const auto &scenes=*project.scenePrograms();
            // Independent authenticated census: exact current setter PC, target
            // ID and Boolean result. One scanner pass per program, not one
            // whole-corpus pass per flag. Research data is test-only.
            auto identity=[](int row,int offset,int flag){return QString("%1:%2:%3").arg(row).arg(offset).arg(flag);};
            QMap<QString,int> expected;QSet<int> rows;
            for(const auto &value:census["flags"].toArray()) {
                const auto flag=value.toObject();const int id=flag["id"].toInt();
                for(const auto &siteValue:flag["eventWrites"].toArray()) {
                    const auto site=siteValue.toObject();const int row=site["row"].toInt();rows.insert(row);
                    expected[identity(row,site["offset"].toInt(),id)]=site["value"].toInt()==1?1:0;
                }
            }
            QCOMPARE(expected.size(),947);
            QMap<QString,QSet<int>> found;QElapsedTimer timer;timer.start();
            for(int row:rows)for(const auto &writer:EventFlagLinks::writersInProgram(project.rom(),events,scenes,row)) {
                QVERIFY(!writer.programReset);found[identity(row,writer.offset,writer.flag)].insert(writer.state);
            }
            QStringList missing,wrong;
            for(auto it=expected.begin();it!=expected.end();++it) {
                if(!found.contains(it.key()))missing<<it.key();
                else if(!found[it.key()].contains(it.value()))wrong<<it.key();
            }
            qInfo()<<"Native writer census"<<expected.size()<<"expected;"<<found.size()<<"found; ms"<<timer.elapsed();
            if(!missing.isEmpty())qWarning()<<"Missing row:PC:flag"<<missing;
            if(!wrong.isEmpty())qWarning()<<"Wrong state row:PC:flag"<<wrong;
            QVERIFY2(missing.isEmpty(),"Some authenticated original flag writers are absent from current-code links");
            QVERIFY2(wrong.isEmpty(),"Some authenticated original flag writer values differ from current-code links");
        }catch(const std::exception &error){QFAIL(error.what());}
    }
    void cutsceneFlagsDeletionGuardChangeReportAndSquadState() {
        const auto path=qEnvironmentVariable("LORDLY_TEST_ROM");if(path.isEmpty())QSKIP("Private ROM required");
        try {
            auto project=Project::fromRom(Rom::open(path));
            project.loadSceneEvents();
            project.loadScenePrograms();
            auto events=*project.sceneEvents();
            auto scenes=*project.scenePrograms();
            const int flag=events.createFlag("Refused Rhade Orders");
            QCOMPARE(flag,256);
            events.setFlagNote(42,"Yumil mission note");
            QCOMPARE(events.flagNote(42),QString("Yumil mission note"));

            // Cutscene 22 sets flag 256 ON (0x8e); Cutscene 23 waits on flag 256 (0x8f)
            const SceneId s22(scenes.original().selectors().at(22));
            auto p22=scenes.program(s22);
            const int exit22=SceneActions::positions(p22).last().command;
            p22=SceneActions::insert(p22,exit22,SceneActions::SetStoryFlag);
            p22=SceneActions::edit(p22,exit22,0,QString::number(flag));
            p22=SceneActions::edit(p22,exit22,1,"1");
            scenes.replace(s22,p22.source);

            const SceneId s23(scenes.original().selectors().at(23));
            auto p23=scenes.program(s23);
            const int exit23=SceneActions::positions(p23).last().command;
            p23=SceneActions::insert(p23,exit23,SceneActions::WaitStoryFlag);
            p23=SceneActions::edit(p23,exit23,0,QString::number(flag));
            p23=SceneActions::edit(p23,exit23,1,"1");
            scenes.replace(s23,p23.source);

            // Event Row 6 checks flag 256 and runs squadState (0x71 0x68); World Node 5 checks flag 256
            const QJsonObject sqAction{{"type","squadState"},{"squad",2},{"present",false},{"hostile",false}};
            const QJsonObject ifNode{{"type","if"},
                                     {"condition",QJsonObject{{"type","flag"},{"flag",flag},{"value",1},{"comparison",10}}},
                                     {"then",QJsonArray{sqAction}},
                                     {"else",QJsonArray{}}};
            const QJsonObject tree{{"id","yumil-refusal-rule"},{"name","When Refused Rhade Orders"},{"group",0},{"nodes",QJsonArray{ifNode}}};
            events.setTrees(6,{tree},scenes);
            events.setWorldRules(5,QJsonArray{QJsonObject{{"event",6},{"clearFrom",200},{"clearTo",255},
                                 {"conditions",QJsonArray{QJsonObject{{"flag",flag},{"value",true}}}}}});

            project.setScenePrograms(scenes.json());
            project.setSceneEvents(events.json());

            // 1. Bidirectional writers & references across Cutscenes, Event Rows, and World Branches
            const auto writers=EventFlagLinks::writers(project.rom(),*project.sceneEvents(),*project.scenePrograms(),-1,flag,false);
            QCOMPARE(writers.size(),1);
            QVERIFY(writers.first().isCutscene);
            QCOMPARE(writers.first().state,1);
            QCOMPARE(writers.first().location.editor,QString("scene"));

            const auto refs=EventFlagLinks::references(project.rom(),*project.sceneEvents(),*project.scenePrograms(),-1,flag);
            bool sawSceneRef=false,sawEventRef=false,sawBranchRef=false;
            for(const auto &r:refs) {
                if(r.isCutscene&&r.location.editor=="scene")sawSceneRef=true;
                if(!r.isCutscene&&r.location.editor=="story-event"&&r.row==6)sawEventRef=true;
                if(r.location.editor=="story-branch"&&r.location.id==5)sawBranchRef=true;
            }
            QVERIFY(sawSceneRef&&sawEventRef&&sawBranchRef);

            // 2. ChangeReport emits Story flags entries instead of Map location customFlags
            const auto report=project.changeReport();
            bool sawCustomFlagChange=false,sawFlagNoteChange=false,sawBogusMapNode=false;
            for(const auto &entry:report.entries) {
                if(entry.location.editor=="story-flag"&&entry.location.id==flag)sawCustomFlagChange=true;
                if(entry.location.editor=="story-flag"&&entry.location.id==42)sawFlagNoteChange=true;
                if(entry.subject.contains("customFlags")||entry.subject.contains("flagNotes"))sawBogusMapNode=true;
            }
            QVERIFY(sawCustomFlagChange&&sawFlagNoteChange&&!sawBogusMapNode);

            // 3. SquadState (0x71 0x68) bytecode & EventFlow readback
            const auto row6Bytes=project.sceneEvents()->program(6);
            QVERIFY(row6Bytes.contains(QByteArray::fromHex("7168")));
            const auto flow6=EventFlow::read(project.rom(),*project.sceneEvents(),*project.scenePrograms(),6);
            bool sawSquadFlow=false;
            for(const auto &ev:flow6)
                if(ev.authoredId=="yumil-refusal-rule")
                    sawSquadFlow=true;
            QVERIFY(sawSquadFlow);

            // 4. Cutscene-aware deletion guard & custom content deletion once unreferenced
            auto guarded=*project.sceneEvents();
            guarded.setTrees(6,{},scenes);
            guarded.setWorldRules(5,{});
            QVERIFY_THROWS_EXCEPTION(Error,guarded.removeFlag(flag,&scenes));
            scenes.restore(s22);
            QVERIFY_THROWS_EXCEPTION(Error,guarded.removeFlag(flag,&scenes));
            scenes.restore(s23);
            project.setScenePrograms(scenes.json());
            project.setSceneEvents(guarded.json());
            project.deleteCustomContent("storyFlags",flag);
            QVERIFY(!project.sceneEvents()->hasCustomFlags());
        }catch(const std::exception &error){QFAIL(error.what());}
    }
};
QTEST_GUILESS_MAIN(EventFlagLinksTests)
#include "event_flag_links_tests.moc"
