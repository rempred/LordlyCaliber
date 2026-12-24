#include "engine/custom_runtime.h"
#include "engine/high_attack.h"
#include "engine/attack_data.h"
#include "engine/actor_art.h"
#include "engine/animation_override_image.h"
#include "engine/animation_overrides.h"
#include "engine/class_data.h"
#include "engine/project.h"
#include "engine/scene_actors.h"
#include "engine/shiftable_manifest.h"
#include "rebuild/compiler.h"
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QProcess>
#include <QTemporaryDir>
#include <QtTest>
using namespace lordly;
class AnimationOverrideTests : public QObject {
    Q_OBJECT
  private slots:
    void stagedBodyAnimations() {
        try {
            const auto path=qEnvironmentVariable("LORDLY_TEST_ROM");
            if(path.isEmpty()) QSKIP("Private ROM required");
            auto project=Project::fromRom(Rom::open(path));
            const auto original=project.bodyAnimationData();
            auto overrides=*project.animationOverrides();
            overrides.setEntries({QJsonObject{{"classId",2},{"actionId",5},{"normalSelector",40},{"blockedSelector",41}}},project.rom(),project.classData(),*project.animationRoutes());
            project.setAnimationOverrides(overrides.json());
            const int id=project.appendClass(2,"Preview body"); QCOMPARE(id,165);
            auto routes=*project.animationRoutes(); auto changed=routes.entry(3);
            changed.speeds[0]=37; changed.selectors=QByteArray::fromHex("05282b2cff");
            routes.setEntry(id,changed); project.setAnimationRoutes(routes.json());
            auto extra=*project.animationOverrides(); auto rows=extra.entries();
            rows<<QJsonObject{{"classId",id},{"actionId",5},{"bodyFlags",1},{"normalSelector",42},{"blockedSelector",43}};
            extra.setEntries(rows,project.rom(),project.classData(),routes);project.setAnimationOverrides(extra.json());
            QCOMPARE(project.appendClass(id,"Owner fallback"),166);
            auto record=project.record(Table::Classes,166).bytes;put8(record,69,2);project.replaceBytes(Table::Classes,166,record);
            routes=*project.animationRoutes();
            const auto data=project.bodyAnimationData();
            QCOMPARE(original->classes().entries().size(),165);QCOMPARE(data->classes().entries().size(),167);
            QCOMPARE(data->selector(id,id,5,0,0),40);QCOMPARE(data->selector(id,id,5,2,1),43);
            QCOMPARE(data->selector(id,id,5,1,1),42);QCOMPARE(data->selector(166,2,5,2,1),43);
            QCOMPARE(data->selector(166,3,5,0,0),original->selector(3,3,5,0,0));
            for(int flags=0;flags<4;++flags) {
                const auto art=ActorArt::loadBody(project.rom(),id,id,flags/2,flags%2,data);
                QCOMPARE(art.bodyHandle(),changed.handles[flags]);
                QCOMPARE(art.descriptorKey(),ActorArt::loadDirect(project.rom(),changed.handles[flags]).descriptorKey());
                art.defaultAppearance(project.rom());
            }
            SceneActors actors(project.rom(),2,255,[](int,float,float){return 0.f;},data);
            actors.supplyBodyRows(QVector<QByteArray>(28,QByteArray(248,0)));int value=0;
            QVERIFY(actors.service(0x14,{0,30,0,0,0,0,0,0,0},value));
            QVERIFY(actors.service(0x2a,{0,quint32(id),0,0,0,quint32(id)},value));
            QCOMPARE(actors.actor(0)->pose().art().bodyHandle(),changed.handles[0]);
            QCOMPARE(actors.bodySpeed(id,id,0),37.f/16);
            // Snapshot lifetime is independent of later authoring and pending assignments.
            auto pending=routes;pending.requireAssignment(id);project.setAnimationRoutes(pending.json());
            const auto missing=project.bodyAnimationData();
            QVERIFY_THROWS_EXCEPTION(Error,ActorArt::loadBody(project.rom(),id,id,0,0,missing));
            QCOMPARE(data->handle(id,id,0,0),changed.handles[0]);
            project.setAnimationRoutes(routes.json());
            QJsonArray cases;
            for(int source=1;source<data->classes().entries().size();++source) {
                QVector<int> owners{source};
                if(source>=165 || source==2 || source==85) owners<<2<<3;
                for(int owner:owners) {
                    const auto sourceRow=routes.entry(source).selectors;
                    const int selected=u8(data->classes().entries()[source].record,69)==owner&&!sourceRow.isEmpty()?source:owner;
                    if(routes.entry(selected).selectors.isEmpty()) continue;
                    for(int action:{0,5,11,17,30,124,125,254}) for(int mode=0;mode<3;++mode)
                        for(int flags=0;flags<(source>=165||source==2?4:1);++flags)
                            cases<<QJsonArray{source,owner,action,mode,flags,data->selector(source,owner,action,mode,flags)};
                }
            }
            QByteArray classes;for(const auto &entry:data->classes().entries())classes+=entry.record;
            QTemporaryDir work;QFile fixture(work.filePath("preview.json"));QVERIFY(fixture.open(QIODevice::WriteOnly));
            fixture.write(QJsonDocument(QJsonObject{{"rom",path},{"classes",QString::fromLatin1(classes.toHex())},
                {"resource",QString::fromLatin1(routes.decodedResource().toHex())},
                {"table",QString::fromLatin1(project.animationOverrides()->table(data->classes()).toHex())},
                {"count",project.animationOverrides()->entries().size()},{"cases",cases}}).toJson());fixture.close();
            QProcess reference;reference.start("node",{QFINDTESTDATA("animation-override-source.cjs"),fixture.fileName()});
            QVERIFY(reference.waitForFinished(60000));QVERIFY2(reference.exitCode()==0,reference.readAllStandardError().constData());
            qInfo().noquote()<<reference.readAllStandardOutput();
        }catch(const Error &e){QFAIL(e.what());}
    }
    void sourceExportImportAndReset() {
        try {
            const auto path = qEnvironmentVariable("LORDLY_TEST_ROM"),
                       tools = qEnvironmentVariable("LORDLY_N64_TOOLCHAIN");
            if (path.isEmpty() || tools.isEmpty())
                QSKIP("Private ROM and compiler required");
            const auto rom = Rom::open(path);
            auto project = Project::fromRom(rom);
            QJsonArray entries{QJsonObject{{"classId", 2},
                                           {"actionId", 5},
                                           {"normalSelector", 40},
                                           {"blockedSelector", 41}},
                               QJsonObject{{"classId", 85},
                                           {"actionId", 30},
                                           {"normalSelector", 42},
                                           {"blockedSelector", 43},
                                           {"bodyFlags", 1}}};
            project.importLegacy(QJsonObject{
                {"format", "ob64-patch"},
                {"version", 15},
                {"patches",
                 QJsonObject{{"combatAnimationOverrides", QJsonObject{{"entries", entries}}}}}});
            QVERIFY(project.pendingLegacySections().isEmpty());
            QCOMPARE(project.animationOverrides()->entries(), entries);
            QTemporaryDir work;
            project.saveFolder(work.filePath("folder"));
            project.saveArchive(work.filePath("overrides.lcpack"));
            for (const auto &file : {work.filePath("folder"), work.filePath("overrides.lcpack")}) {
                auto restored = Project::fromRom(rom);
                restored.applyManifest(Project::readProject(file));
                QCOMPARE(restored.animationOverrides()->entries(), entries);
            }
            auto reset = project;
            auto empty = reset.animationOverrides()->json();
            empty["entries"] = QJsonArray{};
            reset.setAnimationOverrides(empty);
            auto resetRestored = Project::fromRom(rom);
            resetRestored.applyManifest(reset.manifest());
            QVERIFY(resetRestored.animationOverrides()->entries().isEmpty());
            QVERIFY(resetRestored.pendingLegacySections().isEmpty());
            const auto built = rebuild(project, tools, work.path());
            const auto outputRom = Rom::fromBytes(built.image);
            const auto inspected = AnimationOverrideImage::inspect(outputRom);
            QVERIFY2(inspected.recognized(), qPrintable(inspected.reason()));
            QCOMPARE(inspected.version(), 3);
            QCOMPARE(inspected.rows().size(), 2);
            // Exercise the same logical table with a split stream and a custom round.
            auto combined = project;
            combined.loadTools();
            auto settings = combined.tools()->json();
            settings["highAttackStreamSplit"] = true;
            combined.setTools(settings);
            combined.loadEncounters();
            auto encounters = *combined.encounters();
            encounters.setCustomSquad(CustomSquad{}, combined.records(Table::Classes).size());
            combined.setEncounters(encounters.json());
            const auto joined = Rom::fromBytes(rebuild(combined, tools, work.path()).image);
            const auto joinedOverrides = AnimationOverrideImage::inspect(joined);
            QVERIFY2(joinedOverrides.recognized(), qPrintable(joinedOverrides.reason()));
            QCOMPARE(joinedOverrides.rows(), inspected.rows());
            QVERIFY(HighAttack::load(joined).enabled());
            const auto custom = CustomPlacement::read(joined);
            QVERIFY(custom);
            verifyCustomCallers(joined, custom);
            QVERIFY(joined.bytes().mid(0x27a0000, 4) != "OBHS");
            const auto joinedManifest = ShiftableManifest::read(joined);
            QVERIFY(joinedManifest && joinedManifest->highAttack == true);
            QVERIFY(!joinedManifest->animationOverridesTable.isEmpty());
            QCOMPARE(joined.bytes().mid(0x27b0000, 2048), QByteArray(2048, char(-1)));
            QCOMPARE(rebuild(Project::fromRom(joined), tools, work.path()).image, joined.bytes());
            auto badManifest = joined.bytes();
            badManifest[ShiftableManifest::descriptorOffset + 12] ^= 1;
            QVERIFY(!HighAttack::load(Rom::fromBytes(badManifest)).available());
            combined.loadAttacks();
            auto attacks = *combined.attacks();
            attacks.duplicate(55, "Extra spell");
            combined.setAttacks(attacks.json());
            const auto all = Rom::fromBytes(rebuild(combined, tools, work.path()).image);
            const auto allOverrides = AnimationOverrideImage::inspect(all);
            QVERIFY2(allOverrides.recognized(), qPrintable(allOverrides.reason()));
            QCOMPARE(allOverrides.rows(), inspected.rows());
            QVERIFY(HighAttack::load(all).enabled());
            QVERIFY(AttackPlacement::read(all));
            const auto allCustom = CustomPlacement::read(all);
            QVERIFY(allCustom);
            verifyCustomCallers(all, allCustom);
            // 4 MiB shiftable overrides leave legacy 0x27B0000 OBSO and 0x35000 bootstrap untouched.
            const auto definition = AnimationOverrideImage::definition(),
                       layout = definition["layout"].toObject();
            QCOMPARE(built.image.mid(layout["moduleZ64"].toInt(), layout["moduleSize"].toInt()),
                     QByteArray(layout["moduleSize"].toInt(), char(-1)));
            QCOMPARE(built.image.mid(layout["bootstrapZ64"].toInt(), layout["bootstrapSize"].toInt()),
                     QByteArray(layout["bootstrapSize"].toInt(), 0));
            QTemporaryDir candidates(
                QFileInfo(path).dir().filePath("Test ROMs/native-override-export-XXXXXX"));
            QVERIFY(candidates.isValid());
            candidates.setAutoRemove(false);
            const auto candidate = candidates.filePath(QFileInfo(path).fileName());
            exportRom(project, built, candidate);
            auto reopened = Project::fromRom(Rom::open(candidate));
            reopened.loadAnimationOverrides();
            QCOMPARE(reopened.animationOverrides()->entries(), entries);
            QCOMPARE(rebuild(reopened, tools, work.path()).image, built.image);
            QCOMPARE(reopened.appendClass(2, "Copied action overrides"), 165);
            QCOMPARE(reopened.animationOverrides()->entries().size(), 3);
            const auto cloned = rebuild(reopened, tools, work.path());
            const auto clonedRom = Rom::fromBytes(cloned.image);
            const auto clonedOwner = AnimationOverrideImage::inspect(clonedRom);
            QCOMPARE(clonedOwner.rows().size(), 3);
            QCOMPARE(clonedOwner.rows().last()[0], 165);
            QCOMPARE(clonedOwner.rows().last()[1], 165);
            QVERIFY(ActorArt::loadBody(clonedRom, 165, 165, 0, 0).bodyHandle() > 0);
            auto removal =
                Project::fromRom(Rom::fromBytes(cloned.image + QByteArray(512, char(0x37))));
            removal.loadAnimationOverrides();
            auto removed = removal.animationOverrides()->json();
            removed["entries"] = QJsonArray{};
            removal.setAnimationOverrides(removed);
            const auto final = rebuild(removal, tools, work.path());
            const auto finalRom = Rom::fromBytes(final.image);
            QCOMPARE(AnimationOverrideImage::inspect(finalRom).version(), 0);
            QVERIFY(AnimationOverrideImage::inspect(finalRom).recognized());
            QCOMPARE(final.image.mid(cloned.image.size(), 512), QByteArray(512, char(0x37)));
            QCOMPARE(ClassData::load(finalRom).entries().size(), 166);
            qInfo().noquote() << "Source-built animation override candidate:" << candidate;
        } catch (const Error &e) {
            QFAIL(e.what());
        }
    }
    void logicalEntriesAndCurrentSelectors() {
        try {
            const auto path = qEnvironmentVariable("LORDLY_TEST_ROM");
            if (path.isEmpty())
                QSKIP("Private ROM required");
            const auto rom = Rom::open(path);
            auto classes = ClassData::load(rom);
            auto routes = AnimationRoutes::load(rom);
            QTemporaryDir work;
            const auto fileName = work.filePath("selectors.json");
            QProcess node;
            node.start("node", {QFINDTESTDATA("animation-override-fixture.cjs"), fileName, path});
            QVERIFY(node.waitForFinished(30000));
            QVERIFY2(node.exitCode() == 0, node.readAllStandardError().constData());
            QFile file(fileName);
            QVERIFY(file.open(QIODevice::ReadOnly));
            const auto reference = QJsonDocument::fromJson(file.readAll()).object();
            const auto candidates = reference["candidates"].toArray();
            QCOMPARE(candidates.size(), 164);
            for (const auto &value : candidates) {
                const auto row = value.toObject();
                QVector<int> expected;
                for (const auto &selector : row["currentSelectors"].toArray())
                    expected << selector.toInt();
                QCOMPARE(AnimationOverrides::selectors(rom, routes, row["id"].toInt()), expected);
            }
            auto model = AnimationOverrides::load(rom, classes, routes);
            QVERIFY2(model.available(), qPrintable(model.unavailableReason()));
            QVERIFY(!model.needsRebuild(classes));
            QJsonObject ordinary{
                {"classId", 2}, {"actionId", 5}, {"normalSelector", 40}, {"blockedSelector", 41}};
            QJsonObject exact = ordinary;
            exact["bodyFlags"] = 1;
            exact["normalSelector"] = 255;
            exact["blockedSelector"] = 44;
            model.setEntries(QJsonArray{ordinary, exact}, rom, classes, routes);
            QVERIFY(model.needsRebuild(classes));
            const auto table = model.table(classes);
            QCOMPARE(table.left(16), QByteArray::fromHex("0202050200ff2c010202050000282900"));
            const auto saved = model.json();
            auto restored = AnimationOverrides::load(rom, classes, routes);
            restored.apply(saved, rom, classes, routes);
            QCOMPARE(restored.json(), saved);
            auto bad = ordinary;
            bad["normalSelector"] = 44;
            QVERIFY_THROWS_EXCEPTION(Error,
                                     restored.setEntries(QJsonArray{bad}, rom, classes, routes));
            QCOMPARE(restored.json(), saved);
            QVERIFY_THROWS_EXCEPTION(
                Error, restored.setEntries(QJsonArray{ordinary, ordinary}, rom, classes, routes));
            QJsonArray tooMany;
            for (int i = 0; i < 129; ++i)
                tooMany << ordinary;
            QVERIFY_THROWS_EXCEPTION(Error, restored.setEntries(tooMany, rom, classes, routes));
            auto legacy = AnimationOverrides::load(rom, classes, routes);
            legacy.importLegacy(
                QJsonObject{{"entries", QJsonArray{QJsonObject{
                                            {"classId", 2}, {"actionId", 5}, {"selector", 40}}}}},
                14, rom, classes, routes);
            QCOMPARE(legacy.entries()[0].toObject()["blockedSelector"].toInt(), 40);
            legacy.importLegacy(QJsonObject{{"entries", QJsonArray{ordinary, exact}}}, 15, rom,
                                classes, routes);
            QCOMPARE(legacy.entries(), model.entries());
            QCOMPARE(classes.append(2, "New fighter"), 165);
            routes.cloneClass(2, 165);
            auto newRow = ordinary;
            newRow["classId"] = 165;
            model.setEntries(QJsonArray{newRow}, rom, classes, routes);
            QCOMPARE(model.table(classes).left(8), QByteArray::fromHex("a5a5050000282900"));
            auto asset = classes.entries()[165];
            put8(asset.record, 69, 2);
            classes.set(165, asset);
            QCOMPARE(model.table(classes).left(8), QByteArray::fromHex("a502050000282900"));
            put8(asset.record, 69, 0);
            classes.set(165, asset);
            QCOMPARE(model.table(classes).left(8), QByteArray::fromHex("a5a5050000282900"));
            const auto moduleData = model.moduleData(classes);
            QCOMPARE(u16(moduleData, 12), 1);
            QCOMPARE(moduleData.mid(0x400), model.table(classes));
            QCOMPARE(moduleData.mid(0x20, 32), QByteArray::fromHex(sha256(moduleData.mid(0x400))));
            routes.cloneClass(1, 2);
            QVERIFY(AnimationOverrides::selectors(rom, routes, 2).contains(44));
            restored.setEntries(QJsonArray{bad}, rom, classes, routes);
        } catch (const Error &e) {
            QFAIL(e.what());
        }
    }
    void exportedOwnershipAndClassReaders() {
        try {
            const auto path = qEnvironmentVariable("LORDLY_TEST_ROM");
            if (path.isEmpty())
                QSKIP("Private ROM required");
            const auto rom = Rom::open(path);
            const auto retail = AnimationOverrideImage::inspect(rom);
            QVERIFY2(retail.recognized(), qPrintable(retail.reason()));
            QCOMPARE(retail.version(), 0);
            QVERIFY(retail.rows().isEmpty());
            const auto classes = ClassData::load(rom);
            QTemporaryDir work;
            const auto tools = qEnvironmentVariable("LORDLY_N64_TOOLCHAIN");
            if (tools.isEmpty())
                QSKIP("Private compiler required");
            auto source = Project::fromRom(rom);
            source.loadAnimationOverrides();
            auto settings = source.animationOverrides()->json();
            settings["entries"] = QJsonArray{
                QJsonObject{{"classId", 2}, {"actionId", 5}, {"normalSelector", 40}, {"blockedSelector", 41}},
                QJsonObject{{"classId", 85}, {"actionId", 30}, {"normalSelector", 42},
                            {"blockedSelector", 43}, {"bodyFlags", 1}}};
            source.setAnimationOverrides(settings);
            const auto definition = AnimationOverrideImage::definition();
            const auto layout = definition["layout"].toObject();
            const int module = layout["moduleZ64"].toInt();
            auto updateHash = [&](QByteArray &bytes) {
                bytes.replace(module + 0x20, 32,
                              QByteArray::fromHex(sha256(bytes.mid(module + 0x400, 1024))));
            };
            {
                const auto bytes = rebuild(source, tools, work.path()).image;
                const auto ownedRom = Rom::fromBytes(bytes);
                const auto owned = AnimationOverrideImage::inspect(ownedRom);
                QVERIFY2(owned.recognized(), qPrintable(owned.reason()));
                QCOMPARE(owned.version(), 3);
                QCOMPARE(owned.rows().size(), 2);
                QCOMPARE(owned.rows()[0][5], 40);
                QCOMPARE(owned.rows()[0][6], 41);
                QCOMPARE(owned.rows()[1][7], 1);
                QVERIFY(owned.identity() != retail.identity());
                owned.requireUnchanged(ownedRom);
                // The compiled selector shares its class reference with the class-data owner.
                const auto reopened = ClassData::load(ownedRom);
                QCOMPARE(reopened.entries().size(), classes.entries().size());
                for (int id = 0; id < classes.entries().size(); ++id)
                    QCOMPARE(reopened.entries()[id].record, classes.entries()[id].record);
                {
                    auto project = Project::fromRom(ownedRom);
                    QCOMPARE(project.appendClass(2, "Override coexistence"), 165);
                    const auto built =
                        rebuild(project, tools, work.path());
                    const auto rebuilt = Rom::fromBytes(built.image);
                    QCOMPARE(ClassData::load(rebuilt).entries().size(), 166);
                    const auto inherited = AnimationOverrideImage::inspect(rebuilt);
                    QVERIFY(inherited.recognized());
                    QCOMPARE(inherited.rows().size(), 3);
                    for (int i = 0; i < 2; ++i)
                        QCOMPARE(inherited.rows()[i], owned.rows()[i]);
                    QCOMPARE(inherited.rows()[2][0], 165);
                    QCOMPARE(inherited.rows()[2][1], 165);
                    QTemporaryDir candidates(QFileInfo(path).dir().filePath(
                        "Test ROMs/native-animation-override-XXXXXX"));
                    QVERIFY(candidates.isValid());
                    candidates.setAutoRemove(false);
                    const auto output = candidates.filePath(QFileInfo(path).fileName());
                    exportRom(project, built, output);
                    QCOMPARE(ClassData::load(Rom::open(output)).entries().size(), 166);
                    qInfo().noquote() << "Override/class coexistence candidate:" << output;
                }
                // Legacy OBSO 8 MiB cave stays completely untouched on 4 MiB shiftable export.
                QCOMPARE(bytes.mid(module, layout["moduleSize"].toInt()),
                         QByteArray(layout["moduleSize"].toInt(), char(-1)));
                auto bad = bytes;
                bad[ShiftableManifest::descriptorOffset + 12] ^= 1;
                QVERIFY(!AnimationOverrideImage::inspect(Rom::fromBytes(bad)).recognized());
                // Also verify legacy OBSO validation rules still catch malformed legacy modules.
                auto legacyBad = rom.bytes();
                legacyBad.replace(module, 4, "OBSO");
                QVERIFY(!AnimationOverrideImage::inspect(Rom::fromBytes(legacyBad)).recognized());
            }
            auto occupied = rom.bytes();
            occupied[module] = 0;
            QVERIFY(!AnimationOverrideImage::inspect(Rom::fromBytes(occupied)).recognized());
        } catch (const Error &e) {
            QFAIL(e.what());
        }
    }
};
QTEST_GUILESS_MAIN(AnimationOverrideTests)
#include "animation_override_tests.moc"
