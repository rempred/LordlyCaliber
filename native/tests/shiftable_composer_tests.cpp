#include "engine/bugfix_pack.h"
#include "engine/capacity_placement.h"
#include "engine/high_attack.h"
#include "engine/icon_artwork.h"
#include "engine/movement_runtime.h"
#include "engine/movement_types.h"
#include "engine/portal_spawner.h"
#include "engine/project.h"
#include "engine/project_references.h"
#include "engine/rom.h"
#include "engine/scenario_seeder.h"
#include "engine/shiftable_manifest.h"
#include "engine/shop_runtime.h"
#include "engine/shops.h"
#include "rebuild/bugfix_transforms.h"
#include "rebuild/elf_linker.h"
#include "rebuild/rebuild_pipeline.h"
#include "rebuild/shiftable_composer.h"
#include "rebuild/shiftable_internal.h"
#include "rebuild/shiftable_linker.h"
#include "rebuild/shiftable_wave_a.h"
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QProcess>
#include <QScopeGuard>
#include <QTemporaryDir>
#include <QtTest>
#include <exception>

using namespace lordly;

namespace {
template <class T> void checked(T test) {
    try {
        test();
    } catch (const std::exception &e) {
        QFAIL(e.what());
    }
}
} // namespace

class ShiftableComposerTests final : public QObject {
    Q_OBJECT
    QByteArray retail;
    QString romPath = qEnvironmentVariable("LORDLY_TEST_ROM");
    QString tools = qEnvironmentVariable("LORDLY_N64_TOOLCHAIN");
    QTemporaryDir cache;
    QByteArray oldCache = qgetenv("LORDLY_COMPILER_CACHE_DIR");
    QByteArray disabled = qgetenv("LORDLY_DISABLE_COMPILER_CACHE");

  private slots:
    void initTestCase() {
        if (tools.isEmpty() || romPath.isEmpty())
            QSKIP("Private US Rev 0 ROM and bundled KMC tools required");
        QVERIFY(cache.isValid());
        qputenv("LORDLY_COMPILER_CACHE_DIR", cache.path().toUtf8());
        qunsetenv("LORDLY_DISABLE_COMPILER_CACHE");
        retail = Rom::open(romPath).bytes();
    }
    void cleanupTestCase() {
        qputenv("LORDLY_COMPILER_CACHE_DIR", oldCache);
        qputenv("LORDLY_DISABLE_COMPILER_CACHE", disabled);
    }

    void layeringPreSliceAndFailClosed() {
        checked([&] {
            // Two distinct anchored transforms on the same function in different layers compose cleanly.
            ShiftableComposer composer;
            const QString unit = "src/overlays/descriptor_07/stage_unit_fatigue_and_recovery.c";
            ShiftableSourceContribution bugfix;
            bugfix.sourceId = "bugfix:test_fatigue";
            bugfix.unitPath = unit;
            bugfix.symbol = "stage_unit_tick_fatigue";
            bugfix.layer = ShiftableSourceContribution::Layer::Bugfix;
            bugfix.kind = ShiftableSourceContribution::Kind::AnchoredTransform;
            bugfix.transforms = {{"step = 2;", "step = 2; /* bugfix layer */"}};
            composer.add(bugfix);

            ShiftableSourceContribution builtin;
            builtin.sourceId = "builtin:rule:fatigue";
            builtin.unitPath = unit;
            builtin.symbol = "stage_unit_tick_fatigue";
            builtin.layer = ShiftableSourceContribution::Layer::BuiltinFeature;
            builtin.kind = ShiftableSourceContribution::Kind::AnchoredTransform;
            builtin.transforms = {{"if (record->half_b6 > 180) {\n        record->half_b6 -= 180;",
                                   "if (record->half_b6 > 90) {\n        record->half_b6 -= 90;", true}};
            composer.add(builtin);

            ShiftableSourceContribution appendixA;
            appendixA.sourceId = "builtin:z_second";
            appendixA.unitPath = unit;
            appendixA.layer = ShiftableSourceContribution::Layer::BuiltinFeature;
            appendixA.kind = ShiftableSourceContribution::Kind::UnitAppendix;
            appendixA.replacement = "static const int lc_b = 2;";
            composer.add(appendixA);

            ShiftableSourceContribution appendixB;
            appendixB.sourceId = "builtin:a_first";
            appendixB.unitPath = unit;
            appendixB.layer = ShiftableSourceContribution::Layer::BuiltinFeature;
            appendixB.kind = ShiftableSourceContribution::Kind::UnitAppendix;
            appendixB.replacement = "static const int lc_a = 1;";
            composer.add(appendixB);

            const auto composed = composer.compose();
            QCOMPARE(composed.size(), 1);
            QVERIFY(composed[0].source.contains("step = 2; /* bugfix layer */"));
            QVERIFY(composed[0].source.contains("if (record->half_b6 > 90)"));
            QVERIFY(composed[0].source.indexOf("lc_a = 1;") < composed[0].source.indexOf("lc_b = 2;"));

            // Fail closed when BodyReplace tries to clobber a function with an active lower-layer edit.
            ShiftableSourceContribution clobber;
            clobber.sourceId = "user:clobber";
            clobber.unitPath = unit;
            clobber.symbol = "stage_unit_tick_fatigue";
            clobber.layer = ShiftableSourceContribution::Layer::UserPatch;
            clobber.kind = ShiftableSourceContribution::Kind::BodyReplace;
            clobber.replacement = "{ return -1; }";
            composer.add(clobber);
            QVERIFY_THROWS_EXCEPTION(Error, composer.compose());
        });
    }

    void auxiliaryInPlaceFitOvl18AndBootLoader() {
        checked([&] {
            // ovl_18's tutorial_text_panels_and_screen_fades.c has hasAuxiliaries == true.
            // Previously Elf::fit() rejected it unconditionally and full-relink failed with slab overlap.
            const QString ovl18Unit = "src/overlays/descriptor_18/tutorial_text_panels_and_screen_fades.c";
            QVERIFY(shift::catalog().units.value(ovl18Unit)["hasAuxiliaries"].toBool());
            QVERIFY(shift::catalog().inPlaceSlots.value(ovl18Unit).contains(".rodata"));

            ShiftableComposer composer;
            ShiftableSourceContribution edit;
            edit.sourceId = "test:ovl18_aux_noop";
            edit.unitPath = ovl18Unit;
            edit.layer = ShiftableSourceContribution::Layer::Bugfix;
            edit.kind = ShiftableSourceContribution::Kind::AnchoredTransform;
            edit.transforms = {{"/*", "/* aux-in-place-verified"}};
            // Use an actual harmless expression edit inside one function so compiled bytes fit in-place
            const auto original = readBuildFile(":/game/accepted/library/" + ovl18Unit);
            QVERIFY(!original.isEmpty());
            ShiftableOverride ov{ovl18Unit, original, sha256(original), {}};
            auto image = retail;
            int progressCalls = 0;
            const auto res = ShiftableLinker(tools).link(
                retail, image, {ov}, {}, true,
                [&](const QString &, int, int) { ++progressCalls; });
            QCOMPARE(res.layout.scopes.value("ovl_18").mode, QString("in-place"));
            QCOMPARE(res.movedSymbolCounts.value("ovl_18"), 0);
            QVERIFY(progressCalls > 0);
            QCOMPARE(image, retail);

            // Also verify 00040e80 auxiliary TU story_event_interpreter.c links in-place cleanly,
            // while inventory_and_roster.c (whose .ro0 precedes global g_resident_names) safely
            // withholds .rodata from inPlaceSlots so g_resident_names is never displaced.
            QVERIFY(!shift::catalog().inPlaceSlots.value("src/engine/inventory_and_roster.c").contains(".rodata"));
            const QString bootAux = "src/engine/story_event_interpreter.c";
            QVERIFY(shift::catalog().units.value(bootAux)["hasAuxiliaries"].toBool());
            QVERIFY(shift::catalog().inPlaceSlots.value(bootAux).contains(".rodata"));
            const auto bootOrig = readBuildFile(":/game/accepted/library/" + bootAux);
            auto image2 = retail;
            const auto res2 = ShiftableLinker(tools).link(
                retail, image2, {{bootAux, bootOrig, sha256(bootOrig), {}}}, {}, true);
            QCOMPARE(res2.layout.scopes.value("slab:cold-boot-loader-00040e80").mode, QString("in-place"));
            QCOMPARE(res2.movedSymbolCounts.value("slab:cold-boot-loader-00040e80"), 0);
            QCOMPARE(image2, retail);
        });
    }

    void manifestRoundTripAndUntouchedByteIdentical() {
        checked([&] {
            // Untouched export must remain 100% byte-identical to retail (no LCBF0001).
            auto project = Project::fromRom(Rom::open(romPath));
            QTemporaryDir work;
            QVERIFY(work.isValid());
            const auto cleanBuild = rebuild(project, tools, work.path());
            QCOMPARE(cleanBuild.image, retail);
            QVERIFY(!ShiftableManifest::read(Rom::fromBytes(cleanBuild.image)).has_value());

            // Manifest inline write + readback + removal restores exact retail bytes.
            auto image = retail;
            ShiftableManifest m;
            m.bugfixes = {"petrified_withdraw_softlock", "equipment_str_growth"};
            m.gameRules["fatigueRate"] = 200;
            m.experiencePercent = 150;
            m.displayAlignment = true;
            m.shiftedScopes = {"ovl_07", "ovl_09"};
            m.structuralLayoutSha256 = QByteArray(32, char(0x5a));
            ShiftableManifest::write(image, m);
            QCOMPARE(image.size(), retail.size()); // Compressed inline inside 0x27C5C00..0x27C6000
            const auto readBack = ShiftableManifest::read(Rom::fromBytes(image));
            QVERIFY(readBack.has_value());
            QCOMPARE(readBack->bugfixes, m.bugfixes);
            QCOMPARE(readBack->gameRules, m.gameRules);
            QCOMPARE(readBack->experiencePercent, m.experiencePercent);
            QCOMPARE(readBack->displayAlignment, m.displayAlignment);
            QCOMPARE(readBack->shiftedScopes, m.shiftedScopes);
            QCOMPARE(readBack->structuralLayoutSha256, m.structuralLayoutSha256);

            ShiftableManifest::remove(image);
            QCOMPARE(image, retail);
        });
    }

    void waveCWaveAAndUserPatchComposition() {
        checked([&] {
            // Combine:
            // 1. Wave C class-runtime (renaming Knight -> triggers 24-scope class relocation)
            // 2. Chaos Frame Counter (verifies lc_roster_owner 0x801F1550 no longer blocks ovl_07!)
            // 3. Wave A rules in ovl_07 (fatigueRate = 200, reserveXp = 25) + ovl_09 (display-alignment)
            // 4. User shiftable patch in ovl_07 (triggers full ShiftableComposer + ShiftableLinker + LCBF0001)
            auto project = Project::fromRom(Rom::open(romPath));
            project.setClassNameBytes(5, encodeClassName("Paladin"));
            project.loadTools();
            auto settings = project.tools()->json();
            settings["chaosFrameCounter"] = true;
            settings["squadMenuAlignment"] = true;
            auto rules = settings["gameRules"].toObject();
            rules["fatigueRate"] = 200;
            rules["reserveXp"] = 25;
            settings["gameRules"] = rules;
            project.setTools(settings);

            // Add a benign shiftable user patch in ovl_07 and ovl_09 to exercise multi-scope composition.
            const QString ovl07Unit = "src/overlays/descriptor_07/stage_unit_fatigue_and_recovery.c";
            const auto ovl07Orig = readBuildFile(":/game/accepted/library/" + ovl07Unit);
            const auto ovl07Meta = shift::catalog().units.value(ovl07Unit);
            const auto span07 = ovl07Meta["functionBodies"].toObject()["stage_unit_is_at_liberated_site"].toObject();
            const auto body07 = ovl07Orig.mid(span07["start"].toInt(),
                                              span07["endExclusive"].toInt() - span07["start"].toInt());

            const QString ovl09Unit = "src/overlays/descriptor_09/stage_map_unit_and_site_selection.c";
            const auto ovl09Orig = readBuildFile(":/game/accepted/library/" + ovl09Unit);
            const auto ovl09Meta = shift::catalog().units.value(ovl09Unit);
            const auto span09 = ovl09Meta["functionBodies"].toObject()["stage_map_draw_unit_and_site_selection"].toObject();
            QByteArray body09 = ovl09Orig.mid(span09["start"].toInt(),
                                              span09["endExclusive"].toInt() - span09["start"].toInt());
            // Keep ovl_09 edit strictly anchored-compatible by targeting a sibling function in ovl_09 instead
            QString sibling09;
            for (auto it = ovl09Meta["functionBodies"].toObject().begin();
                 it != ovl09Meta["functionBodies"].toObject().end(); ++it) {
                if (it.key() != "stage_map_draw_unit_and_site_selection") {
                    sibling09 = it.key();
                    const auto sp = it.value().toObject();
                    body09 = ovl09Orig.mid(sp["start"].toInt(), sp["endExclusive"].toInt() - sp["start"].toInt());
                    break;
                }
            }
            QVERIFY(!sibling09.isEmpty());

            QJsonArray patches;
            patches.append(QJsonObject{
                {"id", "test_ovl07_shift"},
                {"language", "c"},
                {"owner", "stage_unit_is_at_liberated_site"},
                {"shiftable", true},
                {"expectedSourceSha256", QString::fromLatin1(sha256(ovl07Orig))},
                {"source", QString::fromUtf8(body07)},
                {"enabled", true},
            });
            patches.append(QJsonObject{
                {"id", "test_ovl09_shift"},
                {"language", "c"},
                {"owner", sibling09},
                {"shiftable", true},
                {"expectedSourceSha256", QString::fromLatin1(sha256(ovl09Orig))},
                {"source", QString::fromUtf8(body09)},
                {"enabled", true},
            });
            project.setCodePatches(patches);

            QTemporaryDir work;
            QVERIFY(work.isValid());
            const auto built = rebuild(project, tools, work.path());
            QVERIFY(built.linkedLayout.has_value());
            validateShiftedRomImage(built.image, *built.linkedLayout);

            const auto manifest = ShiftableManifest::read(Rom::fromBytes(built.image));
            QVERIFY(manifest.has_value());
            QCOMPARE(manifest->gameRules["fatigueRate"].toInt(), 200);
            QCOMPARE(manifest->gameRules["reserveXp"].toInt(), 25);
            QCOMPARE(manifest->displayAlignment, std::optional<bool>(true));
            QCOMPARE(manifest->structuralLayoutSha256, ShiftableManifest::structuralLayoutHash(*built.linkedLayout));

            // Reopen the exported ROM and verify tools, rules, class rename, and 4 MiB shiftable payloads.
            auto reopened = Project::fromRom(Rom::fromBytes(built.image));
            QCOMPARE(reopened.record(Table::Classes, 5).name, QString("Paladin"));
            reopened.loadTools();
            QVERIFY(reopened.tools()->chaosCounter().enabled());
            QVERIFY(reopened.tools()->displayTool(ToolLabel::Alignment).enabled());
            QCOMPARE(reopened.tools()->gameRules().value("fatigueRate"), 200);
            QCOMPARE(reopened.tools()->gameRules().value("reserveXp"), 25);
            QCOMPARE(manifest->chaosCounter, std::optional<bool>(true));
            // Reserve XP, Chaos Frame, and Show Alignment no longer write legacy 8 MiB caves.
            QCOMPARE(built.image.mid(0x27C1000, 4096), QByteArray(4096, char(-1)));
            QCOMPARE(built.image.mid(0x27C3000, 4096), QByteArray(4096, char(-1)));
            QCOMPARE(built.image.mid(0x27C6000, 4096), QByteArray(4096, char(-1)));
        });
    }

    void bugfixPackAll88CompileLinkAndReopen() {
        checked([&] {
            auto project = Project::fromRom(Rom::open(romPath));
            project.loadTools();
            QCOMPARE(BugfixPack::catalog().size(), 88);
            QCOMPARE(BugfixPack::corePresetIds().size(), 24);
            QCOMPARE(BugfixPack::recommendedPresetIds().size(), 81);

            QJsonArray allIds;
            for (const auto &d : BugfixPack::catalog())
                allIds.append(d.id);
            auto settings = project.tools()->json();
            settings["bugfixes"] = allIds;
            settings["hardwareTarget"] = "8mb";
            project.setTools(settings);
            QCOMPARE(project.tools()->bugfixes().enabled().size(), 88);

            QTemporaryDir work;
            QVERIFY(work.isValid());
            const auto built = rebuild(project, tools, work.path());
            QVERIFY(built.linkedLayout.has_value());
            validateShiftedRomImage(built.image, *built.linkedLayout);

            const auto manifest = ShiftableManifest::read(Rom::fromBytes(built.image));
            QVERIFY(manifest.has_value());
            QCOMPARE(manifest->bugfixes.size(), 88);

            auto reopened = Project::fromRom(Rom::fromBytes(built.image));
            reopened.loadTools();
            QCOMPARE(reopened.tools()->bugfixes().enabled(), project.tools()->bugfixes().enabled());

            // Execute MIPS behavioral verification across boot loader + all tiers.
            const QString outRom = work.filePath("bugfix_all88.z64");
            const QString outLayout = work.filePath("bugfix_all88.layout.json");
            QFile rf(outRom);
            QVERIFY(rf.open(QIODevice::WriteOnly));
            QCOMPARE(rf.write(built.image), built.image.size());
            rf.close();
            QFile lf(outLayout);
            QVERIFY(lf.open(QIODevice::WriteOnly));
            lf.write(QJsonDocument(built.linkedLayout->toJson()).toJson(QJsonDocument::Compact));
            lf.close();
            QProcess node;
            node.setProgram("node");
            node.setArguments({QFINDTESTDATA("bugfix-pack-mips.cjs"),
                               romPath, outRom, outLayout});
            node.start();
            QVERIFY(node.waitForFinished(30000));
            const QByteArray stdOut = node.readAllStandardOutput();
            const QByteArray stdErr = node.readAllStandardError();
            if (node.exitCode() != 0)
                QFAIL(qPrintable(QString::fromUtf8(stdOut + stdErr)));
            QVERIFY(stdOut.contains("PASS bugfix-pack-mips"));
        });
    }

    void bugfixSingleInPlaceAndAffinityCoexistence() {
        checked([&] {
            // 1. Single small in-place fix (2.1) stays in-place with 0 overflow arena bytes (4 MiB RAM).
            auto pSingle = Project::fromRom(Rom::open(romPath));
            pSingle.loadTools();
            auto s1 = pSingle.tools()->json();
            s1["bugfixes"] = QJsonArray{"equipment_str_growth_bonus"};
            pSingle.setTools(s1);
            QTemporaryDir w1;
            QVERIFY(w1.isValid());
            const auto b1 = rebuild(pSingle, tools, w1.path());
            QVERIFY(b1.linkedLayout.has_value());
            QCOMPARE(b1.linkedLayout->overflow.romStart, 0U);
            QCOMPARE(b1.image.size(), retail.size());

            // 2. Custom LeaderAffinity + Tier 3.3 petrified-leader fix coexist and reopen cleanly.
            auto pAff = Project::fromRom(Rom::open(romPath));
            pAff.loadTools();
            auto s2 = pAff.tools()->json();
            auto affJson = s2["leaderAffinity"].toObject();
            auto rows = affJson["rows"].toObject();
            rows["9"] = QJsonArray{12, 0, 0, 0};
            affJson["rows"] = rows;
            s2["leaderAffinity"] = affJson;
            s2["bugfixes"] = QJsonArray{"fix_leader_affinity_fallthrough_and_petrify"};
            pAff.setTools(s2);
            QTemporaryDir w2;
            QVERIFY(w2.isValid());
            const auto b2 = rebuild(pAff, tools, w2.path());
            auto reopened = Project::fromRom(Rom::fromBytes(b2.image));
            reopened.loadTools();
            QVERIFY(reopened.tools()->leaderAffinity().unavailable().isEmpty());
            QCOMPARE(reopened.tools()->leaderAffinity().strength(9, 0), 12);
            QVERIFY(reopened.tools()->bugfixes().isEnabled("fix_leader_affinity_fallthrough_and_petrify"));
        });
    }

    void fourMibTieredOverflowPortalsAndCustomFlagDefaults() {
        checked([&] {
            // 1. 4 MiB target explicitly blocks only User Expansion Pak code patches (all built-in
            //    features, including Reserve XP, Chaos Frame, Luck, Alignment, Animation Overrides,
            //    and Expanded Armies, now run on stock 4 MiB N64 hardware).
            {
                auto pBlock = Project::fromRom(Rom::open(romPath));
                pBlock.loadTools();
                auto s = pBlock.tools()->json();
                s["hardwareTarget"] = "4mb";
                auto gr = s["gameRules"].toObject();
                gr["reserveXp"] = 25;
                s["gameRules"] = gr;
                pBlock.setTools(s);
                QVERIFY(pBlock.expansionPakRequirements().isEmpty());

                QJsonArray extPatches;
                extPatches.append(QJsonObject{
                    {"id", "test_user_ext_8mb"},
                    {"language", "c"},
                    {"allocation", "expansionPak"},
                    {"enabled", true},
                    {"source", "int lc_ext_probe(void) { return 7; }\n"},
                });
                pBlock.setCodePatches(extPatches);
                QVERIFY(!pBlock.expansionPakRequirements().isEmpty());
                QTemporaryDir wb;
                QVERIFY(wb.isValid());
                QVERIFY_THROWS_EXCEPTION(Error, rebuild(pBlock, tools, wb.path()));
            }

            // 2. Standalone High Attack reserves only the pages its linked payload needs.
            {
                auto pHa = Project::fromRom(Rom::open(romPath));
                pHa.loadTools();
                auto s = pHa.tools()->json();
                s["hardwareTarget"] = "4mb";
                s["highAttackStreamSplit"] = true;
                pHa.setTools(s);
                QVERIFY(pHa.expansionPakRequirements().isEmpty());
                QTemporaryDir wh;
                QVERIFY(wh.isValid());
                const auto built = rebuild(pHa, tools, wh.path());
                QVERIFY(built.linkedLayout.has_value());
                const auto &ov = built.linkedLayout->overflow;
                QCOMPARE(0x80400000U - ov.ramBase, (ov.romEnd - ov.romStart + ov.bssBytes + 4095U) & ~4095U);
                QCOMPARE(built.linkedLayout->overflow.arenaInitHookRom, 0x1060U);
                auto reopened = Project::fromRom(Rom::fromBytes(built.image));
                reopened.loadTools();
                QCOMPARE(reopened.tools()->hardwareTarget(), HardwareTarget::Stock4MiB);
                QVERIFY(reopened.tools()->highAttack().enabled());
            }

            // 3. Any-scenario 3D Portal Spawner on Scenario 1 + Starts ON custom flag on 4 MiB target!
            {
                auto p = Project::fromRom(Rom::open(romPath));
                p.loadTools();
                auto s = p.tools()->json();
                s["hardwareTarget"] = "4mb";
                p.setTools(s);

                // Create custom flag 256 starting ON at New Game.
                p.loadScenePrograms();
                p.loadSceneEvents();
                auto ev = *p.sceneEvents();
                const int flagId = ev.createFlag("Test starts ON", true);
                QCOMPARE(flagId, 256);
                p.setSceneEvents(ev.json());

                // Add 26 custom portals across 10 scenarios (6 on Scenario 1, 8 cycling waves, 6 trigger hours)
                // to prove uncapped portals/waves stream per stage from ROM while staying in stock RAM.
                p.loadPortalSpawner();
                p.loadMapEdits();
                auto ps = *p.portalSpawner();
                ScenarioPortal portal = PortalSpawner::defaultPortal(1, 120, 130, "Tenne Rift", true);
                portal.triggerHourMask = ScenarioPortal::hoursMask({0, 4, 6, 12, 18, 22});
                portal.maxTotalSpawns = 6;
                portal.startCondition = PortalStartCondition::StoryFlagSet;
                portal.startParam = quint16(flagId);
                for (int w = 1; w < 8; ++w)
                    portal.waves.append(portal.waves.first());
                ps.addPortal(portal, p.classData());
                for (int extra = 1; extra < 6; ++extra) {
                    auto p1 = PortalSpawner::defaultPortal(1, quint8(80 + extra * 10), 110,
                                                           QString("Tenne Aux %1").arg(extra), false);
                    p1.triggerHourMask = ScenarioPortal::hoursMask({extra, extra + 12});
                    ps.addPortal(p1, p.classData());
                }
                for (int sc = 2; sc <= 11; ++sc) {
                    for (int k = 0; k < 2; ++k) {
                        auto pk = PortalSpawner::defaultPortal(sc, quint8(90 + k * 20), 120,
                                                               QString("Stage %1 Rift %2").arg(sc).arg(k + 1), false);
                        pk.triggerHourMask = 0x00FFFFFFU; // all 24 hours
                        for (int w = 1; w < 5; ++w)
                            pk.waves.append(pk.waves.first());
                        ps.addPortal(pk, p.classData());
                    }
                }
                QCOMPARE(ps.portalCountForScenario(1), 6);
                QCOMPARE(ps.portals().size(), 28); // 2 retail Key 54 + 26 custom across 10 stages
                const QByteArray romTable = ps.buildRomTable();
                QVERIFY(!romTable.isEmpty());
                QCOMPARE(romTable.size() % 16, 0);
                // Directory entry 1 must have portal_count = 6 and combined hour mask.
                QCOMPARE(int(u16(romTable, 1 * 16 + 12)), 6);
                QCOMPARE(u32(romTable, 1 * 16 + 8),
                         ScenarioPortal::hoursMask({0, 1, 2, 3, 4, 5, 6, 12, 13, 14, 15, 16, 17, 18, 22}));
                p.setPortalSpawner(ps.json());

                // Reject wave leader classes with no stage-map field sprite (e.g. retail Class 11 Ninja).
                {
                    ScenarioPortal badLeader = PortalSpawner::defaultPortal(1, 100, 100, "Bad Leader", false);
                    put8(badLeader.waves[0].squad, 0, 11);
                    QVERIFY_THROWS_EXCEPTION(Error, PortalSpawner::validatePortal(badLeader, p.classData()));
                }

                // Legacy v2 triggerHours array compatibility check.
                {
                    auto legacyJson = ps.json();
                    auto arr = legacyJson["portals"].toArray();
                    auto firstObj = arr[2].toObject();
                    firstObj.remove("triggerHourMask");
                    firstObj["triggerHours"] = QJsonArray{6, 12, 18, 0};
                    arr[2] = firstObj;
                    legacyJson["portals"] = arr;
                    auto legacyCheck = PortalSpawner::load(p.rom());
                    legacyCheck.apply(legacyJson, p.classData());
                    QCOMPARE(legacyCheck.portals()[2].triggerHourMask,
                             ScenarioPortal::hoursMask({0, 6, 12, 18}));
                }

                auto maps = *p.mapEdits();
                const auto &src = maps.source(1);
                maps.placeCity(1, "danika-portal", src.map.world(120, 130), 0);
                p.setMapEdits(maps.json());

                QTemporaryDir w;
                QVERIFY(w.isValid());
                const auto built = rebuild(p, tools, w.path());
                QVERIFY(built.linkedLayout.has_value());
                // Reopen exported ROM and verify portal, custom flag defaults, and ScenarioSeeder.
                const auto outRom = Rom::fromBytes(built.image);
                const auto cp = ClassPlacement::read(outRom);
                QVERIFY(cp.has_value() && cp->layout.customFlags != 0U);
                QVERIFY(cp->layout.indexBase > 0x80243DB0U && (cp->layout.indexBase & 0xFFFU) == 0U &&
                        cp->layout.end <= 0x80400000U);
                const auto &ov = built.linkedLayout->overflow;
                QCOMPARE(cp->layout.indexBase - ov.ramBase, (ov.romEnd - ov.romStart + ov.bssBytes + 4095U) & ~4095U);
                QCOMPARE(built.linkedLayout->overflow.arenaInitHookRom, 0x1060U);
                const qsizetype bankAt =
                    cp->dataRomOffset + cp->layout.customFlags - cp->layout.indexBase;
                QCOMPARE(int(u8(built.image, bankAt)), 1);
                QCOMPARE(int(u8(built.image, bankAt + 64)), 1);

                ScenarioSeeder seeder(outRom);
                auto seeded = SaveDocument::open(outRom, seeder.defaultArmyBytes());
                seeded.selectSlot(0);
                QVERIFY(seeded.eventFlag(256));

                auto reopened = Project::fromRom(outRom);
                reopened.loadPortalSpawner();
                QVERIFY(reopened.portalSpawner().has_value());
                QCOMPARE(reopened.portalSpawner()->portalCountForScenario(1), 6);
                QCOMPARE(reopened.portalSpawner()->portals().size(), 28);
                QCOMPARE(reopened.portalSpawner()->json(), p.portalSpawner()->json());

                // Verify lossless re-export from reopened ROM (old ROM portal table tail cleaned up).
                QTemporaryDir w2;
                QVERIFY(w2.isValid());
                const auto rebuilt2 = rebuild(reopened, tools, w2.path());
                QCOMPARE(rebuilt2.image.size(), built.image.size());
            }

            // 4. Track B Kitchen-Sink 4 MiB Export: ALL 6 migrated built-in features + High Attack +
            //    Core Bugfix Pack + Portal Spawner + Fortress Site Add -> Stock 4 MiB N64!
            {
                auto p = Project::fromRom(Rom::open(romPath));
                p.loadTools();
                auto s = p.tools()->json();
                s["hardwareTarget"] = "4mb";
                s["highAttackStreamSplit"] = true;
                s["chaosFrameCounter"] = true;
                s["characterCardLuck"] = true;
                s["squadMenuAlignment"] = true;
                auto gr = s["gameRules"].toObject();
                gr["reserveXp"] = 25;
                s["gameRules"] = gr;
                QJsonArray coreFixes;
                for (const auto &id : BugfixPack::corePresetIds())
                    coreFixes.append(id);
                s["bugfixes"] = coreFixes;
                p.setTools(s);

                // Animation Overrides.
                p.loadAnimationOverrides();
                p.loadAnimationRoutes();
                auto anim = *p.animationOverrides();
                anim.setEntries(QJsonArray{QJsonObject{
                    {"classId", 2}, {"actionId", 5}, {"normalSelector", 40}, {"blockedSelector", 41}}},
                    p.rom(), p.classData(), *p.animationRoutes());
                p.setAnimationOverrides(anim.json());

                // Portal Spawner on Scenario 1.
                p.loadPortalSpawner();
                auto ps = *p.portalSpawner();
                ps.addPortal(PortalSpawner::defaultPortal(1, 110, 120, "4MB Kitchen Rift", false), p.classData());
                p.setPortalSpawner(ps.json());

                // Fortress Site Addition on Key 39 (Romulus).
                p.loadWorld();
                p.loadMapEdits();
                auto world = *p.world();
                auto maps = *p.mapEdits();
                world.addSite(39, 1, 0);
                maps.addSite(39, maps.source(39).map.world(120, 120));
                p.setWorld(world.json());
                p.setMapEdits(maps.json());

                // Verify zero Expansion Pak requirements!
                QVERIFY2(p.expansionPakRequirements().isEmpty(),
                         qPrintable(p.expansionPakRequirements().join(", ")));

                QTemporaryDir wk;
                QVERIFY(wk.isValid());
                ShiftableFeatureConstraints constraints;
                const auto built = rebuild(p, tools, wk.path(), {}, nullptr, nullptr, &constraints);
                QVERIFY(built.linkedLayout.has_value());
                QVERIFY(built.linkedLayout->overflow.ramBase >= 0x80240000U &&
                        built.linkedLayout->overflow.ramBase < 0x80400000U);
                QCOMPARE(built.linkedLayout->overflow.arenaInitHookRom, 0x1060U);
                // Enforce the 1,424 KiB (0x164000) heap guardrail.
                QVERIFY(constraints.arenaFloor + 0x164000U <= built.linkedLayout->overflow.ramBase);
                QVERIFY(built.linkedLayout->overflow.ramBase < constraints.arenaCeiling);

                // Verify MIPS behavior of all 5 shiftable 4 MiB routines + zero legacy 8 MiB caves.
                const QString outRom = wk.filePath("kitchen_sink_4mb.z64");
                const QString outLayout = wk.filePath("kitchen_sink_4mb.layout.json");
                QFile rf(outRom);
                QVERIFY(rf.open(QIODevice::WriteOnly));
                QCOMPARE(rf.write(built.image), built.image.size());
                rf.close();
                QFile lf(outLayout);
                QVERIFY(lf.open(QIODevice::WriteOnly));
                lf.write(QJsonDocument(built.linkedLayout->toJson()).toJson(QJsonDocument::Compact));
                lf.close();
                QProcess node;
                node.start("node", {QFINDTESTDATA("four-mib-tools-mips.cjs"), outRom, outLayout, "all", "25"});
                QVERIFY(node.waitForFinished(60000));
                QVERIFY2(node.exitCode() == 0,
                         qPrintable(QString::fromUtf8(node.readAllStandardOutput() + node.readAllStandardError())));
                qInfo().noquote() << node.readAllStandardOutput().trimmed();

                // Verify clean reopen + idempotent re-export!
                auto reopened = Project::fromRom(Rom::fromBytes(built.image));
                reopened.loadTools();
                reopened.loadAnimationOverrides();
                reopened.loadPortalSpawner();
                QVERIFY(reopened.tools()->highAttack().enabled());
                QVERIFY(reopened.tools()->chaosCounter().enabled());
                QVERIFY(reopened.tools()->displayTool(ToolLabel::Luck).enabled());
                QVERIFY(reopened.tools()->displayTool(ToolLabel::Alignment).enabled());
                QCOMPARE(reopened.tools()->gameRules().value("reserveXp"), 25);
                QCOMPARE(reopened.animationOverrides()->entries().size(), 1);
                QCOMPARE(reopened.portalSpawner()->portalCountForScenario(1), 1);
                QCOMPARE(rebuild(reopened, tools, wk.path()).image, built.image);

                // Also verify Expanded Army Capacity + Show Alignment + Reserve XP on Stock 4 MiB!
                auto pCap = Project::fromRom(Rom::open(romPath));
                pCap.loadTools();
                auto sc = pCap.tools()->json();
                sc["hardwareTarget"] = "4mb";
                sc["squadMenuAlignment"] = true;
                sc["characterCardLuck"] = true;
                sc["chaosFrameCounter"] = true;
                auto grc = sc["gameRules"].toObject();
                grc["reserveXp"] = 25;
                sc["gameRules"] = grc;
                pCap.setTools(sc);
                pCap.loadScenarios();
                auto scenarios = *pCap.scenarios();
                while (scenarios.scenario(1).squads.size() < 22)
                    scenarios.addSquad(1, 0, pCap.classData());
                pCap.setScenarios(scenarios.json());
                QVERIFY(pCap.expandedArmies());
                QVERIFY(pCap.expansionPakRequirements().isEmpty());
                ShiftableFeatureConstraints capConstraints;
                const auto capBuilt = rebuild(pCap, tools, wk.path(), {}, nullptr, nullptr, &capConstraints);
                QVERIFY(capBuilt.linkedLayout.has_value());
                QVERIFY(capConstraints.arenaFloor + 0x164000U <= capBuilt.linkedLayout->overflow.ramBase);
                QVERIFY(capBuilt.linkedLayout->overflow.ramBase < capConstraints.arenaCeiling);
                QCOMPARE(capBuilt.image.mid(0x27C3000, 4096), QByteArray(4096, char(-1)));
                auto capReopened = Project::fromRom(Rom::fromBytes(capBuilt.image));
                capReopened.loadTools();
                QVERIFY(capReopened.expandedArmies());
                QVERIFY(capReopened.tools()->displayTool(ToolLabel::Alignment).enabled());
                QVERIFY(capReopened.tools()->displayTool(ToolLabel::Luck).enabled());
                QVERIFY(capReopened.tools()->chaosCounter().enabled());
                QCOMPARE(capReopened.tools()->gameRules().value("reserveXp"), 25);
                QCOMPARE(rebuild(capReopened, tools, wk.path()).image, capBuilt.image);
            }
        });
    }

    void encountersBugfixesHighAttackCapacityComposition() {
        checked([&] {
            auto configureEncounterFeatures = [&](Project &p, bool withCapacity, bool use8mb,
                                                  bool allRecommended) {
                p.loadTools();
                p.loadEncounters();
                p.loadScenarios();

                auto toolJson = p.tools()->json();
                toolJson["hardwareTarget"] = use8mb ? "8mb" : "4mb";
                toolJson["highAttackStreamSplit"] = true;
                QSet<QString> fixSet;
                if (allRecommended)
                    fixSet = BugfixPack::recommendedPresetIds();
                for (const auto *id : {"wild_monster_full_roster_slot0_overwrite",
                                       "negative_enemy_level_offset_wrap",
                                       "wild_monster_talk_zero_ap_underflow",
                                       "wild_monster_talk_table_and_target_fixes",
                                       "camp_legion_and_terrain_fixes",
                                       "stage_and_world_map_rule_leaks",
                                       "dialogue_box_sizing_and_panel_case4",
                                       "pool_exhaustion_guards"}) {
                    fixSet.insert(QString::fromLatin1(id));
                }
                QStringList sortedFixes(fixSet.begin(), fixSet.end());
                sortedFixes.sort();
                QJsonArray fixes;
                for (const auto &id : sortedFixes)
                    fixes.append(id);
                toolJson["bugfixes"] = fixes;
                p.setTools(toolJson);

                if (withCapacity) {
                    auto scenarios = *p.scenarios();
                    while (scenarios.scenario(1).squads.size() < 22)
                        scenarios.addSquad(1, 0, p.classData());
                    p.setScenarios(scenarios.json());
                    QVERIFY(p.expandedArmies());
                }

                // Configure Added Pool (11 slots), Custom Squad, Class Reward,
                // Persuasion Table 1 & Table 2 (Giant / Ogre 77).
                auto enc = *p.encounters();
                const int addedSlot = enc.addPool();
                QCOMPARE(addedSlot, 10);
                enc.setTerrain(24, 35, 11);
                enc.setPair(1, 10, 77, 77, int(p.records(Table::Classes).size()));
                CustomSquad sq;
                sq.scenarioKey = 1;
                sq.terrainSlot = 0;
                sq.enabled = true;
                sq.label = "Frost Guard";
                sq.members[0].classId = 77;
                sq.members[0].levelOffset = -2;
                sq.members[1].classId = 52;
                sq.members[1].levelOffset = 1;
                sq.rewards.outcomes = {44, 0, 0};
                sq.rewards.weights = {1, 0, 0};
                enc.setCustomSquad(sq, int(p.records(Table::Classes).size()));
                CreatureReward ogreReward;
                ogreReward.outcomes = {44, 0x8002, 0};
                ogreReward.weights = {3, 2, 1};
                enc.setReward(77, ogreReward);
                auto pers = enc.persuasion();
                pers.setScore(-1, 0, 30); // Fix vanilla Other x Other 80% -> 30%
                pers.setClassBehavior(77, PersuasionClassBehavior{1, 25, 45});
                enc.setPersuasion(pers.json(), int(p.records(Table::Classes).size()));
                p.setEncounters(enc.json());
            };

            // 1. Stock 4 MiB: All 8 encounter-overlapping bugfixes + Zero-SMC High Attack
            //    + Added Pool + Custom Squad + Class Rewards + Persuasion Table 1 & Table 2 (Ogre 77).
            {
                auto p = Project::fromRom(Rom::fromBytes(retail));
                QTemporaryDir wk;
                QVERIFY(wk.isValid());
                configureEncounterFeatures(p, /*withCapacity=*/false, /*use8mb=*/false,
                                           /*allRecommended=*/false);
                QVERIFY(p.expansionPakRequirements().isEmpty());

                ShiftableFeatureConstraints constraints;
                const auto built = rebuild(p, tools, wk.path(), {}, nullptr, nullptr, &constraints);
                QVERIFY(built.linkedLayout.has_value());
                QVERIFY(built.linkedLayout->overflow.ramBase >= 0x80240000U &&
                        built.linkedLayout->overflow.ramBase < 0x80400000U);
                QVERIFY(constraints.arenaFloor + 0x164000U <= built.linkedLayout->overflow.ramBase);
                QVERIFY(built.linkedLayout->overflow.ramBase < constraints.arenaCeiling);

                auto reopened = Project::fromRom(Rom::fromBytes(built.image));
                reopened.loadTools();
                reopened.loadEncounters();
                QCOMPARE(reopened.encounters()->json(), p.encounters()->json());
                QVERIFY(reopened.encounters()->persuasion().hasClassBehavior(77));
                const auto ogreBeh = reopened.encounters()->persuasion().classBehavior(77);
                QCOMPARE(ogreBeh.hpTarget, 1);
                QCOMPARE(ogreBeh.fleeHpPct, 25);
                QCOMPARE(ogreBeh.counterattackPct, 45);
                QCOMPARE(reopened.encounters()->persuasion().score(-1, 0), 30);

                // Pass 2 must be byte-identical.
                const auto built2 = rebuild(reopened, tools, wk.path());
                QCOMPARE(built2.image, built.image);
            }

            // 2. 8 MiB Expansion Pak: ALL Recommended Bugfixes + all 8 encounter bugfixes + Zero-SMC High Attack
            //    + Expanded Army/Enemy Capacity + Added Pool + Custom Squad + Class Rewards
            //    + Persuasion Table 1 & Table 2 (Ogre 77).
            {
                auto p = Project::fromRom(Rom::fromBytes(retail));
                QTemporaryDir wk;
                QVERIFY(wk.isValid());
                configureEncounterFeatures(p, /*withCapacity=*/true, /*use8mb=*/true,
                                           /*allRecommended=*/true);

                const auto built = rebuild(p, tools, wk.path());
                QVERIFY(built.linkedLayout.has_value());

                auto reopened = Project::fromRom(Rom::fromBytes(built.image));
                reopened.loadTools();
                reopened.loadEncounters();
                QVERIFY(reopened.expandedArmies());
                QCOMPARE(reopened.encounters()->json(), p.encounters()->json());
                QVERIFY(reopened.encounters()->persuasion().hasClassBehavior(77));
                QCOMPARE(reopened.encounters()->persuasion().classBehavior(77).counterattackPct, 45);

                // Pass 2 must be byte-identical.
                const auto built2 = rebuild(reopened, tools, wk.path());
                QCOMPARE(built2.image, built.image);
            }
        });
    }

    void relocatedShopsWithBugfixes121And410() {
        checked([&] {
            const QJsonArray shopFixes{"shop_equip_bit80_dup_and_sell_underflow",
                                       "army_org_and_shop_display_polish"};

            // 1. Unmodified shops + Bugfixes 1.21 & 4.10: Shops::load must still verify cleanly on reopen.
            {
                auto p = Project::fromRom(Rom::fromBytes(retail));
                p.loadTools();
                auto t = p.tools()->json();
                t["bugfixes"] = shopFixes;
                p.setTools(t);

                QTemporaryDir wk;
                QVERIFY(wk.isValid());
                const auto built = rebuild(p, tools, wk.path());
                QVERIFY(built.linkedLayout.has_value());
                QVERIFY(!ShopPlacement::read(Rom::fromBytes(built.image)).has_value());

                auto reopened = Project::fromRom(Rom::fromBytes(built.image));
                reopened.loadShops();
                reopened.loadTools();
                QVERIFY(reopened.tools()->bugfixes().isEnabled("shop_equip_bit80_dup_and_sell_underflow"));
                QVERIFY(reopened.tools()->bugfixes().isEnabled("army_org_and_shop_display_polish"));

                const auto built2 = rebuild(reopened, tools, wk.path());
                QCOMPARE(built2.image, built.image);
            }

            // 2. Relocated shops + relocated equipment + Bugfixes 1.21 & 4.10 compose in-place/overflow,
            //    retain halfword consumable IDs + lc_shop_can_buy + both bugfixes, and round-trip identically.
            {
                auto p = Project::fromRom(Rom::fromBytes(retail));
                p.loadShops();
                p.loadTools();

                auto sh = *p.shops();
                auto stock1 = sh.stock(1);
                stock1.consumables.append(9); // Add extra consumable (relocates shops -> LC05SHOP v5)
                sh.setStock(1, stock1);
                p.setShops(sh.json());

                // Also add a custom equipment item so ClassPlacement relocates g_equipment_table.
                p.appendItem(1, "Relocated Blade");

                auto t = p.tools()->json();
                t["bugfixes"] = shopFixes;
                p.setTools(t);

                QTemporaryDir wk;
                QVERIFY(wk.isValid());
                const auto built = rebuild(p, tools, wk.path());
                QVERIFY(built.linkedLayout.has_value());
                validateShiftedRomImage(built.image, *built.linkedLayout);

                const auto shopPlacement = ShopPlacement::read(Rom::fromBytes(built.image));
                QVERIFY(shopPlacement.has_value());
                QCOMPARE(shopPlacement->version, 6);

                const auto manifest = ShiftableManifest::read(Rom::fromBytes(built.image));
                QVERIFY(manifest.has_value());
                QVERIFY(manifest->shiftedScopes.contains("slab:scenario-loader-001977e0"));
                QVERIFY(manifest->bugfixes.contains("shop_equip_bit80_dup_and_sell_underflow"));
                QVERIFY(manifest->bugfixes.contains("army_org_and_shop_display_polish"));

                // Verify compiled func_001977E0 and func_0019A294 are NOT raw retail/consumers.json
                // (Wave A shop stock/halfword/guard edits + both bugfixes composed cleanly).
                for (const auto &v : shopConsumerOwners()) {
                    const auto o = v.toObject();
                    const int start = o["start"].toInt();
                    const int size = o["size"].toInt();
                    if (start == 0x1977e0 || start == 0x19a294) {
                        QVERIFY(sha256(built.image.mid(start, size)) != o["sha256"].toString().toLatin1());
                    }
                }

                auto reopened = Project::fromRom(Rom::fromBytes(built.image));
                reopened.loadShops();
                reopened.loadTools();
                QCOMPARE(reopened.shops()->json(), p.shops()->json());
                QVERIFY(reopened.tools()->bugfixes().isEnabled("shop_equip_bit80_dup_and_sell_underflow"));
                QVERIFY(reopened.tools()->bugfixes().isEnabled("army_org_and_shop_display_polish"));

                const auto built2 = rebuild(reopened, tools, wk.path());
                QCOMPARE(built2.image, built.image);
            }

            // 3. Relocated shops + Expanded Armies (LC07CAPA) + Bugfixes 1.21 & 4.10 compose cleanly
            //    and round-trip byte-identically.
            {
                auto p = Project::fromRom(Rom::fromBytes(retail));
                p.loadShops();
                p.loadScenarios();
                p.loadTools();

                auto sh = *p.shops();
                auto stock1 = sh.stock(1);
                stock1.consumables.append(9);
                sh.setStock(1, stock1);
                p.setShops(sh.json());

                auto sc = *p.scenarios();
                const auto classes = p.classData();
                while (sc.scenario(1).squads.size() < 21)
                    sc.addSquad(1, 0, classes);
                p.setScenarios(sc.json());

                auto t = p.tools()->json();
                t["bugfixes"] = shopFixes;
                p.setTools(t);

                QTemporaryDir wk;
                QVERIFY(wk.isValid());
                const auto built = rebuild(p, tools, wk.path());
                QVERIFY(built.linkedLayout.has_value());
                QVERIFY(ShopPlacement::read(Rom::fromBytes(built.image)).has_value());

                auto reopened = Project::fromRom(Rom::fromBytes(built.image));
                reopened.loadShops();
                reopened.loadScenarios();
                reopened.loadTools();
                QVERIFY(reopened.expandedArmies());
                QCOMPARE(reopened.shops()->json(), p.shops()->json());
                QVERIFY(reopened.tools()->bugfixes().isEnabled("shop_equip_bit80_dup_and_sell_underflow"));
                QVERIFY(reopened.tools()->bugfixes().isEnabled("army_org_and_shop_display_polish"));

                const auto built2 = rebuild(reopened, tools, wk.path());
                QCOMPARE(built2.image, built.image);
            }
        });
    }

    void expandedGraduationOathVmDispatch() {
        checked([&] {
            auto p = Project::fromRom(Rom::fromBytes(retail));
            p.loadGraduationOath();
            auto oath = *p.graduationOath();
            oath.addChoice(0, "revenge");
            const int q7 = oath.addQuestion("What else dost thou swear?", "I swear by @%7.");
            QCOMPARE(q7, 6);
            p.setGraduationOath(oath.json());

            QTemporaryDir wk;
            QVERIFY(wk.isValid());
            const auto built = rebuild(p, tools, wk.path());
            QVERIFY(built.linkedLayout.has_value());
            QVERIFY(built.linkedLayout->overflow.ramBase < 0x80400000U);
            validateShiftedRomImage(built.image, *built.linkedLayout);

            // Retail func_00284288 at ROM 0x2855F4 (RAM 0x80229624) checks (u32)(preset - 0x19) < 10U
            // (0x2C42000A). With >6 questions, expanded presets 40..45 must dispatch to func_002A6150
            // via < 21U (0x2C420015) in-place inside ovl_14.
            QCOMPARE(u32(built.image, 0x2855F4), 0x2C420015U);

            auto reopened = Project::fromRom(Rom::fromBytes(built.image));
            reopened.loadGraduationOath();
            QCOMPARE(reopened.graduationOath()->questionCount(), 7);
            QCOMPARE(reopened.graduationOath()->question(0).options.size(), 7);
            QCOMPARE(reopened.graduationOath()->json(), p.graduationOath()->json());
        });
    }

    void cursorBoundariesPortalsBugfixesAndRelocatedIcons() {
        checked([&] {
            auto p = Project::fromRom(Rom::fromBytes(retail));
            p.loadMapEdits();
            auto maps = *p.mapEdits();
            const QRectF boundary(QPointF(55, 35), QPointF(190, 215));
            maps.setBoundary(1, boundary);
            p.setMapEdits(maps.json());

            p.loadPortalSpawner();
            auto portals = *p.portalSpawner();
            portals.addPortal(PortalSpawner::defaultPortal(1, 120, 110, "Boundary Rift", false), p.classData());
            p.setPortalSpawner(portals.json());

            p.loadIconArtwork();
            auto icons = *p.iconArtwork();
            auto words = icons.words(0x201);
            put16(words, 0, icons.palette(1).last());
            icons.setWords(0x201, words);
            p.setIconArtwork(icons.json());

            p.appendClass(5, "Boundary Vanguard");

            p.loadTools();
            auto t = p.tools()->json();
            t["fatigueTierHud"] = true;
            t["bugfixes"] = QJsonArray{"stage_and_world_map_rule_leaks",
                                       "stage_map_boundary_and_array_oob_fixes"};
            p.setTools(t);

            QTemporaryDir wk;
            QVERIFY(wk.isValid());
            const auto built = rebuild(p, tools, wk.path());
            QVERIFY(built.linkedLayout.has_value());
            if (built.linkedLayout->overflow.romStart)
                QVERIFY(built.linkedLayout->overflow.ramBase < 0x80400000U);
            validateShiftedRomImage(built.image, *built.linkedLayout);
            for (const auto &line : built.report)
                QVERIFY2(!line.contains("skipped", Qt::CaseInsensitive), line.toUtf8().constData());

            auto reopened = Project::fromRom(Rom::fromBytes(built.image));
            reopened.loadMapEdits();
            reopened.loadPortalSpawner();
            reopened.loadIconArtwork();
            reopened.loadTools();
            const auto manifest = ShiftableManifest::read(Rom::fromBytes(built.image));
            QVERIFY(manifest.has_value());
            QVERIFY(manifest->cursorBoundaryKeys.contains(1));
            QCOMPARE(reopened.mapEdits()->boundary(1), boundary);
            QCOMPARE(reopened.portalSpawner()->portalCountForScenario(1), 1);
            QCOMPARE(reopened.iconArtwork()->words(0x201), words);
            QVERIFY(reopened.tools()->fatigueTierHud());

            const auto built2 = rebuild(reopened, tools, wk.path());
            if (built2.image != built.image) {
                QStringList diffs;
                const qsizetype n = std::min(built.image.size(), built2.image.size());
                for (qsizetype i = 0; i < n && diffs.size() < 12; ++i) {
                    if (i >= 16 && i < 24) continue;
                    if (built.image.at(i) != built2.image.at(i)) {
                        diffs << QString("0x%1(p1=%2,p2=%3)")
                                     .arg(quint32(i), 0, 16)
                                     .arg(quint8(built.image.at(i)), 2, 16, QChar('0'))
                                     .arg(quint8(built2.image.at(i)), 2, 16, QChar('0'));
                        while (i + 1 < n && built.image.at(i + 1) != built2.image.at(i + 1))
                            ++i;
                    }
                }
                QFAIL(qPrintable(QString("Pass 2 differed (size %1 vs %2): %3")
                                     .arg(built.image.size())
                                     .arg(built2.image.size())
                                     .arg(diffs.join(", "))));
            }
        });
    }

    void movementBugfixesPortalsFatigueClassesAndCapacity() {
        checked([&] {
            auto configureBase = [&](Project &p) {
                const int moveId = p.createMovementType("WaveA Scout", 2);
                auto types = p.movementTypes();
                auto entry = types.entries()[moveId];
                entry.baseSpeed = 62;
                entry.rules.mapFlight = true;
                entry.rules.fatigue = 5;
                types.set(moveId, entry);
                p.setMovementTypes(types.json());

                const int customClass = p.appendClass(5, "Scout Captain");
                auto cls = p.record(Table::Classes, customClass).bytes;
                put8(cls, 44, quint8(moveId));
                p.replaceBytes(Table::Classes, customClass, cls);

                p.loadPortalSpawner();
                auto portals = *p.portalSpawner();
                portals.addPortal(PortalSpawner::defaultPortal(1, 100, 100, "Movement Rift", false), p.classData());
                p.setPortalSpawner(portals.json());

                p.loadTools();
                auto t = p.tools()->json();
                auto gr = t["gameRules"].toObject();
                gr["fatigueRate"] = 200;
                gr["recoveryRate"] = 50;
                t["gameRules"] = gr;
                t["bugfixes"] = QJsonArray{
                    "legion_unreachable_path_hang",
                    "dijkstra_resume_cost_table",
                    "pathfinding_ai_movement_math",
                    "legion_move_type_flight_passability_regroup",
                    "stage_and_world_map_rule_leaks",
                    "allow_sleipnir_on_any_legion_squad",
                    "middle_row_attack_primary_class_lookup"};
                p.setTools(t);
                return customClass;
            };

            // Variant A: Stock 4 MiB without Expanded Armies.
            {
                auto p = Project::fromRom(Rom::fromBytes(retail));
                const int customClass = configureBase(p);
                QTemporaryDir wk;
                QVERIFY(wk.isValid());
                const auto built = rebuild(p, tools, wk.path());
                QVERIFY(built.linkedLayout.has_value());
                if (built.linkedLayout->overflow.romStart)
                    QVERIFY(built.linkedLayout->overflow.ramBase < 0x80400000U);
                validateShiftedRomImage(built.image, *built.linkedLayout);
                for (const auto &line : built.report)
                    QVERIFY2(!line.contains("skipped", Qt::CaseInsensitive), line.toUtf8().constData());

                const auto outRom = Rom::fromBytes(built.image);
                QVERIFY(MovementTypes::hasInstalledRuntime(outRom));
                QVERIFY(!MovementPlacement::read(outRom).has_value());

                auto reopened = Project::fromRom(outRom);
                reopened.loadTools();
                reopened.loadPortalSpawner();
                QCOMPARE(reopened.portalSpawner()->portalCountForScenario(1), 1);
                QCOMPARE(reopened.movementTypes().json(), p.movementTypes().json());
                QCOMPARE(reopened.records(Table::Classes).size(), p.records(Table::Classes).size());
                QCOMPARE(u8(reopened.record(Table::Classes, customClass).bytes, 44),
                         u8(p.record(Table::Classes, customClass).bytes, 44));
                QCOMPARE(reopened.tools()->gameRules().value("fatigueRate"), 200);
                QCOMPARE(reopened.tools()->gameRules().value("recoveryRate"), 50);

                const auto built2 = rebuild(reopened, tools, wk.path());
                QCOMPARE(built2.image, built.image);
            }

            // Variant B: Same stack + Expanded Armies (LC07CAPA).
            {
                auto p = Project::fromRom(Rom::fromBytes(retail));
                configureBase(p);
                p.loadScenarios();
                auto sc = *p.scenarios();
                const auto classes = p.classData();
                while (!p.expandedArmies()) {
                    sc.addSquad(1, -1, classes);
                    p.setScenarios(sc.json());
                }
                QTemporaryDir wk;
                QVERIFY(wk.isValid());
                const auto built = rebuild(p, tools, wk.path());
                QVERIFY(built.linkedLayout.has_value());
                validateShiftedRomImage(built.image, *built.linkedLayout);
                for (const auto &line : built.report)
                    QVERIFY2(!line.contains("skipped", Qt::CaseInsensitive), line.toUtf8().constData());

                auto reopened = Project::fromRom(Rom::fromBytes(built.image));
                reopened.loadScenarios();
                reopened.loadTools();
                QVERIFY(reopened.expandedArmies());
                QCOMPARE(reopened.movementTypes().json(), p.movementTypes().json());
                QCOMPARE(reopened.tools()->gameRules().value("fatigueRate"), 200);
                QCOMPARE(reopened.tools()->gameRules().value("recoveryRate"), 50);

                const auto built2 = rebuild(reopened, tools, wk.path());
                QCOMPARE(built2.image, built.image);
            }
        });
    }

    void all88BugfixesMovementAndCursorsFitStock4MiB() {
        checked([&] {
            auto p = Project::fromRom(Rom::fromBytes(retail));

            // 1. Enable ALL verified bugfixes in the catalog.
            p.loadTools();
            auto t = p.tools()->json();
            t["hardwareTarget"] = QStringLiteral("4mb");
            t["chaosFrameCounter"] = true;
            t["characterCardLuck"] = true;
            t["squadMenuAlignment"] = true;
            t["fatigueTierHud"] = true;
            QJsonArray allFixes;
            for (const auto &def : BugfixPack::catalog())
                allFixes.append(def.id);
            QVERIFY(allFixes.size() >= 30);
            t["bugfixes"] = allFixes;
            p.setTools(t);

            // 2. Add custom movement type and assign to a custom class.
            const int moveId = p.createMovementType("Stock 4MiB Scout", 2);
            auto types = p.movementTypes();
            auto entry = types.entries()[moveId];
            entry.baseSpeed = 60;
            entry.rules.mapFlight = true;
            types.set(moveId, entry);
            p.setMovementTypes(types.json());

            // 3. Edit cursor boundary on Scenario 1.
            p.loadMapEdits();
            auto maps = *p.mapEdits();
            const QRectF boundary(QPointF(50, 30), QPointF(195, 220));
            maps.setBoundary(1, boundary);
            p.setMapEdits(maps.json());

            // 4. Expand Graduation Oath with an extra question and extra choice.
            p.loadGraduationOath();
            auto oath = *p.graduationOath();
            oath.addChoice(0, "resolve");
            oath.addQuestion("What guides thy blade?", "I am guided by @%7.");
            p.setGraduationOath(oath.json());

            QTemporaryDir wk;
            QVERIFY(wk.isValid());
            const auto built = rebuild(p, tools, wk.path());
            QVERIFY(built.linkedLayout.has_value());
            QVERIFY(built.linkedLayout->overflow.romStart != 0);
            QVERIFY2(built.linkedLayout->overflow.ramBase < 0x80400000U,
                     qPrintable(QString("Expected Stock 4 MiB overflow, got 0x%1")
                                    .arg(built.linkedLayout->overflow.ramBase, 8, 16, QChar('0'))));
            validateShiftedRomImage(built.image, *built.linkedLayout);
            for (const auto &line : built.report)
                QVERIFY2(!line.contains("skipped", Qt::CaseInsensitive), line.toUtf8().constData());

            auto reopened = Project::fromRom(Rom::fromBytes(built.image));
            reopened.loadTools();
            reopened.loadMapEdits();
            reopened.loadGraduationOath();
            QCOMPARE(reopened.tools()->hardwareTarget(), HardwareTarget::Stock4MiB);
            QCOMPARE(reopened.tools()->bugfixes().enabled().size(), BugfixPack::catalog().size());
            QCOMPARE(reopened.movementTypes().json(), p.movementTypes().json());
            QCOMPARE(reopened.mapEdits()->boundary(1), boundary);
            QCOMPARE(reopened.graduationOath()->questionCount(), 7);
            QCOMPARE(reopened.graduationOath()->json(), p.graduationOath()->json());

            const auto built2 = rebuild(reopened, tools, wk.path());
            QVERIFY(built2.linkedLayout.has_value());
            QCOMPARE(built2.linkedLayout->overflow.ramBase, built.linkedLayout->overflow.ramBase);
            QCOMPARE(built2.linkedLayout->overflow.payloadSha256, built.linkedLayout->overflow.payloadSha256);
            QCOMPARE(built2.linkedLayout->relocationWords, built.linkedLayout->relocationWords);
            validateShiftedRomImage(built2.image, *built2.linkedLayout);
        });
    }

    void zeroSmcHighAttackBattleCommandStreamAbiParity() {
        checked([&] {
            auto p = Project::fromRom(Rom::fromBytes(retail));
            p.loadTools();
            auto t = p.tools()->json();
            t["hardwareTarget"] = QStringLiteral("4mb");
            t["highAttackStreamSplit"] = true;
            t["bugfixes"] = QJsonArray{"battle_visual_and_timing_polish"};
            p.setTools(t);

            p.loadScenarios();
            auto sc = *p.scenarios();
            const auto cls = p.classData();
            while (sc.scenario(1).squads.size() < 25)
                sc.addSquad(1, 0, cls);
            p.setScenarios(sc.json());
            QVERIFY(p.expandedArmies());

            p.loadAttacks();
            auto atk = *p.attacks();
            auto entry = atk.entries()[5];
            entry.name = "WaveA Strike";
            atk.set(5, entry);
            p.setAttacks(atk.json());

            QTemporaryDir wk;
            QVERIFY(wk.isValid());
            ShiftableFeatureConstraints active;
            const auto built = rebuild(p, tools, wk.path(), {}, nullptr, nullptr, &active);
            QVERIFY(built.linkedLayout.has_value());
            QVERIFY(built.telemetry.skippedSymbols.isEmpty());
            QVERIFY2(built.telemetry.free4mbHeapKiB >= 1424U,
                     qPrintable(QString("Free 4 MiB heap too low: %1 KiB").arg(built.telemetry.free4mbHeapKiB)));
            // Zero-SMC invariant: no legacy OBHS payload at 0x27a0000.
            QVERIFY(built.image.mid(0x27a0000, 4) != "OBHS");
            // Shared BattleCommandStream ABI override must expand the stream header consistently.
            QCOMPARE(active.headerOverrides.value("include/game/battle_scene.h"),
                     HighAttack::zeroSmcBattleSceneHeader());
            const auto cap = CapacityPlacement::read(Rom::fromBytes(built.image));
            QVERIFY(cap.has_value() && cap->waveA);
            QVERIFY((cap->base & 15U) == 0U);
            validateShiftedRomImage(built.image, *built.linkedLayout);
        });
    }

    void wave3And4ValidationAndParityChecks() {
        checked([&] {
            const auto rom = Rom::fromBytes(retail);

            // 1. Wave 4A: CustomMusicLibrary::romComparableJson strips midiSource/midiTweaks.
            {
                QByteArray dummySong(64, 0);
                put32(dummySong, 0, 0x00000215U);
                const auto withMeta = CustomMusicLibrary::importCompiledMidi(
                    66, "Boss Theme", dummySong, 5000, true, 100, QByteArray("MThd\x00\x00\x00\x06", 8),
                    QJsonObject{{"tempoScalePercent", 110}});
                const auto withoutMeta = CustomMusicLibrary::importCompiledMidi(
                    66, "Boss Theme", dummySong, 5000, true, 100);
                QVERIFY(withMeta.json() != withoutMeta.json());
                QCOMPARE(withMeta.romComparableJson(), withoutMeta.romComparableJson());
            }

            // 2. Wave 4B: CampaignMap unused node 10 (null label pointer) never steals node 1 label.
            {
                auto p = Project::fromRom(rom);
                p.loadCampaignMap();
                auto map = *p.campaignMap();
                QVERIFY(map.label(10) < 0);
                map.setName(1, "Renamed Starting Site");
                QVERIFY(map.name(10) != "Renamed Starting Site");
            }

            // 3. Wave 3C: Graduation Oath expanded archetypes reject reserved flags 736..767 across
            //    consumableEffects and portalSpawner.
            {
                auto p = Project::fromRom(rom);
                p.loadGraduationOath();
                p.loadConsumableEffects();
                p.loadPortalSpawner();
                auto oath = *p.graduationOath();
                oath.addArchetype("Valkyrie");
                p.setGraduationOath(oath.json());

                auto ce = *p.consumableEffects();
                ce.setTree(1, QJsonArray{QJsonObject{{"type", "setStoryFlag"}, {"minimum", 740}, {"maximum", 740}}});
                p.setConsumableEffects(ce.json());
                const auto ceIssues = reservedOathStoryFlagIssues(p);
                QVERIFY(!ceIssues.isEmpty());
                QVERIFY(ceIssues.first().message.contains("740"));

                ce.restoreTree(1);
                p.setConsumableEffects(ce.json());
                QVERIFY(reservedOathStoryFlagIssues(p).isEmpty());

                auto ps = *p.portalSpawner();
                auto portal = PortalSpawner::defaultPortal(1, 100, 100, "OathFlagPortal", false);
                portal.startCondition = PortalStartCondition::StoryFlagSet;
                portal.startParam = 742;
                ps.addPortal(portal, p.classData());
                p.setPortalSpawner(ps.json());
                const auto psIssues = reservedOathStoryFlagIssues(p);
                QVERIFY(!psIssues.isEmpty());
                QVERIFY(psIssues.first().message.contains("742"));
            }

            // 4. Wave 4C: Fast 4 MiB RAM preflight estimator distinguishes healthy builds from
            //    oversubscribed B03-style combinations before invoking N64 compilation.
            {
                auto pHealthy = Project::fromRom(rom);
                pHealthy.loadTools();
                const auto b0 = pHealthy.estimate4MiBBudget();
                QVERIFY(!b0.exceedsHardFloor);

                auto pOver = Project::fromRom(rom);
                pOver.loadTools();
                pOver.loadScenarios();
                pOver.loadAttacks();
                pOver.loadTexts();
                pOver.loadIconArtwork();
                pOver.loadAnimationRoutes();
                pOver.loadPromotion();
                pOver.loadPortalSpawner();
                pOver.loadGraduationOath();
                for (int i = 0; i < 89; ++i) pOver.appendClass(5, QString("ExtraCls%1").arg(i));
                for (int i = 0; i < 173; ++i) pOver.appendItem(1, QString("ExtraItm%1").arg(i));
                for (int i = 0; i < 56; ++i) pOver.appendConsumable(1, QString("ExtraCon%1").arg(i));
                for (int i = 0; i < 61; ++i) pOver.createAttack(QString("ExtraAtk%1").arg(i));
                auto atkData = *pOver.attacks();
                auto e159 = atkData.entry(159);
                e159.visual.sizePercent = 125;
                e159.visual.hue = 30;
                AttackSound snd;
                snd.name = "TestBoom";
                snd.pcm = QByteArray(1600, 1);
                e159.visual.audio.enabled = true;
                e159.visual.audio.sounds.append(snd);
                atkData.set(159, e159);
                pOver.setAttacks(atkData.json());
                pOver.createScenarioBattlefield(69, 1, "exact", "OverStage");
                pOver.loadConsumableEffects();
                auto ceOver = *pOver.consumableEffects();
                ceOver.setTree(45, QJsonArray{QJsonObject{{"type", "heal"}, {"minimum", 50}, {"maximum", 50}}});
                pOver.setConsumableEffects(ceOver.json());
                pOver.createMovementType("ExtraMove", 1);
                auto sc = *pOver.scenarios();
                const auto cls = pOver.classData();
                while (sc.scenario(1).squads.size() < 25) sc.addSquad(1, 0, cls);
                pOver.setScenarios(sc.json());
                auto ps = *pOver.portalSpawner();
                ps.addPortal(PortalSpawner::defaultPortal(1, 100, 100, "OverPortal", false), cls);
                pOver.setPortalSpawner(ps.json());
                auto oath = *pOver.graduationOath();
                oath.addArchetype("OverArch");
                pOver.setGraduationOath(oath.json());
                auto tj = pOver.tools()->json();
                QJsonArray allBf;
                for (const auto &d : BugfixPack::catalog()) allBf.append(d.id);
                tj["bugfixes"] = allBf;
                tj["highAttackStreamSplit"] = true;
                auto gr = tj["gameRules"].toObject();
                gr["consumableBagCapacity"] = 254;
                tj["gameRules"] = gr;
                pOver.setTools(tj);
                const auto bOver = pOver.estimate4MiBBudget();
                QVERIFY2(bOver.exceedsHardFloor, qPrintable(bOver.summary));
            }
        });
    }

    void arena4mbDualEndPoseInvariant() {
        checked([&] {
            ShiftableComposer composer;
            ShiftableManifest manifest;
            addArena4mbLifetimeRules(composer, manifest);
            QVERIFY(manifest.arena4mbLifetime.value_or(false));
            const auto overrides = composer.compose();

            QString cutscenePoseSrc;
            QString battlePoseSrc;
            for (const auto &ov : overrides) {
                if (ov.unit == "src/lib/loader_0029a4c0/cutscene_pose_resource_cache.c")
                    cutscenePoseSrc = QString::fromUtf8(ov.source);
                else if (ov.unit == "src/overlays/descriptor_10/battle_pose_resources_and_image_masks.c")
                    battlePoseSrc = QString::fromUtf8(ov.source);
            }
            QVERIFY(!cutscenePoseSrc.isEmpty());
            QVERIFY(!battlePoseSrc.isEmpty());

            // Extract func_002A2718 body and verify dual-end segregation:
            // bottom-allocated input (resource_load_decompressed) paired with flag | 0x80.
            const qsizetype csPos = cutscenePoseSrc.indexOf("void *func_002A2718(");
            const qsizetype csEnd = cutscenePoseSrc.indexOf("void func_002A2964(", csPos);
            QVERIFY(csPos > 0 && csEnd > csPos);
            const QString csBody = cutscenePoseSrc.mid(csPos, csEnd - csPos);
            QVERIFY(csBody.contains("image = resource_load_decompressed(entry->resources[index + 4]);"));
            QVERIFY(csBody.contains("flag | 0x80"));
            QVERIFY2(!csBody.contains("resource_alloc_tree_scan"),
                     "func_002A2718 must not allocate input top-down while passing | 0x80");

            // Extract func_00206340 body and verify kind < 2 also allocates bottom-up.
            const qsizetype bPos = battlePoseSrc.indexOf("func_00206340(");
            const qsizetype bEnd = battlePoseSrc.indexOf("#define RESOLVE_SLOT", bPos);
            QVERIFY(bPos > 0 && bEnd > bPos);
            const QString bBody = battlePoseSrc.mid(bPos, bEnd - bPos);
            QVERIFY(bBody.contains("| 0x80U"));
            QVERIFY2(!bBody.contains("func_0002e348("),
                     "func_00206340 must not allocate input via top-down func_0002e348 while passing | 0x80U");
            QCOMPARE(bBody.count("decoded = resource_load_decompressed(record->field_08[originalIndex + 4]);"), 2);
        });
    }

    void highAttackAllBattleStreamSitesWired() {
        checked([&] {
            auto p = Project::fromRom(Rom::open(romPath));
            p.loadTools();
            auto s = p.tools()->json();
            s["highAttackStreamSplit"] = true;
            p.setTools(s);

            ShiftableComposer composer;
            ShiftableManifest manifest;
            QMap<QString, QByteArray> headerOverrides;
            composeBuiltinShiftableFeatures(p, composer, manifest, headerOverrides, {});
            QVERIFY(manifest.highAttack.value_or(false));
            const auto overrides = composer.compose();

            QMap<QString, QString> byUnit;
            for (const auto &ov : overrides)
                byUnit.insert(ov.unit, QString::fromUtf8(ov.source));

            // Helpers must live in always-resident ovl_10 (battle_scene_scenery_and_terrain.c),
            // NOT in slab:resource-loader-00213b10 which is unloaded during cutscenes/shop!
            QVERIFY(byUnit.contains("src/overlays/descriptor_10/battle_scene_scenery_and_terrain.c"));
            const QString scenery = byUnit.value("src/overlays/descriptor_10/battle_scene_scenery_and_terrain.c");
            QVERIFY(scenery.contains("void lc_alloc_battle_stream(void)"));
            QVERIFY(scenery.contains("void lc_free_battle_stream(BattleSceneContext *ctx)"));
            QVERIFY(scenery.contains("void lc_clear_battle_stream(BattleCommandStream *stream)"));
            QVERIFY(!byUnit.value("src/battle/loader_00213b10/battle_command_stream_and_stat_modifiers.c")
                         .contains("void lc_alloc_battle_stream(void)"));

            // Every BattleSceneContext allocator & teardown site must delegate to lc_alloc/lc_free
            // and ZERO sites may alias g_battle_command_stream to field_57E0!
            const QStringList allocUnits = {
                "src/overlays/descriptor_10/battle_scene_state.c",
                "src/lib/dispatcher_002a8d20/cutscene_battle_roster_and_draw.c",
                "src/lib/dispatcher_002ae3c0/cutscene_roster_actor_setup.c",
                "src/overlays/descriptor_16/shop_recovery_scene.c",
            };
            for (const auto &u : allocUnits) {
                QVERIFY2(byUnit.contains(u), qPrintable("Missing alloc override for " + u));
                QVERIFY2(byUnit.value(u).contains("lc_alloc_battle_stream();"),
                         qPrintable("Missing lc_alloc_battle_stream() in " + u));
                QVERIFY2(!byUnit.value(u).contains("g_battle_command_stream = (BattleCommandStream *)g_battle_scene_context->field_57E0;"),
                         qPrintable("Legacy field_57E0 alias still present in " + u));
            }
            const QStringList freeUnits = {
                "src/overlays/descriptor_10/battle_scene_state.c",
                "src/lib/dispatcher_002a8d20/cutscene_battle_fade_and_actor_helpers.c",
                "src/lib/dispatcher_002ae3c0/cutscene_actor_projection_and_scene_draw.c",
                "src/overlays/descriptor_16/shop_recovery_scene.c",
            };
            for (const auto &u : freeUnits) {
                QVERIFY2(byUnit.contains(u), qPrintable("Missing free override for " + u));
                QVERIFY2(byUnit.value(u).contains("lc_free_battle_stream(g_battle_scene_context);"),
                         qPrintable("Missing lc_free_battle_stream() in " + u));
            }
        });
    }

    void customMovementAllConsumersWired() {
        checked([&] {
            auto p = Project::fromRom(Rom::open(romPath));
            auto mv = p.movementTypes();
            const int id8 = mv.create("PlainCav", 2);
            const int id9 = mv.create("MarshCav", 6);
            const int id10 = mv.create("ForestCav", 3);
            const int id11 = mv.create("SnowCav", 5);
            QCOMPARE(id8, 8);
            QCOMPARE(id9, 9);
            QCOMPARE(id10, 10);
            QCOMPARE(id11, 11);
            p.setMovementTypes(mv.json());

            for (bool withAllBugfixes : {false, true}) {
                if (withAllBugfixes) {
                    auto tools = ToolSettings::load(p.rom());
                    auto tj = tools.json();
                    QJsonArray allIds;
                    for (const auto &def : BugfixPack::catalog())
                        allIds.append(def.id);
                    tj["bugfixes"] = allIds;
                    p.setTools(tj);
                }

                ShiftableComposer composer;
                ShiftableManifest manifest;
                QMap<QString, QByteArray> headerOverrides;
                if (withAllBugfixes)
                    addBugfixContributions(p, composer, manifest, false, false, false, false);
                BuiltinShiftableOptions opts;
                opts.movementActive = true;
                opts.movementCount = int(mv.entries().size());
                opts.movementRows = mv.entries().lastKey() + 1;
                composeBuiltinShiftableFeatures(p, composer, manifest, headerOverrides, opts);
                const auto overrides = composer.compose();

                QMap<QString, QString> byUnit;
                for (const auto &ov : overrides)
                    byUnit.insert(ov.unit, QString::fromUtf8(ov.source));

                // Detection-radius table D_801EB2F0 has only 8 floats (0..7); indices >= 10 are NaN.
                // Every consumer in ovl_07 must normalize via lc_movement_kind().
                const QString cursorHits = byUnit.value("src/lib/stage_map_cursor_hits_contacts_and_event_checks.c");
                QVERIFY(!cursorHits.isEmpty());
                QVERIFY2(!cursorHits.contains("D_801EB2F0[unit->field_70]"),
                         "Raw D_801EB2F0[unit->field_70] read remains (FPE crash on custom movement >= 10)");
                QCOMPARE(cursorHits.count("D_801EB2F0[(unit->field_70 == 0) ? 0 : lc_movement_kind(unit->field_70)]"), 2);
                QVERIFY(cursorHits.contains("lc_movement_rule((*member_slot)->field_70, 1)"));

                const QString ringDraw = byUnit.value("src/overlays/descriptor_07/func_00113C8C.c");
                QVERIFY(!ringDraw.isEmpty());
                QVERIFY2(!ringDraw.contains("D_801EB2F0[selected->unit_kind]") &&
                             !ringDraw.contains("D_801EB2F0[(unit)->unit_kind]"),
                         "Raw D_801EB2F0[unit_kind] read remains (FPE crash when selecting unit)");
                if (withAllBugfixes)
                    QVERIFY(ringDraw.contains("D_801EB2F0[((unit)->unit_kind == 0) ? 0 : lc_movement_kind((unit)->unit_kind)]"));
                else
                    QVERIFY(ringDraw.contains("D_801EB2F0[(selected->unit_kind == 0) ? 0 : lc_movement_kind(selected->unit_kind)]"));

                // Both 7-icon movement sheets must normalize custom movement IDs via lc_movement_kind().
                QVERIFY(byUnit.value("src/overlays/descriptor_09/stage_map_squad_summary.c")
                            .contains("lc_movement_kind((u32)movement + 1U)"));
                QVERIFY(byUnit.value("src/ui/dma_00087200/army_org_roster_rows_and_panel_widgets.c")
                            .contains("lc_movement_kind(index)"));

                // Remaining flight / immobile / cross-region / raw-resolver sites must all be wired.
                QVERIFY(byUnit.value("src/overlays/descriptor_07/map_unit_avoidance_and_idle_pursuit.c")
                            .contains("lc_movement_rule(unit_kind, 1)"));
                const QString cmdHandlers = byUnit.value("src/overlays/descriptor_07/stage_map_command_handlers.c");
                QCOMPARE(cmdHandlers.count("!lc_movement_rule(unit->unit_kind, 0)"), withAllBugfixes ? 2 : 1);
                QVERIFY(!cmdHandlers.contains("unit->unit_kind == 7"));
                const QString passability = byUnit.value("src/overlays/descriptor_07/stage_map_hit_tests_and_passability.c");
                QVERIFY(passability.contains(withAllBugfixes ? "!lc_movement_rule(raw_kind, 2)"
                                                             : "!lc_movement_rule(unit->unit_kind, 2)"));
                QVERIFY(byUnit.value("src/lib/stage_map_update_waypoint_labels.c")
                            .contains("lc_movement_rule(selected_unit->unit_kind, 1)"));
                QVERIFY(byUnit.value("src/overlays/scenario/loader_00165fc0/stage_map_unit_facing_selection.c")
                            .contains("lc_movement_rule(unit->unit_kind, 0)"));
                QCOMPARE(byUnit.value("src/overlays/descriptor_08/stage_map_marker_animation.c")
                             .count("lc_movement_rule("), 5); // 1 extern decl + 4 call sites
                QVERIFY(!byUnit.value("src/overlays/descriptor_08/stage_map_marker_animation.c")
                             .contains("unit_kind == 1"));
                QVERIFY(byUnit.value("src/overlays/descriptor_08/stage_map_marker_state_handlers.c")
                            .contains("lc_movement_rule(marker->unit->unit_kind, 1)"));
                QCOMPARE(byUnit.value("src/overlays/scenario/loader_0017f9c0/stage_map_clash_preview.c")
                             .count("lc_movement_rule(unit->unit_kind, 1)"), 2);
                QVERIFY(byUnit.value("src/lib/army_org_preview_squad_edit_stats.c").contains("lc_movement_raw("));
                QVERIFY(byUnit.value("src/lib/army_resolve_template_squad_movement.c").contains("lc_movement_raw("));
                QVERIFY(byUnit.value("src/overlays/descriptor_17/campaign_menu_army_presets.c").contains("lc_movement_raw("));
                QVERIFY(byUnit.value("src/ui/dma_00087200/army_org_squad_formation_menus.c").contains("lc_movement_raw("));
            }
        });
    }

    void allFeaturesAndAllBugfixesComposeCleanly() {
        checked([&] {
            const auto rom = Rom::fromBytes(retail);
            for (const bool withAllBugfixes : {false, true}) {
                auto p = Project::fromRom(rom);
                p.loadTools();
                p.loadScenarios();
                p.loadAttacks();
                p.loadTexts();
                p.loadPromotion();
                p.loadPortalSpawner();
                p.loadConsumableEffects();
                p.loadGraduationOath();

                p.appendClass(5, "StressKnight");
                p.appendItem(1, "StressBlade");
                p.appendConsumable(1, "StressPotion");
                p.createAttack("StressSpell");
                p.createMovementType("StressMove", 1);

                auto ce = *p.consumableEffects();
                ce.setTree(45, QJsonArray{QJsonObject{{"type", "heal"}, {"minimum", 40}, {"maximum", 40}}});
                p.setConsumableEffects(ce.json());

                auto ps = *p.portalSpawner();
                ps.addPortal(PortalSpawner::defaultPortal(1, 100, 100, "StressPortal", false), p.classData());
                p.setPortalSpawner(ps.json());

                auto oath = *p.graduationOath();
                oath.addArchetype("StressArch");
                p.setGraduationOath(oath.json());

                auto tj = p.tools()->json();
                QJsonArray bfs;
                if (withAllBugfixes) {
                    for (const auto &d : BugfixPack::catalog())
                        bfs.append(d.id);
                }
                tj["bugfixes"] = bfs;
                tj["highAttackStreamSplit"] = true;
                tj["chaosFrameCounter"] = true;
                tj["characterCardLuck"] = true;
                tj["squadMenuAlignment"] = true;
                tj["fatigueTierHud"] = true;
                auto gr = tj["gameRules"].toObject();
                gr["consumableBagCapacity"] = 120;
                tj["gameRules"] = gr;
                p.setTools(tj);

                ShiftableComposer composer;
                ShiftableManifest manifest;
                QMap<QString, QByteArray> headerOverrides;
                if (withAllBugfixes)
                    addBugfixContributions(p, composer, manifest, true, true, true, true);
                BuiltinShiftableOptions opts;
                opts.relocateAttacks = true;
                opts.attackCustomVisuals = true;
                opts.attackVisualEdits = true;
                opts.attackCustomAudio = true;
                opts.attackSharedPhysical = true;
                opts.customSquads = true;
                opts.expandedArmies = true;
                opts.relocateConsumables = true;
                opts.consumableCount = int(p.records(Table::Consumables).size());
                opts.bagCapacity = 120;
                opts.equipmentInventoryCapacity = int(p.records(Table::Items).size());
                opts.relocateConsumableEffects = true;
                opts.hasConsumableTrees = true;
                opts.relocateShops = true;
                opts.relocatePersuasion = true;
                opts.rewardsActive = true;
                opts.relocateIcons = true;
                opts.expandedClasses = true;
                opts.relocateMissionTables = true;
                opts.independentScenarioMembers = true;
                opts.independentTraining = true;
                opts.relocateLeaderAffinity = true;
                opts.relocateWeaponTypes = true;
                opts.relocateItemText = true;
                opts.relocateClassText = true;
                opts.relocateConsumableText = true;
                opts.relocateActionText = true;
                opts.relocateLocationText = true;
                opts.relocateCategoryIcons = true;
                opts.relocatePortraits = true;
                opts.relocateArmyArtwork = true;
                opts.movementActive = true;
                opts.movementRows = p.movementTypes().entries().lastKey() + 1;
                opts.movementCount = int(p.movementTypes().entries().size());
                opts.relocateClasses = true;
                opts.bodyHeightWide = true;
                opts.bodyMarkersWide = true;
                opts.relocateAnimationRoutes = true;
                opts.relocateDirectDescriptors = true;
                opts.retailEventGates = true;
                opts.customStoryFlags = true;
                opts.sceneLogic = true;
                opts.expandedEventDirectory = true;
                opts.worldMapRuntime = true;
                opts.needsMissionRuntime = true;
                opts.customMissionVictory = true;
                opts.relocatedBattlefieldRoots = true;
                opts.relocateItems = true;
                opts.hasClassDialoguePortraits = true;
                opts.classCount = int(p.records(Table::Classes).size());
                opts.familyTabs = true;
                opts.waveASaveRuntime = true;

                composeBuiltinShiftableFeatures(p, composer, manifest, headerOverrides, opts);
                const auto overrides = composer.compose();
                QVERIFY(overrides.size() > 80);

                QMap<QString, QString> byUnit;
                for (const auto &ov : overrides)
                    byUnit.insert(ov.unit, QString::fromUtf8(ov.source));

                // Spot-check key Track 2 boundary fixes composed cleanly in BOTH 0-bugfix & 88-bugfix modes.
                QVERIFY(byUnit.value("src/overlays/scenario/loader_001b2670/scenario_end_results_and_transformations.c")
                            .contains("lc_class_flags_key"));
                QVERIFY(byUnit.value("src/overlays/descriptor_10/battle_lookup_tables_and_utilities.c")
                            .contains("lc_battle_class_flag("));
                QVERIFY(byUnit.value("src/overlays/descriptor_14/cutscene_scene_helpers.c")
                            .contains("lc_identity_names[primary_class_id]"));
                QVERIFY(byUnit.value("src/overlays/scenario/loader_0017f9c0/stage_map_clash_preview.c")
                            .contains("if (index == -1) index = 0x010;"));
                QVERIFY(byUnit.value("src/ui/dma_00087200/army_org_menu_input_and_inventory.c")
                            .contains("lc_equipment_sort_names_key"));
                QVERIFY(byUnit.value("src/ui/dma_00087200/army_org_menu_sort_and_preview.c")
                            .contains("lc_compare_equip_names(second_id, first_id)"));
                QVERIFY(byUnit.value("src/overlays/descriptor_10/battle_art_tables.c")
                            .contains("(u32)(index & 0xFF) < 96U"));
                QVERIFY(byUnit.value("src/battle/battle_command_playback.c")
                            .contains("lc_visual_donor(command[4])"));
                QVERIFY(byUnit.value("src/lib/shop_purchase_quantity_limit.c")
                            .contains("if (!lc_free) return 0;"));
                QVERIFY(byUnit.value("src/lib/stage_map_dispatch_unit_updates.c")
                            .contains("if (limit > 60) limit = 60;"));
                QVERIFY(byUnit.value("src/lib/loader_0023b220/class_demo_attack_sequence.c")
                            .contains("u16 equipment[4];"));
                QVERIFY(byUnit.value("src/overlays/descriptor_17/campaign_menu_army_presets.c")
                            .contains("lc_clear_game_state(D_80196A58, 0x94);"));
            }
        });
    }
};

QTEST_GUILESS_MAIN(ShiftableComposerTests)
#include "shiftable_composer_tests.moc"
