#include "engine/campaign_map.h"
#include "engine/change_report.h"
#include "engine/effect_machine.h"
#include "engine/event_authoring.h"
#include "engine/event_flag_links.h"
#include "engine/event_flow.h"
#include "engine/event_lifter.h"
#include "engine/event_script.h"
#include "engine/event_simulator.h"
#include "engine/event_templates.h"
#include "engine/project.h"
#include "engine/retail_event_gate.h"
#include "engine/scene_events.h"
#include "engine/story_routes.h"
#include "rebuild/accepted_rom.h"
#include "rebuild/compiler.h"
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QTemporaryDir>
#include <QtTest>

using namespace lordly;

namespace {

// Execute an event handler on the ACTUAL retail OB64 MIPS event interpreter
// (func_00046854 at RAM 0x80170954) with mounted RAM tables for flags,
// consumables, equipment, town flags, world roads, Chaos Frame, and Goth!
struct MipsEventHarness {
    EffectMachine m;
    QMap<int, bool> flags;
    QMap<int, bool> transientFlags;
    QMap<int, bool> roads;
    QMap<int, quint16> translations;
    int lastAnswer = 1;
    QVector<int> scenesPlayed;

    void init(const Rom &rom, const QByteArray &programBytes, int row, int group) {
        constexpr quint32 progBase = 0x80600000;
        constexpr quint32 ctx = 0x80197b00;
        // Mount the retail OB64 resident event VM + getter/setter/altGetter/altSetter routines + inventory search helpers + dispatch tables.
        m.mount(0x8016B000, rom.bytes().mid(0x40F00, 0x7500), true);
        m.mount(0x8018F1B0, rom.bytes().mid(0x650B0, 0x250));
        m.mount(0x801906C8, rom.bytes().mid(0x665C8, 112 + 1308)); // story_event_map_scene_request + story_event_run_program jump tables
        m.mount(0x8018F2F8, rom.bytes().mid(0x651F8, 0x40)); // scene flags table at 0x8018F2F8 / 0x8018F304
        m.mount(progBase, programBytes);

        // Zero RAM backing stores for consumables (40*4), equipment (278*4), towns (32*0x24),
        // player roster (100*0x38), opposing roster (100*0x34), squad records (50*0x19),
        // clash descriptor (0x1C), stage ID (0x8018F480), history records (121*6), and event context.
        m.mount(0x8018F480, QByteArray(16, 0));
        m.mount(0x80193AC0, QByteArray(40 * 4, 0));
        m.mount(0x80193BC0, QByteArray(100 * 0x38, 0));
        m.mount(0x80196B00, QByteArray(278 * 4, 0));
        m.mount(0x801951C0, QByteArray(32 * 0x24, 0));
        m.mount(0x80195560, QByteArray(100 * 0x34, 0));
        m.mount(0x801971F0, QByteArray(50 * 0x19, 0));
        m.mount(0x801976D8, QByteArray(0x20, 0));
        m.mount(0x80197810, QByteArray(121 * 6, -1));
        m.mount(0x80197B00, QByteArray(0x80, 0));
        m.mount(0x80196A20, QByteArray(0xE0, 0));
        m.mount(0x80193670, QByteArray(0x80, 0));

        // Wire clean service hooks for persistent flags (getter/setter 12), dialogue answer (getter 18),
        // transient flags (getter/setter 27), world roads (getter/setter 23), rand(), and func_000492a0.
        constexpr quint32 svcFlagR = 0x80005100, svcFlagW = 0x80005104, svcDlg = 0x80005108;
        constexpr quint32 svcTransR = 0x8000510C, svcTransW = 0x80005110;
        constexpr quint32 svcRoadR = 0x80005114, svcRoadW = 0x80005118;
        constexpr quint32 svcRand = 0x8009C7CC;
        constexpr quint32 svcSceneStatus = 0x801733A0; // func_000492a0
        m.word(0x8018F1B0 + 12 * 4, svcFlagR);
        m.word(0x8018F220 + 12 * 4, svcFlagW);
        m.word(0x8018F1B0 + 18 * 4, svcDlg);
        m.word(0x8018F1B0 + 23 * 4, svcRoadR);
        m.word(0x8018F220 + 23 * 4, svcRoadW);
        m.word(0x8018F1B0 + 27 * 4, svcTransR);
        m.word(0x8018F220 + 27 * 4, svcTransW);

        m.service(svcFlagR, [&] {
            const int key = qint16(m.registers[4]);
            const int id = std::abs(key);
            const bool on = flags.value(id, false);
            m.registers[2] = (key < 0) ? (!on ? 1u : 0u) : (on ? 1u : 0u);
        });
        m.service(svcFlagW, [&] {
            const int id = qint16(m.registers[4]);
            flags[id] = (m.registers[6] == 1);
        });
        m.service(svcDlg, [&] {
            m.registers[2] = (m.registers[4] == 3) ? quint32(lastAnswer) : 0u;
        });
        m.service(svcRoadR, [&] {
            m.registers[2] = roads.value(qint16(m.registers[4]), false) ? 1u : 0u;
        });
        m.service(svcRoadW, [&] {
            roads[qint16(m.registers[4])] = (m.registers[6] != 0);
        });
        m.service(svcTransR, [&] {
            m.registers[2] = transientFlags.value(qint16(m.registers[4]), false) ? 1u : 0u;
        });
        m.service(svcTransW, [&] {
            transientFlags[qint16(m.registers[4])] = (m.registers[6] != 0);
        });
        m.service(svcRand, [&] {
            m.registers[2] = 1234u;
        });
        m.service(svcSceneStatus, [&] {
            m.registers[2] = 2u;
        });
        m.service(0x8009CC00, [&] {});

        m.registers[29] = 0x807FF000;
        m.byte(ctx + 0, quint8(group));
        m.byte(ctx + 1, 0);
        m.byte(ctx + 2, 0);
        m.half(ctx + 4, 0);
        m.half(ctx + 6, quint16(row));
        m.byte(0x801936A8, quint8(row));
    }

    int runToEnd(int entry) {
        constexpr quint32 progBase = 0x80600000;
        for (int guard = 0; guard < 16; ++guard) {
            m.registers[4] = progBase + quint32(entry);
            m.registers[29] = 0x807FF000;
            m.call(0x80170954);
            const int rc = int(m.registers[2]);
            if (rc == 0) return 0;
            if (rc == 1 && m.half(0x8018F1A2) == 0x8002) {
                scenesPlayed << int(m.half(0x8018F1A0) & 0x3FFF);
                // Advance cursor past 0x10 and resume, just like Director completion.
                m.half(0x80197B04, quint16(m.half(0x80197B04) + 1));
                continue;
            }
            return rc;
        }
        return -1;
    }
};

} // namespace

class EventSimulatorTests : public QObject {
    Q_OBJECT

  private slots:
    void mipsCrossCheckNewConditionsAndActions() {
        const auto path = qEnvironmentVariable("LORDLY_TEST_ROM");
        if (path.isEmpty())
            QSKIP("Private ROM required");
        const auto rom = Rom::open(path);
        const auto baseRow4 = SceneEvents::retailRow(rom, 4);

        // Build one comprehensive tree testing giveItem (consumable & equipment),
        // takeItem, itemCount, chaosDelta (up + clamped & down + clamped),
        // worldRoad (write + read), townOwner (write + read), calendar,
        // goth check, transientFlag (write + read), and choice branching!
        QJsonArray nodes{
            QJsonObject{{"type", "giveItem"}, {"inventory", "consumable"}, {"item", 1}, {"count", 3}},
            QJsonObject{{"type", "giveItem"}, {"inventory", "equipment"}, {"item", 7}, {"count", 2}},
            QJsonObject{{"type", "takeItem"}, {"inventory", "consumable"}, {"item", 1}, {"count", 1}},
            QJsonObject{
                {"type", "if"},
                {"condition", QJsonObject{{"type", "itemCount"}, {"inventory", "consumable"}, {"item", 1}, {"comparison", 10}, {"value", 2}}},
                {"then", QJsonArray{QJsonObject{{"type", "flag"}, {"flag", 300}, {"value", 1}}}},
                {"else", QJsonArray{}}},
            QJsonObject{
                {"type", "if"},
                {"condition", QJsonObject{{"type", "itemCount"}, {"inventory", "equipment"}, {"item", 7}, {"comparison", 14}, {"value", 2}}},
                {"then", QJsonArray{QJsonObject{{"type", "flag"}, {"flag", 301}, {"value", 1}}}},
                {"else", QJsonArray{}}},
            QJsonObject{{"type", "chaosDelta"}, {"delta", 15}},
            QJsonObject{{"type", "chaosDelta"}, {"delta", -5}},
            QJsonObject{{"type", "worldRoad"}, {"road", 12}, {"open", true}},
            QJsonObject{
                {"type", "if"},
                {"condition", QJsonObject{{"type", "worldRoad"}, {"road", 12}, {"value", 1}}},
                {"then", QJsonArray{QJsonObject{{"type", "flag"}, {"flag", 302}, {"value", 1}}}},
                {"else", QJsonArray{}}},
            QJsonObject{{"type", "townOwner"}, {"town", 3}, {"owner", "player"}},
            QJsonObject{
                {"type", "if"},
                {"condition", QJsonObject{{"type", "townOwner"}, {"town", 3}, {"owner", "player"}, {"value", 1}}},
                {"then", QJsonArray{QJsonObject{{"type", "flag"}, {"flag", 303}, {"value", 1}}}},
                {"else", QJsonArray{}}},
            QJsonObject{{"type", "transientFlag"}, {"flag", 9}, {"value", 1}},
            QJsonObject{
                {"type", "if"},
                {"condition", QJsonObject{{"type", "transientFlag"}, {"flag", 9}, {"value", 1}}},
                {"then", QJsonArray{QJsonObject{{"type", "flag"}, {"flag", 304}, {"value", 1}}}},
                {"else", QJsonArray{}}},
            QJsonObject{
                {"type", "if"},
                {"condition", QJsonObject{{"type", "goth"}, {"amount", 5000}, {"comparison", 14}}},
                {"then", QJsonArray{QJsonObject{{"type", "flag"}, {"flag", 305}, {"value", 1}}}},
                {"else", QJsonArray{}}},
            QJsonObject{
                {"type", "if"},
                {"condition", QJsonObject{{"type", "calendar"}, {"field", "month"}, {"comparison", 10}, {"value", 5}}},
                {"then", QJsonArray{QJsonObject{{"type", "flag"}, {"flag", 306}, {"value", 1}}}},
                {"else", QJsonArray{}}},
            QJsonObject{
                {"type", "choice"},
                {"scene", 12},
                {"branches", QJsonArray{
                    QJsonObject{{"answer", 1}, {"nodes", QJsonArray{QJsonObject{{"type", "flag"}, {"flag", 307}, {"value", 1}}}}},
                    QJsonObject{{"answer", 255}, {"nodes", QJsonArray{QJsonObject{{"type", "flag"}, {"flag", 308}, {"value", 1}}}}}}}},
        };

        QJsonObject tree{
            {"id", "mips-parity-test"},
            {"name", "MIPS Parity Test"},
            {"group", 2},
            {"nodes", nodes}};

        const auto compiled = EventAuthoring::compile(baseRow4, 4, QJsonArray{tree}, {});
        const auto entries = EventAuthoring::entries(baseRow4, 4, QJsonArray{tree}, {});
        const int entry = entries.value("mips-parity-test", -1);
        QVERIFY(entry >= baseRow4.size());

        // 1) Run on our headless EventSimulator
        EventSimulationState st;
        st.chaosFrame = 50;
        st.goth = 8000;
        st.calendarMonth = 5;
        st.defaultAnswer = 255;
        const auto sim = EventSimulator::simulateProgram(compiled, 4, 2, st, entry);
        QCOMPARE(sim.status, QString("completed"));
        QCOMPARE(sim.finalState.consumableOwned(1), 2);
        QCOMPARE(sim.finalState.equipmentOwned(7), 2);
        QCOMPARE(sim.finalState.chaosFrame, 60);
        QCOMPARE(sim.flagChanges.value(300, false), true);
        QCOMPARE(sim.flagChanges.value(301, false), true);
        QCOMPARE(sim.flagChanges.value(302, false), true);
        QCOMPARE(sim.flagChanges.value(303, false), true);
        QCOMPARE(sim.flagChanges.value(304, false), true);
        QCOMPARE(sim.flagChanges.value(305, false), true);
        QCOMPARE(sim.flagChanges.value(306, false), true);
        QCOMPARE(sim.flagChanges.value(307, false), false);
        QCOMPARE(sim.flagChanges.value(308, false), true);

        // 2) Run the EXACT SAME compiled bytecode on the ACTUAL retail OB64 MIPS VM!
        try {
            MipsEventHarness mips;
            mips.init(rom, compiled, 4, 2);
            mips.m.byte(0x801936A9, 50);       // Chaos Frame = 50
            mips.m.word(0x80196A6C, 8000);     // Goth = 8000
            mips.m.byte(0x80196A32, 5);        // Calendar Month = 5
            mips.lastAnswer = 255;
            QCOMPARE(mips.runToEnd(entry), 0);

            // Verify MIPS RAM matches EventSimulator 100%!
            QCOMPARE(int(mips.m.half(0x80193AC0)), 1);    // Consumable slot 0 item ID = 1
            QCOMPARE(int(mips.m.byte(0x80193AC3)), 2);    // Consumable slot 0 owned = 2 (3 - 1)
            QCOMPARE(int(mips.m.half(0x80196B00)), 7);    // Equipment slot 0 item ID = 7
            QCOMPARE(int(mips.m.byte(0x80196B03)), 2);    // Equipment slot 0 owned = 2
            QCOMPARE(int(mips.m.byte(0x801936A9)), 60);   // Chaos Frame = 50 + 15 - 5 = 60
            QCOMPARE(int(mips.m.half(0x801951CC + 2 * 0x24) & 6), 2); // Town 3 (idx 2) = player (bit 2)
            QCOMPARE(mips.roads.value(12, false), true);
            QCOMPARE(mips.transientFlags.value(9, false), true);
            for (int f : {300, 301, 302, 303, 304, 305, 306, 308})
                QVERIFY2(mips.flags.value(f, false), qPrintable(QString("MIPS VM missed flag %1").arg(f)));
            QVERIFY(!mips.flags.value(307, false));
            QCOMPARE(mips.scenesPlayed, QVector<int>{12});
        } catch (const std::exception &e) {
            QFAIL(qPrintable(QString("MIPS VM threw: %1").arg(e.what())));
        }
    }

    void unlockGlobalSixGroupAndOneGroupRows() {
        const auto path = qEnvironmentVariable("LORDLY_TEST_ROM");
        if (path.isEmpty())
            QSKIP("Private ROM required");
        const auto rom = Rom::open(path);
        // Verify Rows 1, 62 (Endings), 66 (Historical), 68 (Training), 110..114 (Chapter Intros) are all supported!
        for (int r : {1, 62, 66, 68, 110, 111, 112, 113, 114}) {
            QVERIFY2(EventAuthoring::supported(r), qPrintable(QString("Row %1 should be supported").arg(r)));
            const auto base = SceneEvents::retailRow(rom, r);
            const int grp = (r == 68) ? 3 : 0;
            QJsonObject tree{
                {"id", QString("global-row-%1").arg(r)},
                {"name", QString("Test Global Row %1").arg(r)},
                {"group", grp},
                {"nodes", QJsonArray{QJsonObject{{"type", "flag"}, {"flag", 320}, {"value", 1}}}}};
            try {
                const auto compiled = EventAuthoring::compile(base, r, QJsonArray{tree}, {});
                QVERIFY(compiled.size() > base.size());
                const int hdrBytes = (base.size() >= 2 && u16(base, 0) == 2) ? 2 : 12;
                QVERIFY(compiled.mid(hdrBytes, base.size() - hdrBytes) == base.mid(hdrBytes));
                const auto entries = EventAuthoring::entries(base, r, QJsonArray{tree}, {});
                const auto sim = EventSimulator::simulateProgram(compiled, r, grp, {}, entries.value(tree["id"].toString()));
                QCOMPARE(sim.status, QString("completed"));
                QCOMPARE(sim.flagChanges.value(320, false), true);
            } catch (const std::exception &e) {
                QFAIL(qPrintable(QString("Row %1 failed: %2").arg(r).arg(e.what())));
            }
        }
        // Row 0, Row 70 (World Map), and Row 67 (Hugo shared-routine) must remain guarded.
        QVERIFY(!EventAuthoring::supported(0));
        QVERIFY(!EventAuthoring::supported(67));
        QVERIFY(!EventAuthoring::supported(70));
    }

    void retailLifterRoundTrip() {
        const auto path = qEnvironmentVariable("LORDLY_TEST_ROM");
        if (path.isEmpty())
            QSKIP("Private ROM required");
        const auto rom = Rom::open(path);
        const auto row4 = SceneEvents::retailRow(rom, 4);
        const auto handlers = EventScript::decode(row4, 4);
        int liftedCount = 0;
        for (const auto &h : handlers) {
            const auto res = EventLifter::lift(row4, 4, h.group, h.entry, h.title);
            if (!res.ok) continue;
            ++liftedCount;
            // Compile the lifted tree and verify simulation matches the retail handler!
            const auto compiled = EventAuthoring::compile(row4, 4, QJsonArray{res.tree}, {});
            const auto entries = EventAuthoring::entries(row4, 4, QJsonArray{res.tree}, {});
            const int newEntry = entries.value(res.tree["id"].toString(), -1);
            QVERIFY(newEntry >= row4.size());

            EventSimulationState st;
            if (res.tree.contains("target")) {
                if (h.group <= 2) st.targetTown = res.tree["target"].toInt(1);
                else st.targetSquad = res.tree["target"].toInt(0);
            }
            const auto simRetail = EventSimulator::simulateProgram(row4, 4, h.group, st, h.entry);
            const auto simLifted = EventSimulator::simulateProgram(compiled, 4, h.group, st, newEntry);
            QCOMPARE(simLifted.scenesPlayed.size(), simRetail.scenesPlayed.size());
            if (!simRetail.scenesPlayed.isEmpty())
                QCOMPARE(simLifted.scenesPlayed.first().selector, simRetail.scenesPlayed.first().selector);
            QCOMPARE(simLifted.flagChanges, simRetail.flagChanges);
        }
        QVERIFY2(liftedCount >= 3, qPrintable(QString("Expected >=3 liftable retail handlers in Row 4, got %1").arg(liftedCount)));
    }

    void diagnosticsAndCustomTemplates556() {
        const auto path = qEnvironmentVariable("LORDLY_TEST_ROM");
        if (path.isEmpty())
            QSKIP("Private ROM required");
        const auto rom = Rom::open(path);
        auto proj = Project::fromRom(rom);
        proj.loadSceneEvents();
        proj.loadScenePrograms();
        auto ev = *proj.sceneEvents();
        const auto &sp = *proj.scenePrograms();

        // 1) Shadowed world map rule warning
        ev.setWorldRules(6, QJsonArray{
            QJsonObject{{"event", 4}, {"clearFrom", 200}, {"clearTo", 255}, {"conditions", QJsonArray{}}},
            QJsonObject{{"event", 71}, {"clearFrom", 200}, {"clearTo", 255}, {"conditions", QJsonArray{}}}});

        // 2) Orphan custom flag (written, never read) + custom template 556 recruit
        const int customFlag = ev.createFlag("Schism Orphan Flag");
        ev.setTrees(4, QJsonArray{QJsonObject{
            {"id", "custom-tpl-rule"},
            {"name", "Recruit Custom 556"},
            {"group", 2},
            {"nodes", QJsonArray{
                QJsonObject{{"type", "flag"}, {"flag", customFlag}, {"value", 1}},
                QJsonObject{{"type", "recruit"}, {"template", 556}, {"mode", 1}}}}}}, sp);

        // With templateCount=556, template 556 is flagged as dangling!
        const auto diags556 = EventSimulator::diagnostics(rom, ev, sp, 556, -1);
        bool sawShadow = false, sawOrphan = false, sawDangling = false;
        for (const auto &d : diags556) {
            if (d.code == "shadowed-world-rule") sawShadow = true;
            if (d.code == "flag-written-never-read" && d.flag == customFlag) sawOrphan = true;
            if (d.code == "dangling-template") sawDangling = true;
        }
        QVERIFY(sawShadow);
        QVERIFY(sawOrphan);
        QVERIFY(sawDangling);

        // With templateCount=560 (custom templates added), template 556 is VALID!
        const auto diags560 = EventSimulator::diagnostics(rom, ev, sp, 560, 4);
        for (const auto &d : diags560)
            QVERIFY2(d.code != "dangling-template", qPrintable(d.message));

        // Verify EventSimulationState::fromJson and EventSimulationResult::toJson round-trip!
        const auto state = EventSimulationState::fromJson(QJsonObject{
            {"chaos", 75}, {"goth", 12000}, {"targetTown", 1},
            {"flags", QJsonObject{{"102", true}}},
            {"consumables", QJsonObject{{"1", 4}}}});
        QCOMPARE(state.chaosFrame, 75);
        QCOMPARE(int(state.goth), 12000);
        QCOMPARE(state.consumableOwned(1), 4);

        const auto sim = EventSimulator::simulateGroup(rom, ev, 4, 2, state);
        const auto json = sim.toJson();
        QCOMPARE(json["row"].toInt(), 4);
        QVERIFY(json["recruits"].isArray());
    }

    void canonicalScenarioNamesAndCatalogs() {
        auto readJson = [](const QString &res) -> QJsonObject {
            QFile f(res);
            if (!f.open(QIODevice::ReadOnly))
                return {};
            return QJsonDocument::fromJson(f.readAll()).object();
        };
        const auto srcRoot = QString::fromUtf8(LORDLY_SOURCE_DIR);
        const auto entryTitles = readJson(srcRoot + "/game/encounters/entry-titles.json")["titles"].toObject();
        const auto labelsRoot = readJson(":/game/encounters/labels.json");
        const auto seederRoot = readJson(srcRoot + "/game/seeder/mission-labels.json");
        QVERIFY(!entryTitles.isEmpty());
        QVERIFY(!labelsRoot.isEmpty());
        QVERIFY(!seederRoot.isEmpty());
        const auto labels = labelsRoot["labels"].toObject();
        QSet<int> devKeys;
        for (const auto &v : labelsRoot["devKeys"].toArray())
            devKeys.insert(v.toInt());

        // 1. Every non-Dev scenario key in labels.json must include its verified US Rev 0 title card.
        for (auto it = entryTitles.cbegin(); it != entryTitles.cend(); ++it) {
            const int key = it.key().toInt();
            if (devKeys.contains(key))
                continue;
            const QString card = it.value().toString();
            const QString lbl = labels[it.key()].toString();
            QVERIFY2(lbl.contains(card),
                     qPrintable(QString("Key %1 label '%2' missing verified card '%3'").arg(key).arg(lbl, card)));
            QVERIFY2(!lbl.contains(QChar(0x2014)), qPrintable(QString("Em-dash found in label %1: %2").arg(key).arg(lbl)));
        }

        // 2. Event row titles, arrival handlers, and completion flags must match verified ROM names cleanly.
        QCOMPARE(EventScript::rowName(27), QString("27 · Fair Heights · The Eastern Orthodox Church"));
        QCOMPARE(EventScript::rowName(26), QString("26 · Gules Hills · Brigade of Radiant Cross"));
        QCOMPARE(EventScript::rowName(32), QString("32 · Tremos Mountains (North) · No Man's Land (First Route)"));
        QCOMPARE(EventScript::rowName(35), QString("35 · Tremos Mountains (South) · The Mercenaries"));
        QCOMPARE(EventScript::rowName(38), QString("38 · Romulus · Betrayal (Xevec)"));
        QCOMPARE(EventScript::rowName(39), QString("39 · Romulus · Separate Ways (Dio)"));
        QCOMPARE(EventScript::rowName(91), QString("91 · Area Investigation · Fair Heights · The Eastern Orthodox Church"));
        QCOMPARE(EventScript::flagName(124), QString("Flag 124 (Fair Heights · The Eastern Orthodox Church completed)"));
        QCOMPARE(EventScript::flagName(123), QString("Flag 123 (Gules Hills · Brigade of Radiant Cross completed)"));

        const auto sem = readJson(":/game/director/event-semantics.json");
        const auto rows = sem["rows"].toObject();
        for (auto it = rows.cbegin(); it != rows.cend(); ++it) {
            const QString title = it.value().toObject()["title"].toString();
            QVERIFY2(!title.contains("Area Investigation of:"), qPrintable(title));
            QVERIFY2(!title.contains("Area investigation:"), qPrintable(title));
            QVERIFY2(!title.contains("No Mans Land"), qPrintable(title));
            QVERIFY2(!title.contains("Brigade of the Radiant Cross"), qPrintable(title));
            QVERIFY2(!title.contains("Visitors from the West"), qPrintable(title));
            QVERIFY2(!title.contains(QChar(0x2014)), qPrintable(title));
        }
        bool sawLoc16Story = false, sawLoc16Inv = false;
        for (const auto &hv : rows["0"].toObject()["handlers"].toArray()) {
            const QString ht = hv.toObject()["title"].toString();
            QVERIFY2(!ht.contains("World story entry"), qPrintable(ht));
            if (ht == "Story Arrival · Loc 16 (Fair Heights)")
                sawLoc16Story = true;
        }
        for (const auto &hv : rows["70"].toObject()["handlers"].toArray()) {
            const QString ht = hv.toObject()["title"].toString();
            QVERIFY2(!ht.contains("World investigation entry"), qPrintable(ht));
            if (ht == "Area Investigation Arrival · Loc 16 (Fair Heights)")
                sawLoc16Inv = true;
        }
        QVERIFY(sawLoc16Story);
        QVERIFY(sawLoc16Inv);
    }

    void track3EventGateGothAndLifterOpcodes() {
        const auto path = qEnvironmentVariable("LORDLY_TEST_ROM");
        if (path.isEmpty())
            QSKIP("Private ROM required");
        const auto rom = Rom::open(path);

        // 1. Verify 0x2D Goth branch is now supported by RetailEventGate on retail ROM rows!
        int gothRow = -1, gothCmpOffset = -1;
        QByteArray gothRetail;
        for (int r = 4; r <= 115 && gothRow < 0; ++r) {
            if (!EventAuthoring::supported(r) || r == 68) continue;
            const auto bytes = SceneEvents::retailRow(rom, r);
            if (bytes.size() < 14 || u16(bytes, 0) == 2) continue;
            for (const auto &h : EventScript::decode(bytes, r)) {
                for (const auto &step : h.steps) {
                    if (step.offset >= 12 && step.offset + 2 <= bytes.size() && u8(bytes, step.offset) == 0x2d) {
                        gothRow = r;
                        gothCmpOffset = step.offset;
                        gothRetail = bytes;
                        break;
                    }
                }
                if (gothRow >= 0) break;
            }
        }
        QVERIFY2(gothRow >= 0, "Expected at least one retail 0x2D Goth branch in ROM");
        QVERIFY(RetailEventGate::supports(gothRetail, gothRow, gothCmpOffset));
        const auto gated = RetailEventGate::compile(
            gothRetail, gothRetail, gothRow,
            QJsonObject{{QString::number(gothCmpOffset),
                         QJsonObject{{"mode", "if"},
                                     {"condition", QJsonObject{{"type", "flag"}, {"flag", 310}, {"value", 1}}},
                                     {"yes", "original"},
                                     {"no", "no"}}}});
        QVERIFY(gated.size() > gothRetail.size());
        const auto row4 = SceneEvents::retailRow(rom, 4);

        // 2. Verify Track 3.2 authored step types (reportVariant, reportScene, promoteClass, transitionRequest, rawStep, multi-option choice)
        //    compile cleanly and round-trip through EventLifter::lift!
        try {
            QJsonObject liftedTree{
                {"id", "track3-opcodes"},
                {"name", "Track 3 Opcodes"},
                {"group", 2},
                {"nodes", QJsonArray{
                    QJsonObject{{"type", "reportVariant"}, {"subject", 2}, {"variant", 3}},
                    QJsonObject{{"type", "reportScene"}, {"scene", 12}},
                    QJsonObject{{"type", "promoteClass"}, {"matchClass", 5}, {"newPrimary", 6}, {"newSecondary", 0}},
                    QJsonObject{{"type", "rawStep"}, {"hex", "1805"}},
                    QJsonObject{
                        {"type", "choice"},
                        {"scene", 12},
                        {"branches", QJsonArray{
                            QJsonObject{{"answer", 1}, {"nodes", QJsonArray{QJsonObject{{"type", "flag"}, {"flag", 311}, {"value", 1}}}}},
                            QJsonObject{{"answer", 2}, {"nodes", QJsonArray{QJsonObject{{"type", "flag"}, {"flag", 312}, {"value", 1}}}}},
                            QJsonObject{{"answer", 3}, {"nodes", QJsonArray{QJsonObject{{"type", "flag"}, {"flag", 313}, {"value", 1}}}}}}},
                        {"otherwise", QJsonArray{QJsonObject{{"type", "flag"}, {"flag", 314}, {"value", 1}}}}},
                    QJsonObject{{"type", "transitionRequest"}, {"token", 27}}}}};
            const auto compiled = EventAuthoring::compile(row4, 4, QJsonArray{liftedTree}, {});
            const auto entries = EventAuthoring::entries(row4, 4, QJsonArray{liftedTree}, {});
            const auto lifted = EventLifter::lift(compiled, 4, 2, entries.value("track3-opcodes"));
            QVERIFY2(lifted.ok, qPrintable(lifted.reason));
            const auto nodes = lifted.tree["nodes"].toArray();
            QCOMPARE(nodes[0].toObject()["type"].toString(), QString("reportVariant"));
            QCOMPARE(nodes[0].toObject()["subject"].toInt(), 2);
            QCOMPARE(nodes[0].toObject()["variant"].toInt(), 3);
            QCOMPARE(nodes[1].toObject()["type"].toString(), QString("reportScene"));
            QCOMPARE(nodes[1].toObject()["scene"].toInt(), 12);
            QCOMPARE(nodes[2].toObject()["type"].toString(), QString("promoteClass"));
            QCOMPARE(nodes[2].toObject()["matchClass"].toInt(), 5);
            QCOMPARE(nodes[2].toObject()["newPrimary"].toInt(), 6);
            QCOMPARE(nodes[3].toObject()["type"].toString(), QString("rawStep"));
            QCOMPARE(nodes[3].toObject()["hex"].toString(), QString("1805"));
            QCOMPARE(nodes[4].toObject()["type"].toString(), QString("choice"));
            QCOMPARE(nodes[4].toObject()["branches"].toArray().size(), 3);
            QCOMPARE(nodes[4].toObject()["otherwise"].toArray().size(), 1);
            QCOMPARE(nodes[5].toObject()["type"].toString(), QString("transitionRequest"));
            QCOMPARE(nodes[5].toObject()["token"].toInt(), 27);
        } catch (const std::exception &e) {
            QFAIL(e.what());
        }
    }

    void retailSkipReplaceNodesChaosFrameAndChapter3Workflow() {
        const auto path = qEnvironmentVariable("LORDLY_TEST_ROM");
        if (path.isEmpty())
            QSKIP("Private ROM required");
        try {
            const auto rom = Rom::open(path);
            auto proj = Project::fromRom(rom);
            proj.loadCampaignMap();
            proj.loadScenePrograms();
            proj.loadSceneEvents();
            proj.loadDialogues();

            // 1. Track 5: Duplicate World Map name disambiguation without mutating ROM-persisted name().
            auto map = *proj.campaignMap();
            QCOMPARE(map.displayName(14), QString("Tremos Mountains (South)"));
            QCOMPARE(map.displayName(21), QString("Tremos Mountains (North)"));
            QCOMPARE(map.name(14), QString("Tremos Mountains"));
            QCOMPARE(map.name(21), QString("Tremos Mountains"));
            map.setName(7, map.name(6)); // Create a custom duplicate name at different latitude
            QVERIFY(map.displayName(6) != map.displayName(7));
            QCOMPARE(map.name(6), map.name(7));
            map = *proj.campaignMap();

            auto ev = *proj.sceneEvents();
            const auto &sp = *proj.scenePrograms();
            const auto &dlg = *proj.dialogues();

            // 2. Track 3: Vanilla reverse World Map impact queries surface real lockouts (including Row 31 -> Vert Plateau!).
            auto hasLockoutRow = [&](int node, int row) {
                for (const auto &imp : EventFlagLinks::worldLocationImpacts(rom, ev, sp, node))
                    if (imp.row == row && (imp.hidesLocation || imp.clearsMarker))
                        return true;
                return false;
            };
            QVERIFY(hasLockoutRow(14, 28));
            QVERIFY(hasLockoutRow(14, 29));
            QVERIFY(hasLockoutRow(18, 35));
            QVERIFY(hasLockoutRow(33, 35));
            QVERIFY(hasLockoutRow(33, 31));

            // 3. Track 1 & 2: Inspect Row 35 Group 5, skip Capitrium marker clear + Road 2 (Capitrium) & Road 3 (Vert Plateau) 0x1b chains.
            const auto row35Flow = EventFlow::read(rom, ev, sp, 35, true, true, &map, &dlg);
            StoryAction clearCapAct, worldStreamAct;
            int tailStartOffset = -1;
            for (const auto &e : row35Flow) {
                if (e.group != 5) continue;
                for (const auto &a : e.actions) {
                    if (a.title.startsWith("Save world-map scroll") && tailStartOffset < 0)
                        tailStartOffset = a.instructions.first();
                    if (a.title.contains("Clear active scenario marker") && a.title.contains("Capitrium"))
                        clearCapAct = a;
                    if (a.title.startsWith("Update world map") && !a.worldChains.isEmpty())
                        worldStreamAct = a;
                }
            }
            QVERIFY2(clearCapAct.skippable && clearCapAct.skipOffsets.size() == 1,
                     qPrintable("Expected skippable Clear active scenario marker on Capitrium: " + clearCapAct.title));
            QVERIFY2(tailStartOffset >= 0, "Expected Save world-map scroll offset in Row 35 Group 5");
            QVERIFY2(!worldStreamAct.worldChains.isEmpty(), "Expected grouped worldChains in Row 35 Update world map");

            // Track 2: Mode 3 label is renamed cleanly to "Keep icon unchanged (road only)".
            bool sawMode3Label = false;
            for (const auto &f : worldStreamAct.fields)
                if (f.kind == "named-state" && f.choices.value(3) == "Keep icon unchanged (road only)")
                    sawMode3Label = true;
            QVERIFY(sawMode3Label);

            StoryWorldChain hideCapChain, hideVertChain;
            for (const auto &ch : worldStreamAct.worldChains) {
                if (ch.locationIds.contains(18) && ch.title.contains("Hide")) hideCapChain = ch;
                if (ch.locationIds.contains(33) && ch.title.contains("Hide")) hideVertChain = ch;
            }
            QVERIFY2(hideCapChain.anchorOffset >= 0 && !hideCapChain.offsets.isEmpty(), "Missing hide-Capitrium chain");
            QVERIFY2(hideVertChain.anchorOffset >= 0 && !hideVertChain.offsets.isEmpty(), "Missing hide-Vert-Plateau chain");

            const auto origRow35 = ev.program(35, true);
            ev.setRetailSkip(35, clearCapAct.skipAnchor, clearCapAct.skipOffsets, sp);
            ev.setRetailSkip(35, hideCapChain.anchorOffset, hideCapChain.offsets, sp);
            ev.setRetailSkip(35, hideVertChain.anchorOffset, hideVertChain.offsets, sp);

            const auto patchedRow35 = ev.program(35, true);
            QCOMPARE(patchedRow35.size(), origRow35.size());
            // Skipped offsets are patched to native 0x00 0x00; preceding register loads remain untouched!
            for (int off : clearCapAct.skipOffsets)
                QCOMPARE(u16(patchedRow35, off), quint16(0x0000));
            QCOMPARE(u16(patchedRow35, clearCapAct.instructions.first()), u16(origRow35, clearCapAct.instructions.first()));
            for (int off : hideCapChain.offsets)
                QCOMPARE(u16(patchedRow35, off), quint16(0x0000));
            for (int off : hideVertChain.offsets)
                QCOMPARE(u16(patchedRow35, off), quint16(0x0000));
            // Final stream-end 0x1B 0xFF must NOT be NOP'd!
            const int lastStreamInstr = worldStreamAct.instructions.last();
            QCOMPARE(u16(patchedRow35, lastStreamInstr), quint16(0x1bff));

            // EventFlow::read projects [Skipped] cleanly!
            const auto row35After = EventFlow::read(rom, ev, sp, 35, true, true, &map, &dlg);
            bool sawSkippedClear = false, sawSkippedChains = false;
            for (const auto &e : row35After) {
                if (e.group != 5) continue;
                for (const auto &a : e.actions) {
                    if (a.skipAnchor == clearCapAct.skipAnchor && a.skipped && a.title.startsWith("[Skipped] "))
                        sawSkippedClear = true;
                    if (!a.worldChains.isEmpty()) {
                        int skippedCount = 0;
                        for (const auto &ch : a.worldChains)
                            if (ch.skipped) ++skippedCount;
                        if (skippedCount == 2) sawSkippedChains = true;
                    }
                }
            }
            QVERIFY(sawSkippedClear);
            QVERIFY(sawSkippedChains);

            // Execute patched Row 35 Group 5 tail on the ACTUAL retail OB64 MIPS event interpreter!
            {
                MipsEventHarness mips;
                mips.init(rom, patchedRow35, 35, 5);
                mips.m.mount(0x80193A80, QByteArray(0x20, 0)); // D_80193A8C world-stream pointer
                constexpr quint32 svcMapLocW = 0x80005120, svcMarkerW = 0x80005124;
                mips.m.word(0x8018F220 + 22 * 4, svcMapLocW);
                mips.m.word(0x8018F2C0 + 10 * 4, svcMarkerW);
                QMap<int, int> mapStates, markerStates;
                mips.m.service(svcMapLocW, [&] {
                    mapStates[qint16(mips.m.registers[4])] = int(mips.m.registers[6]);
                });
                mips.m.service(svcMarkerW, [&] {
                    markerStates[qint16(mips.m.registers[4])] = int(mips.m.registers[6]);
                });
                QCOMPARE(mips.runToEnd(tailStartOffset), 1); // 68 00; 11 00 Return to gameplay returns 1
                // Capitrium (18) marker must NOT have been cleared, while Tremos South (14) WAS cleared!
                QVERIFY(!markerStates.contains(18));
                QCOMPARE(markerStates.value(14, -1), 0);
                QCOMPARE(mapStates.value(14, -1), 1);
                QVERIFY(mips.flags.value(132, false));
                // Verify D_80197B20 world-reveal stream is contiguously packed with Road 2 & Road 3 completely absent!
                QVector<int> streamBytes;
                for (int i = 0; i < 16; ++i) {
                    const int b = int(mips.m.byte(0x80197B20 + quint32(i)));
                    streamBytes << b;
                    if (i > 0 && streamBytes[i - 1] == 0xff && b == 0xff) break;
                }
                const QVector<int> expectedStream{21, 6, 255, 14, 3, 21, 2, 255, 255};
                QCOMPARE(streamBytes, expectedStream);
            }

            // Unchecking a skip restores original bytes identically.
            ev.setRetailSkip(35, clearCapAct.skipAnchor, {}, sp);
            QCOMPARE(u16(ev.program(35, true), clearCapAct.skipOffsets.first()),
                     u16(origRow35, clearCapAct.skipOffsets.first()));
            // Re-apply Row 35 clear skip, then also skip Row 28 / Row 29 / Row 31 lockouts!
            ev.setRetailSkip(35, clearCapAct.skipAnchor, clearCapAct.skipOffsets, sp);
            auto skipHidesInRow = [&](int row, int targetNode) {
                const auto flow = EventFlow::read(rom, ev, sp, row, true, true, &map, &dlg);
                for (const auto &e : flow) {
                    if (e.group != 5) continue;
                    for (const auto &a : e.actions) {
                        if (a.skippable && a.title.contains("Clear active scenario marker")) {
                            bool hitsNode = false;
                            for (const auto &f : a.fields)
                                if (f.kind == "world-location" && f.value == targetNode) hitsNode = true;
                            if (hitsNode) ev.setRetailSkip(row, a.skipAnchor, a.skipOffsets, sp);
                        }
                        for (const auto &ch : a.worldChains) {
                            if (ch.locationIds.contains(targetNode) && ch.title.contains("Hide"))
                                ev.setRetailSkip(row, ch.anchorOffset, ch.offsets, sp);
                        }
                    }
                }
            };
            skipHidesInRow(28, 14);
            skipHidesInRow(29, 14);
            skipHidesInRow(31, 33);
            // Reverse lockout lists on Nodes 14, 18, 33 are now completely clear!
            QVERIFY(!hasLockoutRow(14, 28));
            QVERIFY(!hasLockoutRow(14, 29));
            QVERIFY(!hasLockoutRow(18, 35));
            QVERIFY(!hasLockoutRow(33, 35));
            QVERIFY(!hasLockoutRow(33, 31));

            // 4. Track 4 Case 5: Empty replaced node stays on World Map (0x2f 0x00).
            ev.setWorldNodeReplace(6, true);
            QVERIFY(ev.worldNodeReplaced(6));
            {
                StoryRoutes sr(rom);
                sr.scripts[0] = ev.program(0, true);
                QVERIFY(sr.routes(6, 50).isEmpty());
                const auto sim6 = EventSimulator::simulateWorldLocation(rom, ev, 0, 6, {});
                QCOMPARE(sim6.status, QString("completed"));
                QCOMPARE(sim6.switchedToRow, -1);
                const int ptr6 = u16(sr.scripts[0], 6 * 2);
                QCOMPARE(u16(sr.scripts[0], ptr6), quint16(0x2f00));
            }
            ev.setWorldNodeReplace(6, false);

            // 5. Track 4 Case 4A: Custom Chaos Frame range checks on a real Chaos-Frame-branched retail node match vanilla 1:1 across CF 0..100!
            int chaosNode = -1;
            {
                StoryRoutes vanillaRoutes(rom);
                for (int n = 1; n <= 40; ++n) {
                    if (!vanillaRoutes.nodes.contains(n)) continue;
                    bool usedChaos = false;
                    vanillaRoutes.routes(n, 50, {}, &usedChaos);
                    if (usedChaos) {
                        chaosNode = n;
                        break;
                    }
                }
                QVERIFY2(chaosNode > 0, "Expected at least one Chaos-Frame-branched retail World Map node");
                QVector<StoryRoute> origCf;
                QVector<QVector<int>> cfVals;
                for (int cf = 0; cf <= 100; ++cf) {
                    for (const auto &rt : vanillaRoutes.routes(chaosNode, cf)) {
                        int idx = origCf.indexOf(rt);
                        if (idx < 0) { idx = origCf.size(); origCf << rt; cfVals.append(QVector<int>{}); }
                        cfVals[idx] << cf;
                    }
                }
                QVERIFY(!origCf.isEmpty());
                QJsonArray copiedCf;
                bool sawChaosSplit = false;
                for (int i = 0; i < origCf.size(); ++i) {
                    QJsonArray conds;
                    for (auto it = origCf[i].requirements.cbegin(); it != origCf[i].requirements.cend(); ++it)
                        conds.append(QJsonObject{{"flag", it.key()}, {"value", it.value() != 0}});
                    const auto &vals = cfVals[i];
                    if (vals.size() == 101) {
                        copiedCf.append(QJsonObject{{"event", origCf[i].event},
                                                    {"clearFrom", origCf[i].clearFrom},
                                                    {"clearTo", origCf[i].clearTo},
                                                    {"conditions", conds}});
                    } else {
                        sawChaosSplit = true;
                        for (int k = 0; k < vals.size();) {
                            const int lo = vals[k];
                            int hi = lo;
                            while (++k < vals.size() && vals[k] == hi + 1) hi = vals[k];
                            copiedCf.append(QJsonObject{{"event", origCf[i].event},
                                                        {"clearFrom", origCf[i].clearFrom},
                                                        {"clearTo", origCf[i].clearTo},
                                                        {"conditions", conds},
                                                        {"chaosMin", lo},
                                                        {"chaosMax", hi}});
                        }
                    }
                }
                QVERIFY2(sawChaosSplit, qPrintable(QString("Expected node %1 to have Chaos Frame ranges").arg(chaosNode)));
                ev.setWorldRules(chaosNode, copiedCf);
                ev.setWorldNodeReplace(chaosNode, true);

                StoryRoutes customRoutes(rom);
                customRoutes.scripts[0] = ev.program(0, true);
                for (int cf = 0; cf <= 100; ++cf) {
                    const auto vr = vanillaRoutes.routes(chaosNode, cf);
                    const auto cr = customRoutes.routes(chaosNode, cf);
                    QVERIFY(!cr.isEmpty());
                    // Every vanilla route's required flag state must dispatch to the exact same event row in customRoutes!
                    for (const auto &r : vr) {
                        const auto matched = customRoutes.routes(chaosNode, cf, r.requirements);
                        QVERIFY2(!matched.isEmpty(), qPrintable(QString("No custom match at CF %1").arg(cf)));
                        for (const auto &m : matched)
                            QCOMPARE(m.event, r.event);
                    }
                    // And every custom route must correspond to a valid vanilla route at the same Chaos Frame!
                    for (const auto &r : cr) {
                        const auto matched = vanillaRoutes.routes(chaosNode, cf, r.requirements);
                        QVERIFY2(!matched.isEmpty(), qPrintable(QString("Extra custom route at CF %1").arg(cf)));
                        for (const auto &m : matched)
                            QCOMPARE(m.event, r.event);
                    }
                }
                // Verify EventSimulator::simulateWorldLocation matches Chaos Frame boundaries AND diagnostics has ZERO false shadowed-world-rule!
                const auto diagsCf = EventSimulator::diagnostics(rom, ev, sp, 556, 0);
                for (const auto &d : diagsCf)
                    QVERIFY2(!(d.code == "shadowed-world-rule" && d.location.id == chaosNode), qPrintable(d.message));
                for (int cf : {10, 50, 90}) {
                    const auto vr = vanillaRoutes.routes(chaosNode, cf);
                    QVERIFY(!vr.isEmpty());
                    EventSimulationState st;
                    st.chaosFrame = cf;
                    for (auto it = vr.first().requirements.cbegin(); it != vr.first().requirements.cend(); ++it)
                        st.flags[it.key()] = (it.value() != 0);
                    const auto simCf = EventSimulator::simulateWorldLocation(rom, ev, 0, chaosNode, st);
                    QCOMPARE(simCf.switchedToRow, vr.first().event);
                    QVERIFY(simCf.matchedArrivalRule >= 0);
                }
            }

            // 6. Track 4 Case 4B: Chapter 3 Celesis (Node 20) & Tremos North (Node 21) replaced custom rules work in BOTH play orders without re-entry!
            ev.setWorldRules(20, QJsonArray{
                QJsonObject{{"event", 30}, {"clearFrom", 200}, {"clearTo", 255},
                            {"conditions", QJsonArray{
                                QJsonObject{{"flag", 126}, {"value", true}},
                                QJsonObject{{"flag", 127}, {"value", false}},
                                QJsonObject{{"flag", 128}, {"value", false}}}}},
                QJsonObject{{"event", 31}, {"clearFrom", 200}, {"clearTo", 255},
                            {"conditions", QJsonArray{
                                QJsonObject{{"flag", 126}, {"value", false}},
                                QJsonObject{{"flag", 127}, {"value", false}},
                                QJsonObject{{"flag", 128}, {"value", false}}}}}});
            ev.setWorldNodeReplace(20, true);
            ev.setWorldRules(21, QJsonArray{
                QJsonObject{{"event", 32}, {"clearFrom", 200}, {"clearTo", 255},
                            {"conditions", QJsonArray{
                                QJsonObject{{"flag", 129}, {"value", false}},
                                QJsonObject{{"flag", 133}, {"value", false}},
                                QJsonObject{{"flag", 127}, {"value", false}}}}},
                QJsonObject{{"event", 36}, {"clearFrom", 200}, {"clearTo", 255},
                            {"conditions", QJsonArray{
                                QJsonObject{{"flag", 129}, {"value", false}},
                                QJsonObject{{"flag", 133}, {"value", false}},
                                QJsonObject{{"flag", 127}, {"value", true}}}}}});
            ev.setWorldNodeReplace(21, true);
            {
                // Order A: Vert Plateau cleared (126=ON) -> Celesis (Row 30) -> sets 127 -> Celesis no re-entry -> Tremos North (Row 36) -> sets 133 -> Tremos North no re-entry.
                EventSimulationState st;
                st.flags[126] = true;
                QCOMPARE(EventSimulator::simulateWorldLocation(rom, ev, 0, 20, st).switchedToRow, 30);
                st.flags[127] = true;
                QCOMPARE(EventSimulator::simulateWorldLocation(rom, ev, 0, 20, st).switchedToRow, -1);
                QCOMPARE(EventSimulator::simulateWorldLocation(rom, ev, 0, 21, st).switchedToRow, 36);
                st.flags[133] = true;
                QCOMPARE(EventSimulator::simulateWorldLocation(rom, ev, 0, 21, st).switchedToRow, -1);
                // Order B: Tremos South cleared (132=ON, 126=OFF) -> Tremos North (Row 32) -> sets 129 -> Tremos North no re-entry -> Celesis (Row 31) -> sets 128 -> Celesis no re-entry.
                EventSimulationState stB;
                stB.flags[132] = true;
                QCOMPARE(EventSimulator::simulateWorldLocation(rom, ev, 0, 21, stB).switchedToRow, 32);
                stB.flags[129] = true;
                QCOMPARE(EventSimulator::simulateWorldLocation(rom, ev, 0, 21, stB).switchedToRow, -1);
                QCOMPARE(EventSimulator::simulateWorldLocation(rom, ev, 0, 20, stB).switchedToRow, 31);
                stB.flags[128] = true;
                QCOMPARE(EventSimulator::simulateWorldLocation(rom, ev, 0, 20, stB).switchedToRow, -1);
            }

            // 7. Case 8: Project save/load round-trip, ChangeReport, and full ROM rebuild (4 MiB compatible + exact reopened bytecode!).
            proj.setSceneEvents(ev.json());
            const auto reportText = proj.changeReport().text();
            QVERIFY2(reportText.contains("Skipped", Qt::CaseInsensitive), qPrintable(reportText));
            QVERIFY2(reportText.contains("Replaced built-in", Qt::CaseInsensitive), qPrintable(reportText));

            QTemporaryDir tmp;
            const QString projPath = tmp.filePath("chapter3.lcproject");
            proj.saveFolder(projPath);
            auto reloaded = Project::fromRom(rom);
            reloaded.applyManifest(Project::readProject(projPath));
            reloaded.loadSceneEvents();
            QCOMPARE(reloaded.sceneEvents()->json(), proj.sceneEvents()->json());
            QVERIFY(reloaded.sceneEvents()->worldNodeReplaced(20));
            QVERIFY(reloaded.sceneEvents()->worldNodeReplaced(chaosNode));
            QVERIFY2(reloaded.expansionPakRequirements().isEmpty(),
                     qPrintable("Native skips/replaceNodes/Chaos Frame rules must stay 4 MiB compatible: " +
                                reloaded.expansionPakRequirements().join(", ")));

            const auto tools = qEnvironmentVariable("LORDLY_N64_TOOLCHAIN");
            if (!tools.isEmpty()) {
                const auto built = rebuild(reloaded, tools, tmp.path());
                auto crc = built.image;
                Rom::updateChecksum(crc);
                QCOMPARE(crc, built.image);
                const auto builtRom = Rom::fromBytes(built.image);
                QCOMPARE(SceneEvents::readRow(builtRom, 0), reloaded.sceneEvents()->program(0, true));
                QCOMPARE(SceneEvents::readRow(builtRom, 35), reloaded.sceneEvents()->program(35, true));
                // Reopening the exported ROM in StoryRoutes confirms Row 0 Chaos Frame & replaceNodes survive!
                StoryRoutes builtSr(builtRom);
                QVERIFY(!builtSr.routes(chaosNode, 10).isEmpty());
                QVERIFY(!builtSr.routes(chaosNode, 90).isEmpty());
            }
        } catch (const std::exception &e) {
            QFAIL(e.what());
        }
    }

    void mipsCrossCheckUpgradedTemplates() {
        const auto path = qEnvironmentVariable("LORDLY_TEST_ROM");
        if (path.isEmpty())
            QSKIP("Private ROM required");
        try {
        const auto rom = Rom::open(path);
        const auto baseRow4 = SceneEvents::retailRow(rom, 4);

        // 1) Group 4 defeat-reaction: MUST NOT fire while target squad leader is alive;
        //    MUST fire when HP == 0 or Petrified, setting 0xE4 = 255 and playing the defeat cutscene!
        EventTemplateParams p;
        p.battlefield = 7;
        p.location = 6;
        p.completionFlag = 210;
        p.flagId = 205;
        p.sceneId = 14;
        p.targetId = 30;
        const auto defeatTree = instantiateEventTemplate("defeat-reaction", p);
        const auto defeatProg = EventAuthoring::compile(baseRow4, 4, QJsonArray{defeatTree}, {});
        const int defeatEntry = EventAuthoring::entries(baseRow4, 4, QJsonArray{defeatTree}, {})
                                    .value(defeatTree["id"].toString(), -1);
        QVERIFY(defeatEntry >= baseRow4.size());

        auto runDefeatCase = [&](quint16 hp, quint8 status, bool expectFire) {
            EventSimulationState st;
            st.targetSquad = 30;
            st.squadMembers[30] = {5, 0, 0, 0, 0};
            st.opposingRoster.append(SimRosterCharacter{5, 10, 10, hp, status, 50, 0});
            const auto sim = EventSimulator::simulateProgram(defeatProg, 4, 4, st, defeatEntry);
            QCOMPARE(!sim.scenesPlayed.isEmpty(), expectFire);
            QCOMPARE(sim.flagChanges.value(205, false), expectFire);
            QCOMPARE(sim.deathSubject == 255, expectFire);

            MipsEventHarness mips;
            mips.init(rom, defeatProg, 4, 4);
            mips.m.byte(0x801976E8, 30);                        // g_battle_side1_source.squad_index = 30 (0xFD)
            mips.m.byte(0x801971F0 + 30 * 0x19 + 2, 5);         // g_squad_records[30].members[0] = 5
            mips.m.half(0x80195560 + 5 * 0x34 + 0x18, hp);      // g_scenario_character_records[5].hp
            mips.m.byte(0x80195560 + 5 * 0x34 + 0x33, status);  // status_flags
            const int rc = mips.runToEnd(defeatEntry);
            QCOMPARE(!mips.scenesPlayed.isEmpty(), expectFire);
            QCOMPARE(mips.flags.value(205, false), expectFire);
            QCOMPARE(int(mips.m.byte(0x80197B62)) == 255, expectFire);
            if (expectFire) {
                QCOMPARE(rc, 1);
                QCOMPARE(mips.scenesPlayed, QVector<int>{14});
            } else {
                QCOMPARE(rc, 0);
            }
        };
        runDefeatCase(120, 0, false); // Alive & unpetrified -> MUST NOT fire!
        runDefeatCase(0, 0, true);    // HP == 0 -> MUST fire + set 0xE4 = 255!
        runDefeatCase(120, 4, true);  // Petrified -> MUST fire + set 0xE4 = 255!

        // 2) Group 1 / Group 3 visitingLeaderReady: fires ONLY when squad is present/friendly
        //    and its slot-0 leader is non-empty, HP > 0, and not Petrified.
        p.targetId = 31;
        const auto encTree = instantiateEventTemplate("encounter-dialogue", p);
        const auto encProg = EventAuthoring::compile(baseRow4, 4, QJsonArray{encTree}, {});
        const int encEntry = EventAuthoring::entries(baseRow4, 4, QJsonArray{encTree}, {})
                                 .value(encTree["id"].toString(), -1);
        QVERIFY(encEntry >= baseRow4.size());

        auto runVisitCase = [&](quint8 squadFlags, quint8 leaderMember, quint16 hp, quint8 status, bool expectFire) {
            EventSimulationState st;
            st.targetSquad = 31;
            st.sourceSquad = 0;
            st.squadStates[0] = squadFlags;
            st.squadMembers[0] = {leaderMember, 0, 0, 0, 0};
            st.armyRoster.append(SimRosterCharacter{leaderMember, 81, 81, hp, status, 50, 0});
            const auto sim = EventSimulator::simulateProgram(encProg, 4, 3, st, encEntry);
            QCOMPARE(!sim.scenesPlayed.isEmpty(), expectFire);
            QCOMPARE(sim.flagChanges.value(205, false), expectFire);

            MipsEventHarness mips;
            mips.init(rom, encProg, 4, 3);
            mips.m.byte(0x801976E8, 31);                        // side1 = 31 (0xFD)
            mips.m.byte(0x801976DC, 0);                         // side0 = 0 (0xFE)
            mips.m.byte(0x801971F0 + 0 * 0x19 + 1, squadFlags); // g_squad_records[0].flags
            mips.m.byte(0x801971F0 + 0 * 0x19 + 2, leaderMember);
            mips.m.half(0x80193BC0 + leaderMember * 0x38 + 0x18, hp);
            mips.m.byte(0x80193BC0 + leaderMember * 0x38 + 0x33, status);
            const int rc = mips.runToEnd(encEntry);
            QCOMPARE(!mips.scenesPlayed.isEmpty(), expectFire);
            QCOMPARE(mips.flags.value(205, false), expectFire);
            QCOMPARE(rc, expectFire ? 1 : 0);
        };
        runVisitCase(0x01, 1, 100, 0, true);  // Friendly, alive, unpetrified -> fires!
        runVisitCase(0x01, 1, 0, 0, false);   // Dead leader -> skipped!
        runVisitCase(0x01, 1, 100, 4, false); // Petrified leader -> skipped!
        runVisitCase(0x81, 1, 100, 0, false); // Hostile squad -> skipped!
        runVisitCase(0x01, 0, 100, 0, false); // Empty leader slot -> skipped!

        // 3) Opening template sets scenario IDs, wraps Scene 1078 with skip flags 180/179, and finishes with token 2.
        const auto openTree = instantiateEventTemplate("opening-battle", p);
        const auto openProg = EventAuthoring::compile(baseRow4, 4, QJsonArray{openTree}, {});
        const int openEntry = EventAuthoring::entries(baseRow4, 4, QJsonArray{openTree}, {})
                                  .value(openTree["id"].toString(), -1);
        {
            const auto sim = EventSimulator::simulateProgram(openProg, 4, 0, {}, openEntry);
            QCOMPARE(sim.transitionToken, 2);
            QCOMPARE(sim.scenesPlayed.size(), 1);
            QCOMPARE(sim.scenesPlayed.first().selector, 1078);
            QCOMPARE(sim.flagChanges.value(179, true), false);
            QCOMPARE(sim.flagChanges.value(180, true), false);

            MipsEventHarness mips;
            mips.init(rom, openProg, 4, 0);
            mips.flags[180] = true;
            mips.m.byte(0x80196A9A, 0x86); // Current world map location = 6
            const int rc = mips.runToEnd(openEntry);
            QCOMPARE(rc, 1);
            QCOMPARE(int(mips.m.half(0x8018F1A2)), 0x8003); // token 2 -> 0x8003 start battlefield
            QCOMPARE(int(mips.m.byte(0x801936A7)), 7);  // selected scenario
            QCOMPARE(int(mips.m.byte(0x8018F481)), 7);  // staged scenario
            QCOMPARE(int(mips.m.byte(0x801936AA)), 6);  // 0x29 snapshotted world map location = 6!
            QCOMPARE(mips.scenesPlayed, QVector<int>{1078});
            QCOMPARE(mips.flags.value(180, true), false);
            QCOMPARE(mips.flags.value(179, true), false);
        }

        // 4) Chapter-finale save-menu victory template resets Row 0 and exits with token 27 (0x8016 + D_8018FAE0=3).
        const auto saveVict = instantiateEventTemplate("victory-chapter-save", p);
        const auto victProg = EventAuthoring::compile(baseRow4, 4, QJsonArray{saveVict}, {});
        const int victEntry = EventAuthoring::entries(baseRow4, 4, QJsonArray{saveVict}, {})
                                  .value(saveVict["id"].toString(), -1);
        {
            const auto sim = EventSimulator::simulateProgram(victProg, 4, 5, {}, victEntry);
            QCOMPARE(sim.transitionToken, 27);
            QCOMPARE(sim.flagChanges.value(210, false), true);
            QCOMPARE(sim.worldLocationChanges.value(6, -1), 1);

            MipsEventHarness mips;
            mips.init(rom, victProg, 4, 5);
            constexpr quint32 svcMapLocW = 0x80005120, svcMarkerW = 0x80005124;
            mips.m.word(0x8018F220 + 22 * 4, svcMapLocW);
            mips.m.word(0x8018F2C0 + 10 * 4, svcMarkerW);
            QMap<int, int> mapStates, markerStates;
            mips.m.service(svcMapLocW, [&] {
                mapStates[qint16(mips.m.registers[4])] = int(mips.m.registers[6]);
            });
            mips.m.service(svcMarkerW, [&] {
                markerStates[qint16(mips.m.registers[4])] = int(mips.m.registers[6]);
            });
            mips.m.byte(0x80196A9A, 0x86); // Current world map location = 6
            QCOMPARE(mips.runToEnd(victEntry), 1);
            QCOMPARE(int(mips.m.half(0x8018F1A2)), 0x8016); // token 27 -> 0x8016 Save Menu
            QCOMPARE(int(mips.m.byte(0x8018FAE0)), 3);      // chapter-end save variant = 3
            QCOMPARE(int(mips.m.byte(0x801936A8)), 0);      // Event Row reset to 0
            QCOMPARE(int(mips.m.byte(0x801936AA)), 6);      // 0x29 snapshotted location = 6
            QCOMPARE(mapStates.value(6, -1), 1);            // Blue Flag (Cleared / normal)
            QCOMPARE(markerStates.value(6, -1), 0);         // Active marker cleared
            QVERIFY(mips.flags.value(210, false));          // Completion flag set
        }

        // 5) Diagnostics warns when a custom Group 0 opening with startBattlefield precedes an active retail opening.
        {
            auto proj = Project::fromRom(rom);
            proj.loadSceneEvents();
            proj.loadScenePrograms();
            auto ev = *proj.sceneEvents();
            ev.setTrees(4, QJsonArray{openTree}, *proj.scenePrograms());
            const auto diags = EventSimulator::diagnostics(rom, ev, *proj.scenePrograms(), 556, 4);
            bool sawShadowOpening = false;
            for (const auto &d : diags)
                if (d.code == "shadowed-opening-rule") sawShadowOpening = true;
            QVERIFY(sawShadowOpening);
        }
        } catch (const std::exception &e) {
            QFAIL(qPrintable(QString("MIPS template cross-check threw: %1").arg(e.what())));
        }
    }
};

QTEST_MAIN(EventSimulatorTests)
#include "event_simulator_tests.moc"
