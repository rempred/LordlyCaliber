#include "engine/archive.h"
#include "engine/project.h"
#include "engine/goth_runtime.h"
#include "engine/squad_members.h"
#include <QJsonArray>
#include "engine/resource.h"
#include "engine/shiftable_manifest.h"
#include "engine/sound_preview.h"
#include "engine/tool_artwork.h"
#include "rebuild/compiler.h"
#include "rebuild/weapon_status.h"
#include <QFile>
#include <QDir>
#include <QJsonDocument>
#include <QProcess>
#include <QTemporaryDir>
#include <QtTest>
using namespace lordly;
static void restoreRuleTables(QByteArray &image, const Rom &original, const GameRules &rules) {
    for (const auto &owner : rules.builds())
        if (owner.name == "goth")
            for (const auto &v : GothRuntime::definition()["retail"].toObject()["tables"].toArray()) {
                const auto table = v.toObject();
                image.replace(table["start"].toInt(), table["size"].toInt(),
                    original.bytes().mid(table["start"].toInt(), table["size"].toInt()));
            }
}
class ToolSettingsTests : public QObject {
    Q_OBJECT
  private slots:
    void statusRecoveryCompatibility() {
        const auto path=qEnvironmentVariable("LORDLY_TEST_ROM"), tools=qEnvironmentVariable("LORDLY_N64_TOOLCHAIN");
        if(path.isEmpty() || tools.isEmpty()) QSKIP("Private ROM and compiler required");
        try {
            const auto rom=Rom::open(path); Compiler compiler(tools); compiler.authenticate(); QTemporaryDir work;
            QTemporaryDir output(QFileInfo(path).absolutePath()+"/Test ROMs/lordly-recovery-compat-XXXXXX");
            QVERIFY(output.isValid());
            const auto code = compileWeaponHit(compiler, work.path());
            auto original=rom.bytes();original.replace(0x22a964,1176,code);Rom::updateChecksum(original);
            auto project=Project::fromRom(Rom::fromBytes(original));project.loadTools();const auto defaults=project.tools()->json();
            auto settings=defaults,rules=settings["gameRules"].toObject();rules["sleepRecoveryChance"]=25;
            settings["gameRules"]=rules;project.setTools(settings);
            const auto built=rebuild(project,tools,work.path());
            const auto candidate=output.filePath(QFileInfo(path).fileName());exportRom(project,built,candidate);
            auto reopened=Project::fromRom(Rom::open(candidate));reopened.loadTools();
            QCOMPARE(reopened.tools()->json(),settings);QCOMPARE(rebuild(reopened,tools,work.path()).image,built.image);
            reopened.setTools(defaults);QCOMPARE(rebuild(reopened,tools,work.path()).image,original);
        } catch(const std::exception &e) { QFAIL(e.what()); }
    }
    void statusEffects() {
        try {
            const auto path=qEnvironmentVariable("LORDLY_TEST_ROM"), tools=qEnvironmentVariable("LORDLY_N64_TOOLCHAIN");
            if(path.isEmpty() || tools.isEmpty()) QSKIP("Private ROM and compiler required");
            const auto rom=Rom::open(path);
            QTemporaryDir work, output(QFileInfo(path).absolutePath()+"/Test ROMs/native-status-XXXXXX");
            QVERIFY(output.isValid());output.setAutoRemove(false);
            for(int amount:{0,1,10,25,50,99,100}) {
                auto project=Project::fromRom(rom);project.loadTools();const auto defaults=project.tools()->json();
                auto settings=defaults, rules=settings["gameRules"].toObject();
                for(const auto key:{"poisonStrength","powerUpStrength","powerDownStrength"}) rules[key]=amount;
                for(const auto key:{"sleepRecoveryChance","paralysisRecoveryChance"}) rules[key]=amount==10?-1:amount;
                settings["gameRules"]=rules;project.setTools(settings);
                project.saveFolder(work.filePath("project"));auto restored=Project::fromRom(rom);
                restored.applyManifest(Project::readProject(work.filePath("project")));restored.loadTools();
                QCOMPARE(restored.tools()->json(),settings);
                const auto built=rebuild(project,tools,work.path());
                const auto folder=output.filePath(QString::number(amount));QVERIFY(QDir().mkpath(folder));
                const auto candidate=folder+"/"+QFileInfo(path).fileName();exportRom(project,built,candidate);
                auto reopened=Project::fromRom(Rom::open(candidate));reopened.loadTools();
                QCOMPARE(reopened.tools()->json(),settings);QCOMPARE(rebuild(reopened,tools,work.path()).image,built.image);
                auto unchanged=built.image;
                for(const auto &owner:project.tools()->gameRules().builds()) unchanged.replace(owner.offset,owner.size,rom.bytes().mid(owner.offset,owner.size));
                Rom::updateChecksum(unchanged);QCOMPARE(unchanged,rom.bytes());
                QProcess execution;execution.start("node",{QFINDTESTDATA("status-rules-mips.cjs"),candidate,QString::number(amount),QString::number(amount==10?-1:amount)});
                QVERIFY(execution.waitForFinished(60000));QVERIFY2(execution.exitCode()==0,execution.readAllStandardError().constData());
                qInfo().noquote()<<execution.readAllStandardOutput();
                reopened.setTools(defaults);QCOMPARE(rebuild(reopened,tools,work.path()).image,rom.bytes());
                if(amount==25) {
                    // Recompiling weapon-on-hit code must preserve the selected waking chance.
                    auto weapon=project.record(Table::Items,1).bytes;weapon[27]=char(u8(weapon,27)|0x20);
                    project.replaceBytes(Table::Items,1,weapon);
                    const auto combined=rebuild(project,tools,work.path());exportRom(project,combined,candidate);
                    auto combinedProject=Project::fromRom(Rom::open(candidate));combinedProject.loadTools();
                    QCOMPARE(combinedProject.tools()->json(),settings);
                    QCOMPARE(rebuild(combinedProject,tools,work.path()).image,combined.image);
                    execution.start("node",{QFINDTESTDATA("status-rules-mips.cjs"),candidate,"25","25"});
                    QVERIFY(execution.waitForFinished(60000));QVERIFY2(execution.exitCode()==0,execution.readAllStandardError().constData());
                }
            }
            auto project=Project::fromRom(rom);project.loadTools();const auto settings=project.tools()->json();
            for(const auto key:{"poisonStrength","powerUpStrength","powerDownStrength","sleepRecoveryChance","paralysisRecoveryChance"}) {
                for(int bad:{-2,101}) {auto invalid=settings,rules=settings["gameRules"].toObject();rules[key]=bad;invalid["gameRules"]=rules;
                    QVERIFY_THROWS_EXCEPTION(Error,project.setTools(invalid));QCOMPARE(project.tools()->json(),settings);}
            }
            for(const auto part:{qMakePair(QString("statusPowerUp"),0x21d790),qMakePair(QString("statusSleep"),0x22a968),qMakePair(QString("statusParalysis"),0x22ec10)}) {
                auto foreign=rom.bytes();foreign[part.second]^=1;auto unknown=Project::fromRom(Rom::fromBytes(foreign));unknown.loadTools();
                QVERIFY(!unknown.tools()->gameRules().unavailable(part.first).isEmpty());
                QCOMPARE(rebuild(unknown,tools,work.path()).image,foreign);
            }
            qInfo().noquote()<<"Status candidates:"<<output.path();
        } catch(const std::exception &e) {QFAIL(e.what());}
    }
    void alignmentCapAndRestHealing() {
        try {
            const auto path=qEnvironmentVariable("LORDLY_TEST_ROM"), tools=qEnvironmentVariable("LORDLY_N64_TOOLCHAIN");
            if(path.isEmpty() || tools.isEmpty()) QSKIP("Private ROM and compiler required");
            const auto rom=Rom::open(path);
            QTemporaryDir work, output(QFileInfo(path).absolutePath()+"/Test ROMs/native-alignment-rest-XXXXXX");
            QVERIFY(output.isValid());output.setAutoRemove(false);
            for(const auto values:{qMakePair(0,0),qMakePair(2,5),qMakePair(5,1),qMakePair(10,999),qMakePair(100,5)}) {
                auto project=Project::fromRom(rom);project.loadTools();const auto defaults=project.tools()->json();
                auto settings=defaults, rules=settings["gameRules"].toObject();
                rules["alignmentCap"]=values.first;rules["restHealing"]=values.second;
                settings["gameRules"]=rules;project.setTools(settings);
                project.saveFolder(work.filePath("project"));auto restored=Project::fromRom(rom);
                restored.applyManifest(Project::readProject(work.filePath("project")));
                restored.loadTools();
                QCOMPARE(restored.tools()->json(),settings);
                for(const auto key:{"alignmentCap","restHealing"}) {
                    auto invalid=settings, bad=rules;bad[key]=QString(key)=="alignmentCap"?101:1000;invalid["gameRules"]=bad;
                    QVERIFY_THROWS_EXCEPTION(Error,project.setTools(invalid));QCOMPARE(project.tools()->json(),settings);
                }
                const auto built=rebuild(project,tools,work.path());
                const auto folder=output.filePath(QString::number(values.first));QVERIFY(QDir().mkpath(folder));
                const auto candidate=folder+"/"+QFileInfo(path).fileName();exportRom(project,built,candidate);
                auto reopened=Project::fromRom(Rom::open(candidate));reopened.loadTools();QCOMPARE(reopened.tools()->json(),settings);
                QCOMPARE(rebuild(reopened,tools,work.path()).image,built.image);
                auto unchanged=built.image;
                for(const auto &owner:project.tools()->gameRules().builds()) unchanged.replace(owner.offset,owner.size,rom.bytes().mid(owner.offset,owner.size));
                Rom::updateChecksum(unchanged);QCOMPARE(unchanged,rom.bytes());
                QProcess execution;execution.start("node",{QFINDTESTDATA("alignment-rest-mips.cjs"),candidate,path,QString::number(values.first),QString::number(values.second)});
                QVERIFY(execution.waitForFinished(60000));QVERIFY2(execution.exitCode()==0,execution.readAllStandardError().constData());
                qInfo().noquote()<<execution.readAllStandardOutput();
                // Old project files preserve new settings already loaded from an edited ROM.
                auto legacy=settings, oldRules=rules;oldRules.remove("alignmentCap");oldRules.remove("restHealing");legacy["gameRules"]=oldRules;
                reopened.setTools(legacy);QCOMPARE(reopened.tools()->json(),settings);
                reopened.setTools(defaults);QCOMPARE(rebuild(reopened,tools,work.path()).image,rom.bytes());
            }
            for(const auto part:{qMakePair(QString("alignmentCap"),0x23336e),qMakePair(QString("restHealing"),0x133bee)}) {
                auto foreign=rom.bytes();foreign[part.second]^=1;
                auto unknown=Project::fromRom(Rom::fromBytes(foreign));unknown.loadTools();
                QVERIFY(!unknown.tools()->gameRules().unavailable(part.first).isEmpty());
                QCOMPARE(rebuild(unknown,tools,work.path()).image,foreign);
                auto settings=unknown.tools()->json(), rules=settings["gameRules"].toObject();rules[part.first]=2;settings["gameRules"]=rules;
                QVERIFY_THROWS_EXCEPTION(Error,unknown.setTools(settings));
            }
            qInfo().noquote()<<"Alignment/rest candidates:"<<output.path();
        } catch(const std::exception &e) {QFAIL(e.what());}
    }
    void deploymentLimitsExportAndExecution() {
        try {
            const auto path=qEnvironmentVariable("LORDLY_TEST_ROM"),tools=qEnvironmentVariable("LORDLY_N64_TOOLCHAIN");
            if(path.isEmpty()||tools.isEmpty())QSKIP("Private ROM and compiler required");
            const auto rom=Rom::open(path);auto project=Project::fromRom(rom);project.loadTools();const auto baseline=project.tools()->json();
            QTemporaryDir work,output(QFileInfo(path).absolutePath()+"/Test ROMs/native-deployment-XXXXXX");QVERIFY(output.isValid());output.setAutoRemove(false);
            for(int limit:{1,10,20}) {
                auto settings=baseline;auto values=settings["gameRules"].toObject();values["deploymentLimit"]=limit;settings["gameRules"]=values;project.setTools(settings);
                const auto built=rebuild(project,tools,work.path());const auto folder=output.filePath(QString::number(limit));QDir().mkpath(folder);
                const auto candidate=QDir(folder).filePath(QFileInfo(path).fileName());exportRom(project,built,candidate);
                auto reopened=Project::fromRom(Rom::open(candidate));reopened.loadTools();QCOMPARE(reopened.tools()->json(),settings);
                auto preserved=built.image;for(const auto &owner:project.tools()->gameRules().builds())preserved.replace(owner.offset,owner.size,rom.bytes().mid(owner.offset,owner.size));
                restoreRuleTables(preserved,rom,project.tools()->gameRules());Rom::updateChecksum(preserved);QCOMPARE(preserved,rom.bytes());
                QProcess execution;execution.start("node",{QFINDTESTDATA("deployment-mips.cjs"),candidate,QString::number(limit)});
                QVERIFY(execution.waitForFinished(60000));QVERIFY2(execution.exitCode()==0,execution.readAllStandardError().constData());qInfo().noquote()<<execution.readAllStandardOutput();
                reopened.setTools(baseline);QCOMPARE(rebuild(reopened,tools,work.path()).image,rom.bytes());
            }
            for(int limit:{21,23,30}) {
                auto settings=baseline;auto values=settings["gameRules"].toObject();
                values["deploymentLimit"]=limit;settings["gameRules"]=values;project.setTools(settings);
                QVERIFY(!project.expandedArmies());
                const auto manifest=project.manifest();auto restored=Project::fromRom(rom);
                restored.applyManifest(manifest);restored.loadTools();
                QCOMPARE(restored.tools()->gameRules().value("deploymentLimit"),limit);
                QVERIFY_THROWS_EXCEPTION(Error,rebuild(restored,tools,work.path()));
                // An already exported older ROM must also be caught when the
                // user has never opened Tools in this session.
                auto older=rom.bytes();for(int at:{0x10d282,0x10d35a,0x1201aa})put16(older,at,quint16(limit));
                Rom::updateChecksum(older);auto imported=Project::fromRom(Rom::fromBytes(older));
                QVERIFY(!imported.tools());QVERIFY_THROWS_EXCEPTION(Error,rebuild(imported,tools,work.path()));
                imported.loadTools();QCOMPARE(imported.tools()->gameRules().value("deploymentLimit"),limit);
                imported.setTools(baseline);QCOMPARE(rebuild(imported,tools,work.path()).image,rom.bytes());
            }
            qInfo().noquote()<<"Deployment candidates:"<<output.path();
        } catch(const Error &e){QFAIL(e.what());}
    }
    void reserveExperienceExportAndExecution() {
        try {
            const auto path=qEnvironmentVariable("LORDLY_TEST_ROM"),tools=qEnvironmentVariable("LORDLY_N64_TOOLCHAIN");
            if(path.isEmpty()||tools.isEmpty())QSKIP("Private ROM and compiler required");
            const auto rom=Rom::open(path);auto project=Project::fromRom(rom);project.loadTools();const auto baseline=project.tools()->json();
            QTemporaryDir work,output(QFileInfo(path).absolutePath()+"/Test ROMs/native-reserve-xp-XXXXXX");QVERIFY(output.isValid());output.setAutoRemove(false);
            for(int amount:{25,100}) {
                auto settings=baseline;auto rules=settings["gameRules"].toObject();rules["reserveXp"]=amount;settings["gameRules"]=rules;project.setTools(settings);
                const auto built=rebuild(project,tools,work.path());const auto folder=output.filePath(QString::number(amount));QDir().mkpath(folder);
                const auto candidate=QDir(folder).filePath(QFileInfo(path).fileName());exportRom(project,built,candidate);
                QVERIFY(built.linkedLayout.has_value());
                QCOMPARE(built.image.mid(0x27c6000,4096),QByteArray(4096,char(-1)));
                auto reopened=Project::fromRom(Rom::open(candidate));reopened.loadTools();QCOMPARE(reopened.tools()->json(),settings);
                const QString layoutPath=candidate+".layout.json";
                { QFile lf(layoutPath); QVERIFY(lf.open(QIODevice::WriteOnly));
                  lf.write(QJsonDocument(built.linkedLayout->toJson()).toJson(QJsonDocument::Compact)); }
                QProcess execution;execution.start("node",{QFINDTESTDATA("four-mib-tools-mips.cjs"),candidate,layoutPath,"reserve",QString::number(amount)});
                QVERIFY(execution.waitForFinished(60000));QVERIFY2(execution.exitCode()==0,execution.readAllStandardError().constData());qInfo().noquote()<<execution.readAllStandardOutput();
                // Reserve on/off composes with independent Goth formula edits.
                auto other=settings;auto changed=other["gameRules"].toObject();changed["gothLowDivisor"]=10;other["gameRules"]=changed;reopened.setTools(other);
                const auto combined=rebuild(reopened,tools,work.path());auto next=Project::fromRom(Rom::fromBytes(combined.image));next.loadTools();QCOMPARE(next.tools()->json(),other);
                next.setTools(baseline);QCOMPARE(rebuild(next,tools,work.path()).image,rom.bytes());
            }
            // Foreign cartridge data in the module allocation must never be overwritten.
            auto foreign=rom.bytes();foreign[0x27c6000]=0;auto protectedProject=Project::fromRom(Rom::fromBytes(foreign));protectedProject.loadTools();
            auto setting=protectedProject.tools()->json();auto values=setting["gameRules"].toObject();values["reserveXp"]=25;setting["gameRules"]=values;
            QVERIFY_THROWS_EXCEPTION(Error,protectedProject.setTools(setting));
            qInfo().noquote()<<"Reserve XP candidates:"<<output.path();
        } catch(const Error &e){QFAIL(e.what());}
    }
    void trainingExportAndExecution() {
        try {
            const auto path=qEnvironmentVariable("LORDLY_TEST_ROM"),tools=qEnvironmentVariable("LORDLY_N64_TOOLCHAIN");
            if(path.isEmpty()||tools.isEmpty())QSKIP("Private ROM and compiler required");
            const auto rom=Rom::open(path);auto project=Project::fromRom(rom);project.loadTraining();project.loadScenarios();
            const auto original=project.training()->json();auto value=original;auto rows=value["opponents"].toArray();
            int selected=-1;for(int i=0;i<rows.size();++i)if(rows[i].toObject()["node"]==7&&rows[i].toObject()["slot"]==0)selected=i;
            QVERIFY(selected>=0);auto row=rows[selected].toObject();row["price"]=0;
            QVector<CustomMember> members{{2,-2,8,{20,30}},{3,-1,0,{21,31}},{5,0,2,{22,32}},{6,1,4,{23,33}},{7,2,6,{24,34}}};
            const auto squad=editSquadMembers(project.training()->entries()[selected].squad,members);QVERIFY(independentSquad(squad));
            row["squad"]=QString::fromLatin1(squad.toHex());rows[selected]=row;value["opponents"]=rows;project.setTraining(value);
            QCOMPARE(Training::fee(20,15),600);QCOMPARE(Training::fee(21,15),615);QCOMPARE(Training::fee(40,15),900);
            QCOMPARE(Training::fee(41,15),945);QCOMPARE(Training::fee(99,255),60435);QCOMPARE(Training::fee(99,0),0);
            QTemporaryDir work;project.saveFolder(work.filePath("project"));auto saved=Project::fromRom(rom);
            saved.applyManifest(Project::readProject(work.filePath("project")));QCOMPARE(saved.training()->json(),value);
            // Simultaneous scenario edit must survive appending private training squads.
            auto scenario=project.scenarios()->scenario(1);project.loadScenarios();auto scenarios=*project.scenarios();
            scenarios.setStartTime(1,22,30,project.classData());project.setScenarios(scenarios.json());
            project.loadTools();auto settings=project.tools()->json();auto rules=settings["gameRules"].toObject();rules["trainingBonus"]=20;settings["gameRules"]=rules;project.setTools(settings);
            const auto built=rebuild(project,tools,work.path());
            QTemporaryDir output(QFileInfo(path).absolutePath()+"/Test ROMs/native-training-XXXXXX");QVERIFY(output.isValid());output.setAutoRemove(false);
            const auto candidate=output.filePath(QFileInfo(path).fileName());exportRom(project,built,candidate);
            auto reopened=Project::fromRom(Rom::open(candidate));reopened.loadTraining();reopened.loadScenarios();QCOMPARE(reopened.training()->json(),value);
            reopened.loadTools();QCOMPARE(reopened.tools()->gameRules().value("trainingBonus"),20);
            QCOMPARE(reopened.scenarios()->scenario(1).layout.startHour(),22);QCOMPARE(rebuild(reopened,tools,work.path()).image,built.image);
            const auto oldEnemies=ScenarioResources::load(rom).enemyData(),newEnemies=ScenarioResources::load(reopened.rom()).enemyData();
            QCOMPARE(newEnemies.first(oldEnemies.size()),oldEnemies);
            for(int node=0;node<48;++node){const int at=Training::tableOffset+node*24;QCOMPARE(built.image.mid(at+20,4),rom.bytes().mid(at+20,4));
                for(int slot=0;slot<5;++slot)QCOMPARE(u8(built.image,at+slot*4+3),u8(rom.bytes(),at+slot*4+3));}
            QProcess execution;execution.start("node",{QFINDTESTDATA("training-mips.cjs"),candidate,path});
            QVERIFY(execution.waitForFinished(60000));QVERIFY2(execution.exitCode()==0,execution.readAllStandardError().constData());qInfo().noquote()<<execution.readAllStandardOutput();
            qInfo().noquote()<<"Training candidate:"<<candidate;
        } catch(const Error &e){QFAIL(e.what());}
    }
    void completionRulesExportAndExecution() {
        try {
            const auto path=qEnvironmentVariable("LORDLY_TEST_ROM"),tools=qEnvironmentVariable("LORDLY_N64_TOOLCHAIN");
            if(path.isEmpty()||tools.isEmpty())QSKIP("Private ROM and compiler required");
            const auto rom=Rom::open(path);auto project=Project::fromRom(rom);project.loadTools();
            const auto baseline=project.tools()->json();QTemporaryDir work;
            QTemporaryDir output(QFileInfo(path).absolutePath()+"/Test ROMs/native-completion-rules-XXXXXX");
            QVERIFY(output.isValid());output.setAutoRemove(false);
            for(int populationScale:{200,0}) {
                auto settings=baseline;auto rules=settings["gameRules"].toObject();
                rules["gothLowDivisor"]=10;rules["gothHighDivisor"]=100;
                rules["soldierPopulationScale"]=populationScale;rules["soldierMinimum"]=populationScale?3:0;
                settings["gameRules"]=rules;project.setTools(settings);
                const auto built=rebuild(project,tools,work.path());
                const auto folder=output.filePath(QString::number(populationScale));QDir().mkpath(folder);
                const auto candidate=QDir(folder).filePath(QFileInfo(path).fileName());exportRom(project,built,candidate);
                auto reopened=Project::fromRom(Rom::open(candidate));reopened.loadTools();QCOMPARE(reopened.tools()->json(),settings);
                auto untouched=built.image;
                for(const auto &owner:project.tools()->gameRules().builds())
                    untouched.replace(owner.offset,owner.size,rom.bytes().mid(owner.offset,owner.size));
                restoreRuleTables(untouched,rom,project.tools()->gameRules());Rom::updateChecksum(untouched);QCOMPARE(untouched,rom.bytes());
                QProcess execution;execution.start("node",{QFINDTESTDATA("completion-rules-mips.cjs"),candidate,path,QString::number(populationScale)});
                QVERIFY(execution.waitForFinished(60000));QVERIFY2(execution.exitCode()==0,execution.readAllStandardError().constData());
                qInfo().noquote()<<execution.readAllStandardOutput();
                reopened.setTools(baseline);QCOMPARE(rebuild(reopened,tools,work.path()).image,rom.bytes());
            }
            qInfo().noquote()<<"Completion candidates:"<<output.path();
        }catch(const Error &e){QFAIL(e.what());}
    }
    void elementRulesExportAndExecution() {
        try {
            const auto path=qEnvironmentVariable("LORDLY_TEST_ROM"),tools=qEnvironmentVariable("LORDLY_N64_TOOLCHAIN");
            if(path.isEmpty()||tools.isEmpty())QSKIP("Private ROM and compiler required");
            const auto rom=Rom::open(path);auto project=Project::fromRom(rom);project.loadTools();
            const auto baseline=project.tools()->json();QTemporaryDir work;
            QTemporaryDir output(QFileInfo(path).absolutePath()+"/Test ROMs/native-element-rules-XXXXXX");
            QVERIFY(output.isValid());output.setAutoRemove(false);
            for(int strength:{0,175,400}) {
                auto settings=project.tools()->json();auto rules=settings["gameRules"].toObject();
                rules["elementAffinity"]=9;rules["weaponAffinity"]=3;rules["resistanceStrength"]=strength;
                settings["gameRules"]=rules;project.setTools(settings);
                const auto built=rebuild(project,tools,work.path());
                const auto folder=output.filePath(QString::number(strength));QDir().mkpath(folder);
                const auto candidate=QDir(folder).filePath(QFileInfo(path).fileName());exportRom(project,built,candidate);
                auto reopened=Project::fromRom(Rom::open(candidate));reopened.loadTools();QCOMPARE(reopened.tools()->json(),settings);
                auto untouched=built.image;
                for(const auto &owner:project.tools()->gameRules().builds())
                    untouched.replace(owner.offset,owner.size,rom.bytes().mid(owner.offset,owner.size));
                restoreRuleTables(untouched,rom,project.tools()->gameRules());Rom::updateChecksum(untouched);QCOMPARE(untouched,rom.bytes());
                QProcess execution;execution.start("node",{QFINDTESTDATA("element-rules-mips.cjs"),candidate,QString::number(strength)});
                QVERIFY(execution.waitForFinished(60000));QVERIFY2(execution.exitCode()==0,execution.readAllStandardError().constData());
                qInfo().noquote()<<execution.readAllStandardOutput();
                reopened.setTools(baseline);QCOMPARE(rebuild(reopened,tools,work.path()).image,rom.bytes());
            }
            // Earlier gameRules objects need not contain later element settings.
            auto earlier=baseline;auto prior=baseline["gameRules"].toObject();
            prior.remove("elementAffinity");prior.remove("weaponAffinity");prior.remove("resistanceStrength");
            earlier["gameRules"]=prior;project.setTools(earlier);
            QCOMPARE(project.tools()->gameRules().value("resistanceStrength"),400);
            qInfo().noquote()<<"Element candidates:"<<output.path();
        }catch(const Error &e){QFAIL(e.what());}
    }
    void gameRulesExportAndExecution() {
        try {
            const auto path=qEnvironmentVariable("LORDLY_TEST_ROM"), tools=qEnvironmentVariable("LORDLY_N64_TOOLCHAIN");
            if(path.isEmpty() || tools.isEmpty()) QSKIP("Private ROM and compiler required");
            const auto rom=Rom::open(path); auto project=Project::fromRom(rom); project.loadTools();
            for(const auto &rule:GameRules::definitions()) {
                QVERIFY2(project.tools()->gameRules().unavailable(rule.group).isEmpty(),qPrintable(project.tools()->gameRules().unavailable(rule.group)));
                QCOMPARE(project.tools()->gameRules().value(rule.key),rule.retail);
            }
            const auto retail=project.tools()->json();
            auto settings=retail; auto rules=settings["gameRules"].toObject();
            rules["dayLength"]=150;rules["nightLength"]=50;rules["fatigueRate"]=200;rules["recoveryRate"]=50;
            rules["tacticAuto"]=-5;rules["tacticStrong"]=2;rules["tacticLeader"]=5;rules["tacticWeak"]=-2;
            settings["gameRules"]=rules;project.setTools(settings);
            auto invalid=settings;auto bad=rules;bad["dayLength"]=112;invalid["gameRules"]=bad;
            QVERIFY_THROWS_EXCEPTION(Error,project.setTools(invalid));QCOMPARE(project.tools()->json(),settings);
            QTemporaryDir work; project.saveFolder(work.filePath("project"));
            auto restored=Project::fromRom(rom);restored.applyManifest(Project::readProject(work.filePath("project")));
            QCOMPARE(restored.tools()->json(),settings);
            const auto built=rebuild(project,tools,work.path());
            QTemporaryDir output(QFileInfo(path).absolutePath()+"/Test ROMs/native-game-rules-XXXXXX");
            QVERIFY(output.isValid());output.setAutoRemove(false);
            const auto candidate=output.filePath(QFileInfo(path).fileName());exportRom(project,built,candidate);
            auto reopened=Project::fromRom(Rom::open(candidate));reopened.loadTools();
            QCOMPARE(reopened.tools()->json(),settings);QVERIFY(!reopened.tools()->modified());
            QCOMPARE(rebuild(reopened,tools,work.path()).image,built.image);
            auto untouched=built.image;
            for(const auto &owner:project.tools()->gameRules().builds())
                untouched.replace(owner.offset,owner.size,rom.bytes().mid(owner.offset,owner.size));
            restoreRuleTables(untouched,rom,project.tools()->gameRules());Rom::updateChecksum(untouched);QCOMPARE(untouched,rom.bytes());
            QProcess execute;
            execute.start("node",{QFINDTESTDATA("game-rules-mips.cjs"),candidate,path});
            QVERIFY(execute.waitForFinished(60000));
            QVERIFY2(execute.exitCode()==0,execute.readAllStandardError().constData());
            qInfo().noquote()<<execute.readAllStandardOutput();
            reopened.setTools(retail);
            QCOMPARE(rebuild(reopened,tools,work.path()).image,rom.bytes());
            auto foreign=rom.bytes();foreign[0x133944]^=1;
            auto unknown=Project::fromRom(Rom::fromBytes(foreign));unknown.loadTools();
            QVERIFY(!unknown.tools()->gameRules().unavailable("fatigue").isEmpty());
            QCOMPARE(rebuild(unknown,tools,work.path()).image,foreign);
            QVERIFY_THROWS_EXCEPTION(Error,unknown.setTools(settings));
            qInfo().noquote()<<"Game rules candidate:"<<candidate;
        } catch(const Error &e) {QFAIL(e.what());}
    }
    void highAttackProjectsAndExports() {
        try {
            const auto path = qEnvironmentVariable("LORDLY_TEST_ROM"),
                       tools = qEnvironmentVariable("LORDLY_N64_TOOLCHAIN");
            if (path.isEmpty() || tools.isEmpty())
                QSKIP("Private ROM and compiler required");
            const auto rom = Rom::open(path);
            QTemporaryDir work;
            QTemporaryDir output(QFileInfo(path).absolutePath() +
                                 "/Test ROMs/native-high-attack-XXXXXX");
            QVERIFY(output.isValid());
            auto save = [&](const Project &project, const BuildResult &build, const QString &name) {
                const auto folder = output.filePath(name);
                QDir().mkpath(folder);
                const auto candidate = QDir(folder).filePath(QFileInfo(path).fileName());
                exportRom(project, build, candidate);
                return Rom::open(candidate);
            };
            auto project = Project::fromRom(rom);
            project.loadTools();
            QVERIFY(project.tools()->highAttack().available());
            QVERIFY(!project.tools()->highAttack().enabled());
            QCOMPARE(rebuild(project, tools, work.path()).image, rom.bytes());
            auto settings = project.tools()->json();
            settings["highAttackStreamSplit"] = true;
            project.setTools(settings);
            project.saveFolder(work.filePath("project"));
            project.saveArchive(work.filePath("project.lcproject"));
            for (const auto &location :
                 {work.filePath("project"), work.filePath("project.lcproject")}) {
                auto restored = Project::fromRom(rom);
                restored.applyManifest(Project::readProject(location));
                QCOMPARE(restored.tools()->json(), settings);
            }
            // Old native schemas must not reset a newer feature.
            for (int version : {1, 2, 3}) {
                auto old = settings;
                old["version"] = version;
                old.remove("highAttackStreamSplit");
                if (version < 3) {
                    old.remove("characterCardLuck");
                    old.remove("squadMenuAlignment");
                }
                if (version < 2)
                    old.remove("chaosFrameCounter");
                project.setTools(old);
                QCOMPARE(project.tools()->json(), settings);
            }
            auto invalid = settings;
            invalid["highAttackStreamSplit"] = 1;
            invalid["experienceScalePercent"] = 75;
            QVERIFY_THROWS_EXCEPTION(Error, project.setTools(invalid));
            QCOMPARE(project.tools()->json(), settings);
            const QJsonObject patch{
                {"format", "ob64-patch"},
                {"version", 36},
                {"patches",
                 QJsonObject{{"tools", QJsonObject{{"high-attack-streamsplit", true}}}}}};
            auto imported = Project::fromRom(rom);
            imported.importLegacy(patch);
            QVERIFY(imported.tools()->highAttack().enabled());
            QVERIFY(imported.pendingLegacySections().isEmpty());
            auto off = settings;
            off["highAttackStreamSplit"] = false;
            imported.setTools(off);
            auto reset = Project::fromRom(rom);
            reset.applyManifest(imported.manifest());
            QVERIFY(!reset.tools()->highAttack().enabled());
            auto owner = patch;
            owner["patches"] = QJsonObject{};
            owner["rebuild_owners"] = QJsonObject{{"schema", 1}, {"high_attack_streamsplit", true}};
            imported.importLegacy(owner);
            QVERIFY(imported.tools()->highAttack().enabled());
            QVERIFY(imported.pendingLegacySections().isEmpty());
            auto conflict = patch;
            conflict["rebuild_owners"] = QJsonObject{{"high_attack_streamsplit", false}};
            const auto before = imported.manifest();
            QVERIFY_THROWS_EXCEPTION(Error, imported.importLegacy(conflict));
            QCOMPARE(imported.manifest(), before);
            const auto built = rebuild(project, tools, work.path());
            QVERIFY(built.linkedLayout.has_value());
            QVERIFY(built.image.mid(0x27a0000, 4) != "OBHS");
            QCOMPARE(built.image.mid(0x27a0000, 0x5000), rom.bytes().mid(0x27a0000, 0x5000));
            const auto enabledFolder = output.filePath("enabled");
            QDir().mkpath(enabledFolder);
            const auto enabledCandidate = QDir(enabledFolder).filePath(QFileInfo(path).fileName());
            exportRom(project, built, enabledCandidate);
            auto reopened = Project::fromRom(Rom::open(enabledCandidate));
            reopened.loadTools();
            QCOMPARE(reopened.tools()->json(), settings);
            QCOMPARE(reopened.tools()->highAttack().installation(),
                     HighAttack::Installation::Native);
            QVERIFY(!reopened.tools()->highAttack().isLegacyV23());
            const auto manifest = ShiftableManifest::read(reopened.rom());
            QVERIFY(manifest && manifest->highAttack == true);
            const auto rebuilt = rebuild(reopened, tools, work.path()).image;
            if (rebuilt != built.image) {
                qsizetype diffAt = 0;
                const qsizetype lim = std::min(rebuilt.size(), built.image.size());
                while (diffAt < lim && rebuilt[diffAt] == built.image[diffAt]) ++diffAt;
                QFAIL(qPrintable(QString("Idempotent rebuild differed: builtSize=%1 rebuiltSize=%2 firstDiff=0x%3 (built=0x%4 rebuilt=0x%5)")
                                     .arg(built.image.size()).arg(rebuilt.size())
                                     .arg(diffAt, 0, 16)
                                     .arg(diffAt < built.image.size() ? quint8(built.image[diffAt]) : 0, 2, 16, QChar('0'))
                                     .arg(diffAt < rebuilt.size() ? quint8(rebuilt[diffAt]) : 0, 2, 16, QChar('0'))));
            }
            QProcess runner;
            runner.start("node", {QFINDTESTDATA("high-attack-zero-smc-mips.cjs"),
                                  path, enabledCandidate, enabledCandidate + ".layout.json"});
            QVERIFY(runner.waitForFinished(60000));
            QVERIFY2(runner.exitCode() == 0, runner.readAllStandardError().constData());
            qInfo().noquote() << runner.readAllStandardOutput();
            reopened.setTools(off);
            QCOMPARE(save(reopened, rebuild(reopened, tools, work.path()), "disabled").bytes(),
                     rom.bytes());
            // Existing unrelated Rev1 continuation reservation is not owned by Rev0.
            auto slot2 = rom.bytes();
            slot2[0x306cc] = 42;
            auto shared = Project::fromRom(Rom::fromBytes(slot2));
            shared.loadTools();
            shared.setTools(settings);
            const auto sharedBuild = rebuild(shared, tools, work.path());
            QCOMPARE(quint8(sharedBuild.image[0x306cc]), quint8(42));
            auto combined = Project::fromRom(rom);
            combined.loadTools();
            settings["characterCardLuck"] = settings["squadMenuAlignment"] =
                settings["chaosFrameCounter"] = true;
            settings["experienceScalePercent"] = 75;
            combined.setTools(settings);
            combined.appendClass(1, "Stream Knight");
            const auto joined = rebuild(combined, tools, work.path());
            auto combinedOpen = Project::fromRom(save(combined, joined, "combined"));
            combinedOpen.loadTools();
            QCOMPARE(combinedOpen.tools()->json(), settings);
            QCOMPARE(combinedOpen.records(Table::Classes).size(), 166);
            QCOMPARE(Rom::open(path).bytes(), rom.bytes());
            output.setAutoRemove(false);
            qInfo().noquote() << "High Attack candidates:" << output.path();
        } catch (const Error &error) {
            QFAIL(error.what());
        }
    }
    void displayProjectsAndExports() {
        try {
            const auto path = qEnvironmentVariable("LORDLY_TEST_ROM"),
                       tools = qEnvironmentVariable("LORDLY_N64_TOOLCHAIN");
            if (path.isEmpty() || tools.isEmpty())
                QSKIP("Private ROM and compiler required");
            const auto rom = Rom::open(path);
            QTemporaryDir work;
            const QStringList keys{"characterCardLuck", "squadMenuAlignment"};
            QTemporaryDir output(QFileInfo(path).absolutePath() +
                                 "/Test ROMs/native-displays-XXXXXX");
            QVERIFY(output.isValid());
            auto save = [&](const Project &project, const BuildResult &build, const QString &name) {
                const auto folder = output.filePath(name);
                QDir().mkpath(folder);
                const auto candidate = QDir(folder).filePath(QFileInfo(path).fileName());
                exportRom(project, build, candidate);
                return Rom::open(candidate);
            };
            for (int mask : {1, 2, 3}) {
                auto project = Project::fromRom(rom);
                project.loadTools();
                auto settings = project.tools()->json();
                for (int i = 0; i < 2; ++i)
                    settings[keys[i]] = bool(mask & (1 << i));
                project.setTools(settings);
                project.saveFolder(work.filePath("project"));
                project.saveArchive(work.filePath("project.lcproject"));
                for (const auto &location :
                     {work.filePath("project"), work.filePath("project.lcproject")}) {
                    auto restored = Project::fromRom(rom);
                    restored.applyManifest(Project::readProject(location));
                    QCOMPARE(restored.tools()->json(), settings);
                }
                const auto built = rebuild(project, tools, work.path());
                QVERIFY(built.image != rom.bytes());
                QVERIFY(built.linkedLayout.has_value());
                QCOMPARE(built.image.mid(0x27c2000, 4096), QByteArray(4096, char(-1)));
                QCOMPARE(built.image.mid(0x27c3000, 4096), QByteArray(4096, char(-1)));
                auto reopened = Project::fromRom(save(project, built, QString::number(mask)));
                if (mask == 2) {
                    const auto exported = QDir(output.filePath(QString::number(mask)))
                                              .filePath(QFileInfo(path).fileName());
                    const QString layoutPath = exported + ".layout.json";
                    QFile lf(layoutPath);
                    QVERIFY(lf.open(QIODevice::WriteOnly));
                    lf.write(QJsonDocument(built.linkedLayout->toJson()).toJson(QJsonDocument::Compact));
                    lf.close();
                    QProcess replay;
                    replay.start("node", {QFINDTESTDATA("four-mib-tools-mips.cjs"), exported, layoutPath, "alignment"});
                    QVERIFY(replay.waitForFinished(30000));
                    QVERIFY2(replay.exitCode() == 0, replay.readAllStandardError().constData());
                }
                reopened.loadTools();
                QCOMPARE(reopened.tools()->json(), settings);
                const auto rebuilt = rebuild(reopened, tools, work.path()).image;
            if (rebuilt != built.image) {
                qsizetype diffAt = 0;
                const qsizetype lim = std::min(rebuilt.size(), built.image.size());
                while (diffAt < lim && rebuilt[diffAt] == built.image[diffAt]) ++diffAt;
                QFAIL(qPrintable(QString("Idempotent rebuild differed: builtSize=%1 rebuiltSize=%2 firstDiff=0x%3 (built=0x%4 rebuilt=0x%5)")
                                     .arg(built.image.size()).arg(rebuilt.size())
                                     .arg(diffAt, 0, 16)
                                     .arg(diffAt < built.image.size() ? quint8(built.image[diffAt]) : 0, 2, 16, QChar('0'))
                                     .arg(diffAt < rebuilt.size() ? quint8(rebuilt[diffAt]) : 0, 2, 16, QChar('0'))));
            }
                settings["characterCardLuck"] = false;
                settings["squadMenuAlignment"] = false;
                reopened.setTools(settings);
                const auto disabled = rebuild(reopened, tools, work.path());
                QCOMPARE(disabled.image, rom.bytes());
                QCOMPARE(save(reopened, disabled, QString("%1-disabled").arg(mask)).bytes(),
                         rom.bytes());
            }
            for (int i = 0; i < 2; ++i) {
                const auto kind = i ? ToolLabel::Alignment : ToolLabel::Luck;
                const auto definition = DisplayTool::definition(kind);
                const auto id = definition["id"].toString();
                const QString ownerKey = i ? "squad_menu_alignment" : "character_card_luck";
                const QJsonObject patch{
                    {"format", "ob64-patch"},
                    {"version", 36},
                    {"patches", QJsonObject{{"tools", QJsonObject{{id, true}}}}}};
                auto imported = Project::fromRom(rom);
                imported.importLegacy(patch);
                QVERIFY(imported.tools()->displayTool(kind).enabled());
                QVERIFY(imported.pendingLegacySections().isEmpty());
                auto reset = imported.tools()->json();
                reset[keys[i]] = false;
                imported.setTools(reset);
                auto reopened = Project::fromRom(rom);
                reopened.applyManifest(imported.manifest());
                QVERIFY(!reopened.tools()->displayTool(kind).enabled());
                auto owner = patch;
                owner["patches"] = QJsonObject{};
                owner["rebuild_owners"] = QJsonObject{{"schema", 1}, {ownerKey, true}};
                imported.importLegacy(owner);
                QVERIFY(imported.tools()->displayTool(kind).enabled());
                QVERIFY(imported.pendingLegacySections().isEmpty());
                auto bad = imported.tools()->json();
                bad[keys[i]] = 1;
                const auto before = imported.manifest();
                QVERIFY_THROWS_EXCEPTION(Error, imported.setTools(bad));
                auto conflict = patch;
                conflict["rebuild_owners"] = QJsonObject{{ownerKey, false}};
                QVERIFY_THROWS_EXCEPTION(Error, imported.importLegacy(conflict));
                QCOMPARE(imported.manifest(), before);
                auto project = Project::fromRom(rom);
                project.loadTools();
                auto settings = project.tools()->json();
                settings[keys[i]] = true;
                project.setTools(settings);
                const auto active = rebuild(project, tools, work.path());
                for (const auto &v : definition["sites"].toArray()) {
                    const auto site = v.toObject();
                    const int at = site["rom"].toInt();
                    auto foreign = rom.bytes();
                    foreign[at] ^= 1;
                    Rom::updateChecksum(foreign);
                    auto held = Project::fromRom(Rom::fromBytes(foreign));
                    held.loadTools();
                    QVERIFY(!held.tools()->displayTool(kind).available());
                    QCOMPARE(rebuild(held, tools, work.path()).image, foreign);
                }
            }
            auto combined = Project::fromRom(rom);
            combined.loadTools();
            auto settings = combined.tools()->json();
            settings["characterCardLuck"] = settings["squadMenuAlignment"] =
                settings["chaosFrameCounter"] = true;
            settings["experienceScalePercent"] = 75;
            combined.setTools(settings);
            combined.appendClass(1, "Display Knight");
            const auto built = rebuild(combined, tools, work.path());
            QVERIFY(built.linkedLayout.has_value());
            auto reopened = Project::fromRom(save(combined, built, "combined"));
            reopened.loadTools();
            QCOMPARE(reopened.tools()->json(), settings);
            QCOMPARE(reopened.records(Table::Classes).size(), 166);
            const auto combinedPath = QDir(output.filePath("combined")).filePath(QFileInfo(path).fileName());
            const QString combinedLayout = combinedPath + ".layout.json";
            {
                QFile lf(combinedLayout);
                QVERIFY(lf.open(QIODevice::WriteOnly));
                lf.write(QJsonDocument(built.linkedLayout->toJson()).toJson(QJsonDocument::Compact));
            }
            QProcess drawingCheck;
            drawingCheck.start("node", {QFINDTESTDATA("four-mib-tools-mips.cjs"), combinedPath, combinedLayout, "luck"});
            QVERIFY(drawingCheck.waitForFinished(60000));
            QVERIFY2(drawingCheck.exitCode() == 0, drawingCheck.readAllStandardError().constData());
            qInfo().noquote() << drawingCheck.readAllStandardOutput();
            QCOMPARE(Rom::open(path).bytes(), rom.bytes());
            output.setAutoRemove(false);
            qInfo().noquote() << "Luck/Alignment export candidates:" << output.path();
        } catch (const Error &error) {
            QFAIL(error.what());
        }
    }
    void displayArtworkFromCurrentRom() {
        try {
            const auto path = qEnvironmentVariable("LORDLY_TEST_ROM");
            if (path.isEmpty())
                QSKIP("Private ROM required");
            const auto rom = Rom::open(path);
            const auto archive = LhaMember::find(rom, "suujifont2.k64");
            const auto font = archive.decode(rom);
            auto relocate = [&](const QByteArray &value) {
                auto bytes = rom.bytes();
                bytes.replace(archive.offset, archive.headerSize + archive.storedSize,
                              QByteArray(archive.headerSize + archive.storedSize, 0));
                bytes += archive.rebuild(rom, value);
                while (bytes.size() % 4)
                    bytes.append(char(0));
                return Rom::fromBytes(bytes);
            };
            auto edited = font;
            bool altered = false;
            for (int x = 0; x < 80 && !altered; ++x) {
                const int shift = (x & 1) ? 0 : 4;
                int count = 0;
                for (int y = 0; y < 9; ++y)
                    count += ((u8(font, 8 + y * 40 + x / 2) >> shift) & 15) == 1;
                if (count < 2)
                    continue;
                for (int y = 0; y < 8 && !altered; ++y) {
                    const int at = 8 + y * 40 + x / 2;
                    if (((u8(font, at) >> shift) & 15) == 1) {
                        put8(edited, at, u8(edited, at) & ~(15 << shift));
                        altered = true;
                    }
                }
            }
            QVERIFY(altered);
            for (int i = 0; i < 2; ++i) {
                const auto label = i ? ToolLabel::Alignment : ToolLabel::Luck;
                const auto expected = displayToolTexture(rom, label);
                QCOMPARE(expected.size(), 512);
                QCOMPARE(sha256(expected).toLower(), i
                    ? QByteArray("2ba17172245e4be12027ddb808dc6f582c4ca530a36980b42e4b924c11735ca2")
                    : QByteArray("6e25171ea93a999d1225f9bb669fc2da3ee91cb651a6f23b178ed5764930fe89"));
                QCOMPARE(displayToolTexture(relocate(font), label), expected);
                QVERIFY(displayToolTexture(relocate(edited), label) != expected);
            }
            auto malformed = font;
            put16(malformed, 4, 79);
            QVERIFY_THROWS_EXCEPTION(Error,
                                     displayToolTexture(relocate(malformed), ToolLabel::Luck));
            malformed = font;
            malformed.replace(8, 360, QByteArray(360, 0));
            QVERIFY_THROWS_EXCEPTION(Error,
                                     displayToolTexture(relocate(malformed), ToolLabel::Luck));
            auto duplicate = rom.bytes();
            duplicate += archive.rebuild(rom, font);
            while (duplicate.size() % 4)
                duplicate.append(char(0));
            QVERIFY_THROWS_EXCEPTION(
                Error, displayToolTexture(Rom::fromBytes(duplicate), ToolLabel::Luck));
            auto badCrc = rom.bytes();
            QCOMPARE(archive.level, 2);
            badCrc[archive.offset + 21] ^= 1;
            QVERIFY_THROWS_EXCEPTION(
                Error, displayToolTexture(Rom::fromBytes(badCrc), ToolLabel::Alignment));
            QCOMPARE(Rom::open(path).bytes(), rom.bytes());
        } catch (const Error &error) {
            QFAIL(error.what());
        }
    }
    void chaosProjectPersistenceAndImport() {
        const auto path = qEnvironmentVariable("LORDLY_TEST_ROM");
        if (path.isEmpty())
            QSKIP("Private ROM required");
        const auto rom = Rom::open(path);
        auto project = Project::fromRom(rom);
        project.loadTools();
        QVERIFY(project.tools()->chaosCounter().available());
        QVERIFY(!project.tools()->chaosCounter().enabled());
        auto settings = project.tools()->json();
        settings["chaosFrameCounter"] = true;
        project.setTools(settings);
        QCOMPARE(project.changedRecords(), 1);
        QTemporaryDir directory;
        project.saveFolder(directory.path());
        project.saveArchive(directory.filePath("counter.lcproject"));
        for (const auto &location : {directory.path(), directory.filePath("counter.lcproject")}) {
            auto reopened = Project::fromRom(rom);
            reopened.applyManifest(Project::readProject(location));
            QVERIFY(reopened.tools()->chaosCounter().enabled());
        }
        const QJsonObject patch{
            {"format", "ob64-patch"},
            {"version", 36},
            {"patches", QJsonObject{{"tools", QJsonObject{{"cf-army-counter", true}}}}}};
        project.importLegacy(patch);
        QVERIFY(project.tools()->chaosCounter().enabled());
        QVERIFY(project.pendingLegacySections().isEmpty());
        settings = project.tools()->json();
        settings["chaosFrameCounter"] = false;
        project.setTools(settings);
        auto reset = Project::fromRom(rom);
        reset.applyManifest(project.manifest());
        QVERIFY(!reset.tools()->chaosCounter().enabled());
        auto owner = patch;
        owner["patches"] = QJsonObject{};
        owner["rebuild_owners"] = QJsonObject{{"schema", 1}, {"chaos_frame_counter", true}};
        project.importLegacy(owner);
        QVERIFY(project.tools()->chaosCounter().enabled());
        QVERIFY(project.pendingLegacySections().isEmpty());
        auto conflict = patch;
        conflict["rebuild_owners"] = QJsonObject{{"chaos_frame_counter", false}};
        const auto before = project.manifest();
        QVERIFY_THROWS_EXCEPTION(Error, project.importLegacy(conflict));
        QCOMPARE(project.manifest(), before);
        for (const QJsonValue invalid : {QJsonValue(1), QJsonValue("true"), QJsonValue()}) {
            auto bad = project.tools()->json();
            bad["experienceScalePercent"] = 75;
            bad["chaosFrameCounter"] = invalid;
            QVERIFY_THROWS_EXCEPTION(Error, project.setTools(bad));
            QCOMPARE(project.manifest(), before);
        }
        // Older native experience-only snapshots leave the counter intact.
        project.setTools({{"version", 1}, {"experienceScalePercent", 137}});
        QVERIFY(project.tools()->chaosCounter().enabled());
        QCOMPARE(project.tools()->experiencePercent(), 137);
    }
    void chaosSourceExportAndReopen() {
        try {
            const auto path = qEnvironmentVariable("LORDLY_TEST_ROM"),
                       tools = qEnvironmentVariable("LORDLY_N64_TOOLCHAIN");
            if (path.isEmpty() || tools.isEmpty())
                QSKIP("Private ROM and compiler required");
            const auto rom = Rom::open(path);
            QTemporaryDir work;
            auto project = Project::fromRom(rom);
            project.loadTools();
            auto settings = project.tools()->json();
            settings["chaosFrameCounter"] = true;
            project.setTools(settings);
            const auto built = rebuild(project, tools, work.path());
            // 4 MiB Chaos Frame leaves osSpTaskStartGo (0x23f7c) and legacy 0x27c1000 untouched.
            QCOMPARE(u32(built.image, 0x23f7c), u32(rom.bytes(), 0x23f7c));
            QCOMPARE(built.image.mid(0x27c1000, 4096), QByteArray(4096, char(-1)));
            QVERIFY(built.linkedLayout.has_value());
            QVERIFY(built.report.join(" ").contains("4 MiB Stock N64"));
            QTemporaryDir output(QFileInfo(path).absolutePath() + "/Test ROMs/native-chaos-XXXXXX");
            QVERIFY(output.isValid());
            auto save = [&](const BuildResult &build, const QString &name) {
                const auto folder = output.filePath(name);
                QDir().mkpath(folder);
                const auto candidate = QDir(folder).filePath(QFileInfo(path).fileName());
                exportRom(project, build, candidate);
                return Rom::open(candidate);
            };
            auto enabled = save(built, "enabled");
            const auto enabledPath = QDir(output.filePath("enabled")).filePath(QFileInfo(path).fileName());
            const QString enabledLayout = enabledPath + ".layout.json";
            {
                QFile lf(enabledLayout);
                QVERIFY(lf.open(QIODevice::WriteOnly));
                lf.write(QJsonDocument(built.linkedLayout->toJson()).toJson(QJsonDocument::Compact));
            }
            QProcess callCheck;
            callCheck.start("node", {QFINDTESTDATA("four-mib-tools-mips.cjs"), enabledPath, enabledLayout, "chaos"});
            QVERIFY(callCheck.waitForFinished(60000));
            QVERIFY2(callCheck.exitCode() == 0, callCheck.readAllStandardError().constData());
            qInfo().noquote() << callCheck.readAllStandardOutput();
            project = Project::fromRom(enabled);
            project.loadTools();
            QVERIFY(project.tools()->chaosCounter().enabled());
            QVERIFY(!project.tools()->modified());
            QCOMPARE(rebuild(project, tools, work.path()).image, built.image);
            settings = project.tools()->json();
            settings["chaosFrameCounter"] = false;
            project.setTools(settings);
            const auto disabled = rebuild(project, tools, work.path());
            QCOMPARE(disabled.image, rom.bytes());
            QVERIFY(!ChaosCounter::load(save(disabled, "disabled")).enabled());
            for (const int at : {0x23f7c, 0x3078c, 0x34e78, 0x27c1000}) {
                auto foreign = rom.bytes();
                foreign[at] ^= 1;
                Rom::updateChecksum(foreign);
                auto held = Project::fromRom(Rom::fromBytes(foreign));
                held.loadTools();
                QVERIFY(!held.tools()->chaosCounter().available());
                QVERIFY(held.tools()->available());
                auto invalid = held.tools()->json();
                invalid["chaosFrameCounter"] = true;
                QVERIFY_THROWS_EXCEPTION(Error, held.setTools(invalid));
                QCOMPARE(rebuild(held, tools, work.path()).image, foreign);
            }
            // Class additions and experience edits coexist with the counter's owners.
            project = Project::fromRom(rom);
            project.loadTools();
            settings = project.tools()->json();
            settings["chaosFrameCounter"] = true;
            settings["experienceScalePercent"] = 137;
            project.setTools(settings);
            project.appendClass(1, "Counter Knight");
            const auto combined = rebuild(project, tools, work.path());
            auto combinedProject = Project::fromRom(save(combined, "combined"));
            combinedProject.loadTools();
            QCOMPARE(combinedProject.records(Table::Classes).size(), 166);
            QVERIFY(combinedProject.tools()->chaosCounter().enabled());
            QCOMPARE(combinedProject.tools()->experiencePercent(), 137);
            QCOMPARE(Rom::open(path).bytes(), rom.bytes());
            output.setAutoRemove(false);
            qInfo().noquote() << "Chaos Frame export/reopen candidates:" << output.path();
        } catch (const Error &error) {
            QFAIL(error.what());
        }
    }
    void chaosArtworkFromCurrentRom() {
        try {
            const auto path = qEnvironmentVariable("LORDLY_TEST_ROM");
            if (path.isEmpty())
                QSKIP("Private ROM required");
            const auto rom = Rom::open(path);
            QTemporaryDir work;
            const auto expected = chaosFrameTitle(rom);
            QCOMPARE(expected.size(), 384);
            QCOMPARE(sha256(expected).toLower(),
                     QByteArray("763dd936516203ed7e579ec60f039edc455a0ee2e2c080a513bbd7b4bcfe4bef"));
            const auto resource = Resource::load(rom, 0x235c9be, u32(rom.bytes(), 0x235c9be) + 4);
            auto bytes = rom.bytes();
            const int offset = bytes.size(), key = offset - 0x594280;
            bytes += resource.originalSlot;
            while (bytes.size() % 4)
                bytes.append(char(0));
            put16(bytes, 0xaed4e, quint16(key >> 16));
            put16(bytes, 0xaed56, quint16(key));
            QCOMPARE(chaosFrameTitle(Rom::fromBytes(bytes)), expected);
            auto changed = resource.decoded;
            // Change one interior cream texel of C to outline. The glyph retains
            // its column span but its body must reach the generated title.
            bool altered = false;
            for (int y = 17; y < 21 && !altered; ++y)
                for (int x = 2; x < 6 && !altered; ++x) {
                    const int at = 0x40f8 + y * 32 + x / 2, shift = (x & 1) ? 0 : 4;
                    if (((u8(changed, at) >> shift) & 15) == 12) {
                        put8(changed, at, u8(changed, at) | (1 << shift));
                        altered = true;
                    }
                }
            QVERIFY(altered);
            const auto compressed = encodeLzss(changed);
            QByteArray relocated(8, 0);
            put32(relocated, 0, compressed.size() + 4);
            put32(relocated, 4, changed.size());
            relocated += compressed;
            bytes.resize(offset);
            bytes += relocated;
            while (bytes.size() % 4)
                bytes.append(char(0));
            QVERIFY(chaosFrameTitle(Rom::fromBytes(bytes)) != expected);
            put32(bytes, offset + 4, 100);
            QVERIFY_THROWS_EXCEPTION(Error, chaosFrameTitle(Rom::fromBytes(bytes)));
            bytes = rom.bytes();
            put32(bytes, 0xaed4c, 0);
            QVERIFY_THROWS_EXCEPTION(Error, chaosFrameTitle(Rom::fromBytes(bytes)));
            changed.fill(0);
            const auto blank = encodeLzss(changed);
            bytes = rom.bytes();
            QByteArray empty(8, 0);
            put32(empty, 0, blank.size() + 4);
            put32(empty, 4, changed.size());
            empty += blank;
            bytes.replace(0x235c9be, empty.size(), empty);
            QVERIFY_THROWS_EXCEPTION(Error, chaosFrameTitle(Rom::fromBytes(bytes)));
            QCOMPARE(Rom::open(path).bytes(), rom.bytes());
        } catch (const Error &error) {
            QFAIL(error.what());
        }
    }
    void projectPersistenceAndImport() {
        const auto path = qEnvironmentVariable("LORDLY_TEST_ROM");
        if (path.isEmpty())
            QSKIP("Private ROM required");
        const auto rom = Rom::open(path);
        auto project = Project::fromRom(rom);
        project.loadTools();
        QVERIFY(project.tools()->available());
        QCOMPARE(project.tools()->experiencePercent(), 100);
        project.setTools({{"version", 1}, {"experienceScalePercent", 137}});
        QCOMPARE(project.changedRecords(), 1);
        QTemporaryDir folder;
        project.saveFolder(folder.path());
        project.saveArchive(folder.filePath("tools.lcproject"));
        for (const auto &location : {folder.path(), folder.filePath("tools.lcproject")}) {
            auto reopened = Project::fromRom(rom);
            reopened.applyManifest(Project::readProject(location));
            QCOMPARE(reopened.tools()->experiencePercent(), 137);
        }
        const auto saved = project.manifest();
        QVERIFY_THROWS_EXCEPTION(Error, project.setTools({{"version", 1},
                                                          {"experienceScalePercent", 137},
                                                          {"unknownFeature", true}}));
        QCOMPARE(project.manifest(), saved);
        for (const QJsonValue value :
             {QJsonValue(-1), QJsonValue(301), QJsonValue(1.5), QJsonValue("75")}) {
            QVERIFY_THROWS_EXCEPTION(
                Error, project.setTools({{"version", 1}, {"experienceScalePercent", value}}));
            QCOMPARE(project.manifest(), saved);
        }
        const QJsonObject patch{
            {"format", "ob64-patch"},
            {"version", 36},
            {"patches",
             QJsonObject{{"tools", QJsonObject{{"experience-size-scale",
                                                QJsonObject{{"schema", 1}, {"percent", 75}}}}}}}};
        auto imported = Project::fromRom(rom);
        imported.importLegacy(patch);
        QCOMPARE(imported.tools()->experiencePercent(), 75);
        QVERIFY(imported.pendingLegacySections().isEmpty());
        imported.setTools({{"version", 1}, {"experienceScalePercent", 100}});
        auto restored = Project::fromRom(rom);
        restored.applyManifest(imported.manifest());
        QCOMPARE(restored.tools()->experiencePercent(), 100); // Native reset supersedes old import.
        auto owner = patch;
        owner["patches"] = QJsonObject{};
        owner["rebuild_owners"] = QJsonObject{{"schema", 1}, {"experience_scale_percent", 300}};
        imported.importLegacy(owner);
        QCOMPARE(imported.tools()->experiencePercent(), 300);
        QVERIFY(imported.pendingLegacySections().isEmpty());
        auto other = patch;
        auto values = other["patches"].toObject();
        auto settings = values["tools"].toObject();
        settings["unknown-future-tool"] = true;
        values["tools"] = settings;
        other["patches"] = values;
        imported.importLegacy(other);
        QCOMPARE(imported.pendingLegacySections(), QStringList{"tools.unknown-future-tool"});
        auto conflict = patch;
        conflict["rebuild_owners"] = QJsonObject{{"experience_scale_percent", 137}};
        const auto before = imported.manifest();
        QVERIFY_THROWS_EXCEPTION(Error, imported.importLegacy(conflict));
        QCOMPARE(imported.manifest(), before);
        auto bytes = rom.bytes();
        bytes[0x2192f8] ^= 1;
        const auto foreign = ToolSettings::load(Rom::fromBytes(bytes));
        QVERIFY(!foreign.available());
        QVERIFY(!foreign.modified());
    }
    void sourceExportAndReopen() {
        try {
            const auto path = qEnvironmentVariable("LORDLY_TEST_ROM"),
                       tools = qEnvironmentVariable("LORDLY_N64_TOOLCHAIN");
            if (path.isEmpty() || tools.isEmpty())
                QSKIP("Private ROM and compiler required");
            const auto rom = Rom::open(path);
            QTemporaryDir work;
            QTemporaryDir output(QFileInfo(path).absolutePath() + "/Test ROMs/native-tools-XXXXXX");
            QVERIFY(output.isValid());
            auto project = Project::fromRom(rom);
            for (const int percent : {0, 75, 137, 300, 100}) {
                project = Project::fromRom(rom);
                project.setTools({{"version", 1}, {"experienceScalePercent", percent}});
                const auto built = rebuild(project, tools, work.path());
                if (percent == 100) {
                    QCOMPARE(built.image, rom.bytes());
                } else {
                    QCOMPARE(built.image.left(0x2190ac), rom.bytes().left(0x2190ac));
                    QCOMPARE(built.image.mid(0x219470), rom.bytes().mid(0x219470));
                    QCOMPARE(built.image.mid(0x219464, 4), QByteArray("LCXP", 4));
                }
                const auto directory = output.filePath(QString::number(percent));
                QVERIFY(QDir().mkpath(directory));
                const auto candidate = QDir(directory).filePath(QFileInfo(path).fileName());
                exportRom(project, built, candidate);
                project = Project::fromRom(Rom::open(candidate));
                project.loadTools();
                QCOMPARE(project.tools()->experiencePercent(), percent);
                QVERIFY(!project.tools()->modified());
            }
            QCOMPARE(project.rom().bytes(),
                     rom.bytes()); // 100% compiled restoration is byte-exact.
            auto foreign = rom.bytes();
            foreign[0x2192f8] ^= 1;
            auto unchanged = Project::fromRom(Rom::fromBytes(foreign));
            unchanged.loadTools();
            QCOMPARE(rebuild(unchanged, tools, work.path()).image, foreign);
            QCOMPARE(Rom::open(path).bytes(), rom.bytes());
            output.setAutoRemove(false);
            qInfo().noquote() << "Experience export/reopen candidates:" << output.path();
        } catch (const Error &error) {
            QFAIL(error.what());
        }
    }
    void bgmVolumeExportAndExecution() {
        try {
            const auto path = qEnvironmentVariable("LORDLY_TEST_ROM"),
                       tools = qEnvironmentVariable("LORDLY_N64_TOOLCHAIN");
            if (path.isEmpty() || tools.isEmpty())
                QSKIP("Private ROM and compiler required");
            const auto rom = Rom::open(path);
            QTemporaryDir work;
            QVERIFY(work.isValid());
            QMap<int, QString> exportedPaths;
            for (const int pct : {0, 50, 100}) {
                auto project = Project::fromRom(rom);
                project.loadTools();
                auto settings = project.tools()->json();
                auto rules = settings["gameRules"].toObject();
                rules["bgmVolume"] = pct;
                settings["gameRules"] = rules;
                project.setTools(settings);
                const auto built = rebuild(project, tools, work.path());
                if (pct == 100) {
                    QCOMPARE(built.image, rom.bytes());
                } else {
                    QCOMPARE(built.image.mid(0x012f64 + 336, 2), QByteArray("LB", 2));
                    QCOMPARE(quint8(built.image[0x012f64 + 338]), quint8(pct));
                }
                const auto candidate = work.filePath(QString("bgm_%1.v64").arg(pct));
                exportRom(project, built, candidate);
                exportedPaths[pct] = candidate;
                auto reopened = Project::fromRom(Rom::open(candidate));
                reopened.loadTools();
                QCOMPARE(reopened.tools()->gameRules().value("bgmVolume"), pct);
                QVERIFY(!reopened.tools()->modified());
                const auto rebuilt = rebuild(reopened, tools, work.path()).image;
            if (rebuilt != built.image) {
                qsizetype diffAt = 0;
                const qsizetype lim = std::min(rebuilt.size(), built.image.size());
                while (diffAt < lim && rebuilt[diffAt] == built.image[diffAt]) ++diffAt;
                QFAIL(qPrintable(QString("Idempotent rebuild differed: builtSize=%1 rebuiltSize=%2 firstDiff=0x%3 (built=0x%4 rebuilt=0x%5)")
                                     .arg(built.image.size()).arg(rebuilt.size())
                                     .arg(diffAt, 0, 16)
                                     .arg(diffAt < built.image.size() ? quint8(built.image[diffAt]) : 0, 2, 16, QChar('0'))
                                     .arg(diffAt < rebuilt.size() ? quint8(rebuilt[diffAt]) : 0, 2, 16, QChar('0'))));
            }
            }
            QProcess runner;
            runner.start("node", {QFINDTESTDATA("bgm-volume-mips.cjs"),
                                  exportedPaths[0], exportedPaths[50], exportedPaths[100]});
            QVERIFY(runner.waitForFinished(60000));
            QVERIFY2(runner.exitCode() == 0, runner.readAllStandardError().constData());
            qInfo().noquote() << runner.readAllStandardOutput();
        } catch (const Error &error) {
            QFAIL(error.what());
        }
    }
    void fatigueTierHudAndBattleBgmExportAndExecution() {
        try {
            const auto path = qEnvironmentVariable("LORDLY_TEST_ROM"),
                       tools = qEnvironmentVariable("LORDLY_N64_TOOLCHAIN");
            if (path.isEmpty() || tools.isEmpty())
                QSKIP("Private ROM and compiler required");
            const auto rom = Rom::open(path);
            QTemporaryDir work;
            QVERIFY(work.isValid());
            auto project = Project::fromRom(rom);
            project.loadTools();
            project.loadScenarios();
            auto settings = project.tools()->json();
            settings["fatigueTierHud"] = true;
            const QJsonObject customBattleBgm{
                {"normal", 12}, {"legion", 14}, {"bossFallback", 16},
                {"bossGroupA", 18}, {"bossGroupB", 20}, {"finalBoss", 22}};
            settings["battleBgm"] = customBattleBgm;
            project.setTools(settings);
            auto scenarios = *project.scenarios();
            const int origTrack = scenarios.scenario(1).bgmTrack;
            QVERIFY(origTrack >= 0 && origTrack != 35);
            scenarios.setBgmTrack(1, 35);
            project.setScenarios(scenarios.json());

            const auto built = rebuild(project, tools, work.path());
            QVERIFY(built.linkedLayout.has_value());
            const auto candidate = work.filePath("fatigue_bgm.v64");
            exportRom(project, built, candidate);
            auto reopened = Project::fromRom(Rom::open(candidate));
            reopened.loadTools();
            reopened.loadScenarios();
            QVERIFY(reopened.tools()->fatigueTierHud());
            QCOMPARE(reopened.tools()->battleBgm().json(), customBattleBgm);
            QCOMPARE(reopened.scenarios()->scenario(1).bgmTrack, 35);
            const auto rebuilt = rebuild(reopened, tools, work.path()).image;
            if (rebuilt != built.image) {
                qsizetype diffAt = 0;
                const qsizetype lim = std::min(rebuilt.size(), built.image.size());
                while (diffAt < lim && rebuilt[diffAt] == built.image[diffAt]) ++diffAt;
                QFAIL(qPrintable(QString("Idempotent rebuild differed: builtSize=%1 rebuiltSize=%2 firstDiff=0x%3 (built=0x%4 rebuilt=0x%5)")
                                     .arg(built.image.size()).arg(rebuilt.size())
                                     .arg(diffAt, 0, 16)
                                     .arg(diffAt < built.image.size() ? quint8(built.image[diffAt]) : 0, 2, 16, QChar('0'))
                                     .arg(diffAt < rebuilt.size() ? quint8(rebuilt[diffAt]) : 0, 2, 16, QChar('0'))));
            }

            QProcess runner;
            runner.start("node", {QFINDTESTDATA("fatigue-tiers-mips.cjs"),
                                  path, candidate, candidate + ".layout.json",
                                  QString::fromUtf8(QJsonDocument(customBattleBgm).toJson(QJsonDocument::Compact))});
            QVERIFY(runner.waitForFinished(60000));
            QVERIFY2(runner.exitCode() == 0, runner.readAllStandardError().constData());
            qInfo().noquote() << runner.readAllStandardOutput();

            // Disable all overrides and verify bit-exact restoration to retail ROM.
            auto off = reopened.tools()->json();
            off["fatigueTierHud"] = false;
            off["battleBgm"] = BattleBgmSettings{}.json();
            reopened.setTools(off);
            auto restoredScenarios = *reopened.scenarios();
            restoredScenarios.setBgmTrack(1, origTrack);
            reopened.setScenarios(restoredScenarios.json());
            QCOMPARE(rebuild(reopened, tools, work.path()).image, rom.bytes());
        } catch (const Error &error) {
            QFAIL(error.what());
        }
    }
    void songPreviewAudition() {
        try {
            const auto path = qEnvironmentVariable("LORDLY_TEST_ROM");
            if (path.isEmpty())
                QSKIP("Private ROM required");
            const auto rom = Rom::open(path);
            const auto catalog = songCatalog();
            QCOMPARE(catalog.size(), 66);
            for (const int emptyId : {1, 5, 15})
                QVERIFY(catalog[emptyId].empty);
            QVERIFY(!catalog[51].empty);
            QVERIFY(!catalog[52].empty);
            QVERIFY(!catalog[26].empty);

            const auto preview = renderSongPreview(rom, 26, 2000);
            QVERIFY(preview.voices > 0);
            QVERIFY(preview.pcm.size() > 32000);
            bool nonZero = false;
            for (int i = 0; i + 1 < preview.pcm.size(); i += 2)
                if (preview.pcm[i] || preview.pcm[i + 1]) { nonZero = true; break; }
            QVERIFY(nonZero);

            LibmusAudioSession session(rom);
            session.playSong(26);
            QCOMPARE(session.currentSongId(), 26);
            int maxVoices = 0;
            QByteArray chunk;
            for (int t = 0; t < 120; t += 6) {
                chunk += session.stepTicks(6);
                maxVoices = std::max(maxVoices, session.activeVoiceCount());
            }
            QVERIFY(chunk.size() > 0);
            QVERIFY(maxVoices > 0);
            session.setChannelGain(0.0, 1.0);
            const auto mutedChunk = session.stepTicks(10);
            bool mutedZero = true;
            for (char ch : mutedChunk) if (ch != 0) { mutedZero = false; break; }
            QVERIFY(mutedZero);
            session.stopSong(0);
            session.stopAll();
            const auto stoppedChunk = session.stepTicks(5);
            QVERIFY(stoppedChunk.size() > 0);
        } catch (const Error &error) {
            QFAIL(error.what());
        }
    }
};
QTEST_GUILESS_MAIN(ToolSettingsTests)
#include "tool_settings_tests.moc"
