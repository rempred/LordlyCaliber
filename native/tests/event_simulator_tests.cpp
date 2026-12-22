#include "engine/effect_machine.h"
#include "engine/event_authoring.h"
#include "engine/event_lifter.h"
#include "engine/event_script.h"
#include "engine/event_simulator.h"
#include "engine/project.h"
#include "engine/retail_event_gate.h"
#include "engine/scene_events.h"
#include "rebuild/accepted_rom.h"
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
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
        m.mount(0x80190738, rom.bytes().mid(0x66638, 1308));
        m.mount(0x8018F2F8, rom.bytes().mid(0x651F8, 0x40)); // scene flags table at 0x8018F2F8 / 0x8018F304
        m.mount(progBase, programBytes);

        // Zero RAM backing stores for consumables (40*4), equipment (278*4), towns (32*0x24),
        // army roster (100*0x34), history records (121*6), and event context.
        m.mount(0x80193AC0, QByteArray(40 * 4, 0));
        m.mount(0x80196B00, QByteArray(278 * 4, 0));
        m.mount(0x801951C0, QByteArray(32 * 0x24, 0));
        m.mount(0x80195560, QByteArray(100 * 0x34, 0));
        m.mount(0x80197810, QByteArray(121 * 6, -1));
        m.mount(0x80197B00, QByteArray(0x80, 0));
        m.mount(0x80196A20, QByteArray(0x80, 0));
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
};

QTEST_MAIN(EventSimulatorTests)
#include "event_simulator_tests.moc"
