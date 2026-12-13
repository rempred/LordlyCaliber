#include "engine/retail_event_gate.h"
#include "engine/effect_machine.h"
#include "engine/event_script.h"
#include "engine/scene_events.h"
#include "engine/event_flag_links.h"
#include "rebuild/retail_event_gate_runtime.h"
#include <QDir>
#include <QFile>
#include <QJsonDocument>
#include <QTemporaryDir>
#include <QtTest>
using namespace lordly;
class RetailEventGateTests final : public QObject {
    Q_OBJECT
  private slots:
    void keepBranchAndInsertCondition() {
        const auto path=qEnvironmentVariable("LORDLY_TEST_ROM");if(path.isEmpty())QSKIP("Private ROM required");
        try {
            const auto rom=Rom::open(path);const auto original=SceneEvents::retailRow(rom,10);
            constexpr int pc=0x7e;
            QVERIFY(RetailEventGate::supports(original,10,pc));
            for(auto name:{QString("yes"),QString("no")}) {
                const auto built=RetailEventGate::compile(original,original,10,{{QString::number(pc),QJsonObject{{"mode","keep"},{"outcome",name}}}});
                QCOMPARE(built.size(),original.size());
                QCOMPARE(built.left(pc),original.left(pc));QCOMPARE(built.mid(pc+2),original.mid(pc+2));
                QCOMPARE(u8(built,pc),name=="yes"?1:0);
                QCOMPARE(u8(built,pc+1),name=="yes"?u8(original,pc+1):0);
            }
            const QJsonObject condition{{"type","flag"},{"flag",34},{"value",1}};
            const QJsonObject gate{{"mode","if"},{"condition",condition},{"yes","original"},{"no","no"}};
            const auto built=RetailEventGate::compile(original,original,10,{{QString::number(pc),gate}});
            QCOMPARE(u8(built,pc),8);QVERIFY(built.size()>original.size());
            QCOMPARE(built.mid(2,pc-2),original.mid(2,pc-2));
            QCOMPARE(built.mid(pc+2,original.size()-pc-2),original.mid(pc+2));
            const int table=u16(built,0);QCOMPARE(built.mid(table-1028,4),QByteArray("LCJG"));
            QCOMPARE(RetailEventGate::originalComparison(built,pc),original.size());
            for(const auto &handler:EventScript::decode(built,10))
                for(const auto &step:handler.steps)QVERIFY(step.offset<table-1028);
            QCOMPARE(u8(built,table-1024+u8(built,pc+1)*4+2),1);
            QVERIFY_EXCEPTION_THROWN(RetailEventGate::compile(original,original,10,{{"127",gate}}),Error);
            auto bad=gate;bad["condition"]=QJsonObject{{"type","not-a-condition"}};
            QVERIFY_EXCEPTION_THROWN(RetailEventGate::compile(original,original,10,{{QString::number(pc),bad}}),Error);
        }catch(const std::exception &e){QFAIL(e.what());}
    }
    void namedConditionReferences() {
        const auto path=qEnvironmentVariable("LORDLY_TEST_ROM");if(path.isEmpty())QSKIP("Private ROM required");
        try {
            auto project=Project::fromRom(Rom::open(path));project.loadSceneEvents();
            auto events=*project.sceneEvents();const int flag=events.createFlag("New gate condition");
            const QJsonObject condition{{"type","flag"},{"flag",flag},{"value",1}};
            const QJsonObject gate{{"mode","if"},{"condition",condition},{"yes","original"},{"no","no"}};
            events.setRetailGate(10,0x7e,gate,*project.scenePrograms());
            const auto refs=EventFlagLinks::references(project.rom(),events,*project.scenePrograms(),10,flag);
            QCOMPARE(refs.size(),1);QVERIFY(refs.first().read);QCOMPARE(refs.first().offset,0x7e);
            QVERIFY_EXCEPTION_THROWN(events.removeFlag(flag),Error);
            events.setRetailGate(10,0x7e,{},*project.scenePrograms());
            QVERIFY(EventFlagLinks::references(project.rom(),events,*project.scenePrograms(),10,flag).isEmpty());
            events.removeFlag(flag);
        }catch(const std::exception &e){QFAIL(e.what());}
    }
    void exportedInstructionFixture() {
        const auto path=qEnvironmentVariable("LORDLY_TEST_ROM"),tools=qEnvironmentVariable("LORDLY_N64_TOOLCHAIN");
        if(path.isEmpty()||tools.isEmpty())QSKIP("Private ROM and N64 compiler required");
        try {
            const auto rom=Rom::open(path);const auto original=SceneEvents::retailRow(rom,10);
            constexpr int pc=0x7e;
            const QJsonObject condition{{"type","flag"},{"flag",34},{"value",1}};
            const QJsonObject gate{{"mode","if"},{"condition",condition},{"yes","original"},{"no","no"}};
            const auto program=RetailEventGate::compile(original,original,10,{{QString::number(pc),gate}});
            QTemporaryDir work;Compiler compiler(tools);
            const auto runtime=buildRetailEventGateRuntime(compiler,work.path(),0x80188000);
            QVERIFY(runtime.entries.value("lc_event_gate_lookup")>=runtime.address);
            auto image=rom.bytes();image.replace(runtime.address-ClassPlacement::residentDelta,runtime.bytes.size(),runtime.bytes);
            linkEventVm(image,rom,compiler,work.path(),runtime.entries.value("lc_event_gate_lookup"),0);
            QCOMPARE(eventVmFeatures(image),1U);
            QVERIFY(u32(image,0x66654)!=u32(image,0x66650));
            auto unsupported=rom.bytes();put32(unsupported,0x66654,0x80001234);
            QVERIFY_EXCEPTION_THROWN(linkEventVm(unsupported,Rom::fromBytes(unsupported),compiler,work.path(),0,0),Error);
            const auto output=qEnvironmentVariable("LORDLY_GATE_FIXTURE");
            if(!output.isEmpty()) {
                QDir().mkpath(output);
                auto write=[&](const QString &name,const QByteArray &bytes){QFile file(QDir(output).filePath(name));if(!file.open(QIODevice::WriteOnly)||file.write(bytes)!=bytes.size())throw Error("Could not write the gate instruction fixture");};
                write("program.bin",program);write("resident.bin",image.mid(0x39810,0x66e10-0x39810));
                int handler=-1;
                for (const auto &h : EventScript::decode(original,10))
                    for (const auto &step : h.steps)
                        if (pc>=step.offset && pc<step.offset+step.length) handler=h.entry;
                QVERIFY(handler>=12 && handler<=pc);
                write("gate.json",QJsonDocument(QJsonObject{{"row",10},{"handler",handler},{"pc",pc},{"yes",pc+2+qint8(u8(original,pc+1))*2},{"no",pc+2},{"flag",34},{"lookup",double(runtime.entries.value("lc_event_gate_lookup"))}}).toJson());
            }
        }catch(const std::exception &e){QFAIL(e.what());}
    }
    void phaseZeroRow65RuntimeExecution() {
        const auto path=qEnvironmentVariable("LORDLY_TEST_ROM"),tools=qEnvironmentVariable("LORDLY_N64_TOOLCHAIN");
        if(path.isEmpty()||tools.isEmpty())QSKIP("Private ROM and N64 compiler required");
        try {
            const auto rom=Rom::open(path);
            const auto original=SceneEvents::retailRow(rom,65);
            int pc=-1;
            for(int at=18;at+2<=original.size();at+=2)
                if(RetailEventGate::supports(original,65,at)){pc=at;break;}
            QVERIFY(pc>=18);
            const QJsonObject condition{{"type","flag"},{"flag",200},{"value",1}};
            const QJsonObject gate{{"mode","if"},{"condition",condition},{"yes","yes"},{"no","no"}};
            const auto program=RetailEventGate::compile(original,original,65,{{QString::number(pc),gate}});
            QCOMPARE(u8(program,pc),8);
            QTemporaryDir work;Compiler compiler(tools);
            const auto runtime=buildRetailEventGateRuntime(compiler,work.path(),0x80188000);
            const quint32 lookup=runtime.entries.value("lc_event_gate_lookup");
            QVERIFY(lookup>=runtime.address);

            EffectMachine m;
            constexpr quint32 secondaryAddr=0x80600000, missionAddr=0x80650000, regsAddr=0x807fe000;
            m.mount(runtime.address,runtime.bytes,true);
            m.mount(secondaryAddr,program);
            m.mount(missionAddr,SceneEvents::retailRow(rom,10));
            m.registers[29]=0x807ff000;
            for(int r=0;r<8;++r)m.half(regsAddr+r*2,quint16(0x1100+r));

            // Phase 0 (D_80197B03 == 0) executes shared row 65 from 0x80197b1c while 0x80197b18 holds the mission row.
            m.byte(0x80197b03,0);
            m.word(0x80197b18,missionAddr);
            m.word(0x80197b1c,secondaryAddr);
            m.registers[4]=secondaryAddr+18; // handler entry in row 65
            m.registers[5]=regsAddr;
            m.registers[6]=u8(program,pc+1);
            m.call(lookup,4096);
            const auto expectedEntry=RetailEventGate::destination(program,pc);
            QVERIFY(expectedEntry.has_value());
            QCOMPARE(quint16(m.registers[2]),quint16((*expectedEntry-18)/2-1));
            // Mode 1 saved the caller's registers into lc_event_gate_frame.
            for(int r=0;r<8;++r)QCOMPARE(m.half(runtime.address+r*2),quint16(0x1100+r));

            // Corrupt caller registers as condition evaluation would, then run mode 2 exit selector (index 2 = trueJump).
            for(int r=0;r<8;++r)m.half(regsAddr+r*2,0);
            m.registers[4]=secondaryAddr+18;
            m.registers[5]=regsAddr;
            m.registers[6]=2;
            m.call(lookup,4096);
            const int yesTarget=pc+2+qint8(u8(original,pc+1))*2;
            QCOMPARE(quint16(m.registers[2]),quint16((yesTarget-18)/2-1));
            for(int r=0;r<8;++r)QCOMPARE(m.half(regsAddr+r*2),quint16(0x1100+r));

            // Phase 2 must still return -1.
            m.byte(0x80197b03,2);
            m.registers[4]=secondaryAddr+18;
            m.registers[5]=regsAddr;
            m.registers[6]=u8(program,pc+1);
            m.call(lookup,4096);
            QCOMPARE(qint32(m.registers[2]),-1);
        }catch(const std::exception &e){QFAIL(e.what());}
    }
};
QTEST_APPLESS_MAIN(RetailEventGateTests)
#include "retail_event_gate_tests.moc"
