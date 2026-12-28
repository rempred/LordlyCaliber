#include "app/campaign_editor.h"
#include "app/cutscene_editor.h"
#include "app/scene_action_editor.h"
#include "app/scene_dialogue_codec.h"
#include "app/scene_selection_controller.h"
#include "app/pending_edits.h"
#include <QPlainTextEdit>
#include <QTableWidget>
#include <cmath>
#include "app/scene_key_picker.h"
#include "app/scene_pose_dialog.h"
#include "app/scene_preview.h"
#include "app/scene_timeline.h"
#include "app/event_flow_editor.h"
#include "app/theme.h"
#include "engine/director_session.h"
#include "engine/event_authoring.h"
#include "engine/scene_background_edit.h"
#include "engine/pose_preview.h"
#include "engine/project.h"
#include "engine/save_document.h"
#include "engine/scene_images.h"
#include "engine/scene_import.h"
#include "engine/scene_sprites.h"
#include "engine/shiftable_manifest.h"
#include "rebuild/compiler.h"
#include "rebuild/scene_logic.h"
#include "rebuild/shiftable_linker.h"
#include <QCheckBox>
#include <QComboBox>
#include <QDialog>
#include <QDialogButtonBox>
#include <QSpinBox>
#include <QFile>
#include <QFontDatabase>
#include <QGraphicsItem>
#include <QGraphicsView>
#include <QInputDialog>
#include <QJsonDocument>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QMessageBox>
#include <QPainter>
#include <QProcess>
#include <QPushButton>
#include <QScrollArea>
#include <QScrollBar>
#include <QTabWidget>
#include <QTabBar>
#include <QTemporaryDir>
#include <QTimer>
#include <QTreeWidget>
#include <QUndoStack>
#include <QVBoxLayout>
#include <QtTest>
#include <bit>
using namespace lordly;
class SceneWorkspaceTests : public QObject {
    Q_OBJECT
    Rom rom()const{return Rom::open(qEnvironmentVariable("LORDLY_TEST_ROM"));}
  private slots:
    void wave43TimelineStacks() {
        auto scenes = ScenePrograms::load(rom());
        const auto id = scenes.createScene("Concurrent fades", 0x1fa8bf4 - 0x594284, true);
        auto program = scenes.program(id);
        for (quint32 duration : {0U, 1U, 3U, 400U})
            program.commands.insert(1, {0, 0x1b, {duration, 0, 0, 0, 0, 255}});
        program = DirectorProgram::decode(program.encode());
        SceneTimeline timeline;
        timeline.resize(820, 330);
        timeline.show();
        timeline.setProgram(id, program);
        QMap<int, int> times;
        for (int i = 1; i <= 3; ++i)
            times[program.commands[i].word] = 17;
        timeline.updatePlayback(id, times, program.commands[2].word, 17);
        auto *legend = timeline.findChild<QLabel *>("sceneTimelineLegend");
        QVERIFY(legend && legend->isVisible() && !legend->grab().isNull());
        const auto legendText = legend->text().replace("&nbsp;", " ");
        for (auto key : {"Observed execution", "Estimated timing", "Current playback branch"})
            QVERIFY(legendText.contains(key));
        auto marks = [&] {
            QMap<int, QGraphicsRectItem *> result;
            for (auto *item : timeline.scene()->items())
                if (item->data(SceneTimeline::AnchorXRole).isValid())
                    result[item->data(0).toInt()] = qgraphicsitem_cast<QGraphicsRectItem *>(item);
            return result;
        };
        auto toggle = [&](const QString &caption) {
            for (auto *item : timeline.scene()->items()) {
                auto *label = qgraphicsitem_cast<QGraphicsSimpleTextItem *>(item);
                if (label && label->text() == caption) {
                    QTest::mouseClick(timeline.viewport(), Qt::LeftButton, Qt::NoModifier,
                                      timeline.mapFromScene(label->sceneBoundingRect().center()));
                    return true;
                }
            }
            return false;
        };
        const auto collapsed = marks();
        QCOMPARE(collapsed.size(), 4);
        const double anchorX = timeline.sceneXForTick(17);
        for (int i = 1; i <= 4; ++i) {
            QVERIFY(collapsed.value(i));
            QCOMPARE(collapsed[i]->rect().left(), anchorX);
            QCOMPARE(collapsed[i]->isVisible(), i <= 2);
        }
        QVERIFY(toggle("+2 at update 17"));
        QSignalSpy selected(&timeline, &SceneTimeline::commandSelected);
        const auto expanded = marks();
        for (int i = 1; i <= 4; ++i) {
            auto *mark = expanded.value(i);
            QVERIFY(mark && mark->isVisible());
            QCOMPARE(mark->rect().x(), anchorX);
            QCOMPARE(mark->data(SceneTimeline::AnchorXRole).toDouble(), anchorX);
            QCOMPARE(mark->pen().style(), i == 4 ? Qt::DashLine : Qt::SolidLine);
            QCOMPARE(mark->brush().style(), i == 4 ? Qt::NoBrush : Qt::SolidPattern);
            if (i <= 2)
                QCOMPARE(mark->rect().width(), (i == 1 ? 400 : 3) * timeline.pixelsPerTick());
            else
                QVERIFY(mark->rect().height() > mark->rect().width());
            QTest::mouseClick(timeline.viewport(), Qt::LeftButton, Qt::NoModifier,
                              timeline.mapFromScene(mark->rect().center()));
            QCOMPARE(selected.size(), i);
            QCOMPARE(selected.last().first().toInt(), i);
        }
        timeline.zoomIn();
        const auto zoomed = marks();
        for (int i = 1; i <= 4; ++i) {
            QVERIFY(zoomed.value(i) && zoomed[i]->isVisible());
            QCOMPARE(zoomed[i]->rect().x(), timeline.sceneXForTick(17));
        }
        QCOMPARE(zoomed[2]->rect().width(), 3 * timeline.pixelsPerTick());
        const auto legendRect = legend->geometry();
        timeline.horizontalScrollBar()->setValue(timeline.horizontalScrollBar()->maximum());
        QVERIFY(legend->isVisible());
        QCOMPARE(legend->geometry(), legendRect);
        timeline.horizontalScrollBar()->setValue(0);
        QVERIFY(toggle("Collapse update 17"));
        QVERIFY(!marks().value(4)->isVisible());
    }

    void wave43SeekRecovery() {
        auto project = Project::fromRom(rom());
        project.loadScenePrograms();
        auto scenes = *project.scenePrograms();
        const auto id = scenes.createScene("Early release", 0x1fa8bf4 - 0x594284, true);
        auto program = SceneActions::insert(scenes.program(id), 1, 0x1b);
        program.commands.insert(1, {0, 0x7d, {}});
        program = DirectorProgram::decode(program.encode());
        scenes.replace(id, program.source);
        project.setScenePrograms(scenes.json());
        QUndoStack undo;
        CutsceneEditor editor(project.rom(), nullptr, &project, &undo);
        editor.resize(1400, 900);
        editor.show();
        QVERIFY(editor.openScene({"scene", -1, -1, id.authoredId}));
        auto *preview = editor.findChild<ScenePreview *>();
        auto *bar = preview->findChild<QWidget *>("sceneTransportBar");
        auto *warning = preview->findChild<QLabel *>("scenePlaybackWarning");
        auto *details = preview->findChild<QLabel *>("scenePlaybackStatus");
        auto *canvas = preview->findChild<QGraphicsView *>("sceneCanvas");
        QVERIFY(bar && warning && details && canvas);
        QTRY_VERIFY(bar->isVisible());
        QVERIFY(warning->isHidden() && !details->isVisible());
        const int healthyTop = canvas->y();
        preview->seekToCommand(program.commands[2].word);
        QTRY_VERIFY(warning->isVisible());
        QVERIFY2(warning->text().contains("not reached on this playback branch"),
                 qPrintable(warning->text()));
        QVERIFY(!details->isVisible());
        QVERIFY(warning->y() > bar->geometry().bottom());
        QVERIFY(warning->geometry().bottom() < canvas->y());
        preview->seekToUpdate(0);
        QTRY_VERIFY(warning->isHidden());
        QTRY_COMPARE(canvas->y(), healthyTop);
        QVERIFY(warning->text().isEmpty());
        QVERIFY(!details->isVisible());
    }

    void wave43SeekAndCanvas() {
        const auto game = rom();
        auto scenes = ScenePrograms::load(game);
        const auto id = scenes.createScene("Stage pick", 0x1fa8bf4 - 0x594284, true);
        auto program = SceneActions::insert(scenes.program(id), 1, 0x2a);
        program = SceneActions::edit(program, 1, 1, "84");
        program = SceneActions::edit(program, 1, 2, "85");
        program = SceneActions::insert(program, SceneActions::positions(program).last().command,
                                       0xe, 1200);
        scenes.replace(id, program.source);
        ScenePreview preview(game);
        preview.resize(1250, 950);
        preview.show();
        preview.setObjectNavigationEnabled(true);
        auto *play = preview.findChild<QPushButton *>("scenePlay");
        auto *step = preview.findChild<QPushButton *>("sceneStep");
        auto *view = preview.findChild<QGraphicsView *>("sceneCanvas");
        auto *position = preview.findChild<QSpinBox *>("scenePosition");
        QVERIFY(play && step && view && position);
        preview.selectScene(scenes, id, 2);
        step->click();
        step->click();
        QCOMPARE(position->value(), 2);
        const auto reference = preview.renderedFrame();
        const auto times = preview.commandTimes();
        preview.scrubToUpdate(1150);
        QVERIFY(play->isChecked() && position->value() < 1150);
        preview.seekToUpdate(2);
        QTRY_VERIFY(!play->isChecked());
        QTest::qWait(30);
        QCOMPARE(position->value(), 2);
        QCOMPARE(preview.renderedFrame(), reference);
        QCOMPARE(preview.commandTimes(), times);

        preview.selectScene(scenes, 0x19abed8U, 2);
        QVERIFY(preview.property("scenePreparing").toBool());
        preview.seekToUpdate(80);
        preview.scrubToUpdate(3);
        QTRY_VERIFY_WITH_TIMEOUT(!play->isChecked(), 30000);
        QCOMPARE(position->value(), 3);
        preview.scrubToUpdate(2000);
        QVERIFY(play->isChecked());
        preview.selectScene(scenes, id, 2);
        QTest::qWait(30);
        QCOMPARE(position->value(), 0);
        QVERIFY(preview.commandTimes().isEmpty());
        step->click();
        step->click();
        QCOMPARE(preview.renderedFrame(), reference);
        QPoint pixel(-1, -1);
        for (int y = 0; y < 240 && pixel.x() < 0; ++y)
            for (int x = 0; x < 320; ++x)
                if (preview.actorAt({x, y}) == 0) {
                    pixel = {x, y};
                    break;
                }
        QVERIFY(pixel.x() >= 0);
        QTest::mouseClick(view->viewport(), Qt::LeftButton, Qt::NoModifier,
                          view->mapFromScene(QPointF(pixel) + QPointF(.5, .5)));
        QCOMPARE(preview.selectedObject().kind, SceneObjectKind::Actor);
        QCOMPARE(preview.selectedObject().slot, 0);
        QSignalSpy picked(&preview, &ScenePreview::positionPicked);
        preview.beginPositionPick(1, 0);
        QTest::mouseClick(view->viewport(), Qt::LeftButton, Qt::NoModifier,
                          view->mapFromScene(preview.selectedOrigin() + QPointF(12, 0)));
        QCOMPARE(picked.size(), 1);
        QCOMPARE(picked.first().first().toInt(), 1);
        QCOMPARE(position->value(), 2);
        QCOMPARE(preview.renderedFrame(), reference);
    }

    void wave43InsertionAgreement() {
        auto project = Project::fromRom(rom());
        project.loadScenePrograms();
        auto scenes = *project.scenePrograms();
        const auto id = scenes.createScene("Insertion agreement", 0x1fa8bf4 - 0x594284, true);
        auto program = scenes.program(id);
        const int at = SceneActions::positions(program).last().command;
        program.commands.insert(at, {0, 2, {}});
        program.commands.insert(at, {0, 7, {0, 0, 0, 0, 0, 1, 0}});
        program.commands.insert(at, {0, 1, {}});
        program = DirectorProgram::decode(program.encode());
        scenes.replace(id, program.source);
        project.setScenePrograms(scenes.json());
        QUndoStack undo;
        CutsceneEditor editor(project.rom(), nullptr, &project, &undo);
        editor.show();
        QVERIFY(editor.openScene({"scene", -1, -1, id.authoredId}));
        auto actions = editor.findChild<SceneActionEditor *>();
        auto position = actions->findChild<QComboBox *>("sceneActionPosition");
        auto kind = actions->findChild<QComboBox *>("sceneActionKind");
        auto add = actions->findChild<QPushButton *>("sceneActionInsert");
        auto quick = actions->findChild<QPushButton *>("sceneQuickAddWait");
        auto dialogue = actions->findChild<QPushButton *>("sceneQuickAddDialogue");
        auto summary = actions->findChild<QLabel *>("sceneInsertionDestination");
        auto compose = editor.findChild<QPushButton *>("sceneComposeStep");
        auto workspace = editor.findChild<QComboBox *>("sceneWorkspaceAction");
        auto accept = editor.findChild<QPushButton *>("sceneWorkspaceAdd");
        auto status = editor.findChild<QLabel *>("sceneWorkspaceStatus");
        auto where = editor.findChild<QComboBox *>("sceneWorkspaceInsertWhere");
        const int shared = at + 1;
        position->setCurrentIndex(position->findData(shared));
        kind->setCurrentIndex(kind->findData(0xbf));
        QVERIFY(!dialogue->isEnabled() && !add->isEnabled() && quick->isEnabled());
        const auto reason = dialogue->toolTip();
        QVERIFY(reason.contains("shared timer"));
        QCOMPARE(add->toolTip(), reason);
        compose->click();
        workspace->setCurrentIndex(workspace->findData(0xbf));
        QCOMPARE(where->currentData().toInt(), shared);
        QVERIFY(!accept->isEnabled());
        QCOMPARE(accept->toolTip(), reason);
        QVERIFY(status->text().contains(reason));
        workspace->setCurrentIndex(workspace->findData(0xe));
        kind->setCurrentIndex(kind->findData(0xe));
        QVERIFY(accept->isEnabled() && quick->isEnabled() && add->isEnabled());
        QCOMPARE(status->text(), summary->text());
        QCOMPARE(quick->toolTip(), add->toolTip());
        const auto expected = SceneActions::insert(program, shared, 0xe).source;
        accept->click();
        QCOMPARE(project.scenePrograms()->program(id).source, expected);
        for (auto button : {quick, add}) {
            undo.undo();
            actions->selectScene(id, shared);
            position->setCurrentIndex(position->findData(shared));
            button->click();
            QCOMPARE(project.scenePrograms()->program(id).source, expected);
        }
        const auto before = summary->text();
        position->setCurrentIndex(position->count() - 1);
        actions->updateTimeline(id, {{int(project.scenePrograms()->program(id).commands[
            position->currentData().toInt()].word), 184}}, -1, 184);
        QVERIFY(summary->text() != before);
        QVERIFY(summary->text().contains("Update 184"));
    }

    void wave43PoseTargets() {
        auto project = Project::fromRom(rom());
        project.loadScenePrograms();
        auto scenes = *project.scenePrograms();
        const auto id = scenes.createScene("Pose targets", 0x1fa8bf4 - 0x594284, true);
        auto program = scenes.program(id);
        const int at = SceneActions::positions(program).last().command;
        program = SceneActions::insert(program, at, 0x14);
        program = SceneActions::insert(program, at, 0x46);
        const int before = at + 1;
        const auto actor = SceneInsertionPlanner::plan(program, 0x14, {SceneDestination::Boundary, before});
        QVERIFY(actor.eligible);
        const auto reserved = program.commands[before].operands[0];
        const auto freeSlot = actor.program.commands[before].operands[0];
        QVERIFY(reserved != freeSlot);

        ScenePoseDialog dialog;
        QVector<int> key;
        bool correctSlot = false, emptyBlocked = false;
        QTimer::singleShot(0, &dialog, [&] {
            auto target = dialog.findChild<QComboBox *>("scenePoseTarget");
            auto picker = dialog.findChild<SceneKeyPicker *>();
            auto ok = dialog.findChild<QDialogButtonBox *>()->button(QDialogButtonBox::Ok);
            correctSlot = target->currentText().contains(QString("Slot %1)").arg(freeSlot));
            target->setCurrentIndex(target->findText("Sprite 0", Qt::MatchStartsWith));
            auto search = picker->findChild<QLineEdit *>("sceneKeySearch");
            search->setText("no visible pose with this name");
            emptyBlocked = picker->selectedKey().isEmpty() && !ok->isEnabled();
            search->clear();
            auto grid = picker->findChild<QListWidget *>("sceneKeyGrid");
            for (int i = 0; i < grid->count(); ++i) {
                if (!grid->item(i)->isHidden() && grid->item(i)->data(Qt::UserRole + 2).toInt() == 0) {
                    grid->setCurrentRow(i);
                    key = picker->selectedKey();
                    break;
                }
            }
            if (key.size() == 5 && ok->isEnabled())
                ok->click();
            else
                dialog.reject();
        });
        const auto result = dialog.compose(&project, program, before, true, {}, nullptr);
        QVERIFY(correctSlot);
        QVERIFY(emptyBlocked);
        QVERIFY(result);
        const auto decoded = DirectorProgram::decode(result->program.source);
        QCOMPARE(decoded.commands[before].opcode, 0x64U);
        QCOMPARE(decoded.commands[before].operands,
                 QVector<quint32>({0, quint32(-1), quint32(key[2]), quint32(key[4])}));
        QCOMPARE(decoded.commands[before + 1].operands[0], reserved);
    }

    void wave43DialogueDecisions() {
        SceneDialogueDraft probe;
        probe.mode = SceneDialogueDraft::Mode::Raw;
        probe.raw = "Test\\x";
        QVERIFY(!probe.diagnostic().isEmpty());
        probe.raw += "01";
        QCOMPARE(probe.encode(), QByteArray::fromHex("5465737401"));
        auto project = Project::fromRom(rom());
        project.loadScenePrograms();
        project.loadDialogues();
        auto scenes = *project.scenePrograms();
        auto dialogues = *project.dialogues();
        const auto table = Dialogues::Table::Primary;
        const auto bytes = Dialogues::encodeRichSpoken({"Joe", "Original."});
        const int entry = dialogues.appendEntry(table, 5, bytes);
        project.setDialogues(dialogues.json());
        const auto id = scenes.createScene("Shared window", 0x1fa8bf4 - 0x594284, true);
        const auto other = scenes.createScene("Other window", 0x1fa8bf4 - 0x594284, true);
        const int at = SceneActions::positions(scenes.program(id)).last().command;
        auto program = SceneActions::insert(scenes.program(id), at, 0xbf);
        program.commands[at].operands[2] = entry;
        for (const auto &scene : {id, other})
            scenes.replace(scene, program.encode());
        project.setScenePrograms(scenes.json());
        QUndoStack undo;
        SceneActionEditor editor(&project, &undo, {});
        editor.selectScene(id, at);
        QSignalSpy opened(&editor, &SceneActionEditor::editDialogue);
        for (const auto &decision : {QString("Cancel"), QString("Discard and open Dialogue"),
                                     QString("Apply and open Dialogue"), QString("Make independent copy")}) {
            bool found = false;
            QTimer::singleShot(0, &editor, [&] {
                auto dialog = editor.findChild<QDialog *>("sceneDialogueDialog");
                auto body = dialog->findChild<QPlainTextEdit *>("sceneDialogueText");
                body->setPlainText("Revised.");
                if (decision == "Make independent copy") {
                    auto copy = dialog->findChild<QPushButton *>("sceneDialogueMakeIndependent");
                    found = copy && copy->text() == decision;
                    if (found) copy->click();
                    else dialog->reject();
                    return;
                }
                QTimer::singleShot(0, dialog, [&] {
                    auto box = qobject_cast<QMessageBox *>(QApplication::activeModalWidget());
                    if (!box) return;
                    for (auto button : box->buttons()) {
                        if (button->text().remove('&') == decision) {
                            found = true;
                            button->click();
                            return;
                        }
                    }
                    box->reject();
                });
                dialog->findChild<QPushButton *>("sceneDialogueRaw")->click();
                if (decision == "Cancel") {
                    found &= dialog->isVisible() && body->toPlainText() == "Revised.";
                    dialog->reject();
                }
            });
            editor.findChild<QPushButton *>("sceneActionEditText")->click();
            QVERIFY2(found, qPrintable(decision));
            const bool apply = decision.startsWith("Apply");
            const bool copy = decision.startsWith("Make");
            QCOMPARE(opened.count(), apply || decision.startsWith("Discard") ? 1 : 0);
            if (!opened.isEmpty()) {
                QCOMPARE(opened.first().at(1).toInt(), entry);
                opened.clear();
            }
            const int assigned = project.scenePrograms()->program(id).commands[at].operands[2];
            QCOMPARE(assigned != entry, copy);
            QCOMPARE(project.scenePrograms()->program(other).commands[at].operands[2], quint32(entry));
            QCOMPARE(Dialogues::spokenFields(project.dialogues()->entry(table, 5, entry))->second,
                     apply ? "Revised." : "Original.");
            if (copy)
                QCOMPARE(Dialogues::spokenFields(project.dialogues()->entry(table, 5, assigned))->second, "Revised.");
            QCOMPARE(undo.index(), apply || copy ? 1 : 0);
            if (undo.canUndo()) undo.undo();
            QCOMPARE(project.dialogues()->json(), dialogues.json());
            QCOMPARE(project.scenePrograms()->json(), scenes.json());
        }
    }

    void wave43InvalidSelectionGuard() {
        auto project = Project::fromRom(rom());
        project.loadScenePrograms();
        auto scenes = *project.scenePrograms();
        const auto id = scenes.createScene("Keep this step", 0x1fa8bf4 - 0x594284, true);
        auto program = scenes.program(id);
        const int at = SceneActions::positions(program).last().command;
        program = SceneActions::insert(program, at, 7);
        program = SceneActions::insert(program, at, 0xe);
        scenes.replace(id, program.source);
        project.setScenePrograms(scenes.json());
        QUndoStack undo;
        CutsceneEditor editor(project.rom(), nullptr, &project, &undo);
        editor.show();
        QVERIFY(editor.openScene({"scene", -1, int(program.commands[at].word), id.authoredId}));
        auto preview = editor.findChild<ScenePreview *>();
        preview->waitForSeekComplete();
        auto timeline = editor.findChild<SceneTimeline *>();
        auto actions = editor.findChild<SceneActionEditor *>();
        auto list = actions->findChild<QListWidget *>("sceneActionList");
        auto browser = editor.findChild<QListWidget *>("cutsceneScenes");
        auto controller = editor.findChild<SceneSelectionController *>();
        auto search = editor.findChild<QLineEdit *>("cutsceneScenesSearch");
        auto events = editor.findChild<QComboBox *>("cutsceneEventRow");
        auto modified = editor.findChild<QPushButton *>("cutsceneModifiedOnly");
        auto raw = editor.findChild<QTableWidget *>("cutsceneCommands");
        auto field = actions->findChild<QLineEdit *>("sceneActionField0");
        QVERIFY(field && controller);
        const auto state = controller->current();
        const int row = browser->currentRow(), step = list->currentRow();
        QCOMPARE(state.command, at);
        QCOMPARE(timeline->selectedCommand(), at);
        const int tick = preview->property("sceneTick").toInt();
        field->setText("-");
        QVERIFY(!controller->canChange());
        QCOMPARE(EditStatusRegistry(&editor).entries.first().field.data(), field);
        QSignalSpy browserChanges(browser, &QListWidget::currentRowChanged);
        QSignalSpy actionChanges(list, &QListWidget::currentRowChanged);
        QSignalSpy commands(controller, &SceneSelectionController::commandChanged);
        search->setText("nothing can match this text");
        modified->setChecked(true);
        events->setCurrentIndex(events->findData(4));
        QCOMPARE(search->text(), QString{});
        QVERIFY(!modified->isChecked());
        QCOMPARE(events->currentData().toInt(), -1);
        browser->setCurrentRow(row + 1);
        list->setCurrentRow(step + 1);
        raw->setCurrentCell(0, 0);
        emit timeline->commandSelected(0);
        emit timeline->commandActivated(0);
        emit timeline->timeSelected(tick + 25);
        preview->seekToUpdate(tick + 10);
        auto position = preview->findChild<QSpinBox *>("scenePosition");
        position->setValue(tick + 10);
        QCOMPARE(position->value(), tick);
        actions->selectCommand(0);
        QVERIFY(!editor.openScene({"scene", 22, 0}));
        editor.selectCommandWord(0);
        QCoreApplication::processEvents();
        QCOMPARE(browserChanges.count(), 0);
        QCOMPARE(actionChanges.count(), 0);
        QCOMPARE(commands.count(), 0);
        QCOMPARE(list->currentRow(), step);
        QCOMPARE(browser->currentRow(), row);
        QVERIFY(!browser->currentItem()->isHidden());
        QCOMPARE(raw->currentRow(), at);
        QCOMPARE(timeline->selectedCommand(), at);
        QCOMPARE(preview->property("sceneTick").toInt(), tick);
        QVERIFY(controller->current().sceneId == id);
        QCOMPARE(controller->current().commandWord, state.commandWord);
        QCOMPARE(controller->current().playhead, state.playhead);
        QCOMPARE(actions->findChild<QLineEdit *>("sceneActionField0"), field);
        QCOMPARE(field->text(), "-");
        actions->findChild<QPushButton *>("sceneActionDiscard")->click();
        QVERIFY(controller->canChange());
        QVERIFY(EditStatusRegistry(&editor).entries.isEmpty());
        QVERIFY(editor.openScene({"scene", 22}));
        QVERIFY(controller->current().sceneId != id);
    }

    void wave43ChoiceLaunchAndContrast() {
        auto project = Project::fromRom(rom());
        project.loadScenePrograms();
        project.loadSceneEvents();
        project.loadDialogues();
        auto scenes = *project.scenePrograms();
        const SceneId source(0x1fa8bf4 - 0x594284);
        const auto id = scenes.createScene("Choice only", source, true);
        scenes.renameScene(source, "Modified original");
        const int selector = scenes.resource(id).selectors.first();
        auto dialogues = *project.dialogues();
        const int entry = dialogues.appendEntry(Dialogues::Table::Primary, 5,
                                                SceneActions::choiceText("Accept", "Decline"));
        project.setDialogues(dialogues.json());
        const int at = SceneActions::positions(scenes.program(id)).last().command;
        auto program = SceneActions::insert(scenes.program(id), at, SceneActions::Choice);
        program.commands[at].operands[2] = entry;
        scenes.replace(id, program.encode());
        project.setScenePrograms(scenes.json());
        auto events = *project.sceneEvents();
        const QJsonObject launch{{"type","scene"}, {"scene",22}};
        const QJsonObject answer{{"answer",1}, {"nodes",QJsonArray{launch}}};
        const QJsonObject choice{{"type","choice"}, {"scene",selector},
                                 {"branches",QJsonArray{answer}}, {"otherwise",QJsonArray{launch}}};
        const QJsonObject condition{{"type","flag"}, {"flag",1}, {"value",1}};
        const QJsonObject rule{{"type","if"}, {"condition",condition}, {"then",QJsonArray{launch}},
                               {"else",QJsonArray{choice}}};
        const QJsonObject tree{{"id","choice-only"}, {"name","Branch launch"}, {"group",1},
                               {"target",2}, {"nodes",QJsonArray{rule}}};
        events.setTrees(4, {tree}, scenes);
        project.setSceneEvents(events.json());
        QVector<int> found;
        for (const auto &ref : events.sceneReferences(4))
            if (ref.ruleId == "choice-only")
                found << ref.selector;
        QCOMPARE(found, QVector<int>({22, selector, 22, 22}));
        auto removed = scenes;
        removed.removeScene(id);
        QVERIFY_THROWS_EXCEPTION(Error, events.validate(removed));
        QUndoStack undo;
        CutsceneEditor editor(project.rom(), nullptr, &project, &undo);
        editor.show();
        QVERIFY(editor.openScene({"scene", -1, -1, id.authoredId}));
        auto browser = editor.findChild<QListWidget *>("cutsceneScenes");
        const auto authored = browser->currentItem();
        auto modified = browser->findItems("Modified original", Qt::MatchExactly);
        QCOMPARE(modified.size(), 1);
        auto accessible = [](QListWidgetItem *item) {
            auto luminance = [](QColor color) {
                auto linear = [](double x) {
                    return x <= 0.04045 ? x / 12.92 : std::pow((x + 0.055) / 1.055, 2.4);
                };
                return 0.2126 * linear(color.redF()) + 0.7152 * linear(color.greenF()) +
                       0.0722 * linear(color.blueF());
            };
            const double bg = luminance(QColor("#fbf2dc"));
            return !item->icon().isNull() && item->foreground().style() != Qt::NoBrush &&
                   (bg + 0.05) / (luminance(item->foreground().color()) + 0.05) >= 4.5;
        };
        QVERIFY(accessible(authored));
        QVERIFY(accessible(modified.first()));
        auto rows = editor.findChild<QComboBox *>("cutsceneEventRow");
        rows->setCurrentIndex(rows->findData(4));
        QVERIFY(!authored->isHidden());
        QCOMPARE(browser->currentItem(), authored);
        const auto provenance = editor.findChild<QLabel *>("sceneProvenanceLabel")->text();
        QVERIFY(provenance.contains("Event Row 4") && provenance.contains("Branch launch"));
        QVERIFY(!editor.findChild<QPushButton *>("sceneOpenLaunchEvent")->isHidden());
        auto list = editor.findChild<QListWidget *>("sceneActionList");
        auto branches = list->findItems("click to add steps here", Qt::MatchContains);
        QCOMPARE(branches.size(), 2);
        QVERIFY(accessible(branches[0]) && accessible(branches[1]));
        for (int i = 0; i < 2; ++i) {
            list->setCurrentItem(branches[i]);
            const auto summary = editor.findChild<QLabel *>("sceneInsertionDestination")->text();
            QVERIFY(summary.contains(i ? "Decline" : "Accept"));
            QCOMPARE(editor.findChild<QPushButton *>("sceneQuickAddMove")->toolTip(), summary);
        }
    }

    void liedelResponseFromItsEvent_data() {
        QTest::addColumn<int>("selector");
        QTest::addColumn<int>("request");
        QTest::addColumn<int>("line");
        QTest::newRow("Welcome") << 122 << 0x19e << 10;
        QTest::newRow("Return") << 123 << 0x1b2 << 12;
    }
    void liedelResponseFromItsEvent() {
        QFETCH(int, selector); QFETCH(int, request); QFETCH(int, line);
        auto project = Project::fromRom(rom());
        project.loadSceneEvents();
        project.loadDialogues();
        const auto &scenes = *project.scenePrograms();
        const auto key = scenes.original().selectors().at(selector);
        ScenePreview preview(project.rom());
        preview.show();
        preview.selectScene(scenes, key, SceneImages::backgrounds(project.rom(), scenes.resource(key), -1).mode,
                            *project.dialogues(), *project.sceneEvents());
        preview.selectEventLaunch(16, request);
        auto *status = preview.findChild<QLabel *>("scenePlaybackStatus");
        auto *confirm = preview.findChild<QPushButton *>("panelConfirm");
        auto *step = preview.findChild<QPushButton *>("sceneStep");
        QTRY_VERIFY_WITH_TIMEOUT(!preview.property("scenePreparing").toBool(), 30000);
        const auto source = QString("ROM dialogue · archive 75, entry %1").arg(line);
        bool sawLine = false;
        for (int tick = 0; tick < 3000 && !preview.property("sceneStopped").toBool(); ++tick) {
            sawLine |= status->text().contains(source) && status->text().contains(QString("selector %1 ·").arg(selector));
            if (tick % 20 == 0 && confirm->isVisible()) confirm->click();
            else step->click();
        }
        QVERIFY2(sawLine, qPrintable(status->text()));
        QVERIFY2(preview.property("sceneStopped").toBool() &&
            (status->text().contains("released", Qt::CaseInsensitive) ||
             status->text().contains("ended", Qt::CaseInsensitive)), qPrintable(status->text()));
    }
    void rewardBranchesAgreeOrRequireGameState() {
        // Two paths driven by an unknown flag select the same equipment.
        auto row = QByteArray::fromHex("68036060ac0368ff6901010268ff690171d068011000");
        QCOMPARE(EventScript::launchReward(row, 0, 20), std::optional<quint16>{1});
        // Changing only the second arm makes the reward depend on the flag.
        row[15] = 2;
        QVERIFY(!EventScript::launchReward(row, 0, 20));
        // Starting after that choice uses the current invocation's own write.
        QCOMPARE(EventScript::launchReward(row, 12, 20), std::optional<quint16>{2});
    }
    void eventSelectedGifts_data() {
        QTest::addColumn<int>("selector");
        QTest::addColumn<int>("row");
        QTest::addColumn<int>("site");
        QTest::addColumn<bool>("edited");
        QTest::addColumn<int>("token");
        QTest::newRow("Bacchus Pedra") << 1554 << 82 << 0x352 << false << 0x22c;
        QTest::newRow("Bacchus edited to Heal Leaf") << 1554 << 82 << 0x352 << true << 0x201;
        QTest::newRow("Equipment gift") << 1157 << 74 << 0xd6 << false << 0x98;
    }
    void consumableGrantFollowsEventWriter() {
        const auto bytes=SceneEvents::retailRow(rom(),82);
        const auto effects=EventScript::giftEffects(bytes,0x88);
        QCOMPARE(effects.consumableGrants,QVector<int>{38});
        auto edited=bytes;
        put8(edited,0x91,1);
        QCOMPARE(EventScript::giftEffects(edited,0x88).consumableGrants,QVector<int>{1});
        put16(edited,0xa2,0);
        QVERIFY(EventScript::giftEffects(edited,0x88).consumableGrants.isEmpty());
    }
    void eventSelectedGifts() {
        QFETCH(int, selector); QFETCH(int, row); QFETCH(int, site); QFETCH(bool, edited); QFETCH(int, token);
        auto project = Project::fromRom(rom());
        project.loadSceneEvents();
        project.loadDialogues();
        const auto &scenes = *project.scenePrograms();
        auto events = *project.sceneEvents();
        if (edited)
            events.editParameter(row, 0x348, "value", token, scenes);
        // The edited case resumes the actual answer in the parent rule.
        const auto key = scenes.original().selectors().at(edited ? 1553 : selector);
        ScenePreview preview(project.rom());
        project.loadIconArtwork();
        preview.setItems(project.itemData(), *project.iconArtwork());
        preview.show();
        preview.selectScene(scenes, key, SceneImages::backgrounds(project.rom(), scenes.resource(key), -1).mode,
                            *project.dialogues(), events);
        preview.selectEventLaunch(row, edited ? 0x33c : site);
        auto *status = preview.findChild<QLabel *>("scenePlaybackStatus");
        auto *confirm = preview.findChild<QPushButton *>("panelConfirm");
        auto *step = preview.findChild<QPushButton *>("sceneStep");
        const auto name = ScenePanels::rewardName(project.rom(), quint16(token));
        QTRY_VERIFY_WITH_TIMEOUT(!preview.property("scenePreparing").toBool(), 15000);
        for (int tick = 0; tick < 2600 && !preview.property("sceneStopped").toBool()
             && !status->text().contains("Launch reward"); ++tick) {
            if (preview.property("sceneFocusedDialogueState").toInt() == 7 ||
                (tick % 20 == 0 && confirm->isVisible())) confirm->click();
            else step->click();
        }
        QVERIFY2(status->text().contains("Launch reward · " + name), qPrintable(status->text()));
        if (row == 82) {
            const auto info = preview.findChild<QLabel *>("sceneGiftEffects")->text();
            QVERIFY2(info.contains(name) && info.contains("Pedra of Bane unlocked"), qPrintable(info));
            QVERIFY2(info.contains("No grant verified"), qPrintable(info));
        }
        for (int i = 0; i < 16; ++i) step->click();
        const auto frame = preview.renderedFrame().scaled(320, 240);
        const auto icon = project.iconArtwork()->image(quint16(token));
        int opaque = 0, matched = 0;
        for (int y = 0; y < icon.height(); ++y)
            for (int x = 0; x < icon.width(); ++x) {
                const auto color = icon.pixelColor(x, y);
                if (color.alpha() != 255) continue;
                ++opaque;
                if (frame.pixelColor(104 + x, 134 + y) == color) ++matched;
            }
        QVERIFY(opaque > 0);
        QCOMPARE(matched, opaque);
        const auto folder = qEnvironmentVariable("LORDLY_SCENE_TEST_OUTPUT");
        if (!folder.isEmpty()) {
            QDir().mkpath(folder);
            QVERIFY(preview.renderedFrame().save(QDir(folder).filePath(QString("gift-%1-%2.png").arg(selector).arg(token))));
        }
    }
    void duelDialogueOrigin_data() {
        QTest::addColumn<int>("selector"); QTest::addColumn<int>("entry"); QTest::addColumn<bool>("edited");
        QTest::newRow("Accept the duel") << 12 << 9 << false;
        QTest::newRow("Decline the duel") << 13 << 20 << false;
        QTest::newRow("Edit only acceptance") << 12 << 9 << true;
    }
    void duelDialogueOrigin() {
        QFETCH(int, selector); QFETCH(int, entry); QFETCH(bool, edited);
        auto project = Project::fromRom(rom());
        project.loadSceneEvents();
        project.loadDialogues();
        auto lines = *project.dialogues();
        const auto retail = lines.entry(Dialogues::Table::Primary, 5, entry);
        QVERIFY(retail.contains(selector == 12 ? "not pest@n control" : "not janitors"));
        if (edited)
            lines.setEntry(Dialogues::Table::Primary, 5, entry, Dialogues::spokenText("Dio", "I have new orders."));
        const auto &scenes = *project.scenePrograms();
        const auto key = scenes.original().selectors().at(11);
        ScenePreview preview(project.rom());
        preview.show();
        preview.selectScene(scenes, key, SceneImages::backgrounds(project.rom(), scenes.resource(key), -1).mode,
                            lines, *project.sceneEvents());
        preview.selectEventLaunch(4, 0x3e);
        auto *status = preview.findChild<QLabel *>("scenePlaybackStatus");
        auto *confirm = preview.findChild<QPushButton *>("panelConfirm");
        auto *step = preview.findChild<QPushButton *>("sceneStep");
        const auto source = QString("%1 dialogue · archive 5, entry %2").arg(edited ? "Project" : "ROM").arg(entry);
        QTRY_VERIFY_WITH_TIMEOUT(!preview.property("scenePreparing").toBool(), 15000);
        bool moved = false;
        auto *down = preview.findChild<QPushButton *>("panelDown");
        for (int tick = 0; tick < 5000 && !preview.property("sceneStopped").toBool()
             && !status->text().contains(source); ++tick) {
            if (preview.property("sceneFocusedDialogueState").toInt() == 7 && selector == 13 && !moved) {
                down->click();
                moved = true;
            } else if (preview.property("sceneFocusedDialogueState").toInt() == 7) confirm->click();
            else if (tick % 20 == 0 && confirm->isVisible()) confirm->click();
            else step->click();
        }
        QVERIFY2(status->text().contains(source), qPrintable(status->text()));
        QVERIFY(status->text().contains(QString("selector %1 ·").arg(selector)));
    }
    void openingClassActors_data() {
        QTest::addColumn<int>("selector");
        QTest::addColumn<int>("slot");
        QTest::addColumn<int>("body");
        QTest::newRow("Ischka graduation") << 2 << 6 << 32;
        QTest::newRow("Dio challenges Magnus") << 11 << 1 << 84;
    }
    void openingClassActors() {
        QFETCH(int, selector);
        QFETCH(int, slot);
        QFETCH(int, body);
        auto project = Project::fromRom(rom());
        project.loadSceneEvents();
        project.loadDialogues();
        const auto &scenes = *project.scenePrograms();
        const auto key = scenes.original().selectors().at(selector);
        ScenePreview preview(project.rom());
        preview.show();
        preview.selectScene(scenes, key, SceneImages::backgrounds(project.rom(), scenes.resource(key), -1).mode,
                            *project.dialogues(), *project.sceneEvents());
        preview.selectEventLaunch(selector == 2 ? 1 : 4, selector == 2 ? 82 : 62);
        auto *actors = preview.findChild<QComboBox *>("sceneLiveActors");
        auto *status = preview.findChild<QLabel *>("scenePlaybackStatus");
        auto *confirm = preview.findChild<QPushButton *>("panelConfirm");
        auto *step = preview.findChild<QPushButton *>("sceneStep");
        QVERIFY(actors && status && confirm && step);
        QTRY_VERIFY_WITH_TIMEOUT(!preview.property("scenePreparing").toBool(), 10000);
        bool appeared = false, spoke = false;
        for (int i = 0; i < 3000 && !preview.property("sceneStopped").toBool(); ++i) {
            const int index = actors->findText(QString("Actor %1").arg(slot));
            if (!appeared && index >= 0) {
                actors->setCurrentIndex(index);
                const auto record = preview.selectedObjectRecord();
                appeared = record.size() >= 0x150 && u8(record,0x13d) && u32(record,0xe8) == quint32(body);
            }
            const int state = preview.property("sceneFocusedDialogueState").toInt();
            spoke |= state == 3 || state == 6 || state == 7;
            if (i % 20 == 0 && confirm->isVisible())
                confirm->click();
            else
                step->click();
        }
        QVERIFY2(appeared && spoke, qPrintable(status->text()));
        QVERIFY2(status->text().contains("Scene released") || status->text().contains("returned to the game")
                 || status->text().contains("requested a scene"), qPrintable(status->text()));
    }
    void theodricusBriefingMenu() {
        auto project = Project::fromRom(rom());
        project.loadSceneEvents();
        project.loadDialogues();
        const auto &scenes = *project.scenePrograms();
        const auto key = scenes.original().selectors().at(10);
        ScenePreview preview(project.rom());
        preview.show();
        preview.selectScene(scenes, key, SceneImages::backgrounds(project.rom(), scenes.resource(key), -1).mode,
                            *project.dialogues(), *project.sceneEvents());
        preview.selectEventLaunch(4, 50);
        auto *status = preview.findChild<QLabel *>("scenePlaybackStatus");
        auto *confirm = preview.findChild<QPushButton *>("panelConfirm");
        auto *down = preview.findChild<QPushButton *>("panelDown");
        auto *step = preview.findChild<QPushButton *>("sceneStep");
        QVERIFY(status && confirm && step && down);
        QTRY_VERIFY_WITH_TIMEOUT(!preview.property("scenePreparing").toBool(), 10000);
        int menus = 0, menuStart = -1;
        bool replayed = false, closing = false;
        for (int n = 0; n < 13000 && !preview.property("sceneStopped").toBool(); ++n) {
            const int word = preview.activeWord();
            if (word >= 1100 && word <= 1755 && menus == 1) replayed = true;
            if (word >= 2392) closing = true;
            // The scheduler waits after the menu input query at word 1948.
            // Map pan/zoom waits at word 1949 until A/B opens the briefing menu (796e557 retail 0x57).
            if (menuStart < 0 && menus < 2 && (menus == 0 || replayed) &&
                status->text().section('\n', 0, 0).endsWith("word 1949")) {
                menuStart = n;
                ++menus;
            }
            if (menuStart >= 0) {
                const int age = n - menuStart;
                if (age == 0) confirm->click();
                else if (menus == 2 && age == 42) {
                    QCOMPARE(preview.property("sceneBriefingMenuChoice").toInt(), 0);
                    down->click();
                    QCOMPARE(preview.property("sceneBriefingMenuChoice").toInt(), 1);
                } else if (age == 44) confirm->click();
                else step->click();
                if (age == 45) menuStart = -1;
            } else if (n % 20 == 0 && confirm->isVisible()) {
                confirm->click();
            } else {
                step->click();
            }
        }
        QVERIFY2(replayed && menus == 2 && closing, qPrintable(status->text()));
        QVERIFY2(status->text().contains("returned to the game") || status->text().contains("Scene released"),
                 qPrintable(status->text()));
    }
    void paulEntryAudio() {
        const auto path = qEnvironmentVariable("LORDLY_PAUL_ENTRY_RAM");
        if (path.isEmpty() || qEnvironmentVariableIsEmpty("LORDLY_TEST_ROM"))
            QSKIP("Selector 290 scene-entry RAM and its ROM required");
        QFile file(path);
        QVERIFY(file.open(QIODevice::ReadOnly));
        auto project = Project::fromRom(rom());
        auto document = SaveDocument::open(project.rom(), file.readAll(), 165);
        project.loadScenePrograms();
        project.loadDialogues();
        const auto &scenes = *project.scenePrograms();
        const auto key = scenes.original().selectors()[290];
        const auto &resource = scenes.original().entries()[key];
        ScenePreview preview(project.rom());
        preview.setSaveProvider([&] { return &document; });
        preview.selectScene(scenes, key, SceneImages::backgrounds(project.rom(), resource, -1).mode,
                            *project.dialogues());
        preview.show();
        auto step = preview.findChild<QPushButton *>("sceneStep");
        auto confirm = preview.findChild<QPushButton *>("panelConfirm");
        auto status = preview.findChild<QLabel *>("scenePlaybackStatus");
        QTRY_VERIFY_WITH_TIMEOUT(!preview.property("scenePreparing").toBool(), 15000);
        bool sawInitial = false, sawFinal = false, sawController = false;
        for (int n = 0; n < 6000 && !preview.property("sceneStopped").toBool(); ++n) {
            if (n % 20 == 0 && confirm->isVisible())
                confirm->click();
            else
                step->click();
            sawInitial |= status->text().contains("Volume envelope 24576. 30 updates remaining.");
            sawFinal |= status->text().contains("Volume envelope 15036. 0 updates remaining.");
            sawController |= status->text().contains("Channel 0 received controller 120.");
        }
        QVERIFY2(status->text().contains("18 active voices at scene entry."), qPrintable(status->text()));
        QVERIFY2(sawInitial && sawFinal, qPrintable(status->text()));
        QVERIFY2(sawController, qPrintable(status->text()));
        QVERIFY2(status->text().contains("Scene released") ||
                     status->text().contains("returned to the game"),
                 qPrintable(status->text()));
        QVERIFY(!status->text().contains("Sound gain 44"));
        qInfo().noquote()<<status->text();
    }
    void storyDecisionHandoff_data() {
        QTest::addColumn<int>("question");
        QTest::addColumn<bool>("second");
        QTest::addColumn<QString>("edit");
        QTest::addColumn<int>("reaction");
        const QString retail, swap = "swap answers", skip = "skip peace reaction";
        QTest::newRow("Wentinus orders") << 180 << false << retail << 181;
        QTest::newRow("Wentinus peace") << 180 << true << retail << 182;
        QTest::newRow("Keep Yes orders") << 180 << false << QString("yes") << 182;
        QTest::newRow("Keep Yes peace") << 180 << true << QString("yes") << 182;
        QTest::newRow("Keep No orders") << 180 << false << QString("no") << 181;
        QTest::newRow("Keep No peace") << 180 << true << QString("no") << 181;
        QTest::newRow("Campaign flag unknown") << 180 << false << QString("flag unknown") << -1;
        QTest::newRow("Campaign flag on") << 180 << false << QString("flag on") << 182;
        QTest::newRow("Campaign flag off") << 180 << true << QString("flag off") << 181;
        QTest::newRow("Wentinus edited orders") << 180 << false << swap << 182;
        QTest::newRow("Wentinus edited peace") << 180 << true << swap << 181;
        QTest::newRow("Only orders resolves") << 180 << false << skip << 181;
        QTest::newRow("Peace continues in gameplay") << 180 << true << skip << -1;
        QTest::newRow("Sheen accepts") << 159 << false << retail << 160;
        QTest::newRow("Sheen refuses") << 159 << true << retail << 161;
        QTest::newRow("Liedel accepts") << 121 << false << retail << 122;
        QTest::newRow("Liedel returns") << 121 << true << retail << 123;
        QTest::newRow("Let Paul leave") << 289 << false << retail << 291;
        QTest::newRow("Confront Paul") << 289 << true << retail << 290;
    }
    void storyDecisionHandoff() {
        QFETCH(int, question);
        QFETCH(bool, second);
        QFETCH(QString, edit);
        QFETCH(int, reaction);
        if (qEnvironmentVariableIsEmpty("LORDLY_TEST_ROM"))
            QSKIP("US Rev 0 ROM required");
        auto project = Project::fromRom(rom());
        project.loadSceneEvents();
        project.loadScenePrograms();
        project.loadDialogues();
        const auto &scenes = *project.scenePrograms();
        auto events = *project.sceneEvents();
        if (edit == "swap answers")
            events.editParameter(22, 562, "value", 1, scenes);
        if (edit.startsWith("flag "))
            events.setRetailGate(22,566,{{"mode","if"},{"condition",QJsonObject{{"type","flag"},{"flag",34},{"value",1}}},
                {"yes","yes"},{"no","no"}},scenes);
        if (edit == "yes" || edit == "no") {
            events.setRetailGate(22,566,{{"mode","keep"},{"outcome",edit}},scenes);
            const auto flow = EventFlow::read(project.rom(),events,scenes,22);
            const auto decisions = EventFlow::playerDecisions(flow,events.program(22),scenes,*project.dialogues(),
                events.flagEdits()["22"].toObject()["gates"].toObject(),22);
            const auto kept = std::find_if(decisions.cbegin(),decisions.cend(),[](const auto &d){return d.selector == 180;});
            QVERIFY(kept != decisions.cend() && kept->keptOutcome);
            QCOMPARE(kept->answers[0].destination, kept->answers[1].destination);
            QCOMPARE(kept->answers[0].effects, kept->answers[1].effects);
        }
        if (edit == "skip peace reaction")
            events.editParameter(22, 566, "destination", 606, scenes);
        const bool wentinus = question == 180;
        const bool liedel = question == 121;
        const bool paul = question == 289;
        ScenePreview preview(project.rom());
        preview.resize(1250, 950);
        preview.show();
        const auto key = scenes.original().selectors()[question];
        const auto &resource = scenes.original().entries()[key];
        preview.selectScene(scenes, key, SceneImages::backgrounds(project.rom(), resource, -1).mode,
                            *project.dialogues(), events);
        const QMap<int, QPair<int, int>> launches{{180,{22,544}}, {121,{16,394}}, {159,{20,202}}, {289,{35,158}}};
        const auto [row, request] = launches.value(question);
        preview.selectEventLaunch(row, request);
        if (edit.startsWith("flag ")) {
            const auto button = preview.findChild<QPushButton *>("sceneSampleFlags");
            QVERIFY(button && button->isVisible());
            if (edit != "flag unknown") {
                QTimer::singleShot(0,&preview,[&] {
                    auto dialog=qobject_cast<QDialog *>(QApplication::activeModalWidget());
                    if (!dialog) return;
                    auto sample=dialog->findChild<QComboBox *>("sampleFlag34");
                    if (sample) sample->setCurrentIndex(edit == "flag on" ? 2 : 1);
                    dialog->accept();
                });
                button->click();
            }
        }
        auto status = preview.findChild<QLabel *>("scenePlaybackStatus");
        auto confirm = preview.findChild<QPushButton *>("panelConfirm");
        auto step = preview.findChild<QPushButton *>("sceneStep");
        auto down = preview.findChild<QPushButton *>("panelDown");
        auto outcome = preview.findChild<QPushButton *>("sceneAnswerOutcome");
        QVERIFY(status && confirm && step && down && outcome);
        QTRY_VERIFY_WITH_TIMEOUT(!preview.property("scenePreparing").toBool(), 15000);
        int choices = 0;
        bool moved = false;
        for (int n = 0;
             n < 4000 && !preview.property("sceneStopped").toBool() && !outcome->isVisible(); ++n) {
            const int state = preview.property("sceneFocusedDialogueState").toInt();
            if (state == 7 && second && !moved) {
                down->click();
                moved = true;
            } else if (state == 7) {
                confirm->click();
                ++choices;
            } else if (n % 20 == 0 && confirm->isVisible()) {
                confirm->click();
                moved = false;
            } else {
                step->click();
                if (state != 7)
                    moved = false;
            }
        }
        QVERIFY2(choices > 0, qPrintable(status->text()));
        if (reaction < 0) {
            QVERIFY(!outcome->isVisible());
            QVERIFY2(status->text().contains(edit == "flag unknown" ? "Test story flags" : "more event or launch information"), qPrintable(status->text()));
            return;
        }
        QVERIFY2(outcome->isVisible(), qPrintable(status->text()));
        QVERIFY2(status->text().contains(QString("selector %1 ·").arg(reaction)),
                 qPrintable(status->text()));
        bool sawReactionPage = false;
        int briefingMenu = -1;
        for (int n = 0; n < 2200 && !preview.property("sceneStopped").toBool(); ++n) {
            const int state = preview.property("sceneFocusedDialogueState").toInt();
            if (n > 8 && (state == 3 || state == 6))
                sawReactionPage = true;
            // The map waits for A before the actual options panel exists.
            // Choose End only after the panel accepts input and its cursor moves.
            const int choice=preview.property("sceneBriefingMenuChoice").toInt();
            if (reaction==181 && choice>=0) {
                if (choice==0) down->click();
                else { briefingMenu=n; confirm->click(); }
            } else if (n % 20 == 0 && confirm->isVisible())
                confirm->click();
            else
                step->click();
        }
        QVERIFY2(sawReactionPage, qPrintable(status->text()));
        if (reaction == 181)
            QVERIFY2(briefingMenu >= 0, qPrintable(status->text()));
        QVERIFY2(preview.property("sceneStopped").toBool() &&
                     (status->text().contains("Scene released") ||
                      status->text().contains("returned to the game")),
                 qPrintable(status->text()));
        QString effects;
        QTimer::singleShot(0, &preview, [&] {
            if (auto dialog = qobject_cast<QMessageBox *>(QApplication::activeModalWidget())) {
                effects = dialog->text();
                dialog->accept();
            }
        });
        outcome->click();
        if (wentinus) {
            QVERIFY(effects.contains("Flag 119"));
            QVERIFY(effects.contains(reaction == 182 ? "scenario 21" : "Flag 19"));
        } else if (paul) {
            QVERIFY2(effects.contains("202"), qPrintable(effects));
            QCOMPARE(effects.contains("203"), reaction == 290);
            if (reaction == 290)
                QVERIFY2(status->text().contains("Sound gain 44"), qPrintable(status->text()));
        } else if (liedel) {
            if (reaction == 122)
                QVERIFY2(effects.contains("Recruit character"), qPrintable(effects));
            else
                QVERIFY2(effects.contains("Central Division", Qt::CaseInsensitive) || effects.contains("return", Qt::CaseInsensitive), qPrintable(effects));
        } else
            QVERIFY(effects.contains(reaction == 160 ? "Recruit character" : "Refuse Sheen"));
    }
    void openTownVisitFromCampaign_data() {
        QTest::addColumn<bool>("redirect");
        QTest::newRow("retail Mulsuk") << false;
        QTest::newRow("edited Jadd") << true;
    }
    void openTownVisitFromCampaign() {
        QFETCH(bool, redirect);
        auto project = Project::fromRom(rom());
        project.loadSceneEvents();
        if (redirect) {
            auto events = *project.sceneEvents();
            events.editParameter(4, 0xaa, "value", 3, *project.scenePrograms());
            events.editParameter(4, 0xb0, "value", 611, *project.scenePrograms());
            project.setSceneEvents(events.json());
        }
        QUndoStack undo;
        CampaignEditor campaign(&project, &undo, [] {});
        campaign.resize(1400, 900);
        campaign.show();
        campaign.selectEvent(4, 0xa8);
        QApplication::processEvents();
        auto tabs = campaign.findChild<QTabWidget *>("storylineTabs");
        QVERIFY(tabs);
        const auto buttons = tabs->currentWidget()->findChildren<QPushButton *>();
        auto play = std::find_if(buttons.cbegin(), buttons.cend(), [](const auto *button) {
            return button->isVisible() && button->text() == "Edit cutscene…";
        });
        QVERIFY(play != buttons.cend());
        (*play)->click();
        QCOMPARE(tabs->tabText(tabs->currentIndex()), QString("Cutscenes"));
        auto context = tabs->currentWidget()->findChild<QComboBox *>("sceneLaunchContext");
        QVERIFY(context);
        QCOMPARE(context->currentData().toString(), QString("event-director:4:b00B4:invocation:168:0"));
        const auto sceneList = tabs->currentWidget()->findChild<QListWidget *>("cutsceneScenes");
        QVERIFY(sceneList && sceneList->currentItem());
        const auto key = project.scenePrograms()->original().selectors().at(redirect ? 611 : 610);
        QCOMPARE(sceneList->currentItem()->data(Qt::UserRole).toUInt(), key);
        QCOMPARE(undo.count(), 0);
    }
    void openDecisionFromCampaign() {
        auto project = Project::fromRom(rom());
        QUndoStack undo;
        CampaignEditor campaign(&project, &undo, [] {});
        campaign.resize(1400, 900);
        campaign.show();
        campaign.selectEvent(22, 190);
        auto tabs = campaign.findChild<QTabWidget *>("storylineTabs");
        QVERIFY(tabs);
        auto decisions = tabs->currentWidget()->findChild<QPushButton *>("storyPlayerDecisions");
        QVERIFY(decisions && decisions->isVisible());
        QTimer::singleShot(0, [&] {
            auto dialog = qobject_cast<QDialog *>(QApplication::activeModalWidget());
            QVERIFY(dialog);
            QTimer::singleShot(5000, dialog, &QDialog::reject);
            auto version = dialog->findChild<QComboBox *>("decisionVersion");
            auto open = dialog->findChild<QPushButton *>("previewStoryDecision");
            QVERIFY(version && open);
            version->setCurrentIndex(3);
            open->click();
        });
        decisions->click();
        QCOMPARE(tabs->tabText(tabs->currentIndex()), QString("Cutscenes"));
        auto context = tabs->currentWidget()->findChild<QComboBox *>("sceneLaunchContext");
        QVERIFY(context);
        const auto &launches = SceneEvents::contexts();
        const auto launch = std::find_if(launches.cbegin(), launches.cend(), [&](const auto &c) {
            return c.id == context->currentData().toString();
        });
        QVERIFY2(launch != launches.cend(), qPrintable(context->currentText()));
        const auto &site = SceneEvents::site(launch->site);
        QCOMPARE(site.row, 22);
        QCOMPARE(site.offset, 544);
        QCOMPARE(undo.count(), 0);
        auto preview = tabs->currentWidget()->findChild<ScenePreview *>();
        QVERIFY(preview);
        preview->selectEventLaunch(22, 8); // An occurrence absent from the launch catalog.
        QCOMPARE(context->currentData().toString(), QString("event:22:8"));
        const int count = context->count();
        preview->selectEventLaunch(22, 8);
        QCOMPARE(context->count(), count);
        preview->selectEventLaunch(22, 544);
        QCOMPARE(context->currentData().toString(), launch->id);
    }
    void storyDecisionUsesSelectedEvent() {
        if (qEnvironmentVariableIsEmpty("LORDLY_TEST_ROM"))
            QSKIP("US Rev 0 ROM required");
        auto project = Project::fromRom(rom());
        project.loadScenePrograms();
        project.loadSceneEvents();
        auto &scenes = *project.scenePrograms();
        const auto &events = *project.sceneEvents();
        for (int selector : {171, 174, 177, 180}) {
            const auto directors = scenes.runtimeDirectors();
            auto plans = SceneLaunchPlan::choices(directors, events, selector);
            SceneLaunchPlan::addAnswerRoutes(plans, project.rom(), scenes, directors, events, selector);
            bool story = false, other = false;
            for (const auto &plan : plans) {
                if (plan.site.isEmpty())
                    continue;
                const int row = SceneEvents::site(plan.site).row;
                if (row == 22) {
                    story = true;
                    QVERIFY(plan.decision);
                    QCOMPARE(plan.decision->reaction(255).selector, selector + 2);
                    QCOMPARE(plan.decision->reaction(1).selector, selector + 1);
                }
                if (row == 66) {
                    other = true;
                    QVERIFY(!plan.decision);
                }
            }
            QVERIFY(story);
            QVERIFY(other);
        }
    }
    void hugoReportTips_data() {
        QTest::addColumn<bool>("upperRdram");
        QTest::newRow("retail capture") << false;
        QTest::newRow("report script in Expansion Pak RAM") << true;
    }
    void hugoReportTips() {
        const auto path = qEnvironmentVariable("LORDLY_REPORT_RAM");
        if (path.isEmpty())
            QSKIP("Requires the native RAM dump of the retail Hugo Report menu-open reference");
        QFile capture(path);
        QVERIFY(capture.open(QIODevice::ReadOnly));
        const auto game = rom();
        const auto programs = ScenePrograms::load(game);
        const auto &original = programs.original();
        const auto key = original.selectors()[0];
        QCOMPARE(programs.displayName(key), QString("Hugo's Report"));
        const auto bytes = original.entries()[key].program.encode();
        auto edited = original.entries()[key];
        auto help =
            std::find_if(edited.program.commands.begin(), edited.program.commands.end(),
                         [](const DirectorCommand &command) { return command.opcode == 0xae; });
        QVERIFY(help != edited.program.commands.end());
        help->operands[1] = 1;
        QCOMPARE(SceneImages::backgrounds(game, edited, -1).mode, 2);
        QCOMPARE(
            SceneImages::backgrounds(game, original.entries()[original.selectors()[1078]], -1).mode,
            0);
        auto input = capture.readAll();
        QFETCH(bool, upperRdram);
        if (upperRdram) {
            QCOMPARE(input.size(), 0x400000);
            const auto originalScript = input.mid(u32(input, 0x22a958) & 0x1fffffff, bytes.size());
            input.append(QByteArray(0x400000, 0));
            input.replace(0x500000, originalScript.size(), originalScript);
            put32(input, 0x22a958, 0x80500000u);
        }
        const auto save = SaveDocument::open(game, input);
        const auto &ram = save.memory();
        QCOMPARE(u32(ram, 0x22a950), 30u);
        QCOMPARE(ram.mid(u32(ram, 0x22a958) & 0x1fffffff, bytes.size()), bytes);
        QCOMPARE(u8(ram, 0x193686) & 2, 0);
        ScenePreview preview(game);
        preview.setSaveProvider([&] { return &save; });
        preview.selectScene(programs, key, 2);
        auto click = [&](const char *name) {
            auto b = preview.findChild<QPushButton *>(name);
            QVERIFY(b && b->isEnabled());
            b->click();
        };
        for (int n = 0; n < 250; ++n) {
            if (n == 22 || n == 29 || (n >= 90 && n < 138 && !(n % 2)))
                click("panelDown");
            else if (n == 45 || n == 152 || n == 197)
                click("panelConfirm");
            else if (n == 218)
                click("panelCancel");
            else
                click("sceneStep");
            QVERIFY2(!preview.property("sceneStopped").toBool(),
                     qPrintable(preview.findChild<QLabel *>("scenePlaybackStatus")->text()));
            if (n == 180)
                QVERIFY(preview.commandTimes().contains(524)); // detail page is waiting for input
        }
        QVERIFY(preview.commandTimes().contains(539)); // Back rebuilds the list
    }
    void zemioBriefingVisit() {
        auto project = Project::fromRom(rom());
        project.loadScenePrograms();
        project.loadSceneEvents();
        project.loadDialogues();
        const auto key = project.scenePrograms()->original().selectors()[1493];
        QUndoStack undo;
        CutsceneEditor editor(project.rom(), nullptr, &project, &undo);
        editor.show();
        auto catalog = editor.findChild<QListWidget *>("cutsceneScenes");
        QTRY_VERIFY_WITH_TIMEOUT(catalog && catalog->count() > 1000, 10000);
        for (int i = 0; i < catalog->count(); ++i)
            if (catalog->item(i)->data(Qt::UserRole).toUInt() == key) {
                catalog->setCurrentRow(i);
                break;
            }
        auto playback = editor.findChild<ScenePreview *>();
        QVERIFY(playback);
        ScenePreview &preview = *playback;
        for (auto pages : editor.findChildren<QTabWidget *>())
            if (pages->indexOf(playback) >= 0) pages->setCurrentWidget(playback);
        QVERIFY(preview.isVisible());
        QCOMPARE(preview.playbackAssetId(), QString("rom-director:01FBDA40"));
        QFile inputs(QFINDTESTDATA("fixtures/zemio-briefing-inputs.json"));
        QVERIFY(inputs.open(QIODevice::ReadOnly));
        preview.importPlaybackInputs(inputs.readAll());
        auto step = preview.findChild<QPushButton *>("sceneStep");
        auto confirm = preview.findChild<QPushButton *>("panelConfirm");
        auto down = preview.findChild<QPushButton *>("panelDown");
        auto objects = preview.findChild<QComboBox *>("sceneLiveActors");
        auto status = preview.findChild<QLabel *>("scenePlaybackStatus");
        QVERIFY(step && confirm && down && objects && status);
        QTRY_VERIFY_WITH_TIMEOUT(!preview.property("scenePreparing").toBool(), 15000);

        // Project64 observed these three slots in both rooms immediately after 0xC2.
        auto checkRoom = [&] {
            QVector<int> slotsSeen;
            for (int i = 0; i < objects->count(); ++i) {
                if (objects->itemData(i, Qt::UserRole + 1).toInt() != int(SceneObjectKind::Actor))
                    continue;
                objects->setCurrentIndex(i);
                const auto record = preview.selectedObjectRecord();
                const int slot = objects->itemData(i).toInt();
                slotsSeen << slot;
                QCOMPARE(record.size(), 336);
                if (slot == 5) {
                    QCOMPARE(u32(record, 0xe8), 81u);
                    QCOMPARE(u32(record, 0xec), 81u);
                    QCOMPARE(u16(record, 0x138), 13);
                    QCOMPARE(u8(record, 0x146), 0);
                    QCOMPARE(u8(record, 0x147), 0); // visiting Magnus, roster row zero
                    QCOMPARE(u8(record, 0x149), 0); // first component
                } else {
                    QCOMPARE(u32(record, 0xe8), slot == 0 ? 42u : 45u);
                    QCOMPARE(u8(record, 0x147), 255);
                }
            }
            QCOMPARE(slotsSeen, QVector<int>({0, 1, 5}));
        };

        // Advance ordinary dialogue, then operate the same two choice panels as the game.
        auto advanceUntil = [&](auto reached, bool advanceDialogue = true) {
            for (int n = 0; n < 3000 && !preview.property("sceneStopped").toBool(); ++n) {
                if (reached()) return true;
                if (advanceDialogue && n % 45 == 0 && confirm->isVisible() && confirm->isEnabled()) confirm->click();
                else step->click();
            }
            return reached();
        };
        auto observed = [&](int word) { return preview.commandTimes().contains(word); };
        auto choicePanel = [&] {
            return observed(1098) && preview.activeWord() >= 1114 && preview.activeWord() <= 1141;
        };
        auto settlePanel = [&] { for (int i = 0; i < 40; ++i) step->click(); };
        QVERIFY2(advanceUntil([&] { return observed(108); }), qPrintable(status->text()));
        checkRoom();
        QVERIFY2(advanceUntil([&] { return observed(1098); }), qPrintable(status->text()));
        settlePanel();
        confirm->click(); // Repeat, then Yes
        QVERIFY2(advanceUntil([&] { return observed(1119); }, false), qPrintable(status->text()));
        settlePanel();
        confirm->click();
        QVERIFY2(advanceUntil([&] { return preview.activeWord() >= 294 && preview.activeWord() < 400; }),
                 qPrintable(status->text()));
        QVERIFY(!observed(1305));
        QVERIFY2(advanceUntil(choicePanel), qPrintable(status->text()));
        settlePanel();
        down->click(); // End, then Yes
        step->click();
        confirm->click();
        QVERIFY2(advanceUntil([&] { return observed(1128); }, false), qPrintable(status->text()));
        settlePanel();
        confirm->click();
        QVERIFY2(advanceUntil([&] { return observed(1305); }, false), qPrintable(status->text()));
        checkRoom();
        QVERIFY2(advanceUntil([&] { return preview.property("sceneStopped").toBool(); }), qPrintable(status->text()));
        QVERIFY2(observed(1374) && status->text().contains("released", Qt::CaseInsensitive), qPrintable(status->text()));
    }
    void briefingTimeline() {
        try {
            auto project = Project::fromRom(rom());
            project.loadScenePrograms();
            auto programs = *project.scenePrograms();
            const SceneId scene(0x01fbda40 - 0x594284);
            auto source = programs.program(scene);
            int command = -1;
            for (int i = 0; i < source.commands.size(); ++i)
                if (source.commands[i].opcode == 0xc2) { command = i; break; }
            QVERIFY(command >= 0);
            QCOMPARE(source.commands[command].operands, QVector<quint32>({5, 13}));
            source.commands[command].operands = {0x12340005, 0xabcd000d};
            const auto before = source.encode();
            programs.replace(scene, before);
            project.setScenePrograms(programs.json());
            QUndoStack undo;
            CutsceneEditor editor(project.rom(), nullptr, &project, &undo);
            editor.resize(1400, 850);
            editor.show();
            auto scenes = editor.findChild<QListWidget *>("cutsceneScenes");
            QTRY_VERIFY_WITH_TIMEOUT(scenes->count() > 1000, 10000);
            for (int i = 0; i < scenes->count(); ++i)
                if (scenes->item(i)->data(Qt::UserRole).toUInt() == scene.nativeKey) {
                    scenes->setCurrentRow(i); break;
                }
            auto timeline = editor.findChild<SceneTimeline *>();
            auto actions = editor.findChild<SceneActionEditor *>();
            QGraphicsItem *clip = nullptr;
            bool actorLane = false;
            for (auto item : timeline->scene()->items()) {
                if (item->toolTip() == "Actor 5" || item->toolTip().endsWith(" (Actor 5)")) actorLane = true;
                if (item->data(0).toInt() == command && item->toolTip().startsWith("Start briefing actors"))
                    clip = item;
            }
            QVERIFY(actorLane);
            QVERIFY(clip);
            timeline->centerOn(clip);
            QTest::mouseClick(timeline->viewport(), Qt::LeftButton, Qt::NoModifier,
                              timeline->mapFromScene(clip->sceneBoundingRect().center()));
            auto anchor = actions->findChild<QLineEdit *>("sceneActionField0");
            auto pose = actions->findChild<QLineEdit *>("sceneActionField1");
            QVERIFY(anchor && pose);
            QCOMPARE(anchor->accessibleName(), QString("Anchor actor slot"));
            QCOMPARE(anchor->text(), QString("5"));
            QCOMPARE(pose->text(), QString("13"));
            anchor->setText("3");
            auto expected = before;
            put32(expected, 4 * (source.commands[command].word + 1), 0x12340003);
            QCOMPARE(project.scenePrograms()->program(scene).source, expected);
            undo.undo();
            QCOMPARE(project.scenePrograms()->program(scene).source, before);
            undo.redo();
            QCOMPARE(project.scenePrograms()->program(scene).source, expected);
            const auto path = qEnvironmentVariable("LORDLY_TEST_ROM");
            const auto tools = qEnvironmentVariable("LORDLY_N64_TOOLCHAIN");
            if (tools.isEmpty()) QSKIP("N64 toolchain is required for the briefing export");
            QTemporaryDir work;
            project.saveFolder(work.filePath("project"));
            auto restored = Project::fromRom(project.rom());
            restored.applyManifest(Project::readProject(work.filePath("project")));
            QCOMPARE(restored.scenePrograms()->program(scene).source, expected);
            const auto built = rebuild(restored, tools, work.filePath("compile"));
            QTemporaryDir output(QFileInfo(path).absolutePath() + "/Test ROMs/native-briefing-XXXXXX");
            QVERIFY(output.isValid());
            output.setAutoRemove(false);
            const auto destination = output.filePath(QFileInfo(path).fileName());
            exportRom(restored, built, destination);
            auto reopened = Project::fromRom(Rom::open(destination));
            reopened.loadScenePrograms();
            const auto &directors = reopened.scenePrograms()->original();
            const auto selectors = programs.resource(scene).selectors;
            QVERIFY(!selectors.isEmpty());
            for (int selector : selectors)
                QCOMPARE(directors.entries()[directors.selectors()[selector]].program.source, expected);
            reopened.scenePrograms()->validateReferences(reopened.rom());
            const auto placement = SceneProgramResources::placement(reopened.rom());
            QVERIFY(placement && quint64(placement->offset) + placement->allocation <= quint64(reopened.rom().bytes().size()));
            auto checksum = reopened.rom().bytes();
            Rom::updateChecksum(checksum);
            QCOMPARE(checksum, reopened.rom().bytes());
            QVERIFY(Rom::open(path).bytes() == project.rom().bytes());
            qInfo().noquote() << "Briefing export:" << destination;
        } catch (const std::exception &e) {
            QFAIL(e.what());
        }
    }
    void keyVisibility(){
        QWidget host;auto layout=new QVBoxLayout(&host);auto picker=new SceneKeyPicker(rom());
        layout->addWidget(picker,1);layout->addWidget(picker->auditionWidget());host.resize(650,850);host.show();
        auto banks=picker->findChild<QComboBox *>("sceneKeyBank"),kind=picker->findChild<QComboBox *>("sceneKeyKind"),variants=picker->findChild<QComboBox *>("sceneKeyAppearance");
        auto grid=picker->findChild<QListWidget *>("sceneKeyGrid");auto image=picker->auditionWidget()->findChild<QLabel *>("sceneKeyPreviewImage");
        for(int bank=1;bank<=ActorArt::bankCount(rom());++bank){banks->setCurrentIndex(banks->findData(bank));QVERIFY2(variants->count()>0,qPrintable(QString("Bank %1 appearances missing").arg(bank)));QCOMPARE(grid->count(),ActorArt::load(rom(),bank).selections().size());}
        for(int mode:{0,1}){
            kind->setCurrentIndex(mode);banks->setCurrentIndex(banks->findData(7));QCOMPARE(variants->currentData().toInt(),1);
            int checked=0;for(int row=0;row<grid->count();++row){auto item=grid->item(row);const int key=item->data(Qt::UserRole+1).toInt();if(key<401||key>408)continue;
                QVERIFY2(!item->icon().isNull(),qPrintable(item->text()));grid->setCurrentRow(row);QVERIFY(!image->pixmap().isNull());++checked;
            }QCOMPARE(checked,8);
            // Source pose 401 has four distinct frames. Real timer/VM playback must change visible pixels.
            for(int row=0;row<grid->count();++row)if(grid->item(row)->data(Qt::UserRole+1).toInt()==401)grid->setCurrentRow(row);
            const auto first=image->pixmap().toImage();QTRY_VERIFY_WITH_TIMEOUT(!image->pixmap().isNull()&&image->pixmap().toImage()!=first,2000);
            variants->setCurrentIndex(variants->findData(0));
            for(int row=0;row<grid->count();++row)if(grid->item(row)->data(Qt::UserRole+1).toInt()==401){QVERIFY(grid->item(row)->text().contains("Empty appearance"));QVERIFY(grid->item(row)->icon().isNull());}
        }
        // Original scene "Hugo assigns Magnus and Dio..." creates Dio in bank3 / appearance6.
        auto programs=ScenePrograms::load(rom());QVector<quint32> dio;
        for(auto id:programs.scenes())if(programs.displayName(id)=="Hugo assigns Magnus and Dio to clear Theodricus Mine")for(auto c:programs.program(id).commands)if(c.opcode==0x14&&c.operands[1]==3&&c.operands[8]==6){dio=c.operands;break;}
        QVERIFY(!dio.isEmpty());kind->setCurrentIndex(0);banks->setCurrentIndex(banks->findData(dio[1]));QVERIFY(variants->count()>6);
        variants->setCurrentIndex(variants->findData(dio[8]));
        int row=-1;for(int i=0;i<grid->count();++i)if(grid->item(i)->data(Qt::UserRole+1).toUInt()==dio[2]&&grid->item(i)->data(Qt::UserRole+2).toUInt()==dio[3])row=i;
        QVERIFY(row>=0);grid->setCurrentRow(row);QVERIFY(!image->pixmap().isNull());QCOMPARE(picker->selectedKey()[4],6);
        QVERIFY(host.grab().save("scene-key-dio.png"));
        banks->setCurrentIndex(banks->findData(7));for(int i=0;i<grid->count();++i)if(grid->item(i)->data(Qt::UserRole+1).toInt()==401){grid->setCurrentRow(i);grid->scrollToItem(grid->item(i),QAbstractItemView::PositionAtTop);break;}
        QTest::qWait(100);QVERIFY(host.grab().save("scene-key-bank7.png"));
    }
    void initTestCase(){if(qEnvironmentVariable("LORDLY_TEST_ROM").isEmpty())QSKIP("Pinned private ROM required");QFontDatabase::addApplicationFont(QDir(qEnvironmentVariable("WINDIR")).filePath("Fonts/segoeui.ttf"));applyEditorTheme(*qApp);}
    void reportedPlaybackAndLayout(){
        auto project=Project::fromRom(rom());project.loadScenePrograms();project.loadSceneEvents();
        QUndoStack undo;CutsceneEditor editor(project.rom(),nullptr,&project,&undo);editor.resize(1280,850);editor.show();
        auto list=editor.findChild<QListWidget *>("cutsceneScenes");QTRY_VERIFY_WITH_TIMEOUT(list->count()>1000,10000);
        for(int i=0;i<list->count();++i)if(list->item(i)->data(Qt::UserRole).toUInt()==0x19aa5b6)list->setCurrentRow(i);
        auto preview=editor.findChild<ScenePreview *>();auto status=preview->findChild<QLabel *>("scenePlaybackStatus");
        auto play=preview->findChild<QPushButton *>("scenePlay");play->click();
        QTRY_VERIFY2_WITH_TIMEOUT(preview->property("sceneTick").toInt()>3,qPrintable(status->text()),5000);play->setChecked(false);
        preview->seekToUpdate(220);QTRY_VERIFY2_WITH_TIMEOUT(preview->property("sceneTick").toInt()>=220||preview->property("sceneStopped").toBool(),qPrintable(status->text()),20000);
        QVERIFY2(!preview->property("sceneStopped").toBool(),qPrintable(status->text()));
        auto canvas=preview->findChild<QGraphicsView *>("sceneCanvas");QVERIFY(canvas);
        auto timeline=editor.findChild<SceneTimeline *>();
        for(const auto size:{QSize(1024,768),QSize(1280,850),QSize(1600,1050)}){
            editor.resize(size);QTest::qWait(100);
            QCOMPARE(editor.size(),size);
            for(auto widget : QList<QWidget *>{canvas,timeline,editor.findChild<QPushButton *>("sceneAddCast"),editor.findChild<QPushButton *>("sceneMove")}) {
                QVERIFY(widget->isVisible());
                QVERIFY2(editor.rect().contains(QRect(widget->mapTo(&editor,QPoint()),widget->size())),qPrintable(widget->objectName()));
            }
            const auto stage=canvas->mapTo(&editor,canvas->rect().bottomLeft()).y();
            QVERIFY(timeline->mapTo(&editor,QPoint()).y()>stage);
            QVERIFY(canvas->transform().m11()>=1);
            QVERIFY(editor.grab().save(QString("stage-%1.png").arg(size.width())));
        }
        QTest::mouseClick(editor.findChild<QPushButton *>("sceneOpenSetup"),Qt::LeftButton);
        QVERIFY(status->isVisible());
        auto details=qobject_cast<QDialog *>(QApplication::activeModalWidget());
        QVERIFY(details);details->reject();
        preview->seekToUpdate(6000);QTRY_VERIFY2_WITH_TIMEOUT(preview->property("sceneTick").toInt()>=6000||preview->property("sceneStopped").toBool(),qPrintable(status->text()),90000);
        QVERIFY2(status->text().contains("Scene released"),qPrintable(status->text()));
    }
    void keyFrameCounts(){
        SceneKeyPicker picker(rom());picker.show();const auto art=ActorArt::load(rom(),1);
        auto grid=picker.findChild<QListWidget *>("sceneKeyGrid");auto kind=picker.findChild<QComboBox *>("sceneKeyKind");
        for(int mode:{0,1}){kind->setCurrentIndex(mode);int checked=0;
            for(int i=0;i<grid->count();++i){auto item=grid->item(i);const int state=item->data(Qt::UserRole).toInt();QSet<int> expected;bool simple=true;
                for(int record=0;record<1024;++record){const auto r=art.poseRecord(state,record);if(r.opcode==0||r.opcode==4)break;if(r.opcode==5||r.opcode==22){simple=false;break;}if(r.opcode==1||r.opcode==21)expected<<u8(r.operands,0)+(r.opcode==21?256*u8(r.operands,1):0);}
                if(simple&&!expected.isEmpty()){QCOMPARE(item->data(Qt::UserRole+3).toInt(),expected.size());QVERIFY(item->text().contains(QString::number(expected.size())+" frame"));++checked;}
            }QVERIFY(checked>=8);
        }
    }
    void originalYawSetter(){
        SceneActors actors(rom(),0,0);int value=0;const QVector<int> actorSlots{0,1,27};QJsonArray initial,indices,cases;
        for(int slot:actorSlots){actors.service(0x14,{quint32(slot),30,0,0,0,0,0,0,0},value);initial<<QString::fromLatin1(actors.actor(slot)->record().toHex());indices<<slot;}
        for(quint32 selector:{0xffffffffU,1U,26U,0x10001U,0x7fffU})for(int angle:{-50000,200000,125})cases<<QJsonObject{{"selector",double(selector)},{"degrees",double(float(angle)/1000.f)},{"word",angle}};
        QTemporaryDir work;QFile input(work.filePath("input.json"));QVERIFY(input.open(QIODevice::WriteOnly));input.write(QJsonDocument(QJsonObject{{"slots",indices},{"initial",initial},{"cases",cases}}).toJson());input.close();
        QProcess process;process.start("node",{QFINDTESTDATA("actor-yaw-mips.cjs"),qEnvironmentVariable("LORDLY_TEST_ROM"),input.fileName(),work.filePath("result.json")});QVERIFY(process.waitForFinished(30000));QVERIFY2(process.exitCode()==0,process.readAllStandardError().constData());
        QFile output(work.filePath("result.json"));QVERIFY(output.open(QIODevice::ReadOnly));
        for(const auto &v:QJsonDocument::fromJson(output.readAll()).object()["cases"].toArray()){
            auto candidate=actors;const auto c=v.toObject();candidate.service(0x22,{quint32(c["selector"].toInteger()),0x7fffffffU,quint32(c["word"].toInt()),0x80000000U},value);
            for(int i=0;i<actorSlots.size();++i)QCOMPARE(candidate.actor(actorSlots[i])->record(),QByteArray::fromHex(c["records"].toArray()[i].toString().toLatin1()));
        }
    }
    void authoringAndUndo(){
        auto project=Project::fromRom(rom());project.loadScenePrograms();project.loadSceneEvents();
        QUndoStack undo;CutsceneEditor editor(project.rom(),nullptr,&project,&undo);
        editor.resize(1280,850);editor.show();
        auto scenes=editor.findChild<QListWidget *>("cutsceneScenes");QVERIFY(scenes);
        QTRY_VERIFY_WITH_TIMEOUT(scenes->count()>1000,10000);
        QTimer::singleShot(0,&editor,[&]{
            auto dialog=editor.findChild<QDialog *>("sceneCreateDialog");QVERIFY(dialog);
            dialog->findChild<QLineEdit *>("newSceneName")->setText("Workspace test");
            QTest::mouseClick(dialog->findChild<QDialogButtonBox *>()->button(QDialogButtonBox::Ok),Qt::LeftButton);
        });
        QTest::mouseClick(editor.findChild<QPushButton *>("sceneCreate"),Qt::LeftButton);
        const auto id=SceneId::authored(scenes->currentItem()->data(Qt::UserRole+1).toString());
        QVERIFY(id);const auto baseline=project.scenePrograms()->program(id).source;
        const auto initialIndex=undo.index();
        auto pages=editor.findChild<QTabWidget *>("cutsceneDetailPages");QVERIFY(pages);
        QCOMPARE(pages->currentWidget()->objectName(),"cutsceneWorkspace");
        auto preview=editor.findChild<ScenePreview *>();QVERIFY(preview);
        QTRY_COMPARE(preview->property("sceneTick").toInt(),1);
        preview->seekToUpdate(0);  // Adding at the opening must use the scene's actual camera.
        auto actions=editor.findChild<SceneActionEditor *>();QVERIFY(actions);
        auto canvas=preview->findChild<QGraphicsView *>("sceneCanvas");QVERIFY(canvas);
        auto picker=editor.findChild<SceneKeyPicker *>();QVERIFY(picker);
        auto add=editor.findChild<QPushButton *>("sceneAddCast");
        auto use=editor.findChild<QPushButton *>("sceneUseSelectedKey");
        auto dialog=editor.findChild<QDialog *>("sceneArtworkDialog");
        QTest::mouseClick(add,Qt::LeftButton);QVERIFY(dialog->isVisible());
        auto gallery=picker->findChild<QListWidget *>("sceneArtworkGallery");
        QVERIFY(gallery->isVisible());
        auto dioTile=[&]() -> QListWidgetItem * {
            for(int i=0;i<gallery->count();++i) {
                auto item=gallery->item(i);
                if(item->data(Qt::UserRole).toInt()==3 && item->data(Qt::UserRole+1).toInt()==6)return item;
            }
            return nullptr;
        };
        QTRY_VERIFY_WITH_TIMEOUT(dioTile(),10000);
        gallery->scrollToItem(dioTile());
        QTest::mouseClick(gallery->viewport(),Qt::LeftButton,Qt::NoModifier,gallery->visualItemRect(dioTile()).center());
        QCOMPARE(picker->selectedKey()[1],3);QCOMPARE(picker->selectedKey()[4],6);
        QVERIFY(dialog->grab().save("cast-gallery.png"));
        auto artPages=picker->findChild<QTabWidget *>("sceneArtworkPages");
        QTest::mouseClick(artPages->tabBar(),Qt::LeftButton,Qt::NoModifier,artPages->tabBar()->tabRect(1).center());
        auto grid=picker->findChild<QListWidget *>("sceneKeyGrid");
        QCOMPARE(grid->count(),ActorArt::load(rom(),3).selections().size());
        QTest::mouseClick(grid->viewport(),Qt::LeftButton,Qt::NoModifier,grid->visualItemRect(grid->item(0)).center());
        QVERIFY(use->isEnabled());
        QVERIFY(dialog->grab().save("cast-artwork.png"));
        QTest::mouseClick(dialog->findChild<QDialogButtonBox *>()->button(QDialogButtonBox::Cancel),Qt::LeftButton);
        QTest::mouseClick(canvas->viewport(),Qt::LeftButton,Qt::NoModifier,canvas->mapFromScene(QPointF(160,120)));
        QCOMPARE(undo.index(),initialIndex);
        QTest::mouseClick(add,Qt::LeftButton);QTest::mouseClick(use,Qt::LeftButton);
        auto cancel=preview->findChild<QPushButton *>("sceneCancelPosition");QVERIFY(cancel->isVisible());
        QTest::mouseClick(canvas->viewport(),Qt::LeftButton,Qt::NoModifier,QPoint(1,1));
        QVERIFY(preview->findChild<QLabel *>("scenePlacementHelp")->text().contains("inside the scene"));
        QCOMPARE(undo.index(),initialIndex);
        QTest::mouseClick(cancel,Qt::LeftButton);QVERIFY(!cancel->isVisible());
        preview->seekToUpdate(0);
        QTest::mouseClick(add,Qt::LeftButton);QTest::mouseClick(use,Qt::LeftButton);
        QSignalSpy placed(preview,&ScenePreview::assetPlaced);
        QTest::mouseClick(canvas->viewport(),Qt::LeftButton,Qt::NoModifier,canvas->mapFromScene(QPointF(110,140)));
        QCOMPARE(placed.count(),1);QCOMPARE(placed.first()[5].toInt(),6);
        QCOMPARE(undo.index(),initialIndex+1);
        bool dio=false;for(auto c:project.scenePrograms()->program(id).commands)if(c.opcode==0x14&&c.operands[1]==3){QCOMPARE(c.operands[8],6U);dio=true;}QVERIFY(dio);
        auto placedActions=SceneActions::inspect(project.scenePrograms()->program(id));
        QVERIFY(std::any_of(placedActions.begin(),placedActions.end(),[](const auto &a){return a.name=="Create Actor";}));
        QTRY_VERIFY_WITH_TIMEOUT(!preview->selectedObjectRecord().isEmpty(),5000);
        QVERIFY2(QLineF(preview->selectedOrigin(),QPointF(110,140)).length()<2,"First placement must appear at the clicked point");
        auto progress=editor.findChild<QSpinBox *>("scenePosition");
        progress->setValue(12);
        QTRY_COMPARE_WITH_TIMEOUT(preview->property("sceneTick").toInt(),12,5000);
        const auto record=preview->selectedObjectRecord();
        auto reposition=editor.findChild<QPushButton *>("sceneReposition");QVERIFY(reposition->isEnabled());
        QTest::mouseClick(reposition,Qt::LeftButton);
        QTest::mouseClick(canvas->viewport(),Qt::LeftButton,Qt::NoModifier,canvas->mapFromScene(QPointF(140,140)));
        QTRY_VERIFY_WITH_TIMEOUT(!preview->selectedObjectRecord().isEmpty() && u32(preview->selectedObjectRecord(),0x11c)!=u32(record,0x11c),5000);
        QVERIFY2(QLineF(preview->selectedOrigin(),QPointF(140,140)).length()<2,"Reposition must show the clicked origin");
        QCOMPARE(undo.index(),initialIndex+2);
        progress->setValue(22);
        QTRY_COMPARE_WITH_TIMEOUT(preview->property("sceneTick").toInt(),22,5000);
        const auto beforeMove=project.scenePrograms()->program(id).source;
        QTest::mouseClick(editor.findChild<QPushButton *>("sceneMove"),Qt::LeftButton);
        editor.findChild<QSpinBox *>("sceneMoveDuration")->setValue(12);
        QVERIFY(editor.findChild<QCheckBox *>("sceneMoveWait")->isChecked());
        QTest::mouseClick(editor.findChild<QPushButton *>("sceneChooseDestination"),Qt::LeftButton);
        QTest::mouseMove(canvas->viewport(),canvas->mapFromScene(QPointF(207,140)));
        QVERIFY(editor.grab().save("choose-destination.png"));
        QTest::mouseClick(canvas->viewport(),Qt::LeftButton,Qt::NoModifier,canvas->mapFromScene(QPointF(207,140)));
        QCOMPARE(undo.index(),initialIndex+3);
        bool moved=false;quint32 dest=0;
        for(const auto &c:project.scenePrograms()->program(id).commands)
            if(c.opcode==7 && c.operands[0]==0 && c.operands[5]==12){moved=true;dest=c.operands[3];}
        QVERIFY(moved);
        auto stepButton=preview->findChild<QPushButton *>("sceneStep");
        QTRY_COMPARE_WITH_TIMEOUT(preview->property("sceneTick").toInt(),22,5000);
        const auto startX=std::bit_cast<float>(u32(preview->selectedObjectRecord(),0x11c));
        for(int i=0;i<5;++i) QTest::mouseClick(stepButton,Qt::LeftButton);
        const auto midX=std::bit_cast<float>(u32(preview->selectedObjectRecord(),0x11c));
        for(int i=0;i<10;++i) QTest::mouseClick(stepButton,Qt::LeftButton);
        const auto endX=std::bit_cast<float>(u32(preview->selectedObjectRecord(),0x11c));
        QVERIFY2(QLineF(preview->selectedOrigin(),QPointF(207,140)).length()<2,"Movement must reach the clicked destination");
        QVERIFY(std::abs(endX-float(qint32(dest))/1000.f)<0.1);
        QVERIFY(std::abs(endX-midX)<std::abs(endX-startX));QVERIFY(midX!=endX);
        const auto gameFolder=qEnvironmentVariable("LORDLY_STAGE_GAME_FIXTURE");
        if (!gameFolder.isEmpty()) {
            auto game=Project::fromRom(rom());game.applyManifest(project.manifest());
            auto events=*game.sceneEvents();
            const auto program=game.scenePrograms()->program(id);
            const auto selector=game.scenePrograms()->resource(id).selectors.first();
            QJsonObject rule{{"id","stage-movement"},{"name","Stage movement"},{"group",1},{"target",2},
                {"nodes",QJsonArray{QJsonObject{{"type","scene"},{"scene",selector}}}}};
            events.setTrees(4,{rule},*game.scenePrograms());
            game.setSceneEvents(events.json());
            QDir().mkpath(gameFolder);QDir out(gameFolder);
            game.saveFolder(out.filePath("project"));
            auto reopened=Project::fromRom(rom());reopened.applyManifest(Project::readProject(out.filePath("project")));
            QCOMPARE(reopened.scenePrograms()->program(id).source,program.source);
            const auto filename=out.filePath("Ogre Battle 64 - Person of Lordly Caliber (USA).z64");
            exportRom(reopened,rebuild(reopened,qEnvironmentVariable("LORDLY_N64_TOOLCHAIN"),out.filePath("build")),filename);
            auto decoded=ScenePrograms::load(Rom::open(filename));
            QCOMPARE(decoded.program(id).source,program.source);
        }
        undo.undo();QCOMPARE(project.scenePrograms()->program(id).source,beforeMove);undo.redo();
        preview->seekToUpdate(0);QTRY_COMPARE_WITH_TIMEOUT(preview->property("sceneTick").toInt(),0,5000);
        actions->addAtPlayhead(SceneActions::SetStoryFlag);
        QVERIFY(needsSceneLogic(project));QVERIFY(project.scenePrograms()->program(id).source!=baseline);
        auto flags=actions->findChild<QComboBox *>("sceneStoryFlag");QVERIFY(flags);
        auto state=actions->findChild<QComboBox *>("sceneStoryFlagState");QVERIFY(state);
        state->setCurrentIndex(state->findData(0));
        const auto edited=project.scenePrograms()->program(id).source;
        auto actual=SceneActions::inspect(project.scenePrograms()->program(id));
        QVERIFY(std::any_of(actual.begin(),actual.end(),[](const auto &a){return a.name=="Set story flag";}));
        QTemporaryDir folder;project.saveFolder(folder.path());
        auto reopened=Project::fromRom(rom());reopened.applyManifest(Project::readProject(folder.path()));
        QCOMPARE(reopened.scenePrograms()->program(id).source,edited);
        while(undo.index()>initialIndex)undo.undo();QCOMPARE(project.scenePrograms()->program(id).source,baseline);
        while(undo.canRedo())undo.redo();QCOMPARE(project.scenePrograms()->program(id).source,edited);
        preview->seekToUpdate(3);QTRY_COMPARE_WITH_TIMEOUT(preview->property("sceneTick").toInt(),3,5000);
        QVERIFY(editor.grab().save("scene-workspace.png"));
        QTest::mouseClick(add,Qt::LeftButton);QTest::mouseClick(use,Qt::LeftButton);
        QTest::mouseClick(canvas->viewport(),Qt::LeftButton,Qt::NoModifier,canvas->mapFromScene(QPointF(185,142)));
        QTRY_COMPARE(preview->selectedObject().slot,1);
        QTRY_VERIFY(!preview->selectedObjectRecord().isEmpty());
        auto cast=editor.findChild<QComboBox *>("sceneLiveActors");
        QCOMPARE(cast->currentData().toInt(),1);
        QTest::mouseClick(editor.findChild<QPushButton *>("sceneAnimate"),Qt::LeftButton);
        QVERIFY(dialog->isVisible());
        QCOMPARE(picker->selectedKey()[1],3);
        QCOMPARE(picker->selectedKey()[4],6);
        QTest::mouseClick(dialog->findChild<QDialogButtonBox *>()->button(QDialogButtonBox::Cancel),Qt::LeftButton);
        undo.undo();QCOMPARE(project.scenePrograms()->program(id).source,edited);
    }
    void filterCreationAndTrigger(){
        auto project=Project::fromRom(rom());project.loadScenePrograms();project.loadSceneEvents();
        QUndoStack undo;CutsceneEditor editor(project.rom(),nullptr,&project,&undo);editor.resize(1280,850);editor.show();
        auto list=editor.findChild<QListWidget *>("cutsceneScenes");QTRY_VERIFY_WITH_TIMEOUT(list->count()>1000,10000);
        auto rows=editor.findChild<QComboBox *>("cutsceneEventRow");QVERIFY(rows);rows->setCurrentIndex(rows->findData(4));
        bool mulsuk=false;for(int i=0;i<list->count();++i){auto item=list->item(i);if(item->toolTip().contains("selectors 610")){QVERIFY(!item->isHidden());list->setCurrentRow(i);mulsuk=true;break;}}QVERIFY(mulsuk);
        auto search=editor.findChild<QLineEdit *>("cutsceneScenesSearch");search->setText("not-a-scene-unique-test");
        auto pages=editor.findChild<QTabWidget *>("cutsceneDetailPages");QVERIFY(pages->isHidden());QVERIFY(!list->currentItem());
        search->clear();QVERIFY(!pages->isHidden());
        QTimer::singleShot(0,&editor,[&]{auto d=editor.findChild<QDialog *>("sceneCreateDialog");QVERIFY(d);d->findChild<QLineEdit *>("newSceneName")->setText("Filtered new scene");d->findChild<QDialogButtonBox *>()->button(QDialogButtonBox::Ok)->click();});
        editor.findChild<QPushButton *>("sceneCreate")->click();
        QCOMPARE(rows->currentData().toInt(),-1);QVERIFY(list->currentItem());QVERIFY(!list->currentItem()->isHidden());QCOMPARE(list->currentItem()->text(),"Filtered new scene");
        const auto id=SceneId::authored(list->currentItem()->data(Qt::UserRole+1).toString());QVERIFY(id);
        const int selector=project.scenePrograms()->resource(id).selectors.first();
        const auto eventsBefore=project.sceneEvents()->json();
        QTimer::singleShot(0,&editor,[&]{auto choose=qobject_cast<QInputDialog *>(QApplication::activeModalWidget());QVERIFY(choose);choose->setTextValue(rows->itemText(rows->findData(4)));choose->accept();
            QTimer::singleShot(0,&editor,[]{auto d=qobject_cast<QDialog *>(QApplication::activeModalWidget());QVERIFY(d);auto target=d->findChild<QComboBox *>("eventTreeTarget");QVERIFY(target);target->setCurrentIndex(target->findData(2));d->findChild<QDialogButtonBox *>()->button(QDialogButtonBox::Ok)->click();});});
        editor.findChild<QPushButton *>("sceneCreateTrigger")->click();
        const auto trees=project.sceneEvents()->flagEdits()["4"].toObject()["trees"].toArray();QVERIFY(!trees.isEmpty());
        const auto trigger=trees.last().toObject();QCOMPARE(trigger["group"].toInt(),1);QCOMPARE(trigger["target"].toInt(),2);QCOMPARE(trigger["nodes"].toArray().first().toObject()["scene"].toInt(),selector);
        QCOMPARE(rows->currentData().toInt(),4);QVERIFY(!list->currentItem()->isHidden());QCOMPARE(list->currentItem()->text(),"Filtered new scene");
        undo.undo();QCOMPARE(project.sceneEvents()->json(),eventsBefore);undo.redo();QVERIFY(project.sceneEvents()->json()!=eventsBefore);
        QCOMPARE(editor.size(),QSize(1280,850));QVERIFY(editor.grab().save("scene-workspace-small.png"));
    }
    void spriteAuthoring_data() {
        QTest::addColumn<bool>("waitForArrival");
        QTest::newRow("continue during travel") << false;
        QTest::newRow("wait for arrival") << true;
    }
    void spriteAuthoring(){
        QFETCH(bool,waitForArrival);
        auto project=Project::fromRom(rom());project.loadScenePrograms();project.loadSceneEvents();auto programs=*project.scenePrograms();SceneId source;
        for(auto id:programs.scenes())if(programs.resource(id).selectors.contains(610))source=id;
        const auto id=programs.createScene("Sprite placement",source,true);project.setScenePrograms(programs.json());
        QUndoStack undo;CutsceneEditor editor(project.rom(),nullptr,&project,&undo);editor.resize(1500,1000);editor.show();
        auto list=editor.findChild<QListWidget *>("cutsceneScenes");QTRY_VERIFY_WITH_TIMEOUT(list->count()>1000,10000);
        for(int i=0;i<list->count();++i)if(list->item(i)->data(Qt::UserRole+1).toString()==id.authoredId)list->setCurrentRow(i);
        auto actions=editor.findChild<SceneActionEditor *>();auto preview=editor.findChild<ScenePreview *>();actions->addAtPlayhead(0xe);preview->seekToUpdate(1);QTRY_COMPARE_WITH_TIMEOUT(preview->property("sceneTick").toInt(),1,5000);
        QTest::mouseClick(editor.findChild<QPushButton *>("sceneAddCast"),Qt::LeftButton);
        auto picker=editor.findChild<SceneKeyPicker *>();picker->findChild<QComboBox *>("sceneKeyKind")->setCurrentIndex(1);
        auto banks=picker->findChild<QComboBox *>("sceneKeyBank");banks->setCurrentIndex(banks->findData(7));auto grid=picker->findChild<QListWidget *>("sceneKeyGrid");grid->setCurrentRow(0);
        auto use=editor.findChild<QPushButton *>("sceneUseSelectedKey");QVERIFY(use->isEnabled());QTest::mouseClick(use,Qt::LeftButton);
        auto canvas=preview->findChild<QGraphicsView *>("sceneCanvas");QSignalSpy placed(preview,&ScenePreview::assetPlaced);
        QTest::mouseClick(canvas->viewport(),Qt::LeftButton,Qt::NoModifier,canvas->viewport()->rect().center());QCOMPARE(placed.count(),1);
        QCOMPARE(placed.first()[5].toInt(),1);
        bool appearance=false;for(auto c:project.scenePrograms()->program(id).commands)if(c.opcode==0x46&&c.operands[1]==7){QCOMPARE(c.operands[8],1U);appearance=true;}QVERIFY(appearance);
        QTRY_VERIFY2_WITH_TIMEOUT(preview->property("sceneTick").toInt()==2,qPrintable(editor.findChild<QLabel *>("sceneActionStatus")->text()+" / "+preview->findChild<QLabel *>("scenePlaybackStatus")->text()),5000);
        QPoint point(-1,-1);for(int y=2;y<238&&point.x()<0;y+=3)for(int x=2;x<318;x+=3)if(preview->spriteAt({x,y})==0&&preview->spriteAt({x+1,y+1})==0&&preview->spriteAt({x-1,y-1})==0){point={x,y};break;}QVERIFY(point.x()>=0);
        const auto before=project.scenePrograms()->program(id).source;
        QTest::mouseClick(editor.findChild<QPushButton *>("sceneMove"),Qt::LeftButton);
        editor.findChild<QSpinBox *>("sceneMoveDuration")->setValue(12);
        auto wait=editor.findChild<QCheckBox *>("sceneMoveWait");if(!waitForArrival)QTest::mouseClick(wait,Qt::LeftButton);QCOMPARE(wait->isChecked(),waitForArrival);
        QTest::mouseClick(editor.findChild<QPushButton *>("sceneChooseDestination"),Qt::LeftButton);
        QTest::mouseClick(canvas->viewport(),Qt::LeftButton,Qt::NoModifier,canvas->mapFromScene(QPointF(200,130)));
        QVERIFY(project.scenePrograms()->program(id).source!=before);
        bool moved=false;const auto p=project.scenePrograms()->program(id);for(const auto &a:SceneActions::inspect(p))if(a.name=="Move sprite"){QCOMPARE(p.commands[a.command+2].operands[1],12U);moved=true;}QVERIFY(moved);
        bool waits=false;for(const auto &c:p.commands)if(c.opcode==0x8f&&(c.operands[2]&0xffff0000)==0x4c4d0000)waits=true;
        QCOMPARE(waits,waitForArrival);
        undo.undo();QCOMPARE(project.scenePrograms()->program(id).source,before);undo.redo();
    }
    void compiledFlagDispatcher(){
        const auto tools=qEnvironmentVariable("LORDLY_N64_TOOLCHAIN");QVERIFY(!tools.isEmpty());
        auto project=Project::fromRom(rom());
        project.loadScenePrograms();project.loadSceneEvents();
        auto events=*project.sceneEvents();
        const int customFlag=events.createFlag("Wave A dispatcher flag");
        project.setSceneEvents(events.json());
        auto scenes=*project.scenePrograms();
        SceneId target;
        for(auto id:scenes.scenes())if(scenes.canCreateBlank(id)){target=id;break;}
        QVERIFY(target);
        const auto sid=scenes.createScene("Wave A logic",target,true);
        scenes.insertCommand(sid,0,0x8e);
        scenes.setOperand(sid,0,0,0x4c430000U|quint32(customFlag));
        scenes.setOperand(sid,0,1,1U);
        project.setScenePrograms(scenes.json());
        QVERIFY(needsSceneLogic(project));
        QTemporaryDir work;
        const auto built=rebuild(project,tools,work.path());
        QVERIFY(built.linkedLayout.has_value());
        QVERIFY(built.telemetry.skippedSymbols.isEmpty());
        validateShiftedRomImage(built.image,*built.linkedLayout);
        const auto placed=ClassPlacement::read(Rom::fromBytes(built.image));
        QVERIFY(placed && placed->customFlagsGetter && placed->customFlagsSetter);
        const auto romOut=work.filePath("scene-logic.z64");
        atomicWrite(romOut,built.image);
        atomicWrite(romOut+".layout.json",QJsonDocument(built.linkedLayout->toJson()).toJson(QJsonDocument::Compact));
        QProcess process;process.start("node",{QFINDTESTDATA("scene-flags-mips.cjs"),qEnvironmentVariable("LORDLY_TEST_ROM"),romOut,QString::number(placed->customFlagsGetter),QString::number(placed->customFlagsSetter)});
        QVERIFY(process.waitForFinished(60000));QVERIFY2(process.exitCode()==0,(process.readAllStandardOutput()+process.readAllStandardError()).constData());
        qInfo().noquote()<<process.readAllStandardOutput();
    }
    void spriteMovement(){
        SceneSprites edited(rom()),control(rom());int value=0;
        const QVector<quint32> create{0,30,1,2,10,20,0,100,0};
        edited.service(0x46,create,value);control.service(0x46,create,value);
        edited.service(0x8e,{0x4c4d0000,50},value);edited.service(0x8e,{0x4c4e0000,60},value);edited.service(0x8e,{0x4c540000,4},value);
        for(int i=1;i<=4;++i){
            QVERIFY(edited.advancePoses());QVERIFY(control.advancePoses());auto expected=control.sprite(0)->record();
            put32(expected,0x24,u32(expected,0x24)+10*i);put32(expected,0x28,u32(expected,0x28)-10*i);
            QCOMPARE(edited.sprite(0)->record(),expected);
            edited.service(0x8f,{0,0,0x4c4d0000},value);QCOMPARE(value,i<4?1:0);
        }
        edited.service(0x8e,{0x4c500000,quint32(-7)},value);edited.service(0x8e,{0x4c510000,9},value);
        QCOMPARE(qint32(u32(edited.sprite(0)->record(),0x24)),-7);QCOMPARE(qint32(u32(edited.sprite(0)->record(),0x28)),-9);
        edited.service(0x8e,{0x4c4d0000,50},value);edited.service(0x8e,{0x4c4e0000,60},value);edited.service(0x8e,{0x4c540000,4},value);
        edited.service(0x66,{0},value);edited.service(0x46,create,value);control.service(0x46,create,value);
        edited.advancePoses();control.advancePoses();QCOMPARE(edited.sprite(0)->record(),control.sprite(0)->record());
    }
    void choiceBranchFlags(){
        auto project=Project::fromRom(rom());project.loadScenePrograms();project.loadSceneEvents();auto scenes=*project.scenePrograms();SceneId source;
        for(auto id:scenes.scenes())if(scenes.canCreateBlank(id)){source=id;break;}QVERIFY(source);
        const auto id=scenes.createScene("Choice branches",source,true);project.setScenePrograms(scenes.json());
        QUndoStack undo;SceneActionEditor editor(&project,&undo,[]{});editor.selectScene(id,-1);
        QTimer::singleShot(0,&editor,[&]{auto dialog=editor.findChild<QDialog *>("sceneChoiceDialog");QVERIFY(dialog);dialog->findChild<QLineEdit *>("sceneChoiceOption1")->setText("Help the town");dialog->findChild<QLineEdit *>("sceneChoiceOption2")->setText("Leave it");dialog->findChild<QDialogButtonBox *>()->button(QDialogButtonBox::Ok)->click();});
        editor.addAtPlayhead(SceneActions::Choice);
        auto choices=SceneActions::choices(project.scenePrograms()->program(id));QCOMPARE(choices.size(),1);
        editor.selectCommand(choices.first().command);editor.addFromWorkspace(SceneActions::SetStoryFlag,3);
        auto create=editor.findChild<QPushButton *>("sceneCreateFlag");QVERIFY(create);
        QTimer::singleShot(0,&editor,[]{auto d=qobject_cast<QInputDialog *>(QApplication::activeModalWidget());QVERIFY(d);d->setTextValue("Town help accepted");d->accept();});
        create->click();const auto flags=project.sceneEvents()->customFlags();QCOMPARE(flags.size(),1);const int flag=flags.first().toObject()["id"].toInt();
        QCOMPARE(project.sceneEvents()->flagName(flag),QString("Flag %1 (Town help accepted)").arg(flag));
        choices=SceneActions::choices(project.scenePrograms()->program(id));editor.selectCommand(choices.first().command);editor.addFromWorkspace(SceneActions::SetStoryFlag,4);
        auto flagBox=editor.findChild<QComboBox *>("sceneStoryFlag");QVERIFY(flagBox);flagBox->setCurrentIndex(flagBox->findData(flag));
        auto state=editor.findChild<QComboBox *>("sceneStoryFlagState");QVERIFY(state);state->setCurrentIndex(state->findData(0));
        const auto program=project.scenePrograms()->program(id);choices=SceneActions::choices(program);QCOMPARE(choices.size(),1);
        for(int option:{1,255}){
            DirectorSession session(project.scenePrograms()->runtimeDirectors(),project.scenePrograms()->resource(id).selectors.first(),0);
            QMap<int,int> written;
            auto service=[&](quint32 opcode,const QVector<quint32> &args,int &value){
                if(opcode==0x25)value=option;
                if(opcode==0x10)value=1;
                if(opcode==0x8e&&(args[0]&0xffff0000U)==SceneActions::storyFlagTag)written[args[0]&0xffff]=args[1];
                return true;
            };
            for(int i=0;i<30;++i){const auto status=session.dispatch(service);if(status==LORDLY_DIRECTOR_END||status==LORDLY_DIRECTOR_RELEASE)break;QVERIFY2(status==LORDLY_DIRECTOR_YIELD,qPrintable(session.reason()));}
            QCOMPARE(written.size(),1);QCOMPARE(written.value(flag,-1),option==1?1:0);
        }
        QTemporaryDir folder;project.saveFolder(folder.path());auto opened=Project::fromRom(rom());opened.applyManifest(Project::readProject(folder.path()));QCOMPARE(opened.scenePrograms()->program(id).source,program.source);QCOMPARE(opened.sceneEvents()->flagName(flag),QString("Flag %1 (Town help accepted)").arg(flag));
    }
    void appearanceExport(){
        const auto tools=qEnvironmentVariable("LORDLY_N64_TOOLCHAIN"),run=qEnvironmentVariable("LORDLY_SCENE_TEST_OUTPUT");QVERIFY(!tools.isEmpty()&&!run.isEmpty());QDir().mkpath(run);
        auto project=Project::fromRom(rom());QCOMPARE(rebuild(project,tools,QDir(run).filePath("unedited")).image,rom().bytes());
        project.loadScenePrograms();project.loadSceneEvents();auto programs=*project.scenePrograms();SceneId source;
        for(auto id:programs.scenes())if(programs.resource(id).selectors.contains(610)){source=id;break;}QVERIFY(source);
        const auto id=programs.createScene("Appearance placement test",source,true);project.setScenePrograms(programs.json());
        QUndoStack undo;SceneActionEditor actions(&project,&undo,{});actions.selectScene(id,SceneActions::positions(programs.program(id)).first().command);
        actions.addAsset(true,3,0,1,{-30,0,0},6);actions.addAsset(true,7,401,0,{40,0,0},1);
        auto p=project.scenePrograms()->program(id);int count=0;for(auto c:p.commands)if(c.opcode==0x46){QCOMPARE(c.operands[8],c.operands[1]==3?6U:1U);++count;}QCOMPARE(count,2);
        auto events=*project.sceneEvents();const int start=events.createFlag("Appearance test started"),done=events.createFlag("Appearance test finished");
        const int at=SceneActions::positions(p).first().command;p=SceneActions::insert(p,at,SceneActions::SetStoryFlag);p=SceneActions::edit(p,at,0,QString::number(start));
        p=SceneActions::insert(p,at+3,0xe,240);p=SceneActions::insert(p,at+9,SceneActions::SetStoryFlag);p=SceneActions::edit(p,at+9,0,QString::number(done));
        programs=*project.scenePrograms();programs.replace(id,p.source);project.setScenePrograms(programs.json());
        events.setTrees(4,QJsonArray{QJsonObject{{"id","appearance-test"},{"name","Appearance test"},{"group",1},{"target",2},{"nodes",QJsonArray{QJsonObject{{"type","scene"},{"scene",programs.resource(id).selectors.first()}}}}}},programs);project.setSceneEvents(events.json());
        project.saveFolder(QDir(run).filePath("project"));auto saved=Project::fromRom(rom());saved.applyManifest(Project::readProject(QDir(run).filePath("project")));QCOMPARE(saved.scenePrograms()->program(id).source,p.source);
        auto build=rebuild(project,tools,QDir(run).filePath("build"));const auto path=QDir(run).filePath("Ogre Battle 64 - Person of Lordly Caliber (USA).z64");exportRom(project,build,path);
        const auto output=Rom::open(path);auto reopened=ScenePrograms::load(output);bool found=false;for(auto candidate:reopened.scenes())if(reopened.program(candidate).source==p.source)found=true;QVERIFY(found);
        const auto placement=ClassPlacement::read(output);QVERIFY(placement);QFile meta(QDir(run).filePath("probe.json"));QVERIFY(meta.open(QIODevice::WriteOnly));
        meta.write(QJsonDocument(QJsonObject{{"flagsAddress",double(placement->layout.customFlags)},{"startFlag",start},{"doneFlag",done},{"scene",programs.resource(id).selectors.first()}}).toJson());
    }
    void rebuildGraduationInPlace() {
        try {
            auto project = Project::fromRom(rom());
            project.loadSceneEvents();
            project.loadDialogues();
            const int selector = 2;
            const auto key = project.scenePrograms()->original().selectors().at(selector);
            const auto original = project.scenePrograms()->program(key);
            const auto blank = wipeSceneProgram(original);
            const auto event = project.sceneEvents()->program(1);
            QUndoStack undo;
            {
                CutsceneEditor editor(project.rom(), nullptr, &project, &undo, [] {});
                editor.show();
                auto *list = editor.findChild<QListWidget *>("cutsceneScenes");
                auto *wipe = editor.findChild<QPushButton *>("sceneWipe");
                QVERIFY(list && wipe);
                QTRY_VERIFY_WITH_TIMEOUT(list->count() > 1000, 10000);
                for (int i = 0; i < list->count(); ++i) {
                    if (list->item(i)->data(Qt::UserRole).toUInt() == key) {
                        list->setCurrentRow(i);
                        break;
                    }
                }
                QCOMPARE(list->currentItem()->data(Qt::UserRole).toUInt(), key);
                QVERIFY(wipe->isEnabled());
                wipe->click();
                QCOMPARE(project.scenePrograms()->program(key).source, blank.source);
                undo.undo();
                QCOMPARE(project.scenePrograms()->program(key).source, original.source);
                undo.redo();
                QCOMPARE(project.scenePrograms()->program(key).source, blank.source);
            }
            int end = 0;
            while (end < blank.commands.size() && blank.commands[end].opcode != 0x7d &&
                   blank.commands[end].opcode != 0x39)
                ++end;
            QVERIFY(end < blank.commands.size());
            auto lines = *project.dialogues();
            const auto text = Dialogues::spokenText("Registrar", "Magnus, step forward and give your name.");
            const int entry = lines.appendEntry(Dialogues::Table::Primary, 5, text);
            auto replacement = SceneActions::insert(blank, end, 0xbf);
            replacement = SceneActions::edit(replacement, end, 2, QString::number(entry));
            auto scenes = *project.scenePrograms();
            scenes.replace(key, replacement.source);
            // Files written by the older editor closed this window and
            // immediately released the scene. Reopen that saved performance.
            auto legacyProgram = replacement;
            legacyProgram.commands.remove(end + 7, 9);
            const auto legacyBytes = legacyProgram.encode();
            QCOMPARE(SceneActions::edit(DirectorProgram::decode(legacyBytes), end, 2,
                                        QString::number(entry)).source, replacement.source);
            auto oldManifest = scenes.json();
            oldManifest["version"] = 1;
            oldManifest["programs"] = QJsonObject{{QString::number(key), QString::fromLatin1(legacyBytes.toHex())}};
            auto restored = *project.scenePrograms();
            restored.apply(oldManifest);
            QCOMPARE(restored.program(key).source, replacement.source);
            project.setDialogues(lines.json());
            project.setScenePrograms(scenes.json());
            QTemporaryDir temporary;
            QDir out(qEnvironmentVariable("LORDLY_SCENE_TEST_OUTPUT", temporary.path()));
            QVERIFY(out.mkpath("."));
            project.saveFolder(out.filePath("project"));
            auto saved = Project::fromRom(rom());
            saved.applyManifest(Project::readProject(out.filePath("project")));
            auto built = rebuild(saved, qEnvironmentVariable("LORDLY_N64_TOOLCHAIN"), out.filePath("build"));
            const auto filename = out.filePath(QFileInfo(qEnvironmentVariable("LORDLY_TEST_ROM")).fileName());
            exportRom(saved, built, filename);
            auto reopened = Project::fromRom(Rom::open(filename));
            reopened.loadSceneEvents();
            reopened.loadDialogues();
            const auto &library = *reopened.scenePrograms();
            const auto current = library.original().selectors().at(selector);
            QCOMPARE(library.program(current).source, replacement.source);
            QCOMPARE(reopened.sceneEvents()->program(1), event);
            ScenePreview playback(reopened.rom());
            playback.show();
            playback.selectScene(library, current, SceneImages::backgrounds(reopened.rom(), library.resource(current), -1).mode,
                                 *reopened.dialogues(), *reopened.sceneEvents());
            playback.selectEventLaunch(1, 82);
            QTRY_VERIFY_WITH_TIMEOUT(!playback.property("scenePreparing").toBool(), 10000);
            auto *step = playback.findChild<QPushButton *>("sceneStep");
            auto *confirm = playback.findChild<QPushButton *>("panelConfirm");
            auto *status = playback.findChild<QLabel *>("scenePlaybackStatus");
            QVERIFY(step && confirm && status);
            bool spoke = false;
            for (int i = 0; i < 600 && !playback.property("sceneStopped").toBool(); ++i) {
                const int state = playback.property("sceneFocusedDialogueState").toInt();
                spoke |= state == 3 || state == 6;
                if (i % 20 == 0 && confirm->isVisible()) confirm->click();
                else step->click();
            }
            QVERIFY2(spoke, qPrintable(status->text()));
            QVERIFY2(status->text().contains("returned to the game") || status->text().contains("Scene released") ||
                     status->text().contains("requested a scene"), qPrintable(status->text()));
        } catch (const std::exception &e) { QFAIL(e.what()); }
    }
    void originalStoryVisits() {
        try {
            auto project = Project::fromRom(rom());
            project.loadSceneEvents();
            project.loadDialogues();
            auto scenes = *project.scenePrograms();
            auto events = *project.sceneEvents();
            auto dialogue = *project.dialogues();
            const SceneId source(scenes.original().selectors().at(610));
            const auto offer = scenes.createScene("The sealed dispatch", source, true);
            const auto sent = scenes.createScene("Dispatch delivered", source, true);
            const auto held = scenes.createScene("Dispatch held", source, true);
            const int seen = events.createFlag("Heard the courier");
            const int accepted = events.createFlag("Took the dispatch");
            const int delivered = events.createFlag("Courier confirmed delivery");
            const int kept = events.createFlag("Courier kept the dispatch");
            auto blank = scenes.program(offer);
            const auto backdrop = BackgroundEdit::inspect(project.rom(), blank);
            QVERIFY2(backdrop.editable(), qPrintable(backdrop.reason));
            blank = backdrop.select(project.rom(), blank, 58);
            auto exitAt = [](const DirectorProgram &p) {
                for (int i = 0; i < p.commands.size(); ++i)
                    if (p.commands[i].opcode == 0x7d) return i;
                throw Error("Missing scene exit");
            };
            // Pick two places on the actual background using the same stage tool as the editor.
            scenes.replace(offer, SceneActions::insert(blank, exitAt(blank), 0xe, 100).source);
            ScenePreview stage(project.rom());
            stage.resize(960, 760);
            stage.show();
            const auto mode = SceneImages::backgrounds(project.rom(), scenes.resource(offer), -1).mode;
            stage.selectScene(scenes, offer, mode, dialogue, events);
            stage.seekToUpdate(1);
            QTRY_COMPARE_WITH_TIMEOUT(stage.property("sceneTick").toInt(), 1, 5000);
            auto canvas = stage.findChild<QGraphicsView *>("sceneCanvas");
            QVERIFY(canvas);
            QVector<SceneVector> positions;
            connect(&stage, &ScenePreview::assetPlaced, &stage,
                    [&](bool,int,int,int,SceneVector position,int){ positions << position; });
            for (const auto x : {104, 183}) {
                stage.armAssetPlacement(false, 3, 0, 0, 6);
                const auto point = canvas->mapFromScene(QPointF(x, 139));
                QTest::mouseClick(canvas->viewport(), Qt::LeftButton, Qt::NoModifier, point);
            }
            QCOMPARE(positions.size(), 2);
            auto setFlag = [](DirectorProgram p, int at, int flag) {
                p = SceneActions::insert(p, at, SceneActions::SetStoryFlag);
                return SceneActions::edit(p, at, 0, QString::number(flag));
            };
            auto addText = [&](DirectorProgram p, quint32 kind, QByteArray text) {
                const int entry = dialogue.appendEntry(Dialogues::Table::Primary, 5, text);
                const int at = exitAt(p);
                p = SceneActions::insert(p, at, kind);
                return SceneActions::edit(p, at, 2, QString::number(entry));
            };
            auto opening = blank;
            int at = exitAt(opening);
            opening = SceneActions::insert(opening, at, 0x14);
            opening = SceneActions::edit(opening, at, 1, "3");
            opening = SceneActions::edit(opening, at, 8, "6");
            opening = SceneActions::edit(opening, at, 4, QString::number(positions[0].x, 'f', 3));
            opening = SceneActions::edit(opening, at, 5, QString::number(positions[0].y, 'f', 3));
            opening = SceneActions::edit(opening, at, 6, QString::number(positions[0].z, 'f', 3));
            at = exitAt(opening);
            opening = SceneActions::insert(opening, at, 7);
            opening = SceneActions::edit(opening, at, 3, QString::number(positions[1].x, 'f', 3));
            opening = SceneActions::edit(opening, at, 4, QString::number(positions[1].z, 'f', 3));
            opening = SceneActions::edit(opening, at, 5, "120");
            opening = SceneActions::insert(opening, exitAt(opening), 0xe, 24);
            opening = addText(opening, 0xbf, Dialogues::spokenText("Courier", "Magnus, a sealed dispatch from Zemio."));
            opening = addText(opening, SceneActions::Choice, SceneActions::choiceText("Take the dispatch", "Leave it here"));
            const auto choices = SceneActions::choices(opening);
            QCOMPARE(choices.size(), 1);
            opening = setFlag(opening, choices.first().firstEnd, accepted);
            scenes.replace(offer, opening.source);
            auto follow = [&](SceneId id, int marker, QString line) {
                auto p = setFlag(blank, exitAt(blank), marker);
                scenes.replace(id, addText(p, 0xbf, Dialogues::spokenText("Courier", line)).source);
            };
            follow(sent, delivered, "Your dispatch reached the captain.");
            follow(held, kept, "I kept the dispatch here, as ordered.");
            const QJsonObject finish{{"type","return"}};
            auto play = [&](SceneId id) { return QJsonObject{{"type","scene"},{"scene",scenes.resource(id).selectors.first()}}; };
            auto ifFlag = [](int flag, int value, QJsonArray yes, QJsonArray no) {
                return QJsonObject{{"type","if"},{"condition",QJsonObject{{"type","flag"},{"flag",flag},{"value",value}}},
                                   {"then",yes},{"else",no}};
            };
            const auto revisit = ifFlag(accepted, 1, {play(sent)}, {play(held)});
            const QJsonObject markVisit{{"type","flag"},{"flag",seen},{"value",1}};
            const auto visit = ifFlag(seen, 0, {play(offer), markVisit}, {revisit});
            const QJsonObject rule{{"id","zemio-courier"},{"name","Visit the Zemio courier"},
                                   {"group",2},{"target",1},{"after",false},{"nodes",QJsonArray{visit,finish}}};
            events.setTrees(4, {rule}, scenes);
            project.setDialogues(dialogue.json());
            project.setScenePrograms(scenes.json());
            project.setSceneEvents(events.json());
            QTemporaryDir temporary;
            const auto run = qEnvironmentVariable("LORDLY_SCENE_TEST_OUTPUT", temporary.path());
            QDir out(run);
            QVERIFY(out.mkpath("."));
            project.saveFolder(out.filePath("project"));
            auto saved = Project::fromRom(rom());
            saved.applyManifest(Project::readProject(out.filePath("project")));
            auto build = rebuild(saved, qEnvironmentVariable("LORDLY_N64_TOOLCHAIN"), out.filePath("build"));
            const auto filename = out.filePath(QFileInfo(qEnvironmentVariable("LORDLY_TEST_ROM")).fileName());
            exportRom(saved, build, filename);
            auto reopened = Project::fromRom(Rom::open(filename));
            reopened.loadSceneEvents(); reopened.loadDialogues();
            QCOMPARE(reopened.sceneEvents()->program(4), events.program(4));
            for (const auto &id : {offer, sent, held})
                QCOMPARE(reopened.scenePrograms()->program(id).source, scenes.program(id).source);
            const auto requests = EventAuthoring::sceneRequests(rule);
            QCOMPARE(requests.size(), 3);
            const int entry = EventAuthoring::entries(events.authoredBase(4), 4, {rule}, {}).value("zemio-courier", -1);
            QVERIFY(entry >= 0);
            QUndoStack undo;
            EventFlowEditor logic(&reopened, &undo, []{});
            QMap<int,int> links;
            logic.editCutscene = [&](int id,int row,int pc){ QCOMPARE(row,4); links[pc]=id; };
            logic.setRow(4); logic.selectOffset(entry); logic.show();
            QApplication::processEvents();
            auto outline = logic.findChild<QScrollArea *>("storyEventDetails")->widget()->findChild<QTreeWidget *>("storyAuthoredTree");
            QVERIFY(outline);
            for(auto button : outline->findChildren<QPushButton *>())
                if(button->text()=="Edit cutscene…") button->click();
            QCOMPARE(links.size(), 3);
            const auto bytes = reopened.sceneEvents()->program(4);
            for (const auto &offset : requests) {
                const int pc = entry + offset;
                QCOMPARE(u16(bytes, pc), 0x1000);
                QCOMPARE(links.value(pc,-1), int(u8(bytes,pc-3) | (u8(bytes,pc-1) << 8)));
            }
            ScenePreview playback(reopened.rom());
            playback.resize(1060, 820);
            playback.show();
            auto *step = playback.findChild<QPushButton *>("sceneStep");
            auto *confirm = playback.findChild<QPushButton *>("panelConfirm");
            auto *down = playback.findChild<QPushButton *>("panelDown");
            auto *status = playback.findChild<QLabel *>("scenePlaybackStatus");
            QVERIFY(step && confirm && down && status);
            for (bool take : {true, false}) {
                for (auto id : {offer, take ? sent : held}) {
                    const auto &library = *reopened.scenePrograms();
                    const auto resource = library.resource(id);
                    playback.selectScene(library, id, SceneImages::backgrounds(reopened.rom(), resource, -1).mode,
                                         *reopened.dialogues(), *reopened.sceneEvents());
                    playback.selectEventLaunch(4, links.key(resource.selectors.first(), -1));
                    QTRY_VERIFY_WITH_TIMEOUT(!playback.property("scenePreparing").toBool(), 10000);
                    bool chose = false, pressedDown = false, sawSpeech = false;
                    bool sawStart = false, sawDestination = false;
                    for (int n = 0; n < 800 && !playback.property("sceneStopped").toBool(); ++n) {
                        const int state = playback.property("sceneFocusedDialogueState").toInt();
                        sawSpeech |= state == 3 || state == 6;
                        if (id == offer && n % 4 == 0 && (!sawStart || !sawDestination)) {
                            for (int y : {115, 123, 131, 137}) {
                                sawStart |= playback.actorAt({108, y}) == 0;
                                sawDestination |= playback.actorAt({181, y}) == 0;
                            }
                        }
                        if (state == 7 && !take && !pressedDown) {
                            down->click();
                            pressedDown = true;
                        } else if (state == 7 && !chose) {
                            confirm->click();
                            chose = true;
                        } else if ((id != offer || n >= 140) && n % 20 == 0 && confirm->isVisible()) {
                            confirm->click();
                        } else {
                            step->click();
                        }
                    }
                    QVERIFY2(sawSpeech, qPrintable(status->text()));
                    QVERIFY2(status->text().contains("returned to the game") || status->text().contains("Scene released"),
                             qPrintable(status->text()));
                    if (id == offer) {
                        QVERIFY(chose);
                        QVERIFY(sawStart && sawDestination);
                        QCOMPARE(status->text().contains("Took the dispatch set"), take);
                    } else {
                        QVERIFY(!chose);
                        QVERIFY2(status->text().contains(take ? "Courier confirmed delivery set" : "Courier kept the dispatch set"),
                                 qPrintable(status->text()));
                    }
                }
            }
        } catch(const std::exception &e) { QFAIL(e.what()); }
    }
    void exportRoundTrip(){
        try {
        const auto tools=qEnvironmentVariable("LORDLY_N64_TOOLCHAIN");QVERIFY(!tools.isEmpty());
        const auto run=qEnvironmentVariable("LORDLY_SCENE_TEST_OUTPUT");QVERIFY2(!run.isEmpty(),"Run-specific local export folder required");
        QDir().mkpath(run);auto project=Project::fromRom(rom());
        auto unedited=rebuild(project,tools,QDir(run).filePath("unedited-build"));QCOMPARE(unedited.image,rom().bytes());
        project.loadScenePrograms();project.loadSceneEvents();auto programs=*project.scenePrograms();SceneId source;
        for(auto id:programs.scenes())if(programs.resource(id).selectors.contains(610)){source=id;break;}QVERIFY(source);
        QVERIFY(programs.canCreateBlank(source));const auto id=programs.createScene("Scene authoring test",source,true);
        auto events=*project.sceneEvents();const int flag=events.createFlag("Scene choice accepted");project.setSceneEvents(events.json());
        const int done=events.createFlag("Scene movement finished");
        auto p=programs.program(id);int at=SceneActions::positions(p).first().command;
        p=SceneActions::insert(p,at,SceneActions::SetStoryFlag);p=SceneActions::edit(p,at,0,QString::number(flag));
        p=SceneActions::insert(p,at+1,0x46);p=SceneActions::insert(p,at+2,SceneActions::MoveSprite,30);
        p=SceneActions::edit(p,at+2,1,"40");p=SceneActions::edit(p,at+2,2,"30");
        p=SceneActions::insert(p,at+5,0xe,90);
        p=SceneActions::insert(p,at+11,SceneActions::SetStoryFlag);p=SceneActions::edit(p,at+11,0,QString::number(done));
        programs.replace(id,p.source);project.setScenePrograms(programs.json());
        const QJsonArray nodes{QJsonObject{{"type","scene"},{"scene",programs.resource(id).selectors.first()}}};
        const QJsonObject trigger{{"id","cutscene-workspace-test"},{"name","Cutscene workspace test"},{"group",1},{"target",2},{"nodes",nodes}};
        events.setTrees(4,QJsonArray{trigger},programs);
        project.setSceneEvents(events.json());project.saveFolder(QDir(run).filePath("project"));
        auto build=rebuild(project,tools,QDir(run).filePath("edited-build"));
        const auto filename=QDir(run).filePath(QFileInfo(qEnvironmentVariable("LORDLY_TEST_ROM")).fileName());exportRom(project,build,filename);
        const auto output=Rom::open(filename);QVERIFY(hasSceneLogicRuntime(output));
        const auto placement=ClassPlacement::read(output);QVERIFY(placement);
        QFile meta(QDir(run).filePath("probe.json"));QVERIFY(meta.open(QIODevice::WriteOnly));meta.write(QJsonDocument(QJsonObject{{"flagsAddress",double(placement->layout.customFlags)},{"startFlag",flag},{"doneFlag",done},{"scene",programs.resource(id).selectors.first()}}).toJson());
        auto reopened=Project::fromRom(output);reopened.loadScenePrograms();reopened.loadSceneEvents();
        bool found=false;for(auto candidate:reopened.scenePrograms()->scenes())if(reopened.scenePrograms()->program(candidate).source==p.source)found=true;QVERIFY(found);
        }catch(const std::exception &e){QFAIL(e.what());}
    }
};
QTEST_MAIN(SceneWorkspaceTests)
#include "scene_workspace_tests.moc"
