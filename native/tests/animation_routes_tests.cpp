#include "engine/actor_art.h"
#include "engine/animation_routes.h"
#include "engine/body_visual_policy.h"
#include "engine/project.h"
#include "engine/scene_actors.h"
#include "engine/stage_placements.h"
#include "rebuild/compiler.h"
#include <QJsonArray>
#include <QJsonDocument>
#include <QProcess>
#include <QTemporaryDir>
#include <QtTest>
using namespace lordly;
class AnimationRoutesTests : public QObject {
    Q_OBJECT
  private slots:
    void copiedClassFieldSprite() {
        const auto path = qEnvironmentVariable("LORDLY_TEST_ROM");
        const auto tools = qEnvironmentVariable("LORDLY_N64_TOOLCHAIN");
        if (path.isEmpty() || tools.isEmpty()) QSKIP("Private ROM and compiler required");
        try {
            const auto rom = Rom::open(path);
            auto project = Project::fromRom(rom);
            const int ronin = project.appendClass(22, "Ronin");
            QCOMPARE(project.appendClass(ronin, "Descendant"), 166);
            const QList<int> sources{22, 22, 11, 9, 57, 81, 90};
            for (int i = 2; i < sources.size(); ++i) {
                if (i == sources.size() - 1) {
                    const int unused = project.createClass("Temporary");
                    project.deleteCustomContent("classes", unused);
                }
                QCOMPARE(project.appendClass(sources[i], QString("Clone %1").arg(i)), 165 + i);
            }
            const auto check = [&](Project &p) {
                const auto classes = p.classData();
                p.loadTools();
                p.loadEncounters();
                const auto &affinity = p.tools()->leaderAffinity();
                const auto &talk = p.encounters()->persuasion();
                for (int i = 0; i < sources.size(); ++i) {
                    const int from = sources[i], to = 165 + i;
                    QCOMPARE(classes.entries()[to].fieldSpriteSlot, u8(rom.bytes(), 0x14e074 + from));
                    QCOMPARE(u8(classes.entries()[to].record, 6), u8(classes.entries()[from].record, 6));
                    QCOMPARE(classes.entries()[to].namedAlias, classes.entries()[from].namedAlias);
                    QCOMPARE(p.personalNames().assignment(to), p.personalNames().assignment(from));
                    QCOMPARE(affinity.groupFor(to), affinity.groupFor(from));
                    for (int group = 0; group < affinity.groups().size(); ++group)
                        QCOMPARE(affinity.strength(to, group), affinity.strength(from, group));
                    QCOMPARE(talk.groupFor(to), talk.groupFor(from));
                    for (int group = 0; group < talk.groups().size(); ++group)
                        QCOMPARE(talk.score(to, group), talk.score(from, group));
                }
            };
            check(project);
            auto customTalk = project.encounters()->persuasion();
            customTalk.addLeader(200);
            customTalk.copyClass(200, 201);
            const auto leaderGroups = customTalk.leaderGroups();
            QVERIFY(std::any_of(leaderGroups.cbegin(), leaderGroups.cend(), [](const auto &g) {
                return g.members.contains(200) && g.members.contains(201);
            }));
            auto manifest = project.manifest();
            auto saved = Project::fromRom(rom);
            saved.applyManifest(manifest);
            check(saved);
            auto additions = manifest["addedClasses"].toArray();
            for (int i = 0; i < additions.size(); ++i) {
                auto row = additions[i].toObject();
                row.remove("fieldSpriteSlot");
                row.remove("namedAlias");
                additions[i] = row;
            }
            manifest["addedClasses"] = additions;
            auto replacements = manifest["replacedClassAssets"].toObject();
            for (auto it = replacements.begin(); it != replacements.end(); ++it) {
                auto row = it.value().toObject();
                row.remove("fieldSpriteSlot");
                row.remove("namedAlias");
                it.value() = row;
            }
            manifest["replacedClassAssets"] = replacements;
            for (const auto key : {"personalNames", "tools", "encounters"}) manifest.remove(key);
            auto legacy = Project::fromRom(rom);
            legacy.applyManifest(manifest);
            check(legacy);
            QTemporaryDir work;
            const auto built = rebuild(saved, tools, work.path());
            QTemporaryDir output(QFileInfo(path).dir().filePath("Test ROMs/field-leader-XXXXXX"));
            QVERIFY(output.isValid());
            const auto file = output.filePath(QFileInfo(path).fileName());
            exportRom(saved, built, file);
            auto reopened = Project::fromRom(Rom::open(file));
            check(reopened);
            const auto placement = ClassPlacement::read(reopened.rom());
            QVERIFY(placement);
            QStringList args{QFINDTESTDATA("field-leader-mips.cjs"), path, file,
                             QString::number(placement->dataRomOffset),
                             QString::number(placement->layout.indexBase),
                             QString::number(placement->layout.end - placement->layout.indexBase)};
            for (int source : sources) args << QString::number(source);
            QProcess probe;
            probe.start("node", args);
            QVERIFY(probe.waitForFinished(30000));
            QVERIFY2(probe.exitCode() == 0, probe.readAllStandardError().constData());
            QCOMPARE(rebuild(reopened, tools, work.path()).image, built.image);
        } catch (const Error &e) { QFAIL(e.what()); }
    }
    void equipmentPolicyInheritance() {
        const auto path = qEnvironmentVariable("LORDLY_TEST_ROM"), tools = qEnvironmentVariable("LORDLY_N64_TOOLCHAIN");
        if (path.isEmpty() || tools.isEmpty()) QSKIP("Private ROM and compiler required");
        try {
            const auto rom = Rom::open(path);
            auto project = Project::fromRom(rom);
            const QList<int> templates{2, 57, 59, 63, 70};
            QJsonArray originals, clones;
            for (int source : templates) {
                originals << source; clones << project.appendClass(source, QString("Art %1").arg(source));
                QVERIFY(project.animationRoutes()->entry(clones.last().toInt()) == project.animationRoutes()->entry(source));
            }
            QVERIFY(project.animationRoutes()->hasVisualPolicies());
            const auto preview = [&](Project &p) {
                const auto data = p.bodyAnimationData();
                for (int i = 0; i < templates.size(); ++i) for (int flags = 0; flags < 4; ++flags) {
                    const auto before = ActorArt::loadBody(rom, templates[i], templates[i], flags >> 1, flags & 1),
                               after = ActorArt::loadBody(p.rom(), clones[i].toInt(), clones[i].toInt(), flags >> 1, flags & 1, data);
                    for (int item : {0, 1, 20, 63, 277}) for (int sepia : {0, 1}) {
                        const auto a = before.bodyFrame(rom, 0, {quint16(item), quint8(3)}, sepia),
                                   b = after.bodyFrame(p.rom(), 0, {quint16(item), quint8(3)}, sepia);
                        QCOMPARE(b.size(), a.size());
                        for (int layer = 0; layer < a.size(); ++layer) {
                            QCOMPARE(b[layer].pixels.image.rgba, a[layer].pixels.image.rgba);
                            QCOMPARE(b[layer].metadata.origin, a[layer].metadata.origin);
                        }
                    }
                }
            };
            preview(project);
            QTemporaryDir work; project.saveFolder(work.filePath("project"));
            auto restored = Project::fromRom(rom); restored.applyManifest(Project::readProject(work.filePath("project")));
            QCOMPARE(restored.animationRoutes()->json(), project.animationRoutes()->json());
            const auto built = rebuild(project, tools, work.path());
            QTemporaryDir candidates(QFileInfo(path).dir().filePath("Test ROMs/native-visual-policies-XXXXXX"));
            QVERIFY(candidates.isValid()); candidates.setAutoRemove(false);
            const auto output = candidates.filePath(QFileInfo(path).fileName()); exportRom(project, built, output);
            auto reopened = Project::fromRom(Rom::open(output)); preview(reopened);
            QCOMPARE(reopened.bodyAnimationData()->routes().visualPolicies(), project.animationRoutes()->visualPolicies());
            QCOMPARE(rebuild(reopened, tools, work.path()).image, built.image);
            for (const auto &block : BodyVisualPolicyImage::owners(false)) {
                QCOMPARE(built.image.mid(block["start"].toInt() - 4, 4), rom.bytes().mid(block["start"].toInt() - 4, 4));
                QCOMPARE(built.image.mid(block["start"].toInt() + block["size"].toInt(), 4), rom.bytes().mid(block["start"].toInt() + block["size"].toInt(), 4));
                auto corrupt = built.image; corrupt[block["start"].toInt()] ^= 1;
                auto bad = Project::fromRom(Rom::fromBytes(corrupt));
                QVERIFY_THROWS_EXCEPTION(Error, bad.loadAnimationRoutes());
            }
            const auto machine = [&](const QString &file, const QJsonArray &sources, const QString &name,
                                     const std::optional<LinkedLayout> &layout = std::nullopt) {
                const auto current = Rom::open(file);
                QJsonObject input{{"sources", sources}, {"items", QJsonArray{0,1,20,63,277}},
                    {"prepare", true}, {"warm", false}, {"key", double(AnimationRoutes::resourceKey(current))}};
                if (const auto placement = ClassPlacement::read(current)) {
                    input["classAddress"] = double(placement->layout.indexBase);
                    input["classOffset"] = double(placement->dataRomOffset);
                    input["classSize"] = double(placement->layout.end - placement->layout.indexBase);
                }
                if (layout) {
                    if (layout->scopes.contains("ovl_10")) {
                        const auto &s = layout->scopes.value("ovl_10");
                        input["ovl10"] = QJsonObject{{"vram", double(s.start)},
                                                     {"romStart", double(s.romStart)},
                                                     {"romEnd", double(s.romEnd)}};
                    }
                    if (layout->overflow.romStart && layout->overflow.romEnd > layout->overflow.romStart) {
                        input["overflow"] = QJsonObject{{"ramBase", double(layout->overflow.ramBase)},
                                                        {"romStart", double(layout->overflow.romStart)},
                                                        {"romEnd", double(layout->overflow.romEnd)}};
                    }
                    QJsonObject syms;
                    for (const auto &sym : layout->symbols) {
                        if (sym.retailVram && (sym.scope == "ovl_10" || sym.vram != sym.retailVram))
                            syms[QString::number(sym.retailVram)] = double(sym.vram);
                    }
                    input["symbols"] = syms;
                }
                const auto config = work.filePath(name + "-input.json"), result = work.filePath(name + ".json");
                atomicWrite(config, QJsonDocument(input).toJson());
                QProcess process; process.setProcessChannelMode(QProcess::MergedChannels);
                process.start("node", {QFINDTESTDATA("body-images-mips.cjs"), file, result, config});
                if (!process.waitForFinished(60000) || process.exitCode()) throw Error(QString::fromLocal8Bit(process.readAll()));
                qInfo().noquote() << process.readAll();
                QFile bytes(result); if (!bytes.open(QIODevice::ReadOnly)) throw Error("Missing image policy fixture");
                auto doc = QJsonDocument::fromJson(bytes.readAll()).object();
                auto rows = doc["rows"].toArray(), prepared = doc["prepared"].toArray();
                const auto normalized = [&](const QJsonValue &value) -> QJsonValue {
                    for (int i = 0; i < sources.size(); ++i) if (sources[i] == value) return originals[i];
                    throw Error("Unexpected fixture source class");
                };
                for (int i = 0; i < rows.size(); ++i) {
                    auto row = rows[i].toObject(); row["source"] = normalized(row["source"]); row["owner"] = normalized(row["owner"]); rows[i] = row;
                }
                for (int i = 0; i < prepared.size(); ++i) {
                    auto row = prepared[i].toArray(); row[0] = normalized(row[0]); prepared[i] = row;
                }
                doc["rows"] = rows; doc["prepared"] = prepared; return doc;
            };
            const auto expected = machine(path, originals, "original");
            QCOMPARE(machine(output, clones, "rebuilt"), expected);
            // Adding private mappings moves the policy table relative to handles.
            auto copies = *reopened.animationSequences(); copies.create(10, 0, *reopened.animationRoutes());
            reopened.setAnimationSequences(copies.json()); reopened.assignPrivateAttack(10, 0, 4, false, 40);
            const auto coexist = rebuild(reopened, tools, work.path());
            QVERIFY(QDir(candidates.path()).mkpath("mapped"));
            const auto mapped = candidates.filePath("mapped/" + QFileInfo(path).fileName());
            exportRom(reopened, coexist, mapped);
            QCOMPARE(machine(mapped, clones, "mapped", coexist.linkedLayout), expected);
            auto last = Project::fromRom(Rom::open(mapped));
            QCOMPARE(rebuild(last, tools, work.path()).image, coexist.image);
            qInfo().noquote() << "Visual policy candidate:" << output;
        } catch (const Error &e) { QFAIL(e.what()); }
    }
    void linkedClassInheritance() {
        const auto path = qEnvironmentVariable("LORDLY_TEST_ROM"), tools = qEnvironmentVariable("LORDLY_N64_TOOLCHAIN");
        if (path.isEmpty() || tools.isEmpty()) QSKIP("Private ROM and compiler required");
        try {
            const auto rom = Rom::open(path);
            auto project = Project::fromRom(rom);
            QMap<int, int> owners;
            for (int source : {10, 25, 123}) {
                const int id = project.appendClass(source, QString("Linked %1").arg(source));
                owners[id] = source;
                QCOMPARE(u8(project.record(Table::Classes, id).bytes, 69), quint8(source));
            }
            const int inherited = project.appendClass(165, "Linked descendant");
            owners[inherited] = 10;
            QCOMPARE(u8(project.record(Table::Classes, inherited).bytes, 69), quint8(10));
            // User-selected owner values are inherited as supplied.
            auto edited = project.record(Table::Classes, 10).bytes; put8(edited, 69, 3);
            project.replaceBytes(Table::Classes, 10, edited);
            const int explicitOwner = project.appendClass(10, "Edited owner");
            QCOMPARE(u8(project.record(Table::Classes, explicitOwner).bytes, 69), quint8(3));
            const auto check = [&](Project &p) {
                const auto data = p.bodyAnimationData();
                for (auto it = owners.cbegin(); it != owners.cend(); ++it) {
                    const int id = it.key(), owner = it.value();
                    QCOMPARE(u8(p.record(Table::Classes, id).bytes, 69), quint8(owner));
                    for (int flags = 0; flags < 4; ++flags)
                        QCOMPARE(ActorArt::loadBody(p.rom(), id, owner, flags >> 1, flags & 1, data).bodyHandle(),
                                 data->routes().row(id)[flags]);
                    QVector<QByteArray> rows(20, QByteArray(248, 0));
                    put32(rows[3], 0x48, id); put32(rows[3], 0x4c, owner); put16(rows[3], 0x36, 1);
                    SceneActors scene(p.rom(), 2, 0x3c, {}, data); scene.supplyBodyRows(rows);
                    for (int slot : {4, 8}) {
                        QByteArray actor(336, 0);
                        put32(actor, 0xe4, slot); put32(actor, 0xe8, id); put32(actor, 0xec, owner);
                        put8(actor, 0x13d, 1);
                        put8(actor, 0x147, 3); put8(actor, 0x149, slot == 8 ? 1 : 0);
                        put32(actor, 0x130, 0x3f800000); scene.supplyActor(slot, actor);
                    }
                    scene.selectBody({4, id, owner, 40, 0, 0, 0, 0, 0x3c});
                    QCOMPARE(u16(scene.actor(4)->record(), 0x138), quint16(40));
                    QCOMPARE(u16(scene.actor(8)->record(), 0x138), quint16(90));
                    QCOMPARE(scene.bodyRegistrations().size(), 2);
                }
            };
            check(project);
            QTemporaryDir work;
            project.saveFolder(work.filePath("project"));
            auto restored = Project::fromRom(rom); restored.applyManifest(Project::readProject(work.filePath("project")));
            check(restored);
            const auto built = rebuild(project, tools, work.path());
            QTemporaryDir candidates(QFileInfo(path).dir().filePath("Test ROMs/native-linked-class-clones-XXXXXX"));
            QVERIFY(candidates.isValid()); candidates.setAutoRemove(false);
            const auto output = candidates.filePath(QFileInfo(path).fileName());
            exportRom(project, built, output);
            auto reopened = Project::fromRom(Rom::open(output)); check(reopened);
            QCOMPARE(rebuild(reopened, tools, work.path()).image, built.image);
            const int later = reopened.appendClass(inherited, "Later descendant");
            QCOMPARE(u8(reopened.record(Table::Classes, later).bytes, 69), quint8(10));
            qInfo().noquote() << "Linked class inheritance candidate:" << output;
        } catch (const Error &e) { QFAIL(e.what()); }
    }
    void inheritanceAndLegacyProjects() {
        try {
            const auto path = qEnvironmentVariable("LORDLY_TEST_ROM");
            if (path.isEmpty())
                QSKIP("Private ROM required");
            const auto rom = Rom::open(path);
            const auto original = AnimationRoutes::load(rom);
            QCOMPARE(original.rowCount(), 172);
            QCOMPARE(original.decodedResource().size(), 11008);
            auto project = Project::fromRom(rom);
            QCOMPARE(project.appendClass(2, "New fighter"), 165);
            QVERIFY(project.animationRoutes());
            QVERIFY(project.animationRoutes()->entry(165) == original.entry(2));
            // Older project documents carried protected template records but no animation model.
            auto older = project.manifest();
            older.remove("animationRoutes");
            auto migrated = Project::fromRom(rom);
            migrated.applyManifest(older);
            QVERIFY(migrated.animationRoutes()->entry(165) == original.entry(2));
            QVERIFY(migrated.animationRoutes()->pending().isEmpty());
            // An edited template with no exact source match is retained for explicit assignment.
            auto additions = older["addedClasses"].toArray();
            auto row = additions[0].toObject();
            auto bytes = QByteArray::fromHex(row["record"].toString().toLatin1());
            put16(bytes, 8, 3333);
            row["record"] = QString::fromLatin1(bytes.toHex());
            additions[0] = row;
            older["addedClasses"] = additions;
            migrated = Project::fromRom(rom);
            migrated.applyManifest(older);
            QVERIFY(migrated.animationRoutes()->pending().contains(165));
            QVERIFY_THROWS_EXCEPTION(Error, migrated.animationRoutes()->decodedResource());
            auto resolved = *migrated.animationRoutes();
            resolved.setEntry(165, original.entry(2));
            migrated.setAnimationRoutes(resolved.json());
            QVERIFY(migrated.animationRoutes()->pending().isEmpty());
            auto next = *project.animationRoutes();
            next.setEntry(165, original.entry(3));
            project.setAnimationRoutes(next.json());
            QCOMPARE(project.appendClass(165, "Inherited knight"), 166);
            QVERIFY(project.animationRoutes()->entry(166) == original.entry(3));
            QTemporaryDir work;
            project.saveFolder(work.filePath("folder"));
            project.saveArchive(work.filePath("project.lcpack"));
            for (const auto &file : {work.filePath("folder"), work.filePath("project.lcpack")}) {
                auto reopened = Project::fromRom(rom);
                reopened.applyManifest(Project::readProject(file));
                QCOMPARE(reopened.animationRoutes()->json(), project.animationRoutes()->json());
            }
            auto bad = original.row(1);
            bad[0] = 0;
            QVERIFY_THROWS_EXCEPTION(Error, next.setRow(165, bad));
            QVERIFY_THROWS_EXCEPTION(Error, next.setRow(256, original.row(1)));
        } catch (const Error &e) {
            QFAIL(e.what());
        }
    }
    void expandedSourceExportAndReopen() {
        try {
            const auto path = qEnvironmentVariable("LORDLY_TEST_ROM"),
                       tools = qEnvironmentVariable("LORDLY_N64_TOOLCHAIN");
            if (path.isEmpty() || tools.isEmpty())
                QSKIP("Private ROM/compiler required");
            const auto rom = Rom::open(path);
            const auto original = AnimationRoutes::load(rom);
            auto project = Project::fromRom(rom);
            for (int id = 165; id <= 173; ++id)
                QCOMPARE(project.appendClass(2, QString("Fighter %1").arg(id)), id);
            QCOMPARE(project.animationRoutes()->rowCount(), 174);
            auto intended = *project.animationRoutes();
            intended.setEntry(166, original.entry(3));
            project.setAnimationRoutes(intended.json());
            const auto decoded = intended.decodedResource();
            auto prefix = decoded.left(original.decodedResource().size());
            prefix.replace(0, 36, original.decodedResource().left(36));
            QCOMPARE(prefix, original.decodedResource());
            for (int header = 0; header < 18; ++header)
                if (!QSet<int>{0, 1, 3, 7, 8, 15}.contains(header))
                    QCOMPARE(u16(decoded, header * 2), u16(original.decodedResource(), header * 2));
            QCOMPARE(u16(decoded, 30), decoded.size());
            for (int id = 0; id < 165; ++id)
                QCOMPARE(intended.row(id), original.row(id));
            QTemporaryDir work;
            const auto built = rebuild(project, tools, work.path());
            const auto output = Rom::fromBytes(built.image);
            const auto actual = AnimationRoutes::load(output);
            QCOMPARE(actual.rowCount(), 174);
            QCOMPARE(actual.decodedResource(), decoded);
            for (int id = 0; id < 174; ++id)
                QVERIFY(actual.entry(id) == intended.entry(id));
            const SceneActors beforeActors(rom, 0, 0), afterActors(output, 0, 0);
            for (int id = 165; id <= 173; ++id)
                for (int direction = 0; direction < 2; ++direction)
                    QCOMPARE(
                        afterActors.bodySpeed(id, id, direction),
                        beforeActors.bodySpeed(id == 166 ? 3 : 2, id == 166 ? 3 : 2, direction));
            for (int selector = 0; selector < 80; ++selector) {
                const auto before = StagePlacements::load(rom, selector),
                           after = StagePlacements::load(output, selector);
                QCOMPARE(after.orthographic().size(), before.orthographic().size());
                QCOMPARE(after.perspective().size(), before.perspective().size());
                for (int i = 0; i < before.orthographic().size(); ++i)
                    QCOMPARE(after.orthographic()[i].source, before.orthographic()[i].source);
                for (int i = 0; i < before.perspective().size(); ++i)
                    QCOMPARE(after.perspective()[i].source, before.perspective()[i].source);
            }
            QCOMPARE(ClassData::load(output).entries().size(), 174);
            for (int id = 165; id <= 173; ++id)
                for (int flag = 0; flag < 4; ++flag) {
                    const auto body = ActorArt::loadBody(output, id, id, flag / 2, flag % 2);
                    QCOMPARE(body.bodyHandle(), intended.row(id)[flag]);
                }
            for (const auto &[hi, lo] : AnimationRoutes::sites()) {
                QCOMPARE(u32(built.image, hi) & 0xffff0000U, u32(rom.bytes(), hi) & 0xffff0000U);
                QCOMPARE(u32(built.image, lo) & 0xffff0000U, u32(rom.bytes(), lo) & 0xffff0000U);
                const auto key =
                    ((u32(built.image, hi) & 65535) << 16) | (u32(built.image, lo) & 65535);
                QCOMPARE(key, AnimationRoutes::resourceKey(output));
                QCOMPARE(u32(built.image, key + AnimationRoutes::resourceBase),
                         quint32(decoded.size()));
            }
            auto checksum = built.image;
            Rom::updateChecksum(checksum);
            QCOMPARE(checksum, built.image);
            QTemporaryDir candidates(
                QFileInfo(path).dir().filePath("Test ROMs/native-animation-routes-XXXXXX"));
            QVERIFY(candidates.isValid());
            candidates.setAutoRemove(false);
            const auto candidate = candidates.filePath(QFileInfo(path).fileName());
            exportRom(project, built, candidate);
            qInfo().noquote() << "Animation routes candidate:" << candidate;
            QCOMPARE(AnimationRoutes::load(Rom::open(candidate)).decodedResource(), decoded);
            const auto placement = ClassPlacement::read(output);
            QVERIFY(placement.has_value());
            QJsonArray entries;
            const auto classes = ClassData::load(output);
            for (int id = 0; id < 174; ++id) {
                const auto expected = intended.entry(id);
                entries << QJsonObject{
                    {"family", u8(classes.entries()[id].record, 69)},
                    {"selectors", QString::fromLatin1(expected.selectors.toHex())}};
            }
            QFile fixture(work.filePath("animation-routes.json"));
            QVERIFY(fixture.open(QIODevice::WriteOnly));
            fixture.write(
                QJsonDocument(QJsonObject{{"rom", candidate},
                                          {"originalRom", path},
                                          {"resource", QString::fromLatin1(decoded.toHex())},
                                          {"key", double(AnimationRoutes::resourceKey(output))},
                                          {"classAddress", double(placement->layout.indexBase)},
                                          {"classOffset", double(placement->dataRomOffset)},
                                          {"classSize", double(placement->layout.end -
                                                               placement->layout.indexBase)},
                                          {"entries", entries}})
                    .toJson());
            fixture.close();
            QProcess reference;
            reference.start("node",
                            {QFINDTESTDATA("animation-routes-mips.cjs"), fixture.fileName()});
            QVERIFY(reference.waitForFinished(120000));
            QVERIFY2(reference.exitCode() == 0, reference.readAllStandardError().constData());
            qInfo().noquote() << reference.readAllStandardOutput();
            auto reopened = Project::fromRom(output);
            QCOMPARE(rebuild(reopened, tools, work.path()).image, built.image);
            QCOMPARE(reopened.appendClass(166, "Later knight"), 174);
            QVERIFY(reopened.animationRoutes()->entry(174) == original.entry(3));
            const auto second = rebuild(reopened, tools, work.path());
            const auto secondRom = Rom::fromBytes(second.image);
            const auto secondRoutes = AnimationRoutes::load(secondRom);
            QCOMPARE(secondRoutes.rowCount(), 175);
            QVERIFY(secondRoutes.entry(174) == original.entry(3));
            QCOMPARE(ClassData::load(secondRom).entries().size(), 175);
            QCOMPARE(ActorArt::loadBody(secondRom, 174, 174, 1, 1).bodyHandle(),
                     original.row(3)[3]);
            auto preserved = secondRoutes.decodedResource().left(original.decodedResource().size());
            preserved.replace(0, 36, original.decodedResource().left(36));
            QCOMPARE(preserved, original.decodedResource());
            // The one-byte class domain can use row255 without shifting unrelated sections.
            auto largest = secondRoutes;
            largest.setEntry(255, original.entry(2));
            const QMap<int, QByteArray> consumers{{0x6e810, second.image.mid(0x6e810, 152)},
                                                    {0x1b902c, second.image.mid(0x1b902c, 244)}};
            const auto maximum = largest.rebuild(secondRom, largest.decodedResource(), consumers);
            const auto maxRoutes = AnimationRoutes::load(Rom::fromBytes(maximum));
            QCOMPARE(maxRoutes.rowCount(), 256);
            QVERIFY(maxRoutes.entry(255) == original.entry(2));
            const auto oldOffset = u32(second.image, AnimationRoutes::descriptorOffset + 12),
                       oldSize = u32(second.image, AnimationRoutes::descriptorOffset + 16);
            auto foreign = second.image + QByteArray(4096, char(0x35));
            const auto foreignRom = Rom::fromBytes(foreign);
            auto around = AnimationRoutes::load(foreignRom);
            around.setEntry(255, original.entry(3));
            const auto moved = around.rebuild(foreignRom, around.decodedResource(), consumers);
            QVERIFY(u32(moved, AnimationRoutes::descriptorOffset + 12) >= quint32(foreign.size()));
            QCOMPARE(moved.mid(second.image.size(), 4096), QByteArray(4096, char(0x35)));
            QCOMPARE(moved.mid(oldOffset, oldSize), QByteArray(oldSize, char(-1)));
            auto corrupt = second.image;
            corrupt[oldOffset + 40] ^= 1;
            QVERIFY_THROWS_EXCEPTION(Error, AnimationRoutes::load(Rom::fromBytes(corrupt)));
            corrupt = second.image;
            put32(corrupt, AnimationRoutes::sites()[1].second,
                  u32(corrupt, AnimationRoutes::sites()[1].second) ^ 2);
            QVERIFY_THROWS_EXCEPTION(Error, AnimationRoutes::load(Rom::fromBytes(corrupt)));
        } catch (const Error &e) {
            QFAIL(e.what());
        }
    }
};
QTEST_GUILESS_MAIN(AnimationRoutesTests)
#include "animation_routes_tests.moc"
