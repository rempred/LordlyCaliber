#include "app/scenario_event_editor.h"
#include "app/event_flow_editor.h"
#include "app/event_rule_inspector.h"
#include "app/event_step_inspector_box.h"
#include "engine/event_simulator.h"
#include "app/main_window.h"
#include "app/pending_edits.h"
#include "app/story_edit_command.h"
#include "app/story_flags_editor.h"
#include <QLineEdit>
#include <QSlider>
#include "app/campaign_editor.h"
#include "app/event_rule_card.h"
#include "app/event_trigger_board.h"
#include "app/world_arrival_board.h"
#include "engine/project.h"
#include "engine/scene_events.h"
#include "app/scenario_flowchart.h"
#include "app/scenario_flowchart_model.h"
#include <QScrollArea>
#include "engine/event_flag_links.h"
#include "engine/event_authoring.h"
#include "engine/event_templates.h"
#include "engine/effect_machine.h"
#include "engine/event_reaction.h"
#include "engine/scene_actions.h"
#include "rebuild/accepted_rom.h"
#include <QAbstractItemView>
#include <QApplication>
#include <QEvent>
#include <QGraphicsView>
#include <QGraphicsItem>
#include <QDialogButtonBox>
#include <QDialog>
#include <QJsonObject>
#include <QMessageBox>
#include <QScopeGuard>
#include <QTabBar>
#include <QTableWidget>
#include <QTimer>
#include "app/theme.h"
#include "engine/event_flow.h"
#include "rebuild/compiler.h"
#include <QCheckBox>
#include <QComboBox>
#include <QDir>
#include <QFile>
#include <QFontDatabase>
#include <QListWidget>
#include <QLabel>
#include <QSpinBox>
#include <QPushButton>
#include <QScrollArea>
#include <QGroupBox>
#include <QJsonArray>
#include <QJsonDocument>
#include <QTreeWidget>
#include <QTemporaryDir>
#include <QUndoStack>
#include <QtTest>
#include <exception>
using namespace lordly;
class EventFlowTests:public QObject {
    Q_OBJECT
    static const StoryEvent &entry(const QVector<StoryEvent> &events,int at){for(const auto &e:events)if(e.entry==at)return e;throw Error("Missing story event");}
  private slots:

    void wave42SelectionAndSimulation() {
        const auto path = qEnvironmentVariable("LORDLY_TEST_ROM");
        if (path.isEmpty()) QSKIP("Private ROM required");
        auto project = Project::fromRom(Rom::open(path));
        project.loadSceneEvents();
        auto events = *project.sceneEvents();
        const auto first = events.createFlag("First visit test");
        const auto second = events.createFlag("Second visit test");
        auto rule = [](QString id, int flag) {
            return QJsonObject{
                {"id", id},
                {"name", id},
                {"group", 1},
                {"target", 6},
                {"nodes", QJsonArray{QJsonObject{{"type", "flag"}, {"flag", flag}, {"value", 1}},
                                     QJsonObject{{"type", "stop"}}}}};
        };
        auto a = rule("crossing", first), b = rule("bridge", second);
        events.setTrees(10, {a, b}, *project.scenePrograms());
        project.setSceneEvents(events.json());
        QUndoStack undo;
        ScenarioEventEditor editor(&project, &undo, [] {});
        editor.resize(1550, 980);
        editor.showAllRows();
        editor.show();
        editor.selectEventRule(10, -1, "bridge");
        auto board = editor.findChild<EventTriggerBoard *>();
        auto inspector = editor.findChild<EventRuleInspector *>();
        auto chart = editor.findChild<ScenarioFlowchart *>();
        auto list = editor.findChild<QListWidget *>("storyEventList");
        auto modes = editor.findChild<QTabBar *>("scenarioEventViewChoice");
        auto raw = editor.findChild<QTreeWidget *>("scenarioEventSteps");
        QVERIFY(board && inspector && chart && list && modes && raw);
        QCOMPARE(modes->count(), 2);
        QVERIFY(!editor.findChild<QPushButton *>("storyToggleSimulator"));
        QVERIFY(!editor.findChild<QWidget *>("eventSimulatorPanel"));
        auto card = [&](QString id) -> EventRuleCard * {
            QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
            for (auto w : board->findChildren<EventRuleCard *>())
                if (w->authoredId() == id) return w;
            return nullptr;
        };
        auto verify = [&](QString id) {
            auto w = card(id);
            QVERIFY(w && w->isSelected());
            QVERIFY(!w->findChild<QPushButton *>("eventRuleTest"));
            QCOMPARE(board->selectedEventIndex(), w->eventIndex());
            QVERIFY(list->currentItem());
            QCOMPARE(list->currentItem()->data(Qt::UserRole + 3).toString(), id);
            QCOMPARE(list->currentItem()->data(Qt::UserRole).toInt(), w->entry());
            QCOMPARE(inspector->selection().authoredId, id);
            QCOMPARE(inspector->selection().entryOffset, w->entry());
            QVERIFY(raw->currentItem());
            QCOMPARE(raw->currentItem()->data(0, Qt::UserRole).toInt(), inspector->selection().instruction);
        };
        verify("bridge");
        QVERIFY(card("crossing"));
        QTest::mouseClick(card("crossing"), Qt::LeftButton);
        verify("crossing");
        list->setCurrentRow(card("bridge")->eventIndex());
        verify("bridge");
        modes->setCurrentIndex(1);
        QApplication::processEvents();
        auto view = chart->findChild<QGraphicsView *>("scenarioFlowCanvas");
        QVERIFY(view && view->isVisible());
        auto pick = [&](QString type, int index, int step) {
            for (auto item : view->scene()->items()) {
                if (item->data(0) != type || item->data(1).toInt() != index || item->data(2).toInt() != step)
                    continue;
                view->centerOn(item);
                const auto point = view->mapFromScene(item->sceneBoundingRect().center());
                QTest::mouseClick(view->viewport(), Qt::LeftButton, {}, point);
                return true;
            }
            return false;
        };
        int index = -1;
        for (auto item : view->scene()->items())
            if (item->data(0) == "event" && item->data(4) == "crossing") index = item->data(1).toInt();
        QVERIFY(index >= 0);
        QVERIFY(pick("event", index, -1));
        QVERIFY(pick("step", index, 2));
        verify("crossing");
        QCOMPARE(chart->selectedAddress().path, QVector<int>{1});
        QCOMPARE(inspector->selection().nodePath, QVector<int>{1});
        modes->setCurrentIndex(0);
        // Campaign initialization requires the game service that the headless dry run cannot execute.
        const auto unsupported =
            EventSimulator::simulateProgram(QByteArray::fromHex("09002f00"), 1, 0, {}, 0);
        QCOMPARE(unsupported.handlers.size(), 1);
        QCOMPARE(unsupported.handlers.first().outcome(), QString("Unsupported"));
        auto edited = *project.sceneEvents();
        edited.renameFlag(second, "Changed after edit");
        StoryEditCommand::commit(&project, &undo, edited);
        verify("crossing");
        editor.setRawInstructions(true);
        editor.selectEventRow(10, card("crossing")->entry());
        verify("crossing");
        auto rawBack = editor.findChild<QPushButton *>("scenarioEventRawBack");
        QVERIFY(rawBack && rawBack->isVisible());
        rawBack->click();
        QApplication::processEvents();
        QVERIFY(!editor.findChild<QCheckBox *>("scenarioEventRaw")->isChecked());
        QVERIFY(board->isVisible());
    }

    void wave42ArrivalIdentity() {
        const auto path = qEnvironmentVariable("LORDLY_TEST_ROM");
        if (path.isEmpty()) QSKIP("Private ROM required");
        auto project = Project::fromRom(Rom::open(path));
        project.loadSceneEvents();
        auto events = *project.sceneEvents();
        auto arrival = [](bool on) {
            return QJsonObject{{"event", 71},
                               {"clearFrom", 0},
                               {"clearTo", 100},
                               {"conditions", QJsonArray{QJsonObject{{"flag", 3}, {"value", on}}}}};
        };
        events.setWorldRules(6, {arrival(false), arrival(true)});
        project.setSceneEvents(events.json());
        WorldArrivalBoard board(&project);
        board.setLocation(0, 6);
        QVERIFY(!board.findChild<QPushButton *>("worldArrivalTest"));
        for (int i : {0, 1}) {
            EventSimulationState state;
            state.flags[3] = i == 1;
            auto result = EventSimulator::simulateWorldLocation(project.rom(), events, 0, 6, state);
            QCOMPARE(result.switchedToRow, 71);
            QCOMPARE(result.matchedArrivalRule, i);
        }
    }

    void wave42StructuredBranchesAndSize() {
        const auto path = qEnvironmentVariable("LORDLY_TEST_ROM");
        if (path.isEmpty()) QSKIP("Private ROM required");
        auto project = Project::fromRom(Rom::open(path));
        project.loadSceneEvents();
        auto events = *project.sceneEvents();
        const int read = events.createFlag("Ask again"), written = events.createFlag("Accepted");
        auto scene = [](int id) { return QJsonObject{{"type", "scene"}, {"scene", id}}; };
        auto choice = [](int id, QString label, QJsonArray body, QJsonArray other) {
            const QJsonObject yes{{"answer", 1}, {"label", label}, {"nodes", body}};
            const QJsonObject no{{"answer", 255}, {"label", "Wait"}, {"nodes", QJsonArray{}}};
            return QJsonObject{
                {"type", "choice"}, {"scene", id}, {"branches", QJsonArray{yes, no}}, {"otherwise", other}};
        };
        const auto nested = choice(22, "Agree", {scene(17)},
                                   {QJsonObject{{"type", "flag"}, {"flag", written}, {"value", 1}}});
        const auto ask = choice(17, "Ask", {nested}, {scene(22)});
        const QJsonObject condition{{"type", "flag"}, {"flag", read}, {"value", 0}};
        const QJsonObject branch{{"type", "if"},
                                 {"condition", condition},
                                 {"then", QJsonArray{scene(22)}},
                                 {"else", QJsonArray{ask}}};
        const QJsonObject tree{{"id", "branches"},
                               {"name", "Crossroads"},
                               {"group", 1},
                               {"target", 6},
                               {"nodes", QJsonArray{branch, scene(17)}}};
        const QJsonObject sibling{
            {"id", "sibling"}, {"name", "Sibling"}, {"group", 1}, {"nodes", QJsonArray{scene(22)}}};
        events.setTrees(10, {tree, sibling}, *project.scenePrograms());
        events.setRetailGate(10, 0x7e,
                             {{"mode", "if"}, {"condition", condition}, {"yes", "original"}, {"no", "no"}},
                             *project.scenePrograms());
        project.setSceneEvents(events.json());
        const auto graphs = scenarioChart(project, {{"Mission", {10, -1, {}}}});
        auto found = std::find_if(graphs.cbegin(), graphs.cend(),
                                  [](const auto &g) { return g.address.tree == "branches"; });
        QVERIFY(found != graphs.cend());
        auto hasEdge = [&](QVector<int> from, QString label, QVector<int> to) {
            for (const auto &edge : found->edges)
                if (found->steps[edge.from].address.path == from && edge.label == label &&
                    found->steps[edge.to].address.path == to)
                    return true;
            return false;
        };
        QVERIFY(hasEdge({0, 0}, "No", {0, 2, 0}));
        QVERIFY(hasEdge({0, 2, 0}, "Ask · Answer 1", {0, 2, 0, 0, 0}));
        QVERIFY(hasEdge({0, 2, 0, 0, 0}, "Agree · Answer 1", {0, 2, 0, 0, 0, 0, 0}));
        QVERIFY(hasEdge({0, 2, 0, 0, 0}, "Otherwise", {0, 2, 0, 0, 0, 2, 0}));
        QVERIFY(hasEdge({0, 2, 0}, "Wait · Answer 255", {1}));
        int references = 0;
        for (const auto &step : found->steps)
            if (step.scene >= 0) {
                ++references;
                QCOMPARE(EventAuthoring::stepPath(tree, step.address.offset - found->address.offset),
                         step.address.path);
            }
        QCOMPARE(references, 6);
        QUndoStack undo;
        EventFlowEditor editor(&project, &undo, [] {});
        editor.setRow(10);
        editor.selectAuthoredRule("branches");
        editor.show();
        EventRuleCard *card = nullptr;
        for (auto w : editor.findChildren<EventRuleCard *>())
            if (w->authoredId() == "branches") card = w;
        QVERIFY(card);
        const auto info = card->info();
        QCOMPARE(info.scenes.size(), 6);
        QCOMPARE(info.flagsRead.first().first, read);
        QCOMPARE(info.flagsWritten.first().first, written);
        auto expand = card->findChild<QPushButton *>("eventRuleBranches");
        QVERIFY(expand && expand->text().contains("ELSE") && expand->text().contains("Choice"));
        expand->click();
        bool visible = false;
        for (auto label : card->findChildren<QLabel *>())
            if (label->isVisible() && label->text().contains("Agree · Answer 1") &&
                label->text().contains("Otherwise"))
                visible = true;
        QVERIFY(visible);
        QString badge, scope;
        QTimer::singleShot(0, [&] {
            auto dialog = qobject_cast<QDialog *>(QApplication::activeModalWidget());
            if (!dialog) return;
            badge = dialog->findChild<QLabel *>("eventTreeSizeBadge")->text();
            QTimer::singleShot(0, dialog, [&] {
                if (auto message = qobject_cast<QMessageBox *>(QApplication::activeModalWidget())) {
                    scope = message->text();
                    message->accept();
                }
            });
            dialog->findChild<QPushButton *>("eventTreeTestDraft")->click();
            dialog->reject();
        });
        editor.editTree("branches");
        QVERIFY2(scope.contains("Isolated draft only") && scope.contains("Crossroads"), qPrintable(scope));
        QVERIFY2(badge.contains(QString("Row total: %1 /").arg(events.program(10).size())),
                 qPrintable(badge));
        QCOMPARE(undo.count(), 0);
    }

    void wave42DiagnosticLocationsAndPendingFlags() {
        const auto path = qEnvironmentVariable("LORDLY_TEST_ROM");
        if (path.isEmpty()) QSKIP("Private ROM required");
        auto project = Project::fromRom(Rom::open(path));
        project.loadSceneEvents();
        auto events = *project.sceneEvents();
        const int id = events.createFlag("Unused checkpoint");
        const QJsonObject write{{"type", "flag"}, {"flag", id}, {"value", 1}};
        const QJsonObject recruit{{"type", "recruit"}, {"template", 12000}, {"mode", 1}};
        auto rule = [](QString key, QJsonObject node) {
            return QJsonObject{{"id", key}, {"name", key}, {"group", 0}, {"nodes", QJsonArray{node}}};
        };
        events.setTrees(10, {rule("write", write), rule("invalid-template", recruit)},
                        *project.scenePrograms());
        project.setSceneEvents(events.json());
        const auto diags = EventSimulator::diagnostics(project.rom(), *project.sceneEvents(),
                                                       *project.scenePrograms(), 556, -1);
        EditLocation invalidLoc, unusedFlagLoc;
        for (const auto &d : diags) {
            if (d.severity == "error" && d.location.editor == "story-event" &&
                d.location.key == "invalid-template")
                invalidLoc = d.location;
            if (d.severity == "warning" && d.location.editor == "story-flag" && d.location.id == id)
                unusedFlagLoc = d.location;
        }
        QCOMPARE(invalidLoc.editor, QString("story-event"));
        QCOMPARE(unusedFlagLoc.editor, QString("story-flag"));

        MainWindow window;
        window.show();
        window.installProject(std::move(project));
        window.navigateTo({"story-event", 10, -1, "write"});
        auto editor = dynamic_cast<ScenarioEventEditor *>(window.findChild<QWidget *>("storylineEvents"));
        QVERIFY(editor && editor->isVisible());
        auto modes = editor->findChild<QTabBar *>("storylineEventViewChoice");
        QVERIFY(modes && modes->count() == 2);
        QVERIFY(!editor->findChild<QWidget *>("storylineEventDiagnosticsPage"));
        auto verify = [&](QString key) {
            auto board = editor->findChild<EventTriggerBoard *>();
            auto inspector = editor->findChild<EventRuleInspector *>();
            auto compact = editor->findChild<QListWidget *>("storyEventList");
            QVERIFY(board && inspector && compact && compact->currentItem());
            QCOMPARE(compact->currentItem()->data(Qt::UserRole + 3).toString(), key);
            QCOMPARE(inspector->selection().authoredId, key);
            QCOMPARE(board->selectedEventIndex(), compact->currentRow());
            QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
            int hits = 0;
            for (auto card : board->findChildren<EventRuleCard *>())
                if (card->isSelected()) {
                    ++hits;
                    QCOMPARE(card->authoredId(), key);
                }
            QCOMPARE(hits, 1);
        };
        verify("write");
        window.navigateTo(invalidLoc);
        verify("invalid-template");
        window.navigateTo(unusedFlagLoc);
        auto flags = window.findChild<StoryFlagsEditor *>();
        QVERIFY(flags && flags->isVisible());
        QCOMPARE(flags->selectedFlag(), id);
        auto name = flags->findChild<QLineEdit *>("storyFlagsNameEdit");
        name->setText("Renamed checkpoint");
        flags->selectFlag(42);
        name->setText("Local note");
        const EditStatusRegistry status(flags);
        QCOMPARE(status.entries.size(), 2);
        flags->selectFlag(id);
        QCOMPARE(name->text(), QString("Renamed checkpoint"));
        for (auto panel : status.panels)
            panel->discard();
        QVERIFY(EditStatusRegistry(flags).entries.isEmpty());
    }
    void resumeEditedStoryRule() {
        const auto path = qEnvironmentVariable("LORDLY_TEST_ROM");
        if (path.isEmpty()) QSKIP("Retail ROM required");
        const auto rom = Rom::open(path);
        auto bytes = SceneEvents::retailRow(rom, 22);
        auto next = [&](int answer) { return storyReaction(bytes, 22, 0, 542, 544, answer, {}); };
        auto orders = next(1), peace = next(255);
        QVERIFY(orders && peace);
        QCOMPARE(orders->selector, 181);
        QCOMPARE(peace->selector, 182);
        QCOMPARE(orders->requestOffset, 570);
        QCOMPARE(peace->requestOffset, 588);
        QVERIFY(orders->flags.value(119) && peace->flags.value(119));
        // Redirect the first arm past the orders scene, through the real relative jump.
        put16(bytes, 568, 0x0108);
        orders = next(1);
        QVERIFY(orders);
        QCOMPARE(orders->requestOffset, 588);
        QCOMPARE(orders->selector, 182);
        // The caller supplied no Chaos Frame for this extra decision.
        put16(bytes, 568, 0x60ff);
        QVERIFY(!next(1));
        QVERIFY(next(255));
    }
    void retailRequestMappings() {
        // This catalog was generated by executing the original ROM mapper.
        QFile file(":/game/director/event-semantics.json");
        QVERIFY(file.open(QIODevice::ReadOnly));
        const auto oracle = QJsonDocument::fromJson(file.readAll()).object()["requests"].toObject();
        QCOMPARE(oracle.size(), 256);
        for (int i = 0; i < 256; ++i) {
            const auto expected = oracle[QString::number(i)].toObject();
            const auto writes = expected["writes"].toObject();
            const auto &mapped = EventScript::request(0x100 | i);
            QCOMPARE(mapped.code, expected["code"].toInt());
            QCOMPARE(mapped.nameEntrySubtype, writes["nameEntrySubtype"].toInt(-1));
            QCOMPARE(mapped.operationSubtype, writes["operationSubtype"].toInt(-1));
            QCOMPARE(mapped.openingVariant, writes["openingVariant"].toInt(-1));
            if (mapped.code != 0xfffe)
                QCOMPARE(mapped.name, expected["name"].toString());
        }
    }
    void editMappedRequests() {
        const auto path = qEnvironmentVariable("LORDLY_TEST_ROM");
        if (path.isEmpty()) QSKIP("Retail ROM required");
        auto project = Project::fromRom(Rom::open(path));
        project.loadSceneEvents();
        const auto scenes = *project.scenePrograms();
        auto events = *project.sceneEvents();
        auto actionAt = [&](int row, int offset) -> StoryAction {
            const auto flow = EventFlow::read(project.rom(), events, scenes, row);
            for (const auto &event : flow)
                for (const auto &action : event.actions)
                    if (action.instructions.contains(offset)) return action;
            throw Error("Missing event action");
        };
        // New Game's first opening map. All three use request code 0x8016.
        const auto first = actionAt(1, 2178);
        QVERIFY(first.title.contains("animation 1"));
        QVERIFY(first.detail.contains("next event step"));
        QVERIFY(!first.fields.isEmpty());
        QCOMPARE(first.fields.first().choices.size(), 19);
        QVERIFY(first.fields.first().choices.value(1).contains("Director"));
        EventFlow::set(events, scenes, 1, first.fields.first(), 25);
        QVERIFY(actionAt(1, 2178).title.contains("animation 3"));
        QCOMPARE(u16(events.program(1),2178), 0x1319);
        // A project can carry any alias for a return. Opening its picker
        // preserves its byte, and the author can still select a distinct operation.
        events.editParameter(1, 2178, "operand", 254, scenes);
        const auto before = events.program(1);
        const auto alias = actionAt(1, 2178);
        QVERIFY(!alias.fields.isEmpty());
        const auto &choice = alias.fields.first();
        QCOMPARE(choice.choices.size(), 20);
        QCOMPARE(choice.value, 254);
        QVERIFY(choice.choices.contains(0) && choice.choices.contains(254) && !choice.choices.contains(253));
        QCOMPARE(events.program(1), before);
        project.setSceneEvents(events.json());
        QUndoStack undo;
        ScenarioEventEditor editor(&project, &undo, [] {});
        editor.showAllRows();
        editor.show();
        editor.selectEventRow(1, 2178);
        QApplication::processEvents();
        QComboBox *picker = nullptr;
        for (auto box : editor.findChildren<QComboBox *>("storyValue_2178_operand"))
            if (box->isVisible()) picker = box;
        QVERIFY(picker);
        QCOMPARE(picker->count(), 20);
        QCOMPARE(picker->currentData().toInt(), 254);
        const int selected = picker->findData(12);
        QVERIFY(selected >= 0);
        picker->setCurrentIndex(selected);
        QMetaObject::invokeMethod(picker, "activated", Q_ARG(int, selected));
        QTRY_COMPARE(u16(project.sceneEvents()->program(1), 2178), 0x130c);
        events = *project.sceneEvents();
        undo.undo();
        QCOMPARE(project.sceneEvents()->program(1), before);
        QVERIFY(actionAt(1,2178).detail.contains("child"));
        // Wentinus's orders exit uses transition request 1; in group-dispatched mission
        // rows (func_00047a94), D_80197B01 = 0xFF wraps to 0 and restarts from Rule 1.
        const auto battle = actionAt(22,584);
        QVERIFY(!battle.fields.isEmpty());
        QCOMPARE(battle.fields.first().choices.value(1), QString("Restart this trigger from Rule 1"));
        QCOMPARE(EventScript::requestChoices(1, true, false).value(1), QString("Finish this event"));
        QVERIFY(battle.detail.contains("Replace"));
        EventFlow::set(events, scenes, 22, battle.fields.first(), 12);
        const auto child = actionAt(22,584);
        QVERIFY(child.title.contains("battlefield") && child.detail.contains("child"));
        QCOMPARE(u16(events.program(22),582), 0x680c);
        events.editParameter(22, 584, "operand", 1, scenes);
        const auto wide = actionAt(22, 584).fields.first();
        QVERIFY(wide.choices.value(1).contains("Director"));
        EventFlow::set(events, scenes, 22, wide, 1);
        QVERIFY(actionAt(22,584).title.contains("Director"));
        QCOMPARE(u16(events.program(22),584), 0x1101);
    }
    void playerDecisionOutcomes(){
        const auto path=qEnvironmentVariable("LORDLY_TEST_ROM");if(path.isEmpty())QSKIP("ROM required");
        auto p=Project::fromRom(Rom::open(path));p.loadSceneEvents();p.loadDialogues();
        const auto retail=p.sceneEvents()->program(22);
        QUndoStack undo;ScenarioEventEditor editor(&p,&undo,[]{});editor.showAllRows();editor.show();editor.selectEventRow(22,190);
        auto *open=editor.findChild<QPushButton *>("storyPlayerDecisions");QVERIFY(open && open->isVisible());
        int selected=-1,row=-1,site=-1;
        editor.editCutscene=[&](int id,int r,int at){selected=id;row=r;site=at;};
        QTimer::singleShot(0,[&]{
            auto dialog=qobject_cast<QDialog *>(QApplication::activeModalWidget());QVERIFY(dialog);
            QTimer::singleShot(5000,dialog,&QDialog::reject);
            auto versions=dialog->findChild<QComboBox *>("decisionVersion");QVERIFY(versions);
            versions->setCurrentIndex(3);
            auto play=dialog->findChild<QPushButton *>("previewStoryDecision");QVERIFY(play && play->isVisible());
            play->click();
        });
        open->click();
        QCOMPARE(selected,180);QCOMPARE(row,22);QCOMPARE(site,544);QCOMPARE(undo.count(),0);
        auto exercise=[&](bool all,bool save){
            QTimer::singleShot(0,[&,all,save]{
                auto *dialog=qobject_cast<QDialog *>(QApplication::activeModalWidget());QVERIFY(dialog);
                QTimer::singleShot(5000,dialog,&QDialog::reject);
                auto versions=dialog->findChild<QComboBox *>("decisionVersion");QCOMPARE(versions->count(),4);
                auto before=dialog->findChild<QLabel *>("decisionEffects0"), after=dialog->findChild<QLabel *>("decisionEffects1");
                for(int i=0;i<4;++i){
                    versions->setCurrentIndex(i);QVERIFY(before->text().contains("Flag 19"));QVERIFY(!before->text().contains("Add 20 Chaos Frame"));
                    QVERIFY(after->text().contains("Add 20 Chaos Frame, up to 100"));QVERIFY(after->text().contains("scenario 21"));
                    QVERIFY(dialog->findChild<QLabel *>("decisionCommonEffects")->text().contains("Flag 119"));
                }
                versions->setCurrentIndex(0);auto scope=dialog->findChild<QComboBox *>("decisionScope");
                QCOMPARE(scope->currentData().toBool(),false);scope->setCurrentIndex(scope->findData(all));
                dialog->findChild<QCheckBox *>("decisionSwap")->setChecked(true);
                QVERIFY(before->text().contains("Add 20 Chaos Frame"));QVERIFY(after->text().contains("Flag 19"));
                auto buttons=dialog->findChild<QDialogButtonBox *>();buttons->button(save?QDialogButtonBox::Save:QDialogButtonBox::Cancel)->click();
            });
            open->click();
        };
        exercise(true,false);QCOMPARE(undo.count(),0);QCOMPARE(p.sceneEvents()->program(22),retail);
        exercise(false,true);auto expected=retail;expected[187]=1;QCOMPARE(p.sceneEvents()->program(22),expected);
        undo.undo();editor.selectEventRow(22,190);
        exercise(true,true);for(int at:{187,327,467,563})expected[at]=1;
        QCOMPARE(p.sceneEvents()->program(22),expected);QCOMPARE(undo.count(),1);
        undo.undo();QCOMPARE(p.sceneEvents()->program(22),retail);
        editor.selectEventRow(22,190);
        QTimer::singleShot(0,[&]{
            auto panel=qobject_cast<QDialog *>(QApplication::activeModalWidget());QVERIFY(panel);
            panel->findChild<QComboBox *>("decisionVersion")->setCurrentIndex(0);
            QTimer::singleShot(0,[&]{
                auto draft=qobject_cast<QDialog *>(QApplication::activeModalWidget());QVERIFY(draft);
                QTimer::singleShot(5000,draft,&QDialog::reject);
                auto tree=draft->findChild<QTreeWidget *>("eventTreeSteps");QVERIFY(tree);QCOMPARE(tree->topLevelItemCount(),2);
                auto branch=tree->topLevelItem(1);QCOMPARE(branch->child(1)->text(0),QString::fromUtf8("…follow orders."));
                QCOMPARE(branch->child(2)->text(0),QString::fromUtf8("…make peace with them."));
                tree->setCurrentItem(branch->child(1));draft->findChild<QPushButton *>("eventTreeAddIf")->click();
                draft->findChild<QDialogButtonBox *>()->button(QDialogButtonBox::Ok)->click();
            });
            panel->findChild<QPushButton *>("createDecisionRule")->click();
        });
        open->click();
        const auto authored=p.sceneEvents()->flagEdits()["22"].toObject()["trees"].toArray();QCOMPARE(authored.size(),1);
        const auto steps=authored.first().toObject()["nodes"].toArray();
        QCOMPARE(steps[0].toObject()["scene"].toInt(),171);
        QCOMPARE(steps[1].toObject()["then"].toArray().size(),1);QVERIFY(steps[1].toObject()["else"].toArray().isEmpty());
        undo.undo();QCOMPARE(p.sceneEvents()->program(22),retail);
        auto dialogue=*p.dialogues();dialogue.setEntry(Dialogues::Table::Primary,109,3,SceneActions::choiceText("Hold position","Negotiate"));
        auto labels=EventFlow::questionAnswers(171,*p.scenePrograms(),dialogue);
        QCOMPARE(labels.size(),2);QCOMPARE(labels[0].second,QString("Hold position"));QCOMPARE(labels[1].second,QString("Negotiate"));
        p.setDialogues(dialogue.json());
        const auto chart=scenarioChart(p,{{"Mission",{22,-1,{}}}});
        bool renamed=false;
        for(const auto &e:chart)for(const auto &s:e.steps)
            if(s.instructions.contains(190) && s.title.contains("Negotiate"))renamed=true;
        QVERIFY(renamed);
        dialogue.setEntry(Dialogues::Table::Primary,109,3,Dialogues::spokenText("Magnus","A statement."));
        QVERIFY(EventFlow::questionAnswers(171,*p.scenePrograms(),dialogue).isEmpty());
    }
    void askAuthoredQuestionInAnotherMission(){
        const auto path=qEnvironmentVariable("LORDLY_TEST_ROM");if(path.isEmpty())QSKIP("ROM required");
        auto p=Project::fromRom(Rom::open(path));p.loadSceneEvents();p.loadDialogues();
        auto scenes=*p.scenePrograms();auto dialogue=*p.dialogues();
        const auto scene=scenes.createScene("Parley",0x1fa8bf4-0x594284,true);
        const int selector=scenes.resource(scene).selectors.first();
        auto program=scenes.program(scene);
        const int at=SceneActions::positions(program).last().command;
        const int entry=dialogue.appendEntry(Dialogues::Table::Primary,5,SceneActions::choiceText("Offer a truce","Withdraw"));
        program=SceneActions::insert(program,at,SceneActions::Choice);
        program=SceneActions::edit(program,at,2,QString::number(entry));
        scenes.replace(scene,program.source);p.setScenePrograms(scenes.json());p.setDialogues(dialogue.json());
        auto answers=EventFlow::questionAnswers(selector,scenes,dialogue);
        QCOMPARE(answers.size(),2);QCOMPARE(answers[0].second,QString("Offer a truce"));
        // A second dialogue after the question can overwrite its return value.
        scenes.replace(scene,SceneActions::insert(program,SceneActions::choices(program).first().end,0xbf).source);
        QVERIFY(EventFlow::questionAnswers(selector,scenes,dialogue).isEmpty());
        QUndoStack undo;ScenarioEventEditor editor(&p,&undo,[]{});editor.showAllRows();editor.show();editor.selectEventRow(9,0);
        QTimer::singleShot(0,[&]{
            auto rule=qobject_cast<QDialog *>(QApplication::activeModalWidget());QVERIFY(rule);
            QTimer::singleShot(7000,rule,&QDialog::reject);
            QTimer::singleShot(0,[&]{
                auto picker=qobject_cast<QDialog *>(QApplication::activeModalWidget());QVERIFY(picker);
                QTimer::singleShot(5000,picker,&QDialog::reject);
                auto list=picker->findChild<QListWidget *>("eventQuestions");QVERIFY(list);
                auto options=list->findItems("*Offer a truce*",Qt::MatchWildcard);QCOMPARE(options.size(),1);
                list->setCurrentItem(options.first());picker->accept();
            });
            rule->findChild<QPushButton *>("eventTreeAsk")->click();
            auto tree=rule->findChild<QTreeWidget *>("eventTreeSteps");QVERIFY(tree);
            const int n=tree->topLevelItemCount();QVERIFY(n>=2);
            auto branch=tree->topLevelItem(n-1);
            QTRY_COMPARE(branch->child(1)->text(0),QString("Offer a truce"));
            QCOMPARE(branch->child(2)->text(0),QString("Withdraw"));
            tree->setCurrentItem(branch->child(2));rule->findChild<QPushButton *>("eventTreeAddIf")->click();
            rule->findChild<QDialogButtonBox *>()->button(QDialogButtonBox::Ok)->click();
        });
        editor.findChild<QPushButton *>("storyCreateEvent")->click();
        const auto rules=p.sceneEvents()->flagEdits()["9"].toObject()["trees"].toArray();QCOMPARE(rules.size(),1);
        const auto nodes=rules[0].toObject()["nodes"].toArray();QVERIFY(nodes.size()>=2);
        QCOMPARE(nodes[nodes.size()-2].toObject()["scene"].toInt(),selector);
        QVERIFY(nodes.last().toObject()["then"].toArray().isEmpty());QCOMPARE(nodes.last().toObject()["else"].toArray().size(),1);
    }
    void standardClosingVisible(){
        const auto path=qEnvironmentVariable("LORDLY_TEST_ROM");if(path.isEmpty())QSKIP("Private ROM required");
        auto project=Project::fromRom(Rom::open(path));project.loadSceneEvents();
        const auto automatic=missionEndFlow(project);QVERIFY(automatic.automatic);QVERIFY(automatic.steps.size()>20);
        const auto node=[&](QString text){for(int i=0;i<automatic.steps.size();++i)if(automatic.steps[i].title.startsWith(text))return i;return -1;};
        const auto edge=[&](int from,QString label,int to){return std::any_of(automatic.edges.cbegin(),automatic.edges.cend(),[&](const auto &e){return e.from==from&&e.to==to&&e.label==label;});};
        const int zombie=node("Zombie roll"),barrier=node("Character is protected"),next=node("Move to the next");
        QVERIFY(zombie>=0&&barrier>=0&&next>=0);
        QVERIFY(edge(node("Angel Knight roll"),"No",zombie));
        QVERIFY(edge(node("Angel Knight roll"),"Yes",node("Change current class to Angel Knight")));
        QVERIFY(edge(zombie,"Yes",barrier));QVERIFY(edge(barrier,"Yes",next));
        QVERIFY(edge(barrier,"No",node("Change current class to Zombie")));
        QVERIFY(edge(node("Character is a squad leader"),"Yes",next));
        QVERIFY(edge(node("Both identity class"),"No",next));
        for(const auto &step:automatic.steps){QVERIFY(step.address.row<0);QVERIFY(step.instructions.isEmpty());}
        for(const auto &e:automatic.edges)QVERIFY(e.from>=0&&e.from<automatic.steps.size()&&e.to>=0&&e.to<automatic.steps.size());
        auto retail=scenarioChart(project,{{"Mission",{4,-1,{}}}});
        QCOMPARE(std::count_if(retail.cbegin(),retail.cend(),[](const auto &e){return e.automatic;}),1);
        auto events=*project.sceneEvents();const int row=events.createMission(6,1,"Closing example",-1,17,*project.scenePrograms());
        project.setSceneEvents(events.json());const auto before=project.manifest();const auto program=events.program(row);
        auto chart=scenarioChart(project,{{"Mission",{row,-1,{}}}});
        QCOMPARE(std::count_if(chart.cbegin(),chart.cend(),[](const auto &e){return e.automatic;}),1);
        auto shared=std::find_if(chart.cbegin(),chart.cend(),[](const auto &e){return e.automatic;});
        QCOMPARE(shared->steps.size(),automatic.steps.size());
        const auto flow=EventFlow::read(project.rom(),events,*project.scenePrograms(),row);
        auto closing=std::find_if(flow.cbegin(),flow.cend(),[](const auto &e){return e.group==5;});QVERIFY(closing!=flow.cend());
        QUndoStack undo;EventFlowEditor editor(&project,&undo,[]{});editor.setRow(row);editor.selectOffset(closing->entry);
        auto common=editor.findChild<QTreeWidget *>("storyMissionEndTree");QVERIFY(common);
        QVERIFY(!common->findItems("*Zombie roll*",Qt::MatchWildcard|Qt::MatchRecursive).isEmpty());
        auto authored=editor.findChild<QTreeWidget *>("storyAuthoredTree");QVERIFY(authored);
        QCOMPARE(authored->topLevelItemCount(),3);
        QVERIFY(authored->topLevelItem(0)->text(0).startsWith("Play cutscene"));
        QVERIFY(authored->topLevelItem(2)->text(0).contains("Finish mission and return"));
        QCOMPARE(project.manifest(),before);QCOMPARE(project.sceneEvents()->program(row),program);QCOMPARE(undo.count(),0);
        if(const auto capture=qEnvironmentVariable("LORDLY_CLOSING_SCREENSHOT");!capture.isEmpty()){
            editor.resize(1400,1050);editor.show();QApplication::processEvents();QVERIFY(editor.grab().save(capture));
        }
        ScenarioFlowchart canvas(&project);int edits=0;
        canvas.edit=[&](ChartAddress){++edits;};canvas.setScenario("closing-example",chart);canvas.resize(1400,950);canvas.show();
        for(auto button:canvas.findChildren<QPushButton *>())if(button->text()=="Expand all")button->click();
        QApplication::processEvents();auto view=canvas.findChild<QGraphicsView *>("scenarioFlowCanvas");QVERIFY(view);
        const int commonIndex=int(shared-chart.cbegin());
        for(auto item:view->scene()->items())if(item->data(0)=="event"&&item->data(1).toInt()==commonIndex){
            view->centerOn(item);QApplication::processEvents();
            QTest::mouseDClick(view->viewport(),Qt::LeftButton,{},view->mapFromScene(item->sceneBoundingRect().center()));break;
        }
        QCOMPARE(edits,0);
        for(auto button:canvas.findChildren<QPushButton *>())if(button->text()=="Add step"||button->text().startsWith("Delete"))QVERIFY(!button->isEnabled());
        if(const auto capture=qEnvironmentVariable("LORDLY_CLOSING_SCREENSHOT");!capture.isEmpty()){
            for(auto item:view->scene()->items())if(item->data(0)=="step"&&item->data(1).toInt()==commonIndex&&item->data(2).toInt()==zombie){view->centerOn(item);break;}
            QApplication::processEvents();QVERIFY(canvas.grab().save(capture+"-chart.png"));
        }
        QCOMPARE(project.manifest(),before);QCOMPARE(project.sceneEvents()->program(row),program);
        // Unknown altered native code must not silently acquire the stock chart.
        auto bytes=project.rom().bytes();bytes[0x1b676b]=4;
        auto modified=Project::fromRom(Rom::fromBytes(bytes));
        const auto unknown=missionEndFlow(modified);QCOMPARE(unknown.steps.size(),1);QVERIFY(unknown.steps.first().title.contains("modified"));
    }
    void templatesCopyAndOptionBTeardown() {
        const auto path = qEnvironmentVariable("LORDLY_TEST_ROM");
        if (path.isEmpty()) QSKIP("Private ROM required");
        auto project = Project::fromRom(Rom::open(path));
        project.loadSceneEvents();
        project.loadTools();

        // All 14 standard event templates instantiate and compile cleanly into valid VM bytecode.
        const auto templates = standardEventTemplates();
        QCOMPARE(templates.size(), 14);
        EventTemplateParams params;
        params.battlefield = 7;
        params.location = 6;
        params.completionFlag = 210;
        params.flagId = 205;
        params.sceneId = 1078;
        params.altSceneId = 1078;
        const auto baseProgram = project.sceneEvents()->program(4);
        for (const auto &t : templates) {
            const auto tree = instantiateEventTemplate(t.id, params);
            QVERIFY2(!tree.isEmpty(), qPrintable(t.id));
            const auto compiled = EventAuthoring::compile(baseProgram, 4, QJsonArray{tree}, {});
            QVERIFY2(compiled.size() > baseProgram.size(), qPrintable(t.id));
        }

        // Equipment variant of town-gift and saveMenu variant of victory-cutscene compile cleanly.
        {
            auto eqParams = params;
            eqParams.giftInventory = "equipment";
            eqParams.saveMenu = true;
            const auto eqGift = instantiateEventTemplate("town-gift", eqParams);
            const auto thenNodes = eqGift["nodes"].toArray().first().toObject()["then"].toArray();
            QCOMPARE(thenNodes.at(1).toObject()["inventory"].toString(), QString("equipment"));
            QVERIFY(EventAuthoring::compile(baseProgram, 4, QJsonArray{eqGift}, {}).size() > baseProgram.size());

            const auto saveVict = instantiateEventTemplate("victory-cutscene", eqParams);
            QCOMPARE(saveVict["nodes"].toArray().last().toObject()["saveMenu"].toBool(), true);
            QVERIFY(EventAuthoring::compile(baseProgram, 4, QJsonArray{saveVict}, {}).size() > baseProgram.size());

            const auto defTree = instantiateEventTemplate("defeat-reaction", params);
            const auto defCond = defTree["nodes"].toArray().first().toObject()["condition"].toObject();
            QCOMPARE(defCond["type"].toString(), QString("all"));
            QCOMPARE(defCond["conditions"].toArray().first().toObject()["type"].toString(), QString("targetLeaderDefeated"));
            const auto defThen = defTree["nodes"].toArray().first().toObject()["then"].toArray();
            QCOMPARE(defThen.first().toObject()["type"].toString(), QString("deathSubject"));
            QCOMPARE(defThen.first().toObject()["subject"].toInt(), 255);
        }

        // Cross-scenario remap updates battlefield, location, completion flag, and clears relativeTo.
        auto opening = instantiateEventTemplate("opening-battle", params);
        // Opening templates wrap Scene 1078 with Start-button skip flags (180 OFF, 179 ON/OFF).
        {
            const auto openNodes = opening["nodes"].toArray();
            QCOMPARE(openNodes.size(), 6);
            QCOMPARE(openNodes.at(1).toObject()["flag"].toInt(), 180);
            QCOMPARE(openNodes.at(2).toObject()["flag"].toInt(), 179);
            QCOMPARE(openNodes.at(2).toObject()["value"].toInt(), 1);
            QCOMPARE(openNodes.at(4).toObject()["flag"].toInt(), 179);
            QCOMPARE(openNodes.at(4).toObject()["value"].toInt(), 0);
        }
        opening["relativeTo"] = 120;
        opening["after"] = true;
        const auto remappedOpen = remapCopiedRule(opening, 19, 12, 220, 210, {"mission-opening"}, true);
        QVERIFY(!remappedOpen.contains("relativeTo"));
        QCOMPARE(remappedOpen["id"].toString(), QString("mission-opening-2"));
        QCOMPARE(remappedOpen["nodes"].toArray().first().toObject()["battlefield"].toInt(), 19);

        auto victory = instantiateEventTemplate("victory-standard", params);
        const auto remappedVict = remapCopiedRule(victory, 19, 12, 220, 210, {}, true);
        QCOMPARE(remappedVict["nodes"].toArray().at(0).toObject()["flag"].toInt(), 220);
        QCOMPARE(remappedVict["nodes"].toArray().at(1).toObject()["location"].toInt(), 12);

        // Lane 0 warning banner appears when a custom opening with startBattlefield precedes an active retail opening.
        {
            QUndoStack undo;
            EventFlowEditor editor(&project, &undo, [] {});
            auto ev = *project.sceneEvents();
            ev.setTrees(4, QJsonArray{instantiateEventTemplate("opening-battle", params)}, *project.scenePrograms());
            project.setSceneEvents(ev.json());
            editor.setRow(4);
            QVERIFY(editor.findChild<QFrame *>("triggerBoardOpeningShadowWarning") != nullptr);
            ev.setTrees(4, QJsonArray{}, *project.scenePrograms());
            project.setSceneEvents(ev.json());
        }

        // Option B teardown knobs update missionEndFlow live.
        auto toolsJson = project.tools()->json();
        auto rulesJson = toolsJson["gameRules"].toObject();
        rulesJson["zombieChance"] = 15;
        rulesJson["angelKnightDivisor"] = 200;
        toolsJson["gameRules"] = rulesJson;
        project.setTools(toolsJson);
        const auto flow = missionEndFlow(project);
        bool sawZombie15 = false, sawAngel200 = false;
        for (const auto &s : flow.steps) {
            if (s.title.contains("15%")) sawZombie15 = true;
            if (s.title.contains("0 to 199")) sawAngel200 = true;
        }
        QVERIFY(sawZombie15);
        QVERIFY(sawAngel200);
    }
    void standardClosingReopened(){
        const auto path=qEnvironmentVariable("LORDLY_CLOSING_REOPEN_ROM");if(path.isEmpty())QSKIP("Exported campaign ROM required");
        const auto project=Project::fromRom(Rom::open(path));
        const auto graph=missionEndFlow(project);QVERIFY(graph.automatic);QVERIFY(graph.steps.size()>20);
    }
    void allProgramCharts(){
        const auto path=qEnvironmentVariable("LORDLY_TEST_ROM");if(path.isEmpty())QSKIP("Private ROM required");
        auto project=Project::fromRom(Rom::open(path));project.loadSceneEvents();
        const auto before=project.manifest();int programs=0;
        for(int row=0;row<115;++row){
            const auto offsets=EventScript::instructionOffsets(row);if(offsets.isEmpty())continue;
            QVector<ChartEvent> chart;
            try {
                chart=scenarioChart(project,{{"Program",{row,-1,{}}}});
            } catch(const std::exception &error) {
                QFAIL(qPrintable(QString("Chart for row %1: %2").arg(row).arg(QString::fromUtf8(error.what()))));
            }
            QSet<int> owned;
            for(const auto &event:chart){
                for(const auto &step:event.steps)for(int pc:step.instructions)owned.insert(pc);
                for(const auto &edge:event.edges)
                    QVERIFY(edge.from>=0&&edge.to>=0&&edge.from<event.steps.size()&&edge.to<event.steps.size());
            }
            QVERIFY2(owned==offsets,qPrintable(QString("Chart omitted instructions from program %1 (%2/%3 mapped)").arg(row).arg(owned.size()).arg(offsets.size())));
            ++programs;
        }
        QCOMPARE(programs,113);QCOMPARE(project.manifest(),before);
    }
    void originalConditionFlowchart(){
        const auto path=qEnvironmentVariable("LORDLY_TEST_ROM");if(path.isEmpty())QSKIP("Private ROM required");
        auto project=Project::fromRom(Rom::open(path));project.loadSceneEvents();auto events=*project.sceneEvents();
        const int flag=events.createFlag("Visited the northern crossing");
        QJsonObject gate{{"mode","if"},{"condition",QJsonObject{{"type","flag"},{"flag",flag},{"value",1}}},{"yes","original"},{"no","no"}};
        events.setRetailGate(10,0x7e,gate,*project.scenePrograms());project.setSceneEvents(events.json());
        auto model=scenarioChart(project,{{"Mission",{10,-1,{}}}});
        bool visible=false;
        for(const auto &event:model)for(int i=0;i<event.steps.size();++i){
            const auto &step=event.steps[i];if(!step.address.gateControl||step.address.gate!=0x7e)continue;
            visible=true;QVERIFY(step.title.contains("Visited the northern crossing"));QVERIFY(step.decision);
            bool yes=false,no=false;
            for(const auto &edge:event.edges)if(edge.from==i){yes|=edge.label=="Yes"&&event.steps[edge.to].address.gate==0x7e&&!event.steps[edge.to].address.gateControl;no|=edge.label=="No";}
            QVERIFY(yes);QVERIFY(no);
        }
        QVERIFY(visible);
        QUndoStack undo;EventFlowEditor editor(&project,&undo,[]{});editor.setRow(10);editor.selectOffset(0x7e);
        auto compact=editor.findChild<QTreeWidget *>("storyCompactTree");QVERIFY(compact);
        QVERIFY(!compact->findItems("*Visited the northern crossing*",Qt::MatchWildcard|Qt::MatchRecursive).isEmpty());
        const auto native=EventFlow::read(project.rom(),events,*project.scenePrograms(),10,true,false);
        bool edited=false;
        for(const auto &event:native)if(event.triggerInstructions.contains(0x7e)){
            QVERIFY(!event.triggerFields.isEmpty());EventFlow::set(events,*project.scenePrograms(),10,event.triggerFields.first(),7);edited=true;break;
        }
        QVERIFY(edited);QCOMPARE(u8(events.program(10,false),0x7d),7);QCOMPARE(u8(events.program(10),0x7e),8);
        events.setRetailGate(10,0x7e,{{"mode","keep"},{"outcome","no"}},*project.scenePrograms());
        project.setSceneEvents(events.json());model=scenarioChart(project,{{"Mission",{10,-1,{}}}});
        visible=false;for(const auto &event:model)for(const auto &step:event.steps)if(step.address.gate==0x7e){
            visible=true;QVERIFY(!step.decision);QVERIFY(step.title.contains("ELSE"));
        }QVERIFY(visible);
        events.setRetailGate(10,0x7e,gate,*project.scenePrograms());project.setSceneEvents(events.json());
        ScenarioEventEditor scenario(&project,&undo,[]{});scenario.selectScenario(7);
        auto view=scenario.findChild<QGraphicsView *>("scenarioFlowCanvas");QVERIFY(view);
        ScenarioFlowchart *chart=nullptr;
        for(auto parent=view->parentWidget();parent&&!chart;parent=parent->parentWidget())chart=dynamic_cast<ScenarioFlowchart *>(parent);
        QVERIFY(chart);
        QTimer chooseBranch;
        QObject::connect(&chooseBranch,&QTimer::timeout,&scenario,[&]{
            auto dialog=qobject_cast<QMessageBox *>(QApplication::activeModalWidget());if(!dialog)return;
            for(auto button:dialog->buttons())if(button->text()=="Keep THEN"){button->click();return;}
            qWarning().noquote()<<dialog->text();dialog->reject();
        });
        ChartAddress address{10,0x7a};address.gate=0x7e;
        chooseBranch.start(30);chart->editGate(address,2,true);chooseBranch.stop();
        const auto retained=project.sceneEvents()->flagEdits()["10"].toObject()["gates"].toObject()["126"].toObject();
        QCOMPARE(retained["mode"].toString(),QString("if"));QCOMPARE(retained["condition"],gate["condition"]);
        QCOMPARE(retained["yes"].toString(),QString("yes"));QCOMPARE(retained["no"].toString(),QString("no"));
        const auto removed=scenarioChart(project,{{"Mission",{10,-1,{}}}});
        for(const auto &event:removed){
            for(const auto &step:event.steps)if(step.address.gate==0x7e)QVERIFY(step.address.gateControl);
            for(const auto &edge:event.edges)QVERIFY(edge.from>=0&&edge.to>=0&&edge.from<event.steps.size()&&edge.to<event.steps.size());
        }
        undo.undo();QCOMPARE(project.sceneEvents()->flagEdits()["10"].toObject()["gates"].toObject()["126"].toObject(),gate);
        undo.redo();QCOMPARE(project.sceneEvents()->flagEdits()["10"].toObject()["gates"].toObject()["126"].toObject(),retained);
    }
    void scenarioFlowchartNavigation(){
        const auto path=qEnvironmentVariable("LORDLY_TEST_ROM");if(path.isEmpty())QSKIP("Private ROM required");
        auto project=Project::fromRom(Rom::open(path));project.loadSceneEvents();auto events=*project.sceneEvents();
        const int flag=events.createFlag("Chart test");
        QJsonObject condition{{"type","flag"},{"flag",flag},{"value",0}};
        QJsonObject write{{"type","flag"},{"flag",flag},{"value",1}};
        QJsonObject give{{"type","goth"},{"amount",25}};
        QJsonObject decision{{"type","if"},{"condition",condition},{"then",QJsonArray{write}},{"else",QJsonArray{give}}};
        QJsonObject tree{{"id","chart-fixture"},{"name","Cayes choice"},{"group",1},{"target",6},{"nodes",QJsonArray{decision}}};
        events.setTrees(10,{tree},*project.scenePrograms());project.setSceneEvents(events.json());const auto before=project.manifest();
        auto model=scenarioChart(project,{{"Mission",{10,-1,EventContexts::programName(10)}}});
        const auto offer=std::find_if(model.cbegin(),model.cend(),[](const auto &e){return e.address.offset==0x4a;});
        QVERIFY(offer!=model.cend());
        auto transition=[&](int from,QString arm,int to){
            for(const auto &link:offer->edges)if(offer->steps[link.from].instructions.contains(from)&&link.label==arm&&offer->steps[link.to].instructions.contains(to))return true;
            return false;
        };
        QVERIFY(transition(0x4a,"Yes",0x7a)); // Visitor qualifies, then test the town.
        QVERIFY(transition(0x7a,"Yes",0x82)); // At Cayes, then test flag 202.
        QVERIFY(transition(0x82,"Yes",0x8e)); // First visit plays the offer.
        QVERIFY(transition(0x98,"Yes",0xba)); // The selected answer is the refusal.
        QVERIFY(transition(0x98,"No",0xa0));
        auto authored=std::find_if(model.begin(),model.end(),[](const auto &e){return e.address.tree=="chart-fixture";});QVERIFY(authored!=model.end());
        QCOMPARE(authored->steps.size(),5);QCOMPARE(authored->steps[1].flags.first().use,QString("Checks"));
        QCOMPARE(authored->steps[2].flags.first().use,QString("Sets ON"));QCOMPARE(authored->steps[3].address.path,(QVector<int>{0,2,0}));
        auto edge=[&](int from,int to,QString label){return std::any_of(authored->edges.begin(),authored->edges.end(),[&](const auto &v){return v.from==from&&v.to==to&&v.label==label;});};
        QVERIFY(edge(0,1,"Yes"));QVERIFY(edge(0,4,"No")); // A different target skips the whole rule.
        QVERIFY(edge(1,2,"Yes"));QVERIFY(edge(1,3,"No"));QVERIFY(edge(2,4,{}));QVERIFY(edge(3,4,{}));
        const auto links=EventFlagLinks::references(project.rom(),events,*project.scenePrograms(),4,flag);
        QCOMPARE(links.size(),2);
        for(const auto &hit:links){QCOMPARE(hit.row,10);QCOMPARE(hit.authoredId,tree["id"].toString());
            QCOMPARE(EventAuthoring::stepPath(tree,hit.offset-hit.entry),hit.read?(QVector<int>{0,0}):(QVector<int>{0,1,0}));}
        QUndoStack undo;ScenarioEventEditor editor(&project,&undo,[]{});editor.selectScenario(7);editor.resize(1450,900);editor.show();QApplication::processEvents();
        auto modes=editor.findChild<QTabBar *>("scenarioEventViewChoice");QVERIFY(modes);QCOMPARE(modes->currentIndex(),0);
        QVERIFY(editor.findChild<QTreeWidget *>("storyCompactTree"));modes->setCurrentIndex(1);QApplication::processEvents();
        auto view=editor.findChild<QGraphicsView *>("scenarioFlowCanvas");QVERIFY(view&&view->isVisible());
        auto items=[&](QString kind){QList<QGraphicsItem *> out;for(auto item:view->scene()->items())if(item->data(0).toString()==kind)out<<item;return out;};
        auto card=[&](QString title)->int{for(auto e:items("event"))for(auto child:e->childItems()){
            if(auto text=qgraphicsitem_cast<QGraphicsTextItem *>(child);text&&text->toPlainText().contains(title))return e->data(1).toInt();
        }return -1;};
        auto click=[&](QString kind,int event,int step,int id,bool twice){
            for(auto item:items(kind))if(item->data(1).toInt()==event&&(step<0||item->data(2).toInt()==step)&&(id<0||item->data(3).toInt()==id)){
                view->centerOn(item);QApplication::processEvents();auto rect=item->sceneBoundingRect();
                const auto point=view->mapFromScene(QPointF(rect.center().x(),rect.top()+9));
                if(twice)QTest::mouseDClick(view->viewport(),Qt::LeftButton,{},point);
                else QTest::mouseClick(view->viewport(),Qt::LeftButton,{},point);
                QApplication::processEvents();return true;
            }return false;
        };
        const int custom=card("Cayes choice");QVERIFY(custom>=0);QVERIFY(click("event",custom,-1,-1,false));
        QVERIFY(click("flag",custom,1,flag,false));auto uses=editor.findChild<QListWidget *>("scenarioFlowFlagUses");QVERIFY(uses->isVisible());QCOMPARE(uses->count(),2);
        QCOMPARE(project.manifest(),before);QCOMPARE(undo.count(),0);
        QTimer editDialog;QObject::connect(&editDialog,&QTimer::timeout,&editor,[&]{auto dialog=qobject_cast<QDialog *>(QApplication::activeModalWidget());if(!dialog)return;
            editDialog.stop();
            auto steps=dialog->findChild<QTreeWidget *>("eventTreeSteps");
            auto item=steps?steps->currentItem():nullptr;const bool correct=item&&item->text(0).contains("25")&&item->parent()&&item->parent()->text(0)=="ELSE";
            if(correct){auto amount=dialog->findChild<QSpinBox *>();if(amount)amount->setValue(35);dialog->accept();}else dialog->reject();
        });editDialog.start(30);
        QVERIFY(click("step",custom,3,-1,true));QCOMPARE(modes->currentIndex(),1);QCOMPARE(undo.count(),1);
        const auto edited=project.sceneEvents()->flagEdits()["10"].toObject()["trees"].toArray().first().toObject();
        QCOMPARE(edited["nodes"].toArray().first().toObject()["else"].toArray().first().toObject()["amount"].toInt(),35);
        undo.undo();QCOMPARE(project.manifest(),before);
        modes->setCurrentIndex(1);QApplication::processEvents();
        const int cayes=card("Katreda asks");QVERIFY(cayes>=0);QVERIFY(click("event",cayes,-1,-1,false));
        QVERIFY(click("flag",cayes,-1,202,false));QVERIFY(uses->count()>=3);
        for(auto type:{"Checks","Sets ON"}){bool found=false;for(int i=0;i<uses->count();++i)found|=uses->item(i)->text().startsWith(type);QVERIFY(found);}
        if(auto capture=qEnvironmentVariable("LORDLY_FLOW_SCREENSHOT");!capture.isEmpty())QVERIFY(editor.grab().save(capture));
        int writer=-1;for(int i=0;i<uses->count();++i)if(uses->item(i)->text().startsWith("Sets ON"))writer=i;
        QVERIFY(writer>=0);uses->itemActivated(uses->item(writer));QCOMPARE(modes->currentIndex(),0);
        auto compact=editor.findChild<QScrollArea *>("storyEventDetails")->widget()->findChild<QTreeWidget *>("storyCompactTree");
        QVERIFY(compact&&compact->currentItem()->text(0).contains("202"));
        QCOMPARE(project.manifest(),before);
    }
    void initTestCase(){QFontDatabase::addApplicationFont("C:/Windows/Fonts/segoeui.ttf");QFontDatabase::addApplicationFont("C:/Windows/Fonts/segoeuib.ttf");qApp->setFont(QFont("Segoe UI",10));applyEditorTheme(*qApp);}
    void everyInstructionAccountedFor(){
        const auto path=qEnvironmentVariable("LORDLY_TEST_ROM");if(path.isEmpty())QSKIP("Private ROM required");
        try {auto project=Project::fromRom(Rom::open(path));project.loadSceneEvents();const auto baseline=project.manifest();
            int words=0,programs=0,actions=0,advanced=0,visits=0;
            for(int row=0;row<115;++row){if(row==2||row==3)continue;
                const auto flow=EventFlow::read(project.rom(),*project.sceneEvents(),*project.scenePrograms(),row);
                QSet<int> seen;auto account=[&](int at){if(seen.contains(at))throw Error(QString("Repeated word row %1 @%2").arg(row).arg(at));seen.insert(at);};
                for(const auto &e:flow){for(int at:e.triggerInstructions)account(at);for(const auto &r:e.requirements)for(int at:r.instructions)account(at);visits+=e.simpleVisit;
                    for(const auto &a:e.actions){for(int at:a.instructions)account(at);++actions;advanced+=a.advanced;}}
                const auto expected=EventScript::instructionOffsets(row);
                QVERIFY2(seen==expected,qPrintable(QString("Inventory differs in row %1: expected %2, found %3").arg(row).arg(expected.size()).arg(seen.size())));
                words+=seen.size();++programs;
            }
            QCOMPARE(words,55471);QCOMPARE(programs,113);QCOMPARE(project.manifest(),baseline);QVERIFY(visits>100);
            qInfo()<<"Programs"<<programs<<"words"<<words<<"actions"<<actions<<"advanced blocks"<<advanced<<"simple visits"<<visits;
        }catch(const std::exception &e){QFAIL(e.what());}
    }
    void simpleVisitAndExtraLogic(){
        const auto path=qEnvironmentVariable("LORDLY_TEST_ROM");if(path.isEmpty())QSKIP("Private ROM required");
        try {auto project=Project::fromRom(Rom::open(path));project.loadSceneEvents();auto events=*project.sceneEvents();
            auto flow=EventFlow::read(project.rom(),events,*project.scenePrograms(),4);auto visit=entry(flow,0xa8);
            QVERIFY(visit.simpleVisit);QCOMPARE(visit.triggerFields.size(),1);QCOMPARE(visit.triggerFields[0].value,2);QCOMPARE(visit.triggerFields[0].choices[2],QString("Mulsuk"));
            QCOMPARE(visit.actions.size(),1);QCOMPARE(visit.actions[0].scene,610);QCOMPARE(visit.triggerInstructions.size()+visit.actions[0].instructions.size(),9);
            QCOMPARE(visit.actions.first().requestOffset,0xb4);
            const auto original=events.program(4);
            EventFlow::set(events,*project.scenePrograms(),4,visit.triggerFields[0],3);
            EventFlow::set(events,*project.scenePrograms(),4,visit.actions[0].fields[0],611);
            auto expected=original;expected[0xab]=3;expected[0xb1]=char(611&255);QCOMPARE(events.program(4),expected);
            flow=EventFlow::read(project.rom(),events,*project.scenePrograms(),4);visit=entry(flow,0xa8);
            QVERIFY(visit.simpleVisit);QCOMPARE(visit.title,QString("Jadd"));QCOMPARE(visit.actions[0].scene,611);
            QCOMPARE(visit.actions.first().requestOffset,0xb4);
            // A different return request is an extra action, never silently hidden.
            events.editParameter(4,0xb6,"value",3,*project.scenePrograms());
            flow=EventFlow::read(project.rom(),events,*project.scenePrograms(),4);visit=entry(flow,0xa8);
            QVERIFY(!visit.simpleVisit);QCOMPARE(visit.actions.size(),2);QVERIFY(visit.actions.last().title.contains("world map"));
            // Redirecting the town guard changes its meaning. It must stop being
            // presented as a simple town trigger; its explicit branch remains visible.
            events.editParameter(4,0xac,"destination",0xb6,*project.scenePrograms());
            flow=EventFlow::read(project.rom(),events,*project.scenePrograms(),4);visit=entry(flow,0xa8);
            QVERIFY(visit.triggerFields.isEmpty());QCOMPARE(visit.actions.first().kind,QString("condition"));
            QCOMPARE(visit.actions.first().target,0xb6);QCOMPARE(visit.actions.first().otherwise,0xae);
            const auto gunther=EventFlow::read(project.rom(),*project.sceneEvents(),*project.scenePrograms(),10);
            const auto offer=entry(gunther,74);QCOMPARE(offer.triggerFields.first().value,6);
            QCOMPARE(offer.requirements.size(),2);QCOMPARE(offer.requirements.first().condition.children.size(),2);
            QCOMPARE(offer.requirements.first().condition.children[1].fields[2].choices[0],QString("Not petrified"));
            QVERIFY(offer.requirements.last().title.contains("202"));QCOMPARE(offer.actions.first().scene,69);
            bool namedAnswer=false;
            for(const auto &a:offer.actions)for(const auto &f:a.condition.fields)if(f.kind=="dialogue-answer"){
                QVERIFY(a.title.startsWith("Dialogue answer"));QVERIFY(f.choices.contains(f.value));
                QVERIFY(!f.choices[f.value].startsWith("Answer ID"));QCOMPARE(a.condition.fields.size(),2);namedAnswer=true;
            }
            QVERIFY(namedAnswer);
        }catch(const std::exception &e){QFAIL(e.what());}
    }
    void sharedAndTrainingEntries() {
        const auto path = qEnvironmentVariable("LORDLY_TEST_ROM");
        if (path.isEmpty()) QSKIP("Retail ROM required");
        auto project = Project::fromRom(Rom::open(path));
        project.loadSceneEvents();
        const auto &events = *project.sceneEvents();
        const auto report = EventFlow::read(project.rom(), events, *project.scenePrograms(), 67);
        const QStringList triggers{
            "Open Hugo's Report", "Open Hugo's Report", "Open Hugo's Report",
            "Advance the campaign calendar by one day", "Open Miscellany", "Open Tips"};
        const QVector<int> directEntries{14, 4370, 5128, 7074, 8988, 9330};
        QVector<int> called;
        for (const auto &routine : report)
            if (triggers.contains(routine.trigger)) called << routine.entry;
        QCOMPARE(called, directEntries);
        for (int i = 0; i < directEntries.size(); ++i) {
            const auto &routine = entry(report, directEntries[i]);
            QCOMPARE(routine.trigger, triggers[i]);
            QCOMPARE(routine.ruleIndex, -1);
        }
        const auto training = EventFlow::read(project.rom(), events, *project.scenePrograms(), 68);
        QCOMPARE(entry(training, 18).trigger, QString("Training encounter"));
        QCOMPARE(entry(training, 150).trigger, QString("Unit defeated during training"));
        QCOMPARE(entry(training, 18).ruleIndex, 0);
        QCOMPARE(entry(training, 42).ruleIndex, 1);
        QCOMPARE(entry(training, 150).ruleIndex, 0);
        QCOMPARE(entry(training, 236).ruleIndex, 1);
    }
    void arrivalAndInvestigationRoutes(){
        const auto path=qEnvironmentVariable("LORDLY_TEST_ROM");if(path.isEmpty())QSKIP("Private ROM required");
        try {auto project=Project::fromRom(Rom::open(path));project.loadSceneEvents();const auto baseline=project.manifest();
            const auto arrival=entry(EventFlow::read(project.rom(),*project.sceneEvents(),*project.scenePrograms(),0),0xec);
            QCOMPARE(arrival.trigger,QString("Arrive at map location"));QCOMPARE(arrival.actions.size(),4);
            const auto &condition=arrival.actions[0];QCOMPARE(condition.condition.fields.first().value,102);
            QVERIFY(condition.title.endsWith("is OFF"));QCOMPARE(condition.target,0xf4);QCOMPARE(condition.otherwise,0xf2);
            QCOMPARE(arrival.actions[1].target,0xfa);QCOMPARE(arrival.actions[2].fields.first().value,4);
            QVERIFY(arrival.actions[2].title.startsWith("Load event row"));
            QCOMPARE(arrival.actions[3].instructions,QVector<int>{0xfa});QCOMPARE(arrival.actions[3].title,QString("Stay on the world map"));
            const auto investigation=entry(EventFlow::read(project.rom(),*project.sceneEvents(),*project.scenePrograms(),70),0xa8);
            QCOMPARE(investigation.trigger,QString("Choose Area Investigation"));QCOMPARE(investigation.actions.first().fields.first().value,71);
            // Displaying the result and its branch destinations must not change
            // the stored event instructions or project data.
            QUndoStack undo;ScenarioEventEditor editor(&project,&undo,[]{});editor.showAllRows();editor.selectEventRow(0,0xec);
            auto outline=editor.findChild<QScrollArea *>("storyEventDetails")->widget()->findChild<QTreeWidget *>("storyCompactTree");
            const bool worldMapOutcome=outline&&!outline->findItems("Stay on the world map",Qt::MatchContains|Qt::MatchRecursive).isEmpty();
            QVERIFY(worldMapOutcome);QCOMPARE(project.manifest(),baseline);
            QVERIFY(project.sceneEvents()->scenarioRows(1).contains(71));
            editor.selectEventRow(70,0xa8);
            auto open=editor.findChild<QPushButton *>("storyOpenProgram_172");QVERIFY(open&&open->isEnabled());open->click();
            QCOMPARE(editor.findChild<QComboBox *>("scenarioEventRow")->currentData().toInt(),71);
            QVERIFY(editor.findChild<QListWidget *>("storyEventList")->count()>1);QCOMPARE(project.manifest(),baseline);
        }catch(const std::exception &e){QFAIL(e.what());}
    }
    void defeatedSquadConditionsAndEdits(){
        const auto path=qEnvironmentVariable("LORDLY_TEST_ROM");if(path.isEmpty())QSKIP("Private ROM required");
        try {auto project=Project::fromRom(Rom::open(path));project.loadSceneEvents();auto events=*project.sceneEvents();
            auto flow=EventFlow::read(project.rom(),events,*project.scenePrograms(),16);auto offer=entry(flow,330);
            auto branch=[&](const StoryEvent &event,int at)->const StoryAction&{for(const auto &a:event.actions)if(a.instructions.contains(at))return a;throw Error("Missing defeated-squad predicate");};
            QCOMPARE(offer.triggerFields.size(),1);QCOMPARE(offer.triggerFields.first().value,30);
            for(int at:{346,352,356,362,368,374,382}){const auto &a=branch(offer,at);QVERIFY(!a.advanced);QCOMPARE(a.kind,QString("condition"));QCOMPARE(a.condition.operation,QString("test"));QVERIFY(a.fields.isEmpty());}
            QVERIFY(branch(offer,346).title.contains("has no"));QCOMPARE(branch(offer,346).target,378);
            QCOMPARE(branch(offer,352).target,366);QVERIFY(branch(offer,356).title.contains("army roster"));QVERIFY(branch(offer,368).title.contains("opposing roster"));
            QVERIFY(branch(offer,362).title.contains("petrified"));QVERIFY(branch(offer,374).title.contains("petrified"));
            QCOMPARE(branch(offer,382).title,QString("Chaos Frame > 33"));
            auto findField=[&](const StoryAction &a,int at,const QString &key){for(const auto &f:a.condition.fields)if(f.offset==at&&f.key==key)return f;throw Error("Missing source field in predicate");};
            const auto squad=offer.triggerFields.first();QCOMPARE(squad.label,QString("Squad"));
            QCOMPARE(squad.choices[30],QString("Liedel (Archer) squad"));QCOMPARE(squad.choices[31],QString("Ninja Master squad"));
            QCOMPARE(findField(branch(offer,352),352,"comparison").label,QString("Squad roster"));
            QVERIFY(!branch(offer,352).title.contains("Liedel"));
            EventFlow::set(events,*project.scenePrograms(),16,squad,31);QCOMPARE(u8(events.program(16),333),quint8(31));
            EventFlow::set(events,*project.scenePrograms(),16,findField(branch(offer,346),340,"value"),1);
            QCOMPARE(u8(events.program(16),341),quint8(1));
            EventFlow::set(events,*project.scenePrograms(),16,findField(branch(offer,382),382,"comparison"),13);
            EventFlow::set(events,*project.scenePrograms(),16,findField(branch(offer,382),380,"value"),67);
            QCOMPARE(u16(events.program(16),382),quint16(0xd102));
            flow=EventFlow::read(project.rom(),events,*project.scenePrograms(),16);offer=entry(flow,330);
            QCOMPARE(branch(offer,382).title,QString("Chaos Frame < 67"));QVERIFY(branch(offer,346).title.contains("Second member"));
            project.setSceneEvents(events.json());QTemporaryDir work;project.saveFolder(work.filePath("project"));
            auto reopened=Project::fromRom(project.rom());reopened.applyManifest(Project::readProject(work.filePath("project")));reopened.loadSceneEvents();
            QCOMPARE(reopened.sceneEvents()->program(16),events.program(16));
        }catch(const std::exception &e){QFAIL(e.what());}
    }
    void namedConditionsUseCurrentInstructions(){
        const auto path=qEnvironmentVariable("LORDLY_TEST_ROM");if(path.isEmpty())QSKIP("Private ROM required");
        auto project=Project::fromRom(Rom::open(path));project.loadSceneEvents();auto events=*project.sceneEvents();
        const auto &scenes=*project.scenePrograms();
        auto read=[&](int row){return EventFlow::read(project.rom(),events,scenes,row);};
        auto at=[](const QVector<StoryEvent> &flow,int pc){
            for(const auto &e:flow)for(const auto &a:e.actions)if(a.instructions.contains(pc))return a;
            throw Error("Missing expected retail event instruction");
        };
        auto gunther=read(10);
        auto condition=at(gunther,278);QCOMPARE(condition.title,QString("Visiting squad uses the opposing roster"));
        QCOMPARE(condition.target,330);QCOMPARE(condition.otherwise,280);QCOMPARE(condition.condition.fields.size(),1);
        const auto roster=condition.condition.fields.first();
        QCOMPARE(roster.label,QString("Squad roster"));QCOMPARE(roster.value,14);QVERIFY(roster.choices[13].contains("0–29"));
        const auto original=events.program(10);EventFlow::set(events,scenes,10,roster,13);
        auto expected=original;put8(expected,278,0xd6);QCOMPARE(events.program(10),expected);
        QCOMPARE(at(read(10),278).title,QString("Visiting squad uses the player army roster"));
        events.editParameter(10,276,"value",31,scenes);
        condition=at(read(10),278);QVERIFY(condition.title.contains("slot < 31"));QVERIFY(condition.condition.fields.first().label.contains("cutoff"));
        const auto katreda=at(gunther,610);
        QVERIFY(katreda.instructions.contains(608));QVERIFY(katreda.title.contains("Katreda"));
        QVERIFY(std::any_of(katreda.condition.fields.cbegin(),katreda.condition.fields.cend(),[](const auto &f){return f.label=="Shared check"&&f.value==1190;}));
        QCOMPARE(at(gunther,610).target,624);QCOMPARE(at(gunther,618).target,656);QVERIFY(at(gunther,618).title.contains("Seraph"));
        const auto scan=at(gunther,280);
        QVERIFY(std::any_of(scan.fields.cbegin(),scan.fields.cend(),[](const auto &f){return f.offset==280&&f.value==0&&f.choices.contains(4);}));
        const auto helper=entry(gunther,1190);QCOMPARE(helper.actions.size(),1);QCOMPARE(helper.actions[0].instructions.size(),48);
        const auto investigation=read(96);
        QCOMPARE(at(investigation,244).title,QString("Clock time < 06:00"));
        QVERIFY(at(investigation,396).title.contains("no inventory entry"));QVERIFY(at(investigation,402).title.startsWith("99 ≤ Owned copies"));
        events.editParameter(96,392,"value",510,scenes);QVERIFY(!at(read(96),396).title.contains("no inventory entry"));
        QVERIFY(at(read(66),4100).title.contains("0–2"));QVERIFY(at(read(54),868).title.contains("locked"));
        const auto intro=read(1);const auto reveal=at(intro,2318);
        QVERIFY(reveal.title.contains("Tenne"));QVERIFY(reveal.instructions.size()>1);
        QVERIFY(std::any_of(reveal.fields.cbegin(),reveal.fields.cend(),[](const auto &f){return f.kind=="world-location"&&f.choices.contains(f.value);}));
        const auto gift=at(read(71),258);
        auto fallback=std::find_if(gift.condition.fields.cbegin(),gift.condition.fields.cend(),[](const auto &f){return f.offset==258&&f.value==0;});
        QVERIFY(fallback!=gift.condition.fields.cend());QVERIFY(fallback->label.contains("no inventory entry"));
        EventFlow::set(events,scenes,71,*fallback,2);QCOMPARE(u8(events.program(71),259),quint8(2));
        const auto squadOverride=at(read(35),560).fields.first();
        QCOMPARE(squadOverride.value,290);QVERIFY(squadOverride.choices.contains(0x8122));
        const auto originalOverride=events.program(35);
        EventFlow::set(events,scenes,35,squadOverride,0x8122);
        auto leaderOnly=originalOverride;put8(leaderOnly,559,0x81);QCOMPARE(events.program(35),leaderOnly);
        QCOMPARE(at(read(35),560).fields.first().value,0x8122);
        const auto guard=at(read(68),226).fields.first();QVERIFY(guard.choices.contains(0));
        EventFlow::set(events,scenes,68,guard,0);QCOMPARE(at(read(68),226).fields.first().value,0);
        QUndoStack undo;EventFlowEditor editor(&project,&undo,[&]{editor.setRow(10);});
        editor.setRow(10);editor.resize(1450,950);editor.show();editor.selectOffset(610);QApplication::processEvents();
        auto check=editor.findChild<QPushButton *>("storyOpenCheck_1190");QVERIFY(check&&check->isVisible());
        const auto labels=editor.findChildren<QLabel *>();
        QVERIFY(std::any_of(labels.cbegin(),labels.cend(),[](QLabel *l){return l->isVisible()&&l->text().contains("Katreda");}));
        check->click();QApplication::processEvents();
        QCOMPARE(editor.findChild<QListWidget *>("storyEventList")->currentItem()->data(Qt::UserRole).toInt(),1190);
    }
    void arrivalRuleRoundTrip() {
        const auto path = qEnvironmentVariable("LORDLY_TEST_ROM");
        if (path.isEmpty()) QSKIP("Private ROM required");
        auto project = Project::fromRom(Rom::open(path));
        project.loadSceneEvents();
        auto events = *project.sceneEvents();
        const int custom = events.createFlag("Reached the ford");
        const QJsonObject first{{"flag", custom}, {"value", false}, {"note", "Keep me"}};
        const QJsonObject second{{"flag", 102}, {"value", true}};
        QJsonObject rule{{"event", 4}, {"clearFrom", 202}, {"clearTo", 245},
                         {"conditions", QJsonArray{first, second}}, {"note", "Northern road"}};
        auto single = rule, fallback = rule;
        single["conditions"] = QJsonArray{second};
        fallback["conditions"] = QJsonArray{};
        events.setWorldRules(6, {rule, single, fallback});
        project.setSceneEvents(events.json());
        const auto before = project.sceneEvents()->json();
        auto rules = [&] { return project.sceneEvents()->flagEdits()["0"].toObject()["6"].toArray(); };
        QUndoStack undo;
        EventFlowEditor editor(&project, &undo, [&] { editor.setRow(0, -1, 6); });
        editor.setRow(0, -1, 6);
        editor.show();
        auto board = editor.findChild<WorldArrivalBoard *>();
        QVERIFY(board && board->isVisible());
        auto edit = [&](QPushButton *button, int count, int destination, bool cancel) {
            QVERIFY(button && button->isEnabled());
            bool opened = false;
            QTimer::singleShot(0, &editor, [&] {
                auto dialog = qobject_cast<QDialog *>(QApplication::activeModalWidget());
                QVERIFY(dialog);
                auto close = qScopeGuard([&] { if (dialog->isVisible()) dialog->reject(); });
                opened = true;
                auto table = dialog->findChild<QTableWidget *>("storyBranchConditions");
                QVERIFY(table);
                QCOMPARE(table->rowCount(), count);
                if (count == 2) {
                    QCOMPARE(qobject_cast<QComboBox *>(table->cellWidget(0, 0))->currentData().toInt(), custom);
                    QCOMPARE(qobject_cast<QComboBox *>(table->cellWidget(1, 0))->currentData().toInt(), 102);
                }
                auto target = dialog->findChild<QComboBox *>("storyBranchDestination");
                QVERIFY(target && target->findData(destination) >= 0);
                target->setCurrentIndex(target->findData(destination));
                if (cancel)
                    dialog->findChild<QPushButton *>("storyBranchAddCondition")->click();
                dialog->findChild<QDialogButtonBox *>()->button(
                    cancel ? QDialogButtonBox::Cancel : QDialogButtonBox::Save)->click();
                QCOMPARE(dialog->result(), cancel ? QDialog::Rejected : QDialog::Accepted);
            });
            button->click();
            QVERIFY(opened);
            QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
        };
        edit(board->findChild<QPushButton *>("worldArrivalEdit_0"), 2, 5, true);
        QCOMPARE(project.sceneEvents()->json(), before);
        QCOMPARE(undo.count(), 0);
        edit(board->findChild<QPushButton *>("worldArrivalEdit_0"), 2, 5, false);
        rule["event"] = 5;
        QCOMPARE(rules(), (QJsonArray{rule, single, fallback}));
        undo.undo();
        QCOMPARE(project.sceneEvents()->json(), before);
        undo.redo();
        QCOMPARE(rules(), (QJsonArray{rule, single, fallback}));
        auto down = board->findChild<QPushButton *>("worldArrivalDown_0");
        QVERIFY(down);
        down->click();
        QCOMPARE(rules(), (QJsonArray{single, rule, fallback}));
        undo.undo();
        QCOMPARE(rules(), (QJsonArray{rule, single, fallback}));
        undo.redo();
        QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
        edit(board->findChild<QPushButton *>("worldArrivalEdit_0"), 1, 6, false);
        edit(board->findChild<QPushButton *>("worldArrivalEdit_2"), 0, 7, false);
        single["event"] = 6;
        fallback["event"] = 7;
        QCOMPARE(rules(), (QJsonArray{single, rule, fallback}));
        QTemporaryDir folder;
        project.saveFolder(folder.filePath("project"));
        auto reopened = Project::fromRom(project.rom());
        reopened.applyManifest(Project::readProject(folder.filePath("project")));
        reopened.loadSceneEvents();
        QCOMPARE(reopened.sceneEvents()->json(), project.sceneEvents()->json());
        QCOMPARE(reopened.sceneEvents()->program(0), project.sceneEvents()->program(0));

        QUndoStack campaignUndo;
        CampaignEditor campaign(&reopened, &campaignUndo, [] {});
        campaign.show();
        campaign.selectNode(6);
        campaign.findChild<QPushButton *>("campaignEditEntryRules")->click();
        auto table = campaign.findChild<QTableWidget *>("storylineRules");
        QVERIFY(table);
        for (int i = 0; i < 3; ++i) {
            table->setCurrentCell(i, 0);
            edit(campaign.findChild<QPushButton *>("storylineEditBranch"), i == 0 ? 1 : i == 1 ? 2 : 0, 4, false);
            QCOMPARE(campaignUndo.index(), 1);
            auto expected = rules();
            auto changed = expected[i].toObject();
            changed["event"] = 4;
            expected[i] = changed;
            QCOMPARE(reopened.sceneEvents()->flagEdits()["0"].toObject()["6"].toArray(), expected);
            campaignUndo.undo();
            QCOMPARE(reopened.sceneEvents()->json(), project.sceneEvents()->json());
            campaignUndo.redo();
            QCOMPARE(reopened.sceneEvents()->flagEdits()["0"].toObject()["6"].toArray(), expected);
            campaignUndo.undo();
        }
    }

    void triggerBoardSelectionAfterRefresh() {
        const auto path = qEnvironmentVariable("LORDLY_TEST_ROM");
        if (path.isEmpty()) QSKIP("Private ROM required");
        auto project = Project::fromRom(Rom::open(path));
        project.loadSceneEvents();
        auto events = *project.sceneEvents();
        const int retail = 0x1bc;
        const auto original = EventFlow::read(project.rom(), events, *project.scenePrograms(), 4);
        const int group = entry(original, retail).group;
        QJsonObject tree{{"id", "ford"}, {"name", "At the ford"}, {"group", group},
                         {"relativeTo", retail}, {"nodes", QJsonArray{QJsonObject{{"type", "return"}}}}};
        events.setTrees(4, {tree}, *project.scenePrograms());
        project.setSceneEvents(events.json());
        QUndoStack undo;
        EventFlowEditor editor(&project, &undo, [&] { editor.setRow(4); });
        editor.setRow(4);
        editor.show();
        auto board = editor.findChild<EventTriggerBoard *>();
        auto list = editor.findChild<QListWidget *>("storyEventList");
        QVERIFY(board && board->isVisible() && list);
        auto press = [&](const QString &text, bool authored) {
            QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
            for (auto card : board->findChildren<EventRuleCard *>()) {
                if (authored ? card->authoredId() != "ford" : card->entry() != retail)
                    continue;
                for (auto button : card->findChildren<QPushButton *>()) {
                    if (button->text() != text) continue;
                    const int selected = card->entry();
                    const int index = undo.index();
                    button->click();
                    QCOMPARE(undo.index(), index + 1);
                    QCOMPARE(editor.selectedOffset(), selected);
                    QCOMPARE(list->currentItem()->data(Qt::UserRole).toInt(), selected);
                    return;
                }
            }
            QFAIL(qPrintable("Missing rule control " + text));
        };
        for (int i = 0; i < 3; ++i) {
            press("↓", true);
            auto state = project.sceneEvents()->flagEdits()["4"].toObject();
            QVERIFY(state["trees"].toArray().first().toObject()["after"].toBool());
            press("↑", true);
            state = project.sceneEvents()->flagEdits()["4"].toObject();
            QVERIFY(!state["trees"].toArray().first().toObject()["after"].toBool());
            press("Disable", false);
            QVERIFY(entry(EventFlow::read(project.rom(), *project.sceneEvents(), *project.scenePrograms(), 4), retail).disabled);
            press("Enable", false);
            QVERIFY(!entry(EventFlow::read(project.rom(), *project.sceneEvents(), *project.scenePrograms(), 4), retail).disabled);
        }
    }

    void authoredArrivalRuleProjection(){
        const auto path=qEnvironmentVariable("LORDLY_TEST_ROM");if(path.isEmpty())QSKIP("Private ROM required");
        try {auto project=Project::fromRom(Rom::open(path));project.loadSceneEvents();auto events=*project.sceneEvents();
            const QJsonArray conditions{QJsonObject{{"flag",102},{"value",false}},QJsonObject{{"flag",3},{"value",true}}};
            events.setWorldRules(6,QJsonArray{QJsonObject{{"conditions",conditions},{"event",71},{"clearFrom",200},{"clearTo",255}}});
            const int appended=u16(events.program(0),12);auto flow=EventFlow::read(project.rom(),events,*project.scenePrograms(),0);auto arrival=entry(flow,appended);
            QCOMPARE(arrival.actions.size(),3);QCOMPARE(arrival.actions[0].condition.operation,QString("all"));QCOMPARE(arrival.actions[0].condition.children.size(),2);
            QCOMPARE(arrival.actions[0].target,appended+12);QCOMPARE(arrival.actions[0].otherwise,appended+18);QCOMPARE(arrival.actions[2].target,0xec);
            auto state=arrival.actions[0].condition.children[0].fields[1];QCOMPARE(state.mode,StoryField::WorldRule);
            EventFlow::set(events,*project.scenePrograms(),0,state,1);
            QCOMPARE(u8(events.program(0),appended+4),quint8(0xac));
            EventFlow::set(events,*project.scenePrograms(),0,arrival.actions[1].fields[0],4);
            flow=EventFlow::read(project.rom(),events,*project.scenePrograms(),0);arrival=entry(flow,appended);
            QVERIFY(arrival.actions[0].condition.children[0].title.endsWith("is ON"));QCOMPARE(arrival.actions[1].fields[0].value,4);
            project.setSceneEvents(events.json());QTemporaryDir work;project.saveFolder(work.filePath("project"));
            auto reopened=Project::fromRom(project.rom());reopened.applyManifest(Project::readProject(work.filePath("project")));reopened.loadSceneEvents();
            QCOMPARE(reopened.sceneEvents()->program(0),events.program(0));
        }catch(const std::exception &e){QFAIL(e.what());}
    }
    void defaultViewAndUndo(){
        const auto path=qEnvironmentVariable("LORDLY_TEST_ROM");if(path.isEmpty())QSKIP("Private ROM required");
        try {auto project=Project::fromRom(Rom::open(path));project.loadSceneEvents();QUndoStack undo;
            ScenarioEventEditor editor(&project,&undo,[]{});editor.resize(1450,950);editor.showAllRows();editor.show();editor.selectEventRow(4,0xa8);QApplication::processEvents();
            auto raw=editor.findChild<QCheckBox *>("scenarioEventRaw");QVERIFY(raw);QVERIFY(!raw->isChecked());
            auto board=editor.findChild<QWidget *>("eventTriggerBoard");QVERIFY(board&&board->isVisible());
            auto list=editor.findChild<QListWidget *>("storyEventList");QVERIFY(list);QCOMPARE(list->currentItem()->data(Qt::UserRole).toInt(),0xa8);
            auto toggleList=editor.findChild<QPushButton *>("storyToggleBoardList");QVERIFY(toggleList);
            toggleList->click();QApplication::processEvents();QVERIFY(list->isVisible());
            toggleList->click();QApplication::processEvents();QVERIFY(board->isVisible());
            // Verify 2-scope navigator (Scenarios & Areas, Campaign & Chronicle), campaign-ordered Map location,
            // no Simulator / Diagnostics tabs, and framed Selected Step box.
            auto scope=editor.findChild<QTabBar *>("scenarioEventScope");QVERIFY(scope&&scope->count()==2);
            auto views=editor.findChild<QTabBar *>("scenarioEventViewChoice");QVERIFY(views&&views->count()==2);
            QVERIFY(!editor.findChild<QPushButton *>("storyToggleSimulator"));
            QVERIFY(!editor.findChild<QWidget *>("eventSimulatorPanel"));
            auto locCombo=editor.findChild<QComboBox *>("scenarioEventLocation");
            QVERIFY(locCombo && locCombo->count() >= 2);
            QCOMPARE(locCombo->itemData(0).toInt(), 6); // Tenne Plains (Key 1) first in campaign order
            QCOMPARE(locCombo->itemData(1).toInt(), 4); // Volmus Mine (Key 2) second in campaign order
            auto stepBox=editor.findChild<QGroupBox *>("storySelectedStepBox");
            auto stepSummary=editor.findChild<QLabel *>("storySelectedStepSummary");
            QVERIFY(stepBox && stepBox->isVisible() && stepSummary && !stepSummary->text().isEmpty());
            auto visibleCombo=[&](const QString &name){for(auto c:editor.findChildren<QComboBox *>(name))if(c->isVisible())return c;return static_cast<QComboBox *>(nullptr);};
            auto town=visibleCombo("storyValue_170_value");QVERIFY(town);QCOMPARE(town->currentData().toInt(),2);
            const int choice=town->findData(3);town->setCurrentIndex(choice);QMetaObject::invokeMethod(town,"activated",Q_ARG(int,choice));
            QTRY_COMPARE(u8(project.sceneEvents()->program(4),0xab),quint8(3));
            undo.undo();QApplication::processEvents();QCOMPARE(u8(project.sceneEvents()->program(4),0xab),quint8(2));
            undo.redo();QApplication::processEvents();QCOMPARE(u8(project.sceneEvents()->program(4),0xab),quint8(3));
            editor.setRawInstructions(true);editor.selectEventRow(4,0xaa);QApplication::processEvents();
            auto scalar=editor.findChild<QSpinBox *>("scenarioEventParameter_value");QVERIFY(scalar&&scalar->isVisible());scalar->setValue(2);
            QTRY_COMPARE(u8(project.sceneEvents()->program(4),0xab),quint8(2));editor.setRawInstructions(false);QApplication::processEvents();
            town=visibleCombo("storyValue_170_value");QVERIFY(town);QCOMPARE(town->currentData().toInt(),2);
            QVERIFY(editor.grab().save("native/build/story-event-mulsuk.png"));
            editor.selectEventRow(10,74);QApplication::processEvents();QVERIFY(editor.grab().save("native/build/story-event-gunther.png"));
            editor.selectEventRow(67,14);QApplication::processEvents();
            QPushButton *next=nullptr;for(auto p:editor.findChildren<QPushButton *>("storyNextSteps"))if(p->isVisible())next=p;
            if(next){QVERIFY(next->isEnabled());next->click();QApplication::processEvents();}
            QVERIFY(editor.findChild<QScrollArea *>("storyEventDetails")->widget()->findChildren<QGroupBox *>().size()<=200);
            editor.selectEventRow(4,0xa8);QApplication::processEvents();
            for(int n=0;n<list->count();++n)if(list->item(n)->data(Qt::UserRole).toInt()==0xba)list->setCurrentRow(n);
            editor.setRawInstructions(true);QApplication::processEvents();
            QCOMPARE(editor.findChild<QTreeWidget *>("scenarioEventSteps")->currentItem()->data(0,Qt::UserRole).toInt(),0xba);
            QTemporaryDir folder;project.saveFolder(folder.path());auto reopened=Project::fromRom(Rom::open(path));reopened.applyManifest(Project::readProject(folder.path()));reopened.loadSceneEvents();
            QCOMPARE(reopened.sceneEvents()->program(4),project.sceneEvents()->program(4));
        }catch(const std::exception &e){QFAIL(e.what());}
    }
    void selectedStepBoxAndWorldUnlockUx() {
        const auto path = qEnvironmentVariable("LORDLY_TEST_ROM");
        if (path.isEmpty()) QSKIP("Private ROM required");
        const auto shotDir = qEnvironmentVariable("LORDLY_UX_SCREENSHOT_DIR");
        if (!shotDir.isEmpty()) {
            applyEditorTheme(*qApp);
            QDir().mkpath(shotDir);
        }
        auto project = Project::fromRom(Rom::open(path));
        project.loadSceneEvents();
        project.loadCampaignMap();
        QUndoStack undo;
        ScenarioEventEditor editor(&project, &undo, [] {});
        editor.resize(1280, 720);
        editor.showAllRows();
        editor.show();
        auto snap = [&](const QString &name) {
            if (shotDir.isEmpty()) return;
            QApplication::processEvents();
            QVERIFY(editor.grab().save(QDir(shotDir).filePath(name)));
        };

        // 1. Debonair non-liftable retail rule (Row 32, entry 74): clicking "Finish this event" shows non-empty THEN Action box.
        editor.selectEventRow(32, 74);
        QApplication::processEvents();
        auto compact = editor.findChild<QTreeWidget *>("storyCompactTree");
        QVERIFY(compact);
        auto finishItems = compact->findItems("Finish this event", Qt::MatchExactly | Qt::MatchRecursive);
        QVERIFY(!finishItems.isEmpty());
        compact->setCurrentItem(finishItems.first());
        QApplication::processEvents();
        auto stepBox = editor.findChild<QGroupBox *>("storySelectedStepBox");
        auto summary = editor.findChild<QLabel *>("storySelectedStepSummary");
        QVERIFY(stepBox && summary);
        QCOMPARE(stepBox->title(), QString("THEN Action"));
        QVERIFY(summary->text().contains("Stops running this rule"));
        auto changeStep = editor.findChild<QPushButton *>("storyChangeStep");
        QVERIFY(changeStep && changeStep->isVisible());
        snap("ux_debonair_then_1280x720.png");
        if (!shotDir.isEmpty()) {
            editor.resize(1920, 1080);
            snap("ux_debonair_then_1920x1080.png");
            editor.resize(1280, 720);
        }

        // Clicking Debonair's IF Flag 202 shows IF Condition box with inline Flag/State controls.
        auto flagIfItems = compact->findItems("*Flag 202*", Qt::MatchWildcard | Qt::MatchRecursive);
        QVERIFY(!flagIfItems.isEmpty());
        compact->setCurrentItem(flagIfItems.first());
        QApplication::processEvents();
        QCOMPARE(stepBox->title(), QString("IF Condition"));
        QVERIFY(editor.findChild<QPushButton *>("storyChangeStep"));
        snap("ux_debonair_if_1280x720.png");

        // Clicking a gate-supported retail IF (Row 10 @ 0x7e) shows Mode combo and Combine/replace condition button.
        editor.selectEventRow(10, 0x7e);
        QApplication::processEvents();
        stepBox = editor.findChild<QGroupBox *>("storySelectedStepBox");
        QVERIFY(stepBox);
        QCOMPARE(stepBox->title(), QString("IF Condition"));
        QVERIFY(editor.findChild<QPushButton *>("storyAddRetailCondition"));
        QVERIFY(editor.findChild<QComboBox *>("storyRetailConditionMode"));
        snap("ux_gateable_if_1280x720.png");

        // 2. Retail World-Map Update Stream on Tenne Plains completion (Row 4) groups standalone vs Road Reveal chains.
        const auto row4Flow = EventFlow::read(project.rom(), *project.sceneEvents(), *project.scenePrograms(), 4);
        int worldStreamOffset = -1;
        bool foundGroupedWorldStream = false;
        for (const auto &ev : row4Flow) {
            for (const auto &act : ev.actions) {
                if (act.title.startsWith("Update world map")) {
                    QStringList labels;
                    for (const auto &f : act.fields) labels << f.label;
                    QVERIFY2(labels.contains("Update 1 · Location"), qPrintable(labels.join(", ")));
                    QVERIFY2(labels.contains("Road 2 · From location"), qPrintable(labels.join(", ")));
                    QVERIFY2(labels.contains("Road 2 · To destination"), qPrintable(labels.join(", ")));
                    worldStreamOffset = act.instructions.first();
                    foundGroupedWorldStream = true;
                }
            }
        }
        QVERIFY(foundGroupedWorldStream);
        if (worldStreamOffset >= 0) {
            editor.selectEventRow(4, worldStreamOffset);
            QApplication::processEvents();
            snap("ux_world_stream_1280x720.png");
        }

        // 3. Custom worldRoad / worldLocationState summaries use named roads and active scenario marker labels.
        const QString roadSummary = eventTreeSummary(
            QJsonObject{{"type", "worldRoad"}, {"road", 5}, {"open", true}}, 4, &*project.sceneEvents(), &project);
        QVERIFY2(roadSummary.contains("<->") && roadSummary.contains("Open road"), qPrintable(roadSummary));
        const QString locSummary = eventTreeSummary(
            QJsonObject{{"type", "worldLocationState"}, {"location", 4}, {"state", 2}, {"activeMarker", true}}, 4,
            &*project.sceneEvents(), &project);
        QVERIFY2(locSummary.contains("Volmus Mine") && locSummary.contains("Active scenario") &&
                     locSummary.contains("marker ON"),
                 qPrintable(locSummary));

        // 4. Authored rule: Trigger box has Change WHEN, clicking IF / THEN / THEN Action updates Selected Step box.
        auto events = *project.sceneEvents();
        const int flagId = events.createFlag("UX test flag");
        QJsonObject customRule{
            {"id", "ux-rule"},
            {"name", "UX test rule"},
            {"group", 2},
            {"target", 2},
            {"nodes",
             QJsonArray{QJsonObject{
                 {"type", "if"},
                 {"condition", QJsonObject{{"type", "flag"}, {"flag", flagId}, {"value", 0}}},
                 {"then", QJsonArray{QJsonObject{{"type", "flag"}, {"flag", flagId}, {"value", 1}},
                                     QJsonObject{{"type", "return"}}}},
                 {"else", QJsonArray{QJsonObject{{"type", "continue"}}}}}}}};
        events.setTrees(4, {customRule}, *project.scenePrograms());
        StoryEditCommand::commit(&project, &undo, events);
        editor.selectEventRule(4, -1, "ux-rule");
        QApplication::processEvents();

        QVERIFY(editor.findChild<QPushButton *>("storyChangeWhen"));
        auto authored = editor.findChild<QTreeWidget *>("storyAuthoredTree");
        QVERIFY(authored && authored->topLevelItemCount() == 1);
        auto *ifItem = authored->topLevelItem(0);
        authored->setCurrentItem(ifItem);
        QApplication::processEvents();
        stepBox = editor.findChild<QGroupBox *>("storySelectedStepBox");
        QVERIFY(stepBox);
        QCOMPARE(stepBox->title(), QString("IF Condition"));
        QCOMPARE(editor.findChild<QPushButton *>("storyChangeStep")->text(), QString("Change IF…"));
        QVERIFY(editor.findChild<QPushButton *>("storyAddThenStep"));
        QVERIFY(editor.findChild<QPushButton *>("storyAddElseStep"));
        snap("ux_custom_if_1280x720.png");

        // Click THEN folder -> THEN Branch
        auto *thenBranch = ifItem->child(1);
        QVERIFY(thenBranch);
        authored->setCurrentItem(thenBranch);
        QApplication::processEvents();
        QCOMPARE(stepBox->title(), QString("THEN Branch"));
        QVERIFY(editor.findChild<QPushButton *>("storyAddStepAfter"));

        // Click action inside THEN -> THEN Action with Change THEN...
        QVERIFY(thenBranch->childCount() >= 2);
        authored->setCurrentItem(thenBranch->child(0));
        QApplication::processEvents();
        QCOMPARE(stepBox->title(), QString("THEN Action"));
        QCOMPARE(editor.findChild<QPushButton *>("storyChangeStep")->text(), QString("Change THEN…"));
        QVERIFY(editor.findChild<QPushButton *>("storyRemoveStep"));
        snap("ux_custom_then_1280x720.png");

        // Click action inside ELSE -> ELSE Action with Change ELSE...
        auto *elseBranch = ifItem->child(2);
        QVERIFY(elseBranch && elseBranch->childCount() >= 1);
        authored->setCurrentItem(elseBranch->child(0));
        QApplication::processEvents();
        QCOMPARE(stepBox->title(), QString("ELSE Action"));
        QCOMPARE(editor.findChild<QPushButton *>("storyChangeStep")->text(), QString("Change ELSE…"));

        // 5. Raw Instructions escape button + Fair Heights Arrival screenshot.
        editor.setRawInstructions(true);
        QApplication::processEvents();
        auto *rawBack = editor.findChild<QPushButton *>("scenarioEventRawBack");
        QVERIFY(rawBack && rawBack->isVisible());
        snap("ux_raw_back_1280x720.png");
        rawBack->click();
        QApplication::processEvents();
        QVERIFY(!editor.findChild<QCheckBox *>("scenarioEventRaw")->isChecked());

        if (!shotDir.isEmpty()) {
            editor.selectLocation(16); // Fair Heights Arrival
            auto *phases = editor.findChild<QTabBar *>("scenarioEventPhase");
            if (phases) phases->setCurrentIndex(0);
            QApplication::processEvents();
            snap("ux_fair_heights_arrival_1280x720.png");
        }
    }

    void exportReopen(){
        const auto path=qEnvironmentVariable("LORDLY_TEST_ROM"),tools=qEnvironmentVariable("LORDLY_N64_TOOLCHAIN");if(path.isEmpty()||tools.isEmpty())QSKIP("Private ROM and N64 tools required");
        try{const auto rom=Rom::open(path);auto project=Project::fromRom(rom);project.loadSceneEvents();auto events=*project.sceneEvents();
            auto flow=EventFlow::read(rom,events,*project.scenePrograms(),4);const auto visit=entry(flow,0xa8);
            EventFlow::set(events,*project.scenePrograms(),4,visit.triggerFields[0],3);EventFlow::set(events,*project.scenePrograms(),4,visit.actions[0].fields[0],611);
            const auto kinseya=entry(EventFlow::read(rom,events,*project.scenePrograms(),10),262);
            // Switch New Game's first route-map request to its third variant.
            events.editParameter(1,2178,"operand",25,*project.scenePrograms());
            auto roster=std::find_if(kinseya.actions.cbegin(),kinseya.actions.cend(),[](const auto &a){return a.instructions.contains(278);});
            QVERIFY(roster!=kinseya.actions.cend());QCOMPARE(roster->condition.fields.first().label,QString("Squad roster"));
            EventFlow::set(events,*project.scenePrograms(),10,roster->condition.fields.first(),13);
            project.setSceneEvents(events.json());
            QTemporaryDir work;project.saveFolder(work.filePath("project"));auto loaded=Project::fromRom(rom);loaded.applyManifest(Project::readProject(work.filePath("project")));
            const auto built=rebuild(loaded,tools,work.path());auto crc=built.image;Rom::updateChecksum(crc);QCOMPARE(crc,built.image);
            const auto output=Rom::fromBytes(built.image);auto reopened=Project::fromRom(output);reopened.loadSceneEvents();
            QCOMPARE(SceneEvents::readRow(output,4),events.program(4));QCOMPARE(reopened.sceneEvents()->json(),events.json());
            const auto opening = SceneEvents::readRow(output, 1);
            QCOMPARE(opening, events.program(1));
            QCOMPARE(u16(opening, 2178), 0x1319);
            QCOMPARE(EventScript::request(u8(opening,2179)).openingVariant, 2);
            QCOMPARE(SceneEvents::readRow(output,10),events.program(10));QCOMPARE(u16(events.program(10),278),quint16(0xd619));
            const auto reopenedVisit=entry(EventFlow::read(output,*reopened.sceneEvents(),*reopened.scenePrograms(),10,false),262);
            QVERIFY(std::any_of(reopenedVisit.actions.cbegin(),reopenedVisit.actions.cend(),[](const auto &a){return a.title=="Visiting squad uses the player army roster";}));
            flow=EventFlow::read(output,*reopened.sceneEvents(),*reopened.scenePrograms(),4,false);QVERIFY(entry(flow,0xa8).simpleVisit);QCOMPARE(entry(flow,0xa8).actions.first().scene,611);
            QCOMPARE(entry(flow,0xa8).actions.first().requestOffset,0xb4);
            QCOMPARE(rebuild(reopened,tools,work.path()).image,built.image);QCOMPARE(SceneEvents::retailRow(output,4),SceneEvents::retailRow(rom,4));
            QDir parent(QFileInfo(path).absolutePath());QVERIFY(parent.mkpath("Test ROMs"));QTemporaryDir folder(parent.filePath("Test ROMs/event-flow-XXXXXX"));QVERIFY(folder.isValid());folder.setAutoRemove(false);
            exportRom(loaded,built,folder.filePath(QFileInfo(path).fileName()));QFile event(folder.filePath("event-4.bin"));QVERIFY(event.open(QIODevice::WriteOnly));event.write(SceneEvents::readRow(output,4));event.close();
            qInfo().noquote()<<"Grouped event export:"<<folder.path();
        }catch(const std::exception &e){QFAIL(e.what());}
    }
    void triggerRestartAndPerSceneTitles(){
        const auto path=qEnvironmentVariable("LORDLY_TEST_ROM");if(path.isEmpty())QSKIP("Private ROM required");
        try{
            // 1. Verify in real guest MIPS (func_00047a94 + func_00046854) that 68 01; 11 00
            // restarts the current trigger group from Rule 0, whereas 2F 00 exits after the last rule.
            auto runGroup=[&](bool restartWithTokenOne){
                // Header: group 0 table at offset 12, groups 1..5 empty at offset 18.
                // Table at 12: [20, 38, 0xffff]; empty at 18: [0xffff].
                // Rule 0 (at 20, 18 bytes): if Flag 200 == OFF (69 c8; 60 61; ac 05) -> 36 (2f 00);
                //   else SET Flag 201 = ON (68 c9; 69 01; 71 60) and return to gameplay (68 00; 11 00); 2f 00.
                // Rule 1 (at 38, 10 bytes): SET Flag 200 = ON (68 c8; 69 01; 71 60);
                //   then either 68 01; 11 00 (restart group) or 2f 00 (finish rule).
                QByteArray prog=QByteArray::fromHex("000c00120012001200120012" "00140026ffff" "ffff"
                                                    "69c86061ac0568c969017160680011002f00"
                                                    "68c869017160");
                prog += restartWithTokenOne ? QByteArray::fromHex("68011100") : QByteArray::fromHex("2f002f00");
                EffectMachine m;
                constexpr quint32 progAddr=0x80600000, ctx=0x80197b00, flagRead=0x80005004, flagWrite=0x80005008;
                m.mount(0x80170838,acceptedRomBytes(0x46738,284),true);
                m.mount(0x801906c8,acceptedRomBytes(0x665c8,108));
                m.mount(0x80170954,acceptedRomBytes(0x46854,4672),true);
                m.mount(0x80190738,acceptedRomBytes(0x66638,1308));
                m.mount(0x80171b94,acceptedRomBytes(0x47a94,836),true);
                for(int g=0;g<6;++g)m.half(0x8018f2f8+g*2,1<<g);
                // func_00047a94 calls func_00048294 (0x80172394) only when 0x801936a8 == 0; here row == 4.
                m.mount(progAddr,prog);
                m.registers[29]=0x807ff000;
                m.byte(ctx+0,0);m.byte(ctx+1,0);m.byte(ctx+2,0);m.byte(ctx+3,1);
                m.half(ctx+4,0);m.half(ctx+6,4);
                m.word(ctx+12,1u);m.word(ctx+16,1u);m.word(ctx+24,progAddr);
                m.byte(0x801936a8,4);
                QMap<int,bool> flags;
                m.word(0x8018f1b0+(0x60>>3)*4,flagRead);
                m.word(0x8018f220+(0x60>>3)*4,flagWrite);
                m.service(flagRead,[&]{const int k=qint16(m.registers[4]);const bool v=flags.value(std::abs(k),false);m.registers[2]=k<0?!v:v;});
                m.service(flagWrite,[&]{flags[qint16(m.registers[4])]=m.registers[6]==1;});
                m.call(0x80171b94,20000);
                return flags;
            };
            const auto restarted=runGroup(true),advanced=runGroup(false);
            QVERIFY(restarted.value(200) && restarted.value(201));
            QVERIFY(advanced.value(200) && !advanced.value(201));

            // 2. Verify that editing one dialogue and one cutscene does NOT wipe researched titles across other rows,
            // and verify Phase-0 shared rule navigation between a mission row and Program 65.
            auto p=Project::fromRom(Rom::open(path));p.loadSceneEvents();p.loadDialogues();
            const auto baselineGunther=entry(EventFlow::read(p.rom(),*p.sceneEvents(),*p.scenePrograms(),10),74).title;
            QVERIFY(!baselineGunther.isEmpty() && !baselineGunther.contains(" · event "));
            auto dlg=*p.dialogues();dlg.setEntry(Dialogues::Table::Primary,1,0,Dialogues::spokenText("Magnus","Updated line."));
            p.setDialogues(dlg.json());
            auto sp=*p.scenePrograms();const auto customId=sp.createScene("Custom Interlude",0x1fa8bf4-0x594284,true);
            QVERIFY(customId);p.setScenePrograms(sp.json());
            QVERIFY(p.scenePrograms()->modified() && p.dialogues()->modified());

            QUndoStack undo;ScenarioEventEditor editor(&p,&undo,[]{});editor.showAllRows();editor.show();editor.selectEventRow(10,74);
            QApplication::processEvents();
            const auto afterGunther=entry(EventFlow::read(p.rom(),*p.sceneEvents(),*p.scenePrograms(),10,true,true,&*p.campaignMap(),&*p.dialogues()),74).title;
            QCOMPARE(afterGunther,baselineGunther);

            // Navigate from mission row 4 to Phase-0 shared Program 65 and back.
            editor.selectEventRow(4,150);QApplication::processEvents();
            auto sharedBar=editor.findChild<QWidget *>("storySharedPreRules");
            auto sharedBtn=editor.findChild<QPushButton *>("storyOpenSharedPreRule");
            QVERIFY(sharedBar && sharedBar->isVisible() && sharedBtn);
            sharedBtn->click();QApplication::processEvents();
            QCOMPARE(editor.findChild<QComboBox *>("scenarioEventRow")->currentData().toInt(),65);
            QVERIFY(sharedBar->isVisible());
            sharedBtn->click();QApplication::processEvents();
            QCOMPARE(editor.findChild<QComboBox *>("scenarioEventRow")->currentData().toInt(),4);
        }catch(const std::exception &e){QFAIL(e.what());}
    }
    void semanticPolishAndPlainDescriptions(){
        const auto path=qEnvironmentVariable("LORDLY_TEST_ROM");if(path.isEmpty())QSKIP("Private ROM required");
        try{
            auto project=Project::fromRom(Rom::open(path));project.loadSceneEvents();
            auto events=*project.sceneEvents();const auto &scenes=*project.scenePrograms();
            auto findAction=[&](int row,int pc)->StoryAction{
                const auto flow=EventFlow::read(project.rom(),events,scenes,row);
                for(const auto &e:flow)for(const auto &a:e.actions)if(a.instructions.contains(pc))return a;
                throw Error(QString("Missing expected action in row %1 @%2").arg(row).arg(pc));
            };

            // 1. 0xF9 return-location + re-entry lifting & editable fields (Row 111 & Row 5).
            const auto ret111=findAction(111,18);
            QVERIFY(!ret111.advanced);
            QCOMPARE(ret111.instructions,(QVector<int>{12,14,16,18}));
            QVERIFY(ret111.title.contains("Set world return location"));
            QVERIFY(ret111.title.contains("Alba"));
            QVERIFY(ret111.title.contains("re-entry requested"));
            QCOMPARE(ret111.fields.size(),2);
            QCOMPARE(ret111.fields[0].label,QString("Map location"));
            QCOMPARE(ret111.fields[1].label,QString("World re-entry"));
            const QString desc111=describeRetailStep(ret111,{},false,false,false,{});
            QVERIFY(!desc111.isEmpty() && desc111!=ret111.title+"." && desc111.contains("World Map"));

            const auto ret5=findAction(5,862);
            QVERIFY(!ret5.advanced);
            QVERIFY(ret5.title.contains("Set world return location") && ret5.title.contains("Alba"));

            // Edit Map location + World re-entry on Row 111 and verify round-trip.
            const auto orig111=events.program(111);
            EventFlow::set(events,scenes,111,ret111.fields[0],6);
            EventFlow::set(events,scenes,111,ret111.fields[1],0);
            const auto edited111=findAction(111,18);
            QVERIFY(edited111.title.contains("Tenne Plains") && edited111.title.contains("no re-entry request"));
            events=*project.sceneEvents();

            // 2. Scenario-scoped Bank 27 temporary gameplay flags across all 12 mission rows.
            for(int row:{5,11,14,15,19,24,29,40,43,48,50,55}){
                const auto flow=EventFlow::read(project.rom(),events,scenes,row);
                for(const auto &e:flow)for(const auto &a:e.actions){
                    QVERIFY2(!a.title.contains("temporary gameplay flag",Qt::CaseInsensitive),
                             qPrintable(QString("Row %1 still has unnamed temporary flag: %2").arg(row).arg(a.title)));
                }
            }

            // 3. 0x19 snapshot clear (Row 48) and substitution (Row 38).
            const auto clearSnap=findAction(48,1660);
            QVERIFY(!clearSnap.advanced);
            QCOMPARE(clearSnap.title,QString("Clear world-location snapshot substitution"));
            QCOMPARE(clearSnap.fields.size(),2);
            const auto subSnap=findAction(38,532);
            QVERIFY(!subSnap.advanced);
            QVERIFY(subSnap.title.startsWith("Substitute world-location snapshots"));
            QCOMPARE(subSnap.fields.size(),2);
            QVERIFY(describeRetailStep(clearSnap,{},false,false,false,{})!=clearSnap.title+".");
            QVERIFY(describeRetailStep(subSnap,{},false,false,false,{})!=subSnap.title+".");

            // 4. 0x1A world-map scroll (Row 1).
            const auto scroll1=findAction(1,2314);
            QVERIFY(!scroll1.advanced);
            QCOMPARE(scroll1.title,QString("Save world-map scroll · X 144, Y 108"));
            QCOMPARE(scroll1.fields.size(),2);
            QCOMPARE(scroll1.fields[0].label,QString("Scroll X"));
            QCOMPARE(scroll1.fields[1].label,QString("Scroll Y"));
            QVERIFY(describeRetailStep(scroll1,{},false,false,false,{})!=scroll1.title+".");

            // 5. Clamped Chaos Frame folding: Lower (Row 9 @ 522) and Raise (Row 17 @ 94).
            const auto cfLower=findAction(9,522);
            QVERIFY(!cfLower.advanced);
            QCOMPARE(cfLower.instructions.size(),7);
            QCOMPARE(cfLower.title,QString("Lower Chaos Frame by 20 (down to 0)"));
            QCOMPARE(cfLower.fields.size(),1);
            QCOMPARE(cfLower.fields[0].label,QString("Points to lower"));
            const auto cfRaise=findAction(17,94);
            QVERIFY(!cfRaise.advanced);
            QCOMPARE(cfRaise.instructions.size(),8);
            QCOMPARE(cfRaise.title,QString("Raise Chaos Frame by 15 (up to 100)"));
            QCOMPARE(cfRaise.fields.size(),1);
            QCOMPARE(cfRaise.fields[0].label,QString("Points to raise"));
            QVERIFY(describeRetailStep(cfLower,{},false,false,false,{}).contains("Chaos Frame"));
            QVERIFY(describeRetailStep(cfRaise,{},false,false,false,{}).contains("Chaos Frame"));

            if(const auto shot=qEnvironmentVariable("LORDLY_STEP3_SCREENSHOT");!shot.isEmpty()){
                QUndoStack undo;ScenarioEventEditor editor(&project,&undo,[]{});
                editor.resize(1360,860);editor.showAllRows();editor.show();
                editor.selectEventRow(111,12);QApplication::processEvents();
                auto *tree=editor.findChild<QTreeWidget *>("storyCompactTree");
                if(tree){
                    auto hits=tree->findItems("Set world return location",Qt::MatchContains|Qt::MatchRecursive);
                    if(!hits.isEmpty()){tree->setCurrentItem(hits.first());QApplication::processEvents();}
                }
                QVERIFY(editor.grab().save(shot));
            }
        }catch(const std::exception &e){QFAIL(e.what());}
    }
    void eventInspectorCustomFlagsBypassAndDropdownFix() {
        const auto path = qEnvironmentVariable("LORDLY_TEST_ROM");
        if (path.isEmpty()) QSKIP("Private ROM required");
        try {
            auto project = Project::fromRom(Rom::open(path));
            project.loadScenePrograms();
            project.loadSceneEvents();
            project.loadDialogues();
            project.loadCampaignMap();

            // 1. Custom flag with Starts ON at New Game.
            auto events = *project.sceneEvents();
            const int flagId = events.createFlag("Biske always joins", true);
            QCOMPARE(flagId, 256);
            QVERIFY(events.flagInitialValue(flagId));
            const QByteArray defBytes = events.customFlagDefaultBytes();
            QCOMPARE(defBytes.size(), 64);
            QCOMPARE(int(u8(defBytes, 0)), 1);

            QUndoStack undo;
            StoryEditCommand::commit(&project, &undo, events);
            ScenarioEventEditor editor(&project, &undo, [] {});
            editor.resize(1360, 860);
            editor.showAllRows();
            editor.show();

            // 2. Open Row 28 (The Rebel, Biske recruitment) -> Group 5 completion rule with IF Flag 17 is OFF.
            editor.selectEventRow(28, 0x30c);
            QApplication::processEvents();

            // Mission end collapsible uses QPushButton toggle (not a broken checkable QGroupBox).
            QVERIFY(editor.findChild<QPushButton *>("storyMissionEndToggle"));

            // Select IF Flag 17 is OFF in the tree.
            auto *compact = editor.findChild<QTreeWidget *>("storyCompactTree");
            QVERIFY(compact);
            auto flag17Items = compact->findItems("*Flag 17*", Qt::MatchWildcard | Qt::MatchRecursive);
            QVERIFY(!flag17Items.isEmpty());
            compact->setCurrentItem(flag17Items.first());
            QApplication::processEvents();

            // Verify black dropdown fix: inner step widget has NO cascading transparent stylesheet!
            auto *stepBox = editor.findChild<QGroupBox *>("storySelectedStepBox");
            QVERIFY(stepBox);
            auto *stepScroll = stepBox->findChild<QScrollArea *>();
            QVERIFY(stepScroll && !stepScroll->viewport()->autoFillBackground());
            QVERIFY(stepScroll->styleSheet().isEmpty());
            QVERIFY(stepScroll->widget() && stepScroll->widget()->styleSheet().isEmpty());

            // Verify Mode selector exists and Custom Flag 256 is directly in the Flag dropdown!
            auto *modeBox = editor.findChild<QComboBox *>("storyRetailConditionMode");
            QVERIFY(modeBox && modeBox->count() == 3);
            QComboBox *flagCombo = nullptr;
            for (auto *cb : stepBox->findChildren<QComboBox *>()) {
                if (cb->findData(256) >= 0) {
                    flagCombo = cb;
                    break;
                }
            }
            QVERIFY2(flagCombo, "Custom flag 256 must appear directly in gateable retail IF Flag dropdown");

            // 3. Test "Always run THEN (skip check)" on gateReversed Biske IF Flag 17 is OFF!
            modeBox->setCurrentIndex(1);
            QMetaObject::invokeMethod(modeBox, "activated", Qt::DirectConnection, Q_ARG(int, 1));
            QCoreApplication::processEvents();
            const auto gatesAfterBypass =
                project.sceneEvents()->flagEdits()["28"].toObject()["gates"].toObject();
            QVERIFY(!gatesAfterBypass.isEmpty());
            const auto gateVal = gatesAfterBypass.begin().value().toObject();
            QCOMPARE(gateVal["mode"].toString(), QString("keep"));
            // Verify scenarioChart interprets the bypassed branch as "Always run THEN (bypassed)"!
            const auto charts = scenarioChart(project, {{"Victory", {28, 0x30c, {}}}});
            QVERIFY(!charts.isEmpty());
            bool hasAlwaysThen = false;
            for (const auto &ch : charts) {
                for (const auto &s : ch.steps) {
                    if (s.title == "Always run THEN (bypassed)")
                        hasAlwaysThen = true;
                }
            }
            QVERIFY2(hasAlwaysThen, "Bypassed gateReversed IF must show 'Always run THEN (bypassed)'");

            // Undo back and pick Custom Flag 256 directly from the Flag dropdown!
            undo.undo();
            QCoreApplication::processEvents();
            compact = editor.findChild<QTreeWidget *>("storyCompactTree");
            QVERIFY(compact);
            flag17Items = compact->findItems("*Flag 17*", Qt::MatchWildcard | Qt::MatchRecursive);
            QVERIFY(!flag17Items.isEmpty());
            compact->setCurrentItem(flag17Items.first());
            QApplication::processEvents();
            stepBox = editor.findChild<QGroupBox *>("storySelectedStepBox");
            flagCombo = nullptr;
            for (auto *cb : stepBox->findChildren<QComboBox *>()) {
                if (cb->findData(256) >= 0) {
                    flagCombo = cb;
                    break;
                }
            }
            QVERIFY(flagCombo);
            const int idx256 = flagCombo->findData(256);
            flagCombo->setCurrentIndex(idx256);
            QMetaObject::invokeMethod(flagCombo, "activated", Qt::DirectConnection, Q_ARG(int, idx256));
            QCoreApplication::processEvents();
            const auto gatesAfterCustom =
                project.sceneEvents()->flagEdits()["28"].toObject()["gates"].toObject();
            QVERIFY(!gatesAfterCustom.isEmpty());
            const auto customGate = gatesAfterCustom.begin().value().toObject();
            QCOMPARE(customGate["mode"].toString(), QString("if"));
            QCOMPARE(customGate["condition"].toObject()["flag"].toInt(), 256);

            // Verify EventSimulator does NOT emit flag-read-never-written for Starts ON flag 256!
            const auto diags = EventSimulator::diagnostics(
                project.rom(), *project.sceneEvents(), *project.scenePrograms(), 556, 28);
            for (const auto &d : diags) {
                QVERIFY2(!(d.code == "flag-read-never-written" && d.flag == 256),
                         "Starts ON custom flag must not trigger flag-read-never-written warning");
            }
        } catch (const std::exception &e) {
            QFAIL(e.what());
        }
    }

    void storyWorldMapUxControlsAndCrossLinks() {
        const auto path = qEnvironmentVariable("LORDLY_TEST_ROM");
        if (path.isEmpty()) QSKIP("Private ROM required");
        try {
            auto project = Project::fromRom(Rom::open(path));
            project.loadCampaignMap();
            project.loadScenePrograms();
            project.loadSceneEvents();
            project.loadDialogues();

            QUndoStack undo;
            CampaignEditor campaign(&project, &undo, [] {});
            campaign.resize(1400, 900);
            campaign.show();

            // 1. Track 5: World Map location list disambiguates Tremos Mountains (South) vs (North).
            auto *nodeList = campaign.findChild<QListWidget *>("campaignNodes");
            QVERIFY(nodeList);
            bool sawSouth = false, sawNorth = false;
            for (int i = 0; i < nodeList->count(); ++i) {
                const QString t = nodeList->item(i)->text();
                if (t == "14 · Tremos Mountains (South)") sawSouth = true;
                if (t == "21 · Tremos Mountains (North)") sawNorth = true;
            }
            QVERIFY(sawSouth);
            QVERIFY(sawNorth);

            // 2. Track 3 & 7: Select 33 · Vert Plateau Entry Rules -> lockout summary lists both Row 35 and Row 31!
            campaign.selectBranch(33);
            QApplication::processEvents();
            auto *lockout = campaign.findChild<QLabel *>("storylineLockoutSummary");
            QVERIFY(lockout);
            QVERIFY2(lockout->text().contains("Event row 35") || lockout->text().contains("Tremos Mountains"),
                     qPrintable(lockout->text()));
            QVERIFY2(lockout->text().contains("Event row 31") || lockout->text().contains("Celesis"),
                     qPrintable(lockout->text()));

            // 3. Track 4 & 7: Select 20 · Celesis -> On completion outcome box, Set ON by hint, wide flag dropdown!
            campaign.selectBranch(20);
            QApplication::processEvents();
            auto *outcome = campaign.findChild<QGroupBox *>("storylineBranchOutcome");
            QVERIFY2(outcome, "Expected 'On completion of this destination' outcome box on Celesis");
            QComboBox *anyBranchFlag = nullptr;
            for (auto *cb : campaign.findChildren<QComboBox *>()) {
                if (cb->objectName().startsWith("branchFlag_")) {
                    anyBranchFlag = cb;
                    break;
                }
            }
            QVERIFY2(anyBranchFlag, "Expected at least one branchFlag_* combobox on Celesis");
            QVERIFY(anyBranchFlag->view() && anyBranchFlag->view()->minimumWidth() >= 560);
            QCOMPARE(anyBranchFlag->view()->textElideMode(), Qt::ElideNone);
            QVERIFY(!anyBranchFlag->toolTip().isEmpty());
            // Producer hint appears for at least one checked flag on Celesis.
            bool sawProducerHint = false;
            for (auto *lbl : campaign.findChildren<QLabel *>()) {
                if (lbl->objectName().startsWith("flagProducerHint_") && lbl->text().startsWith("Set ON by:")) {
                    sawProducerHint = true;
                    break;
                }
            }
            QVERIFY2(sawProducerHint, "Expected inline 'Set ON by:' producer hint in Entry Rules");

            // 4. Track 4: Click 'Copy built-in rules to custom' on a Chaos-Frame-branched retail node and verify undo!
            int chaosNode = -1;
            {
                StoryRoutes sr(project.rom());
                for (int n = 1; n <= 40; ++n) {
                    if (!sr.nodes.contains(n)) continue;
                    bool uc = false;
                    sr.routes(n, 50, {}, &uc);
                    if (uc) { chaosNode = n; break; }
                }
            }
            QVERIFY2(chaosNode > 0, "Expected at least one Chaos-Frame-branched retail node");
            campaign.selectBranch(chaosNode);
            QApplication::processEvents();
            auto *copyBtn = campaign.findChild<QPushButton *>("storylineCopyBuiltIn");
            auto *replaceBox = campaign.findChild<QCheckBox *>("storylineReplaceBuiltIn");
            QVERIFY(copyBtn && copyBtn->isEnabled());
            QVERIFY(replaceBox && !replaceBox->isChecked());
            copyBtn->click();
            QApplication::processEvents();
            QVERIFY(project.sceneEvents()->worldNodeReplaced(chaosNode));
            QVERIFY(replaceBox->isChecked());
            const auto copiedRules = project.sceneEvents()->flagEdits()["0"].toObject()[QString::number(chaosNode)].toArray();
            QVERIFY(!copiedRules.isEmpty());
            bool sawChaosField = false;
            for (const auto &v : copiedRules)
                if (v.toObject().contains("chaosMin") || v.toObject().contains("chaosMax"))
                    sawChaosField = true;
            QVERIFY2(sawChaosField, "Copying Chaos-Frame-branched built-in rules must preserve Chaos Frame ranges");
            undo.undo();
            QApplication::processEvents();
            QVERIFY(!project.sceneEvents()->worldNodeReplaced(chaosNode));
            QVERIFY(!replaceBox->isChecked());

            // 5. Track 1, 2, 6: Open ScenarioEventEditor on Row 35 Group 5 -> Skip checkboxes, chain boxes, reverse entry-rules jump!
            ScenarioEventEditor evEditor(&project, &undo, [] {});
            int jumpedToNode = -1;
            evEditor.openWorldEntryRules = [&](int node) { jumpedToNode = node; };
            evEditor.resize(1360, 860);
            evEditor.showAllRows();
            evEditor.show();
            const auto row35Flow = EventFlow::read(project.rom(), *project.sceneEvents(),
                                                   *project.scenePrograms(), 35, true, true,
                                                   &*project.campaignMap(), &*project.dialogues());
            int group5Entry = -1;
            for (const auto &e : row35Flow)
                if (e.group == 5) { group5Entry = e.entry; break; }
            QVERIFY(group5Entry >= 0);
            evEditor.selectEventRow(35, group5Entry);
            QApplication::processEvents();

            auto *tree = evEditor.findChild<QTreeWidget *>("storyCompactTree");
            QVERIFY(tree);
            // Select Clear active scenario marker · Capitrium -> verify skip checkbox + Open entry rules button!
            auto capItems = tree->findItems("Clear active scenario marker · Capitrium", Qt::MatchContains | Qt::MatchRecursive);
            QVERIFY(!capItems.isEmpty());
            tree->setCurrentItem(capItems.first());
            QApplication::processEvents();
            QCheckBox *skipStep = nullptr;
            for (auto *cb : evEditor.findChildren<QCheckBox *>())
                if (cb->objectName().startsWith("storySkipRetailStep_")) { skipStep = cb; break; }
            QVERIFY2(skipStep, "Expected storySkipRetailStep_* checkbox on Clear active scenario marker");
            auto *openCapBtn = evEditor.findChild<QPushButton *>("storyOpenWorldEntry_18");
            QVERIFY2(openCapBtn, "Expected reverse navigation button storyOpenWorldEntry_18");
            openCapBtn->click();
            QCOMPARE(jumpedToNode, 18);

            // Check 'Skip this step' and verify skips persisted + tree updates to [Skipped]!
            skipStep->click();
            QApplication::processEvents();
            QVERIFY(!project.sceneEvents()->flagEdits()["35"].toObject()["skips"].toObject().isEmpty());
            tree = evEditor.findChild<QTreeWidget *>("storyCompactTree");
            QVERIFY(!tree->findItems("[Skipped] Clear active scenario marker · Capitrium",
                                     Qt::MatchContains | Qt::MatchRecursive).isEmpty());

            // Select Update world map -> verify per-chain groupboxes + Skip this update checkboxes!
            auto mapItems = tree->findItems("Update world map", Qt::MatchContains | Qt::MatchRecursive);
            QVERIFY(!mapItems.isEmpty());
            tree->setCurrentItem(mapItems.first());
            QApplication::processEvents();
            int chainBoxCount = 0, chainSkipCount = 0;
            for (auto *gb : evEditor.findChildren<QGroupBox *>())
                if (gb->objectName().startsWith("storyWorldChainBox_")) ++chainBoxCount;
            for (auto *cb : evEditor.findChildren<QCheckBox *>())
                if (cb->objectName().startsWith("storySkipWorldChain_")) ++chainSkipCount;
            QVERIFY2(chainBoxCount >= 3, qPrintable(QString("Expected >=3 chain boxes, got %1").arg(chainBoxCount)));
            QCOMPARE(chainSkipCount, chainBoxCount);
        } catch (const std::exception &e) {
            QFAIL(e.what());
        }
    }
};
QTEST_MAIN(EventFlowTests)
#include "event_flow_tests.moc"
