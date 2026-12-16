#include "app/cutscene_editor.h"
#include "app/event_flow_editor.h"
#include "app/main_window.h"
#include "app/scene_action_editor.h"
#include "app/scene_key_picker.h"
#include "app/scene_preview.h"
#include "app/scene_timeline.h"
#include "app/story_flags_editor.h"
#include "app/theme.h"
#include "engine/event_flag_links.h"
#include "engine/dialogues.h"
#include "engine/scene_events.h"
#include "engine/scene_programs.h"
#include "engine/event_flow.h"
#include "engine/project.h"
#include "engine/scene_actions.h"
#include "rebuild/scene_logic.h"
#include <QAction>
#include <QApplication>
#include <QCheckBox>
#include <QComboBox>
#include <QDialog>
#include <QDialogButtonBox>
#include <QDoubleSpinBox>
#include <QFileDialog>
#include <QGraphicsItem>
#include <QGraphicsView>
#include <QGroupBox>
#include <QInputDialog>
#include <QJsonArray>
#include <QJsonObject>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QScopeGuard>
#include <QSpinBox>
#include <QStandardPaths>
#include <QTabWidget>
#include <QTableWidget>
#include <QTemporaryDir>
#include <QTimer>
#include <QTreeWidget>
#include <QUndoStack>
#include <QtTest>

using namespace lordly;

namespace {
QPushButton *button(QWidget *root, const char *name) {
    return root->findChild<QPushButton *>(name);
}
void click(QWidget *w) {
    QVERIFY(w && w->isVisible() && w->isEnabled());
    if (auto *ab = qobject_cast<QAbstractButton *>(w))
        ab->click();
    else
        QTest::mouseClick(w, Qt::LeftButton);
    QCoreApplication::processEvents();
}
void ok(QDialog *d) {
    click(d->findChild<QDialogButtonBox *>()->button(QDialogButtonBox::Ok));
}
void tab(QTabWidget *tabs, const QString &name) {
    QVERIFY(tabs);
    for (int i = 0; i < tabs->count(); ++i)
        if (tabs->tabText(i) == name) {
            tabs->setCurrentIndex(i);
            return;
        }
    QFAIL(qPrintable("Missing workspace tab " + name));
}
void chooseFile(const QString &path) {
    QTRY_VERIFY_WITH_TIMEOUT(qobject_cast<QFileDialog *>(QApplication::activeModalWidget()), 5000);
    auto d = qobject_cast<QFileDialog *>(QApplication::activeModalWidget());
    QVERIFY(d);
    // Use the same filename field and acceptance path as the desktop dialog.
    d->selectFile(path);
    QMetaObject::invokeMethod(d, "accept", Qt::QueuedConnection);
}
QAction *fileAction(MainWindow &w, const QString &name) {
    for (auto action : w.findChildren<QAction *>())
        if (action->text().remove('&').startsWith(name))
            return action;
    return nullptr;
}
} // namespace

class StoryAuthoringTests : public QObject {
    Q_OBJECT
  private slots:
    void inlineSceneAndDialogueUndo() {
        const auto path = qEnvironmentVariable("LORDLY_TEST_ROM");
        if (path.isEmpty()) QSKIP("US Rev 0 ROM required");
        auto project = Project::fromRom(Rom::open(path));
        project.loadSceneEvents();
        QUndoStack undo;
        EventFlowEditor editor(&project, &undo, [&] { editor.setRow(5); });
        editor.setRow(5);
        editor.show();
        const auto before = project.manifest();
        const auto sceneCount = project.scenePrograms()->authoredScenes().size();
        const int lines = project.dialogues()->entryCount(Dialogues::Table::Primary, 5);
        auto addRule = [&](bool accept) {
            bool created = false;
            QTimer::singleShot(0, &editor, [&] {
                auto rule = qobject_cast<QDialog *>(QApplication::activeModalWidget());
                QVERIFY(rule);
                auto close = qScopeGuard([&] { if (rule->isVisible()) rule->reject(); });
                auto create = button(rule, "eventTreeCreateScene");
                QVERIFY(create);
                QTimer::singleShot(0, rule, [&] {
                    auto scene = qobject_cast<QDialog *>(QApplication::activeModalWidget());
                    QVERIFY(scene);
                    auto cancel = qScopeGuard([&] { if (scene->isVisible()) scene->reject(); });
                    QCOMPARE(scene->objectName(), QString("sceneCreateDialog"));
                    scene->findChild<QLineEdit *>("newSceneName")->setText("Crossing at dawn");
                    scene->findChild<QCheckBox *>("newSceneStarterToggle")->setChecked(true);
                    scene->findChild<QLineEdit *>("newSceneStarterText")->setText("The ford is clear.");
                    ok(scene);
                });
                create->click();
                auto selector = rule->findChild<QComboBox *>("eventTreeSceneCombo");
                QVERIFY(selector);
                created = selector->currentData().toInt() > 255;
                QCOMPARE(project.manifest(), before);
                if (accept)
                    ok(rule);
                else
                    rule->reject();
            });
            click(button(&editor, "storyQuickCutsceneRule"));
            QVERIFY(created);
        };
        addRule(false);
        QCOMPARE(undo.count(), 0);
        QCOMPARE(project.manifest(), before);
        QCOMPARE(project.scenePrograms()->authoredScenes().size(), sceneCount);
        QCOMPARE(project.dialogues()->entryCount(Dialogues::Table::Primary, 5), lines);
        addRule(true);
        QCOMPARE(undo.count(), 1);
        QCOMPARE(project.scenePrograms()->authoredScenes().size(), sceneCount + 1);
        QCOMPARE(project.dialogues()->entryCount(Dialogues::Table::Primary, 5), lines + 1);
        const auto trees = project.sceneEvents()->flagEdits()["5"].toObject()["trees"].toArray();
        QCOMPARE(trees.size(), 1);
        const auto scene = project.scenePrograms()->authoredScenes().first();
        QCOMPARE(trees.first().toObject()["nodes"].toArray().first().toObject()["scene"].toInt(),
                 scene.selector);
        bool referencesLine = false;
        for (const auto &command : scene.current.commands)
            if (command.opcode == 0xbf && command.operands[1] == 5 && int(command.operands[2]) == lines)
                referencesLine = true;
        QVERIFY(referencesLine);
        const auto after = project.manifest();
        undo.undo();
        QCOMPARE(project.manifest(), before);
        project.sceneEvents()->validate(*project.scenePrograms());
        undo.redo();
        QCOMPARE(project.manifest(), after);
        project.sceneEvents()->validate(*project.scenePrograms());
        project.scenePrograms()->validateReferences(project.rom(), &*project.dialogues());
    }

    void lastFerry() {
        const auto input = qEnvironmentVariable("LORDLY_TEST_ROM");
        if (input.isEmpty())
            QSKIP("US Rev 0 ROM required");
        QTemporaryDir temporary;
        QDir out(qEnvironmentVariable("LORDLY_STORY_OUTPUT", temporary.path()));
        QVERIFY(QDir().mkpath(out.absolutePath()));
        const auto archive = out.filePath("The Last Ferry.lcproject");
        const auto filename = out.filePath(QFileInfo(input).fileName());
        QVERIFY2(!QFileInfo::exists(filename), "Use a fresh output folder");
        QApplication::setAttribute(Qt::AA_DontUseNativeDialogs);
        QStandardPaths::setTestModeEnabled(true);
        applyEditorTheme(*qApp);
        QTimer dismissFailedDialog;
        connect(&dismissFailedDialog, &QTimer::timeout, [] {
            if (QTest::currentTestFailed())
                if (auto dialog = qobject_cast<QDialog *>(QApplication::activeModalWidget()))
                    dialog->reject();
        });
        dismissFailedDialog.start(200);
        MainWindow window;
        window.resize(1520, 1000);
        window.show();
        window.loadRom(input);
        QTRY_VERIFY_WITH_TIMEOUT(window.findChild<QTabWidget *>("storylineTabs"), 30000);
        auto storyline = window.findChild<QTabWidget *>("storylineTabs");
        tab(qobject_cast<QTabWidget *>(window.centralWidget()), "Story and Cutscenes");
        tab(storyline, "Cutscenes");
        auto scenes = storyline->findChild<QListWidget *>("cutsceneScenes");
        QTRY_VERIFY_WITH_TIMEOUT(scenes && scenes->count() > 1000, 30000);
        auto editor = storyline;
        QTimer::singleShot(0, [&] {
            auto d = qobject_cast<QDialog *>(QApplication::activeModalWidget());
            QVERIFY(d);
            d->findChild<QLineEdit *>("newSceneName")->setText("The Last Ferry");
            ok(d);
        });
        click(button(editor, "sceneCreate"));
        QCOMPARE(scenes->currentItem()->text(), "The Last Ferry");
        auto stage = storyline->findChild<ScenePreview *>();
        auto canvas = stage->findChild<QGraphicsView *>("sceneCanvas");
        auto tick = stage->findChild<QSpinBox *>("scenePosition");
        auto cast = stage->findChild<QComboBox *>("sceneLiveActors");
        auto seek = [&](int at) {
            tick->setValue(at);
            QTRY_COMPARE_WITH_TIMEOUT(stage->property("sceneTick").toInt(), at, 10000);
        };
        auto stageClick = [&](QPoint at) {
            QTest::mouseClick(canvas->viewport(), Qt::LeftButton, Qt::NoModifier,
                              canvas->mapFromScene(at));
        };
        auto place = [&](int appearance, int slot, QPoint point) {
            click(button(editor, "sceneAddCast"));
            auto gallery = editor->findChild<QListWidget *>("sceneArtworkGallery");
            auto findTile = [&]() -> QListWidgetItem * {
                for (int i = 0; i < gallery->count(); ++i) {
                    auto t = gallery->item(i);
                    if (t->data(Qt::UserRole).toInt() == 3 &&
                        t->data(Qt::UserRole + 1).toInt() == appearance)
                        return t;
                }
                return nullptr;
            };
            QTRY_VERIFY_WITH_TIMEOUT(findTile(), 15000);
            gallery->scrollToItem(findTile());
            QApplication::processEvents();
            QTest::mouseClick(gallery->viewport(), Qt::LeftButton, Qt::NoModifier,
                              gallery->visualItemRect(findTile()).center());
            click(button(editor, "sceneUseSelectedKey"));
            stageClick(point);
            QTRY_COMPARE_WITH_TIMEOUT(stage->selectedObject().slot, slot, 10000);
            QTRY_VERIFY_WITH_TIMEOUT(!stage->selectedObjectRecord().isEmpty(), 10000);
            QVERIFY(QLineF(stage->selectedOrigin(), point).length() < 2);
        };
        place(0, 0, {68, 146});
        place(6, 1, {236, 146});
        auto move = [&](int slot, int start, int duration, QPoint point, bool wait) {
            seek(start);
            cast->setCurrentIndex(cast->findData(slot));
            click(button(editor, "sceneMove"));
            editor->findChild<QSpinBox *>("sceneMoveDuration")->setValue(duration);
            editor->findChild<QCheckBox *>("sceneMoveWait")->setChecked(wait);
            click(button(editor, "sceneChooseDestination"));
            stageClick(point);
            QTRY_COMPARE_WITH_TIMEOUT(stage->property("sceneTick").toInt(), start, 10000);
        };
        move(0, 12, 24, {129, 144}, false);
        move(1, 17, 27, {174, 144}, true);
        seek(55);
        for (auto [slot, at] : {qMakePair(0, QPoint(129, 144)), qMakePair(1, QPoint(174, 144))}) {
            cast->setCurrentIndex(cast->findData(slot));
            QVERIFY2(QLineF(stage->selectedOrigin(), at).length() < 2,
                     "Both actors must reach their meeting points");
        }
        auto step = [&](QString kind, QString where, int slot, QString first, QString second,
                        bool cancel = false) {
            click(button(editor, "sceneComposeStep"));
            auto kindBox = editor->findChild<QComboBox *>("sceneWorkspaceAction");
            const int k = kindBox->findText(kind, Qt::MatchStartsWith);
            QVERIFY2(k >= 0, qPrintable(kind));
            kindBox->setCurrentIndex(k);
            auto position = editor->findChild<QComboBox *>("sceneWorkspaceInsertWhere");
            const int index = position->findText(where, Qt::MatchContains);
            QVERIFY2(index >= 0, qPrintable(where));
            position->setCurrentIndex(index);
            bool opened = false;
            QTimer::singleShot(0, [&] {
                auto d = qobject_cast<QDialog *>(QApplication::activeModalWidget());
                QVERIFY(d);
                opened = true;
                if (kind == "Dialogue") {
                    d->findChild<QLineEdit *>("sceneDialogueSpeaker")->setText(first);
                    d->findChild<QPlainTextEdit *>("sceneDialogueText")->setPlainText(second);
                    auto who = d->findChild<QComboBox *>("sceneDialogueCast");
                    const int entry = who->findData(slot);
                    QVERIFY(entry >= 0);
                    who->setCurrentIndex(entry);
                    auto faces = d->findChild<QComboBox *>("sceneDialoguePortrait");
                    QVERIFY(faces);
                    const int face = slot == 1 ? faces->findData(84)
                                               : faces->findText("Knight ·", Qt::MatchStartsWith);
                    QVERIFY2(face >= 0, qPrintable(faces->toolTip()));
                    QVERIFY(!faces->itemIcon(face).isNull());
                    faces->setCurrentIndex(face);
                } else {
                    d->findChild<QLineEdit *>("sceneChoiceOption1")->setText(first);
                    d->findChild<QLineEdit *>("sceneChoiceOption2")->setText(second);
                }
                if (cancel)
                    d->reject();
                else
                    ok(d);
            });
            click(button(editor, "sceneWorkspaceAdd"));
            QVERIFY(opened);
            if (!cancel)
                QVERIFY2(
                    stage->findChild<QLabel *>("scenePlacementHelp")->text().startsWith("Added"),
                    qPrintable(stage->findChild<QLabel *>("scenePlacementHelp")->text()));
        };
        step("Dialogue", "End of scene", 0, "Gatekeeper",
             "The east gate is barred. Which way do we go?");
        step("Dialogue", "End of scene", 1, "Dio",
             "The ferry still runs. Or we can raise the gate.");
        step("Choice", "End of scene", -1, "Raise the east gate", "Take the ferry");
        step("Dialogue", "Take the ferry", 1, "Dio", "This canceled line must never appear.", true);
        step("Dialogue", "Take the ferry", 1, "Dio",
             "The boat is waiting. Follow me to the river.");
        step("Dialogue", "Raise the east gate", 0, "Gatekeeper",
             "I have the key. The east gate is yours.");
        auto timeline = editor->findChild<QGraphicsView *>("sceneTimeline");
        QVERIFY(timeline);
        auto clipHasText = [&](const QString &text) {
            for (auto item : timeline->scene()->items())
                if (item->toolTip().contains(text))
                    return true;
            return false;
        };
        QVERIFY(clipHasText("Gatekeeper: The east gate is barred."));
        QVERIFY(clipHasText("Raise the east gate / Take the ferry"));
        QVERIFY(clipHasText("If “Take the ferry”\nDio: The boat is waiting."));
        QVERIFY(clipHasText("If “Raise the east gate”\nGatekeeper: I have the key."));

        auto rows = editor->findChild<QComboBox *>("cutsceneEventRow");
        const auto rowName = rows->itemText(rows->findData(4));
        QTimer::singleShot(0, [&] {
            auto row = qobject_cast<QInputDialog *>(QApplication::activeModalWidget());
            QVERIFY(row);
            row->setTextValue(rowName);
            row->accept();
            QTimer::singleShot(0, [&] {
                auto rule = qobject_cast<QDialog *>(QApplication::activeModalWidget());
                QVERIFY(rule);
                auto target = rule->findChild<QComboBox *>("eventTreeTarget");
                int site = target->findText("Mulsuk", Qt::MatchContains);
                QVERIFY2(site >= 0, qPrintable(target->currentText()));
                target->setCurrentIndex(site);
                ok(rule);
            });
        });
        click(button(editor, "sceneCreateTrigger"));
        QCOMPARE(rows->currentData().toInt(), 4);
        auto file = [&](QString action, QString path) {
            auto a = fileAction(window, action);
            QVERIFY(a);
            QTimer::singleShot(0, [path] { chooseFile(path); });
            a->trigger();
        };
        const auto jsonProject = out.filePath("The Last Ferry.json");
        file("Save project file", jsonProject);
        QVERIFY(QFileInfo(jsonProject).isFile());
        file("Load project file", jsonProject);
        file("Save sharing archive", archive);
        QVERIFY(QFileInfo::exists(archive));
        file("Load project file", archive);
        auto exportAction = fileAction(window, "Build and export ROM");
        QVERIFY(exportAction);
        QTimer::singleShot(0, [&] {
            auto d = qobject_cast<QDialog *>(QApplication::activeModalWidget());
            QVERIFY(d);
            auto confirm = button(d, "confirmRomExport");
            QTRY_VERIFY_WITH_TIMEOUT(confirm && confirm->isEnabled(), 60000);
            confirm->click();
            QTimer::singleShot(0, [filename] { chooseFile(filename); });
        });
        exportAction->trigger();
        auto done = button(&window, "romBuildClose");
        QTRY_VERIFY_WITH_TIMEOUT(done && done->isEnabled(), 120000);
        QVERIFY2(QFileInfo::exists(filename),
                 qPrintable(window.findChild<QPlainTextEdit *>("romBuildLog")->toPlainText()));
        click(done);

        // Read the exported artifact independently of the widgets which authored it.
        const auto manifest = Project::readProject(archive);
        auto saved = Project::fromRom(Rom::open(input));
        saved.applyManifest(manifest);
        auto exported = Project::fromRom(Rom::open(filename));
        exported.loadScenePrograms();
        exported.loadDialogues();
        const auto authored = saved.scenePrograms()->authoredScenes();
        QCOMPARE(authored.size(), 1);
        const auto id = SceneId::authored(authored.first().id);
        const auto program = exported.scenePrograms()->program(id);
        QCOMPARE(program.source, saved.scenePrograms()->program(id).source);
        const auto choices = SceneActions::choices(program);
        QCOMPARE(choices.size(), 1);
        const auto &question = program.commands[choices.first().command].operands;
        const auto answers = exported.dialogues()->entry(Dialogues::Table::Primary, question[1], question[2]);
        QVERIFY(!answers.contains("{T05}"));
        auto olderAnswers = answers;
        olderAnswers.replace("1. ", "1. {T05}").replace("2. ", "2. {T05}");
        QCOMPARE(SceneActions::choiceOptions(olderAnswers), SceneActions::choiceOptions(answers));
        int moves = 0;
        QStringList lines;
        for (int i = 0; i < program.commands.size(); ++i) {
            const auto &c = program.commands[i];
            if (c.opcode == 7 && c.operands[5] > 0)
                ++moves;
            if (c.opcode != 0xbf || i == choices.first().command)
                continue;
            const auto line = Dialogues::spokenFields(exported.dialogues()->entry(
                Dialogues::Table::Primary, c.operands[1], c.operands[2]));
            QVERIFY(line);
            lines << line->second;
            QCOMPARE(c.operands[3], line->first == "Dio" ? 1U : 0U);
            if (line->first == "Dio")
                QCOMPARE(c.operands[10], 84U);
            else
                QCOMPARE(saved.record(Table::Classes, int(c.operands[10])).name, QString("Knight"));
            QCOMPARE(c.operands[12], 0U);
            if (line->second.contains("key"))
                QCOMPARE(choices.first().option(i), 1);
            if (line->second.contains("boat"))
                QCOMPARE(choices.first().option(i), 2);
        }
        QCOMPARE(moves, 2);
        QCOMPARE(lines.size(), 4);
        QVERIFY(!lines.join(" ").contains("canceled"));
        auto bytes = exported.rom().bytes();
        Rom::updateChecksum(bytes);
        QCOMPARE(bytes, exported.rom().bytes());
    }

    void yumilRefusalAndPoseWorkflow() {
        const auto input = qEnvironmentVariable("LORDLY_TEST_ROM");
        if (input.isEmpty())
            QSKIP("US Rev 0 ROM required");
        QTemporaryDir temporary;
        QDir out(qEnvironmentVariable("LORDLY_CUTSCENE_UX_OUTPUT", temporary.path()));
        QVERIFY(QDir().mkpath(out.absolutePath()));
        const auto projectPath = out.filePath("Yumil Rescue Refusal.json");
        const auto filename = out.filePath(QFileInfo(input).fileName());
        if (QFileInfo::exists(filename))
            QVERIFY(QFile::remove(filename));

        QApplication::setAttribute(Qt::AA_DontUseNativeDialogs);
        QStandardPaths::setTestModeEnabled(true);
        applyEditorTheme(*qApp);
        QTimer dismissFailedDialog;
        connect(&dismissFailedDialog, &QTimer::timeout, [] {
            if (QTest::currentTestFailed())
                if (auto dialog = qobject_cast<QDialog *>(QApplication::activeModalWidget()))
                    dialog->reject();
        });
        dismissFailedDialog.start(200);

        auto reference = Project::fromRom(Rom::open(input));
        reference.loadScenePrograms();
        const quint32 s22Key = reference.scenePrograms()->original().selectors().at(22);
        const quint32 worldBlankKey = 0x1fa8bf4U - 0x594284U;

        MainWindow window;
        window.resize(1540, 1000);
        window.show();
        window.loadRom(input);
        QTRY_VERIFY_WITH_TIMEOUT(window.findChild<QTabWidget *>("storylineTabs"), 30000);
        auto *storyline = window.findChild<QTabWidget *>("storylineTabs");
        tab(qobject_cast<QTabWidget *>(window.centralWidget()), "Story and Cutscenes");
        tab(storyline, "Cutscenes");
        auto *cutscenes = storyline->findChild<CutsceneEditor *>();
        auto *scenes = cutscenes->findChild<QListWidget *>("cutsceneScenes");
        QTRY_VERIFY_WITH_TIMEOUT(scenes && scenes->count() > 1000, 30000);

        // 1. Technical tabs hidden by default; select Scene 22 (Yumil Rescue)
        auto *techToggle = cutscenes->findChild<QPushButton *>("sceneToggleTechnicalTabs");
        QVERIFY(techToggle && !techToggle->isChecked());
        for (int i = 0; i < scenes->count(); ++i) {
            if (scenes->item(i)->data(Qt::UserRole).toUInt() == s22Key &&
                scenes->item(i)->data(Qt::UserRole + 1).toString().isEmpty()) {
                scenes->setCurrentRow(i);
                break;
            }
        }
        QCOMPARE(scenes->currentItem()->data(Qt::UserRole).toUInt(), s22Key);
        auto *provLabel = cutscenes->findChild<QLabel *>("sceneProvenanceLabel");
        QVERIFY(provLabel && provLabel->isVisible() && provLabel->text().contains("Row 5"));

        // 2. Preview advances cleanly past 0xbc (word 107) without halting
        auto *stage = cutscenes->findChild<ScenePreview *>();
        auto *stepBtn = stage->findChild<QPushButton *>("sceneStep");
        auto *confirmBtn = stage->findChild<QPushButton *>("panelConfirm");
        auto *daytimeBox = stage->findChild<QComboBox *>("scenePreviewDaytime");
        QVERIFY(stage && stepBtn && confirmBtn && daytimeBox);
        for (int i = 0; i < 240 && !stage->property("sceneStopped").toBool(); ++i) {
            if (i % 20 == 0 && confirmBtn->isVisible())
                confirmBtn->click();
            else
                stepBtn->click();
        }
        QVERIFY2(!stage->property("sceneStopped").toBool(),
                 qPrintable(stage->findChild<QLabel *>("scenePlaybackStatus")->text()));
        QVERIFY(stage->commandTimes().contains(107));

        // 3. All 21 retail dialogue windows display speaker + text; select [184] ("All rebels deserve to die")
        auto *actionEditor = cutscenes->findChild<SceneActionEditor *>();
        auto *actionList = actionEditor->findChild<QListWidget *>("sceneActionList");
        QVERIFY(actionEditor && actionList);
        int dialogueRows = 0, rebelsRow = -1;
        for (int r = 0; r < actionList->count(); ++r) {
            const auto txt = actionList->item(r)->text();
            if (txt.contains("Dialogue · ") || txt.contains("Dialogue window · ")) {
                ++dialogueRows;
                if (txt.contains("All rebels deserve to die"))
                    rebelsRow = r;
            }
        }
        QCOMPARE(dialogueRows, 21);
        QVERIFY2(rebelsRow >= 0, "Retail @a@c line [105] must appear with speaker & summary");
        actionList->setCurrentRow(rebelsRow);

        // 4. + Choice with Magnus cast preset
        QTimer::singleShot(0, [&] {
            auto *d = qobject_cast<QDialog *>(QApplication::activeModalWidget());
            QVERIFY(d);
            auto *preset = d->findChild<QComboBox *>("sceneDialogueCastPreset");
            QVERIFY(preset);
            const int magIdx = preset->findText("Magnus", Qt::MatchContains);
            QVERIFY(magIdx >= 0);
            preset->setCurrentIndex(magIdx);
            QMetaObject::invokeMethod(preset, "activated", Q_ARG(int, magIdx));
            d->findChild<QLineEdit *>("sceneChoiceOption1")->setText("Follow orders");
            d->findChild<QLineEdit *>("sceneChoiceOption2")->setText("Refuse to kill them");
            ok(d);
        });
        click(button(actionEditor, "sceneQuickAddChoice"));

        // 5. Select the second answer and build its refusal branch with Quick Add.
        int opt2Header = -1;
        for (int r = 0; r < actionList->count(); ++r)
            if (actionList->item(r)->text().startsWith("Option 2: “Refuse to kill them”"))
                opt2Header = r;
        QVERIFY2(opt2Header >= 0, "Choice must render selectable Option 2 branch header");
        actionList->setCurrentRow(opt2Header);

        // 5a. + Flag -> Create Flag 256 "Refused Rhade Orders" = ON
        click(button(actionEditor, "sceneQuickAddFlag"));
        QTimer::singleShot(0, [&] {
            auto *in = qobject_cast<QInputDialog *>(QApplication::activeModalWidget());
            QVERIFY(in);
            in->setTextValue("Refused Rhade Orders");
            in->accept();
        });
        click(button(actionEditor, "sceneCreateFlag"));
        auto *flagCombo = actionEditor->findChild<QComboBox *>("sceneStoryFlag");
        QVERIFY(flagCombo);
        QCOMPARE(flagCombo->currentData().toInt(), 256);
        auto *flagStateCombo = actionEditor->findChild<QComboBox *>("sceneStoryFlagState");
        QVERIFY(flagStateCombo);
        flagStateCombo->setCurrentIndex(flagStateCombo->findData(1));

        // 5b. + Dialogue -> Magnus (@%0 player speaker) refusal line
        QTimer::singleShot(0, [&] {
            auto *d = qobject_cast<QDialog *>(QApplication::activeModalWidget());
            QVERIFY(d);
            auto *preset = d->findChild<QComboBox *>("sceneDialogueCastPreset");
            const int magIdx = preset->findText("Magnus", Qt::MatchContains);
            QVERIFY(magIdx >= 0);
            preset->setCurrentIndex(magIdx);
            QMetaObject::invokeMethod(preset, "activated", Q_ARG(int, magIdx));
            QVERIFY(d->findChild<QCheckBox *>("sceneDialoguePlayerSpeaker")->isChecked());
            d->findChild<QPlainTextEdit *>("sceneDialogueText")
                ->setPlainText("I won't slaughter unarmed prisoners, Rhade!");
            ok(d);
        });
        click(button(actionEditor, "sceneQuickAddDialogue"));

        // 5c. + Animation -> Rhade (Actor 2, Bank 3) Key 201
        auto addRhadeKey = [&](int wantedKey, bool waitFinish) {
            QTimer::singleShot(0, [&, wantedKey, waitFinish] {
                auto *d = qobject_cast<QDialog *>(QApplication::activeModalWidget());
                QVERIFY(d);
                auto *target = d->findChild<QComboBox *>("scenePoseTarget");
                QVERIFY(target);
                const int rhadeIdx = target->findText("Rhade", Qt::MatchContains);
                QVERIFY2(rhadeIdx >= 0, qPrintable(target->currentText()));
                target->setCurrentIndex(rhadeIdx);
                auto *grid = d->findChild<QListWidget *>("sceneKeyGrid");
                QVERIFY(grid && grid->count() > 0);
                bool foundKey = false;
                for (int i = 0; i < grid->count(); ++i) {
                    if (grid->item(i)->data(Qt::UserRole + 1).toInt() == wantedKey) {
                        grid->setCurrentItem(grid->item(i));
                        foundKey = true;
                        break;
                    }
                }
                QVERIFY2(foundKey, qPrintable(QString("Missing Rhade key %1").arg(wantedKey)));
                auto *waitBox = d->findChild<QCheckBox *>("scenePoseWaitFinish");
                QVERIFY(waitBox && waitBox->isEnabled());
                waitBox->setChecked(waitFinish);
                ok(d);
            });
            click(button(actionEditor, "sceneQuickAddPose"));
        };
        addRhadeKey(201, false);

        // 5d. + Dialogue -> Rhade Variant 1 + @k shake + @%0 dynamic player name
        QTimer::singleShot(0, [&] {
            auto *d = qobject_cast<QDialog *>(QApplication::activeModalWidget());
            QVERIFY(d);
            auto *preset = d->findChild<QComboBox *>("sceneDialogueCastPreset");
            const int rhIdx = preset->findText("Rhade", Qt::MatchContains);
            QVERIFY(rhIdx >= 0);
            preset->setCurrentIndex(rhIdx);
            QMetaObject::invokeMethod(preset, "activated", Q_ARG(int, rhIdx));
            auto *variant = d->findChild<QComboBox *>("sceneDialoguePortraitVariant");
            QVERIFY(variant);
            variant->setCurrentIndex(variant->findData(1));
            auto *shake = d->findChild<QCheckBox *>("sceneDialogueShake");
            QVERIFY(shake);
            shake->setChecked(true);
            auto *textEdit = d->findChild<QPlainTextEdit *>("sceneDialogueText");
            textEdit->clear();
            click(button(d, "sceneDialogueInsertPlayerName"));
            textEdit->insertPlainText(", defy me again and you hang with them!");
            ok(d);
        });
        click(button(actionEditor, "sceneQuickAddDialogue"));

        // 5e. + Animation -> Rhade Key 221 (with 0x0f completion wait!) & Key 0 (idle)
        addRhadeKey(221, true);
        addRhadeKey(0, false);

        // 6. Change existing animation key & facing via inline Pose Card + sceneChangePoseDialog
        QVERIFY(actionEditor->findChild<QWidget *>("sceneInlinePoseCard") &&
                actionEditor->findChild<QWidget *>("sceneInlinePoseCard")->isVisible());
        click(button(actionEditor, "scenePoseFacing2"));
        QCOMPARE(actionEditor->findChild<QLineEdit *>("sceneActionField3")->text(), QString("2"));
        auto changeKeyTo = [&](int wantedKey) {
            QTimer::singleShot(0, [&, wantedKey] {
                auto *d = qobject_cast<QDialog *>(QApplication::activeModalWidget());
                QVERIFY(d);
                auto *grid = d->findChild<QListWidget *>("sceneKeyGrid");
                QVERIFY(grid);
                for (int i = 0; i < grid->count(); ++i)
                    if (grid->item(i)->data(Qt::UserRole + 1).toInt() == wantedKey) {
                        grid->setCurrentItem(grid->item(i));
                        break;
                    }
                ok(d);
            });
            click(button(actionEditor, "sceneActionChoosePose"));
        };
        changeKeyTo(201);
        QCOMPARE(actionEditor->findChild<QLineEdit *>("sceneActionField2")->text(), QString("201"));
        changeKeyTo(0);
        QCOMPARE(actionEditor->findChild<QLineEdit *>("sceneActionField2")->text(), QString("0"));

        // 7. Scrub Option 2 in ScenePreview & verify Flag 256 is set during preview playback
        auto *choicePath = stage->findChild<QComboBox *>("sceneChoicePath");
        QVERIFY(choicePath && choicePath->isVisible() && choicePath->count() == 2);
        int flagActionRow = -1;
        for (int r = 0; r < actionList->count(); ++r)
            if (actionList->item(r)->text().contains("Option 2") &&
                actionList->item(r)->text().contains("Set story flag"))
                flagActionRow = r;
        QVERIFY(flagActionRow >= 0);
        actionList->setCurrentRow(flagActionRow);
        const int afterFlagRow = flagActionRow + 1;
        const int afterFlagCmd = actionList->item(afterFlagRow)->data(Qt::UserRole).toInt();
        // Activate the step after Set story flag so seekToCommand executes 0x8e in Option 2
        QMetaObject::invokeMethod(actionEditor, "actionActivated", Q_ARG(int, afterFlagCmd));
        QTRY_VERIFY_WITH_TIMEOUT(
            stage->findChild<QLabel *>("scenePlaybackStatus")
                ->text()
                .contains("Refused Rhade Orders set"),
            20000);
        QCOMPARE(choicePath->currentData().toInt(), 2);

        // 8. Link Flag 256 into Event Row 6 with squadState (0x71 0x68) & verify Story Flags Hub
        actionList->setCurrentRow(flagActionRow);
        QTimer::singleShot(0, [&] {
            auto *useDlg = qobject_cast<QDialog *>(QApplication::activeModalWidget());
            QVERIFY(useDlg);
            auto *evList = useDlg->findChild<QListWidget *>("useFlagEventList");
            QVERIFY(evList);
            for (int i = 0; i < evList->count(); ++i)
                if (evList->item(i)->data(Qt::UserRole).toInt() == 6) {
                    evList->setCurrentRow(i);
                    break;
                }
            useDlg->accept();
            QTimer::singleShot(0, [&] {
                auto *treeDlg = qobject_cast<QDialog *>(QApplication::activeModalWidget());
                QVERIFY(treeDlg);
                auto *tree = treeDlg->findChild<QTreeWidget *>("eventTreeSteps");
                QVERIFY(tree && tree->topLevelItemCount() == 1);
                auto *thenBranch = tree->topLevelItem(0)->child(1);
                QVERIFY(thenBranch);
                tree->setCurrentItem(thenBranch);
                QTimer::singleShot(0, [&] {
                    auto *picker = qobject_cast<QDialog *>(QApplication::activeModalWidget());
                    QVERIFY(picker);
                    auto *tbl = picker->findChild<QTableWidget *>();
                    QVERIFY(tbl);
                    for (int r = 0; r < tbl->rowCount(); ++r)
                        if (tbl->item(r, 0)->data(Qt::UserRole).toString() == "squadState") {
                            tbl->setCurrentCell(r, 0);
                            break;
                        }
                    picker->accept();
                });
                click(button(treeDlg, "eventTreeAddAction"));
                auto *presentBox = treeDlg->findChild<QCheckBox *>("eventSquadPresent");
                auto *hostileBox = treeDlg->findChild<QCheckBox *>("eventSquadHostile");
                QVERIFY(presentBox && hostileBox);
                presentBox->setChecked(false);
                hostileBox->setChecked(false);
                ok(treeDlg);
            });
        });
        click(button(actionEditor, "sceneUseFlagInEvent"));

        tab(storyline, "Story Flags");
        auto *flagsHub = storyline->findChild<StoryFlagsEditor *>();
        QVERIFY(flagsHub);
        flagsHub->selectFlag(256);
        auto *producers = flagsHub->findChild<QListWidget *>("storyFlagsProducers");
        auto *consumers = flagsHub->findChild<QListWidget *>("storyFlagsConsumers");
        QVERIFY(producers && consumers);
        QCOMPARE(producers->count(), 1);
        QCOMPARE(consumers->count(), 1);
        producers->setCurrentRow(0);
        click(button(flagsHub, "storyFlagsOpenProducer"));
        QCOMPARE(storyline->tabText(storyline->currentIndex()), QString("Cutscenes"));

        // 9. Class-body (0x2a, decoder_mode == 1) animation key add & change without corruption
        auto *rowFilter = cutscenes->findChild<QComboBox *>("cutsceneEventRow");
        if (rowFilter && rowFilter->currentIndex() != 0)
            rowFilter->setCurrentIndex(0);
        for (int i = 0; i < scenes->count(); ++i) {
            if (scenes->item(i)->data(Qt::UserRole).toUInt() == worldBlankKey &&
                scenes->item(i)->data(Qt::UserRole + 1).toString().isEmpty()) {
                scenes->setCurrentRow(i);
                break;
            }
        }
        QTimer::singleShot(0, [&] {
            auto *d = qobject_cast<QDialog *>(QApplication::activeModalWidget());
            QVERIFY(d);
            d->findChild<QLineEdit *>("newSceneName")->setText("Class Body Pose Test");
            ok(d);
        });
        click(button(cutscenes, "sceneCreate"));
        const auto authoredUuid = scenes->currentItem()->data(Qt::UserRole + 1).toString();
        QVERIFY(!authoredUuid.isEmpty());
        auto *kindCombo = actionEditor->findChild<QComboBox *>("sceneActionKind");
        kindCombo->setCurrentIndex(kindCombo->findData(0x2a));
        click(button(actionEditor, "sceneActionInsert"));
        actionEditor->findChild<QLineEdit *>("sceneActionField1")->setText("84");
        actionEditor->findChild<QLineEdit *>("sceneActionField2")->setText("84");

        // Add a new class-body pose step via + Animation -> must emit opcode 0x2a, never 0x03!
        QTimer::singleShot(0, [&] {
            auto *d = qobject_cast<QDialog *>(QApplication::activeModalWidget());
            QVERIFY(d);
            auto *kindBox = d->findChild<QComboBox *>("sceneKeyKind");
            QVERIFY(kindBox && kindBox->currentIndex() == 2);
            auto *grid = d->findChild<QListWidget *>("sceneKeyGrid");
            QVERIFY(grid && grid->count() > 1);
            for (int i = 0; i < grid->count(); ++i)
                if (grid->item(i)->data(Qt::UserRole + 1).toInt() == 5) {
                    grid->setCurrentItem(grid->item(i));
                    break;
                }
            ok(d);
        });
        click(button(actionEditor, "sceneQuickAddPose"));
        QCOMPARE(actionEditor->findChild<QLineEdit *>("sceneActionField1")->text(), QString("-1"));
        QCOMPARE(actionEditor->findChild<QLineEdit *>("sceneActionField2")->text(), QString("-1"));
        QCOMPARE(actionEditor->findChild<QLineEdit *>("sceneActionField3")->text(), QString("5"));
        {
            QVERIFY(actionList->currentItem()->text().contains("Set Actor class and pose"));
            const int selCmd = actionList->currentItem()->data(Qt::UserRole).toInt();
            auto *cmdTable = cutscenes->findChild<QTableWidget *>("cutsceneCommands");
            QVERIFY(cmdTable && selCmd >= 0 && selCmd < cmdTable->rowCount());
            QCOMPARE(cmdTable->item(selCmd, 1)->text(), QString("actor_body_pose_program_start"));
        }

        // Change that class-body pose via Change animation key… -> must remain 0x2a!
        QTimer::singleShot(0, [&] {
            auto *d = qobject_cast<QDialog *>(QApplication::activeModalWidget());
            QVERIFY(d);
            auto *kindBox = d->findChild<QComboBox *>("sceneKeyKind");
            QVERIFY(kindBox && kindBox->currentIndex() == 2);
            auto *grid = d->findChild<QListWidget *>("sceneKeyGrid");
            QVERIFY(grid);
            for (int i = 0; i < grid->count(); ++i)
                if (grid->item(i)->data(Qt::UserRole + 1).toInt() == 0) {
                    grid->setCurrentItem(grid->item(i));
                    break;
                }
            ok(d);
        });
        click(button(actionEditor, "sceneActionChoosePose"));
        QCOMPARE(actionEditor->findChild<QLineEdit *>("sceneActionField3")->text(), QString("0"));
        {
            const int selCmd = actionList->currentItem()->data(Qt::UserRole).toInt();
            auto *cmdTable = cutscenes->findChild<QTableWidget *>("cutsceneCommands");
            QVERIFY(cmdTable && selCmd >= 0 && selCmd < cmdTable->rowCount());
            QCOMPARE(cmdTable->item(selCmd, 1)->text(), QString("actor_body_pose_program_start"));
        }

        // Remove temporary authored world scene so exported ROM is a pure Yumil Rescue Refusal patch
        auto *sceneOpts = cutscenes->findChild<QPushButton *>("sceneOptions");
        if (sceneOpts && !sceneOpts->isChecked())
            sceneOpts->setChecked(true);
        click(button(cutscenes, "sceneRemove"));

        // 10. Save project & export candidate ROM through the full N64 compiler pipeline
        auto saveAction = fileAction(window, "Save project file");
        QVERIFY(saveAction);
        QTimer::singleShot(0, [projectPath] { chooseFile(projectPath); });
        saveAction->trigger();
        QVERIFY(QFileInfo::exists(projectPath));

        auto exportAction = fileAction(window, "Build and export ROM");
        QVERIFY(exportAction);
        QTimer::singleShot(0, [&] {
            auto *d = qobject_cast<QDialog *>(QApplication::activeModalWidget());
            QVERIFY(d);
            auto *confirm = button(d, "confirmRomExport");
            QTRY_VERIFY_WITH_TIMEOUT(confirm && confirm->isEnabled(), 60000);
            confirm->click();
            QTimer::singleShot(0, [filename] { chooseFile(filename); });
        });
        exportAction->trigger();
        auto *done = button(&window, "romBuildClose");
        QTRY_VERIFY_WITH_TIMEOUT(done && done->isEnabled(), 120000);
        QVERIFY2(QFileInfo::exists(filename),
                 qPrintable(window.findChild<QPlainTextEdit *>("romBuildLog")->toPlainText()));
        click(done);

        // 11. Independently reopen exported ROM and verify CRC, SceneLogic runtime, Scene 22 & Row 6
        const auto exportedRom = Rom::open(filename);
        auto crcCheck = exportedRom.bytes();
        Rom::updateChecksum(crcCheck);
        QCOMPARE(crcCheck, exportedRom.bytes());
        QVERIFY(hasSceneLogicRuntime(exportedRom));

        auto exported = Project::fromRom(exportedRom);
        exported.loadScenePrograms();
        exported.loadDialogues();
        exported.loadSceneEvents();
        const SceneId exp22(exported.scenePrograms()->original().selectors().at(22));
        const auto prog22 = exported.scenePrograms()->program(exp22);
        const auto choices22 = SceneActions::choices(prog22);
        QCOMPARE(choices22.size(), 1);
        QCOMPARE(prog22.commands[737].operands[6], 192U);
        QCOMPARE(prog22.commands[choices22.first().command].operands[6], 0U);

        bool sawFlag256 = false, sawPoseWait = false, sawShake = false, sawPlayerMacro = false;
        for (int i = choices22.first().secondBegin; i < choices22.first().secondEnd; ++i) {
            const auto &c = prog22.commands[i];
            if (c.opcode == 0x8e && c.operands == QVector<quint32>{0x4c430100U, 1U})
                sawFlag256 = true;
            if (c.opcode == 0x0f && c.operands.size() == 3 && c.operands[2] == 2U)
                sawPoseWait = true;
            if (c.opcode == 0xbf && c.operands.size() == 13) {
                QCOMPARE(c.operands[6], 0U);
                const auto lineBytes = exported.dialogues()->entry(
                    Dialogues::Table::Primary, c.operands[1], c.operands[2] & 0x3fff);
                if (lineBytes.contains("@k")) {
                    sawShake = true;
                    QVERIFY(lineBytes.contains("@%0"));
                    QCOMPARE(c.operands[10], 112U);
                    QCOMPARE(c.operands[11], 1U);
                }
                if (Dialogues::summarize(lineBytes).playerSpeaker) {
                    sawPlayerMacro = true;
                    QCOMPARE(c.operands[10], 81U);
                }
            }
        }
        QVERIFY(sawFlag256);
        QVERIFY(sawPoseWait);
        QVERIFY(sawShake);
        QVERIFY(sawPlayerMacro);
        QVERIFY(exported.sceneEvents()->program(6).contains(QByteArray::fromHex("7168")));
    }

    void streamlinedEpilogueFromEventRowWorkflow() {
        const auto input = qEnvironmentVariable("LORDLY_TEST_ROM");
        const auto tools = qEnvironmentVariable("LORDLY_N64_TOOLCHAIN");
        if (input.isEmpty() || tools.isEmpty())
            QSKIP("US Rev 0 ROM and N64 toolchain required");

        QTemporaryDir temporary;
        QDir out(qEnvironmentVariable("LORDLY_PHASE2_UX_OUTPUT", temporary.path()));
        QVERIFY(QDir().mkpath(out.absolutePath()));
        const auto shotDir = qEnvironmentVariable("LORDLY_PHASE2_SCREENSHOT_DIR");
        if (!shotDir.isEmpty())
            QVERIFY(QDir().mkpath(shotDir));
        const auto filename = out.filePath(QFileInfo(input).fileName());
        if (QFileInfo::exists(filename))
            QFile::remove(filename);

        QApplication::setAttribute(Qt::AA_DontUseNativeDialogs);
        QStandardPaths::setTestModeEnabled(true);
        applyEditorTheme(*qApp);

        QTimer dismissFailedDialog;
        connect(&dismissFailedDialog, &QTimer::timeout, [] {
            if (QTest::currentTestFailed())
                if (auto dialog = qobject_cast<QDialog *>(QApplication::activeModalWidget()))
                    dialog->reject();
        });
        dismissFailedDialog.start(200);

        MainWindow window;
        window.resize(1540, 1000);
        window.show();
        window.loadRom(input);
        QTRY_VERIFY_WITH_TIMEOUT(window.findChild<QTabWidget *>("storylineTabs"), 30000);

        auto *storyline = window.findChild<QTabWidget *>("storylineTabs");
        tab(qobject_cast<QTabWidget *>(window.centralWidget()), "Story and Cutscenes");

        // 1. Start directly in Event rows -> jump to Row 5 (Sparks / Volmus Mine I) -> Mission completion
        tab(storyline, "Event rows");
        auto *programSearch = storyline->findChild<QLineEdit *>("storylineEventProgramSearch");
        QVERIFY(programSearch);
        programSearch->setText("5");
        QMetaObject::invokeMethod(programSearch, "returnPressed");
        QCoreApplication::processEvents();
        auto *rowCombo = storyline->findChild<QComboBox *>("storylineEventRow");
        QVERIFY(rowCombo);
        QCOMPARE(rowCombo->currentData().toInt(), 5);

        auto *eventsView = storyline->findChild<QWidget *>("storyEventsView");
        QVERIFY(eventsView);
        auto *triggerFilter = eventsView->findChild<QComboBox *>("storyTriggerFilter");
        QVERIFY(triggerFilter);
        const int compIdx = triggerFilter->findText("Scenario completion", Qt::MatchContains);
        QVERIFY(compIdx >= 0);
        triggerFilter->setCurrentIndex(compIdx);
        QCoreApplication::processEvents();

        // 2. Click + Cutscene rule… -> verify friendly ruleRelativeTo, create Flag 256 & New cutscene… inline, then Save & Open Stage!
        int deduplicatedStageCount = 0;
        bool templatePreselectedRoom = false;
        bool friendlyRuleTitleSeen = false;
        QTimer::singleShot(0, [&] {
            auto *treeDlg = qobject_cast<QDialog *>(QApplication::activeModalWidget());
            QVERIFY(treeDlg);
            auto *relCombo = treeDlg->findChild<QComboBox *>("ruleRelativeTo");
            QVERIFY(relCombo && relCombo->count() >= 2);
            friendlyRuleTitleSeen =
                relCombo->currentText().contains("victory", Qt::CaseInsensitive) &&
                !relCombo->currentText().contains("event 17", Qt::CaseInsensitive);
            auto *hint = treeDlg->findChild<QLabel *>("eventTreePlacementHint");
            QVERIFY(hint && hint->isVisible() &&
                    hint->text().contains("save screen", Qt::CaseInsensitive));

            // Create new cutscene directly inside EventTreeDialog!
            QTimer::singleShot(0, [&] {
                auto *createDlg = qobject_cast<QDialog *>(QApplication::activeModalWidget());
                QVERIFY(createDlg && createDlg->objectName() == "sceneCreateDialog");
                auto *tmpl = createDlg->findChild<QComboBox *>("newSceneTemplate");
                QVERIFY(tmpl);
                deduplicatedStageCount = tmpl->count();
                templatePreselectedRoom = tmpl->currentText().startsWith("Room ·");
                createDlg->findChild<QLineEdit *>("newSceneName")
                    ->setText("Rhade Warns Jeal About Magnus");
                if (!shotDir.isEmpty()) {
                    QCoreApplication::processEvents();
                    createDlg->grab().save(QDir(shotDir).filePath("phase2_1_stage_presets_dialog.png"));
                }
                ok(createDlg);
            });
            click(button(treeDlg, "eventTreeCreateScene"));
            QCOMPARE(treeDlg->findChild<QLineEdit *>("eventTreeName")->text(),
                     QString("Rhade Warns Jeal About Magnus"));
            if (!shotDir.isEmpty()) {
                QCoreApplication::processEvents();
                treeDlg->grab().save(QDir(shotDir).filePath("phase2_2_event_tree_inline_scene.png"));
            }
            click(button(treeDlg, "eventTreeOpenScene"));
        });
        click(button(eventsView, "storyQuickCutsceneRule"));

        QVERIFY2(friendlyRuleTitleSeen, "ruleRelativeTo must show EventFlowEditor's friendly rule title");
        QVERIFY2(deduplicatedStageCount > 10 && deduplicatedStageCount < 150,
                 qPrintable(QString("Expected deduplicated stage presets, got %1")
                                .arg(deduplicatedStageCount)));
        QVERIFY2(templatePreselectedRoom, "Mission 2 completion must pre-select Scene 28's Room stage");

        // 3. Verify Save & Open Stage jumped straight to Cutscenes with our new scene pinned at Row 0!
        auto *cutscenes = storyline->findChild<CutsceneEditor *>();
        QVERIFY(cutscenes && storyline->currentWidget() == cutscenes);
        auto *scenesList = cutscenes->findChild<QListWidget *>("cutsceneScenes");
        QVERIFY(scenesList);
        QCOMPARE(scenesList->currentRow(), 0);
        QCOMPARE(scenesList->item(0)->text(), QString("Rhade Warns Jeal About Magnus"));
        auto *modOnlyBtn = cutscenes->findChild<QPushButton *>("cutsceneModifiedOnly");
        QVERIFY(modOnlyBtn && modOnlyBtn->text().contains("(1)"));

        auto *actionEditor = cutscenes->findChild<SceneActionEditor *>();
        auto *actionList = actionEditor->findChild<QListWidget *>("sceneActionList");
        auto *stage = cutscenes->findChild<ScenePreview *>();
        auto *timeline = cutscenes->findChild<SceneTimeline *>();
        QVERIFY(actionEditor && actionList && stage && timeline);

        // 4. Add Rhade & Jeal via + Actor Character Presets -> verify auto-staggered marks & compass facings!
        auto addCharacterActor = [&](const QString &charQuery, int expectedFacing, double expectedX,
                                     const QString &shotName) {
            QTimer::singleShot(0, [&, charQuery, expectedFacing, expectedX, shotName] {
                auto *d = qobject_cast<QDialog *>(QApplication::activeModalWidget());
                QVERIFY(d && d->objectName() == "scenePoseComposerDialog");
                auto *preset = d->findChild<QComboBox *>("scenePoseCharacterPreset");
                QVERIFY(preset);
                const int pIdx = preset->findText(charQuery, Qt::MatchContains);
                QVERIFY2(pIdx >= 0, qPrintable("Missing character preset " + charQuery));
                preset->setCurrentIndex(pIdx);
                QMetaObject::invokeMethod(preset, "activated", Q_ARG(int, pIdx));
                auto *facingBtn = d->findChild<QPushButton *>(
                    QString("sceneComposerFacing%1").arg(expectedFacing));
                QVERIFY(facingBtn && facingBtn->isChecked());
                auto *xSpin = d->findChild<QDoubleSpinBox *>("scenePoseStartX");
                QVERIFY(xSpin);
                QCOMPARE(xSpin->value(), expectedX);
                if (!shotDir.isEmpty() && !shotName.isEmpty()) {
                    QCoreApplication::processEvents();
                    d->grab().save(QDir(shotDir).filePath(shotName));
                }
                ok(d);
            });
            click(button(actionEditor, "sceneQuickAddActor"));
        };
        addCharacterActor("Rhade", 0, -24.0, "phase2_3_actor_preset_compass.png");
        addCharacterActor("Jeal", 3, 18.0, {});

        // 5. Verify Stage & Cast Setup header is at Row 0, collapse it, and click + Dialogue directly!
        QVERIFY(actionList->item(0)->text().contains("Stage & Cast Setup"));
        if (!actionList->item(1)->isHidden()) {
            actionList->setCurrentRow(0);
            QTest::mouseClick(actionList->viewport(), Qt::LeftButton, Qt::NoModifier,
                              actionList->visualItemRect(actionList->item(0)).center());
            QCoreApplication::processEvents();
        }
        QVERIFY(actionList->item(1)->isHidden());
        actionList->setCurrentRow(0);

        // 5a. Add Rhade's line using 1-click speaker chip
        QTimer::singleShot(0, [&] {
            auto *d = qobject_cast<QDialog *>(QApplication::activeModalWidget());
            QVERIFY(d && d->objectName() == "sceneDialogueDialog");
            click(button(d, "sceneDialogueCastChip0"));
            QCOMPARE(d->findChild<QLineEdit *>("sceneDialogueSpeaker")->text(), QString("Rhade"));
            d->findChild<QPlainTextEdit *>("sceneDialogueText")
                ->setPlainText("Jeal. Keep your eyes on @%0 from this day forward.");
            click(button(d, "sceneDialogueAutoWrap"));
            ok(d);
        });
        click(button(actionEditor, "sceneQuickAddDialogue"));

        // 5b. Add Jeal's multi-page reply using 1-click speaker chip (verifying Portrait 150 Variant 1!), Auto-wrap, and Page 2 preview!
        QTimer::singleShot(0, [&] {
            auto *d = qobject_cast<QDialog *>(QApplication::activeModalWidget());
            QVERIFY(d && d->objectName() == "sceneDialogueDialog");
            click(button(d, "sceneDialogueCastChip1"));
            QCOMPARE(d->findChild<QLineEdit *>("sceneDialogueSpeaker")->text(), QString("Jeal"));
            QCOMPARE(d->findChild<QComboBox *>("sceneDialoguePortrait")->currentData().toInt(), 150);
            QCOMPARE(
                d->findChild<QComboBox *>("sceneDialoguePortraitVariant")->currentData().toInt(),
                1);
            d->findChild<QPlainTextEdit *>("sceneDialogueText")
                ->setPlainText("Understood, Commander Rhade. @%0 showed dangerous sympathy for the "
                               "rebels at Volmus Mine, and I will report his every move.");
            click(button(d, "sceneDialogueAutoWrap"));
            auto *nextPg = button(d, "sceneDialogueNextPage");
            QVERIFY(nextPg && nextPg->isEnabled());
            click(nextPg);
            QVERIFY(d->findChild<QLabel *>("sceneDialoguePageLabel")->text().startsWith("Page 2 /"));
            if (!shotDir.isEmpty()) {
                QTest::qWait(120);
                QCoreApplication::processEvents();
                d->grab().save(QDir(shotDir).filePath("phase2_4_dialogue_width_and_pages.png"));
            }
            ok(d);
        });
        click(button(actionEditor, "sceneQuickAddDialogue"));

        // 6. Verify Inline Dialogue Card hides raw 0xbf fields, settled speech-bubble seek works, and Cast/Timeline show Rhade & Jeal!
        auto *inlineCard = actionEditor->findChild<QWidget *>("sceneInlineDialogueCard");
        auto *advFields = actionEditor->findChild<QWidget *>("sceneAdvancedDialogueFields");
        QVERIFY(inlineCard && inlineCard->isVisible());
        QVERIFY(advFields && !advFields->isVisible());

        // Select Rhade's Dialogue step in Step List -> Stage must settle to focusedDialogueState 3 or 6!
        int rhadeLineRow = -1;
        for (int r = 0; r < actionList->count(); ++r)
            if (!actionList->item(r)->isHidden() &&
                actionList->item(r)->text().contains("Rhade:")) {
                rhadeLineRow = r;
                break;
            }
        QVERIFY(rhadeLineRow >= 0);
        actionList->setCurrentRow(rhadeLineRow);
        QTRY_VERIFY_WITH_TIMEOUT(
            stage->property("sceneFocusedDialogueState").toInt() == 3 ||
                stage->property("sceneFocusedDialogueState").toInt() == 6,
            15000);

        auto *castCombo = stage->findChild<QComboBox *>("sceneLiveActors");
        QVERIFY(castCombo && castCombo->count() == 2);
        QCOMPARE(castCombo->itemText(0), QString("Rhade (Actor 0)"));
        QCOMPARE(castCombo->itemText(1), QString("Jeal (Actor 1)"));

        bool sawRhadeTrack = false, sawJealTrack = false;
        for (auto *gi : timeline->scene()->items())
            if (auto *txt = qgraphicsitem_cast<QGraphicsSimpleTextItem *>(gi)) {
                sawRhadeTrack |= txt->text().contains("Rhade (Actor 0)") ||
                                 txt->toolTip() == "Rhade (Actor 0)";
                sawJealTrack |= txt->text().contains("Jeal (Actor 1)") ||
                                txt->toolTip() == "Jeal (Actor 1)";
            }
        QVERIFY2(sawRhadeTrack && sawJealTrack, "SceneTimeline must label Actor lanes with cast names");

        if (!shotDir.isEmpty()) {
            QCoreApplication::processEvents();
            window.grab().save(QDir(shotDir).filePath("phase2_5_workspace_overview.png"));
        }

        // 7. Export ROM & verify binary readback
        auto exportAction = fileAction(window, "Build and export ROM");
        QVERIFY(exportAction);
        QTimer::singleShot(0, [&] {
            auto *d = qobject_cast<QDialog *>(QApplication::activeModalWidget());
            QVERIFY(d);
            auto *confirm = button(d, "confirmRomExport");
            QTRY_VERIFY_WITH_TIMEOUT(confirm && confirm->isEnabled(), 60000);
            confirm->click();
            QTimer::singleShot(0, [filename] { chooseFile(filename); });
        });
        exportAction->trigger();
        auto *done = button(&window, "romBuildClose");
        QTRY_VERIFY_WITH_TIMEOUT(done && done->isEnabled(), 120000);
        QVERIFY2(QFileInfo::exists(filename),
                 qPrintable(window.findChild<QPlainTextEdit *>("romBuildLog")->toPlainText()));
        click(done);

        const auto exportedRom = Rom::open(filename);
        auto crcCheck = exportedRom.bytes();
        Rom::updateChecksum(crcCheck);
        QCOMPARE(crcCheck, exportedRom.bytes());
        auto reopened = Project::fromRom(exportedRom);
        reopened.loadScenePrograms();
        reopened.loadDialogues();
        QCOMPARE(reopened.scenePrograms()->authoredScenes().size(), 1);
        const auto authored = reopened.scenePrograms()->authoredScenes().first();
        bool sawMultiPageJeal = false;
        for (const auto &c : authored.current.commands) {
            if (c.opcode == 0xbf && c.operands.size() == 13 && c.operands[10] == 150U) {
                QCOMPARE(c.operands[11], 1U);
                const auto raw = reopened.dialogues()->entry(Dialogues::Table::Primary,
                                                             c.operands[1], c.operands[2] & 0x3fff);
                if (raw.contains("@p@c"))
                    sawMultiPageJeal = true;
            }
        }
        QVERIFY(sawMultiPageJeal);
    }

    void timelinePlayheadHoldAndClipElisionOnPruflasVad() {
        const auto input = qEnvironmentVariable("LORDLY_TEST_ROM");
        if (input.isEmpty())
            QSKIP("US Rev 0 ROM required");
        const auto shotDir = qEnvironmentVariable("LORDLY_TIMELINE_SCREENSHOT_DIR");
        applyEditorTheme(*qApp);

        auto project = Project::fromRom(Rom::open(input));
        project.loadScenePrograms();
        project.loadDialogues();
        project.loadSceneEvents();

        // Locate the retail Pruflas & Vad cutscene ("A Bolmaukan, working with the...")
        SceneId pruflasScene;
        for (const auto &id : project.scenePrograms()->scenes()) {
            const auto prog = project.scenePrograms()->program(id);
            for (const auto &c : prog.commands) {
                if (c.opcode == 0xbf && c.operands.size() == 13 &&
                    (c.operands[1] & 0xffffff00U) != 0x08880000U &&
                    (c.operands[2] & 0xffffff00U) != 0x08880000U) {
                    const quint16 arc = quint16(c.operands[1]);
                    const quint16 raw = quint16(c.operands[2]);
                    const auto tbl = (raw & 0x8000) ? Dialogues::Table::Alternate : Dialogues::Table::Primary;
                    if ((raw & 0x3fff) < project.dialogues()->entryCount(tbl, arc)) {
                        if (project.dialogues()->entry(tbl, arc, raw & 0x3fff).contains("A Bolmaukan")) {
                            pruflasScene = id;
                            break;
                        }
                    }
                }
            }
            if (pruflasScene)
                break;
        }
        QVERIFY2(bool(pruflasScene), "Could not find retail Pruflas & Vad scene");

        QUndoStack undo;
        CutsceneEditor editor(project.rom(), nullptr, &project, &undo);
        editor.resize(1500, 940);
        editor.show();
        auto *scenesList = editor.findChild<QListWidget *>("cutsceneScenes");
        QTRY_VERIFY_WITH_TIMEOUT(scenesList && scenesList->count() > 1000, 15000);
        editor.setCatalogVisible(false);
        for (int i = 0; i < scenesList->count(); ++i) {
            if (scenesList->item(i)->data(Qt::UserRole).toUInt() == pruflasScene.nativeKey) {
                scenesList->setCurrentRow(i);
                break;
            }
        }

        auto *stage = editor.findChild<ScenePreview *>();
        auto *timeline = editor.findChild<SceneTimeline *>();
        auto *playBtn = stage->findChild<QPushButton *>("scenePlay");
        auto *confirmBtn = stage->findChild<QPushButton *>("panelConfirm");
        QVERIFY(stage && timeline && playBtn && confirmBtn);
        QTRY_VERIFY_WITH_TIMEOUT(!stage->property("scenePreparing").toBool(), 15000);

        // Speed up playback rate so reaching Pruflas's bubble (~105 updates) is fast
        if (auto *rate = stage->findChild<QSpinBox *>("scenePlaybackRate"))
            rate->setValue(120);

        const int confirmYBefore = confirmBtn->mapTo(&editor, QPoint(0, 0)).y();
        playBtn->click();
        QVERIFY(playBtn->isChecked());
        QTRY_VERIFY_WITH_TIMEOUT(stage->property("sceneWaitingForInput").toBool(), 10000);

        const int heldTick = stage->property("sceneTick").toInt();
        QVERIFY(heldTick > 30);
        auto *warning = stage->findChild<QLabel *>("scenePlaybackWarning");
        QVERIFY(warning && warning->isHidden());
        QCOMPARE(confirmBtn->mapTo(&editor, QPoint(0, 0)).y(), confirmYBefore);
        QVERIFY(!stage->findChild<QLabel *>("scenePlaybackStatus")->isVisible());
        // Wait 200ms while Play remains checked: tick MUST stay stationary without Confirm (A)!
        QTest::qWait(200);
        QVERIFY(playBtn->isChecked());
        QCOMPARE(stage->property("sceneTick").toInt(), heldTick);

        // Verify playhead group is high-visibility (z >= 100, shows "Press A") and zero clips overflow with '\n'
        bool sawPlayheadBadge = false;
        int clipBoxesChecked = 0;
        for (auto *item : timeline->scene()->items()) {
            if (item->data(0).isValid()) {
                if (auto *rect = qgraphicsitem_cast<QGraphicsRectItem *>(item)) {
                    QVERIFY(rect->flags().testFlag(QGraphicsItem::ItemClipsChildrenToShape));
                    ++clipBoxesChecked;
                }
                if (auto *txt = qgraphicsitem_cast<QGraphicsSimpleTextItem *>(item)) {
                    QVERIFY2(!txt->text().contains('\n'),
                             qPrintable("Clip text still contains newline: " + txt->text()));
                }
            } else if (auto *txt = qgraphicsitem_cast<QGraphicsSimpleTextItem *>(item)) {
                if (txt->text().contains("Press A"))
                    sawPlayheadBadge = true;
            }
        }
        QVERIFY(clipBoxesChecked >= 3);
        QVERIFY2(sawPlayheadBadge, "Expected playhead cap to display 'Press A' while waiting at prompt");

        if (!shotDir.isEmpty()) {
            QCoreApplication::processEvents();
            editor.grab().save(QDir(shotDir).filePath("timeline_pruflas_vad_fixed.png"));
        }

        // Pressing Confirm (A) must immediately resume playback past heldTick!
        confirmBtn->click();
        QTRY_VERIFY_WITH_TIMEOUT(stage->property("sceneTick").toInt() > heldTick + 3, 5000);
        QVERIFY(warning->isHidden());
        playBtn->setChecked(false);
    }

    void timelineSeekStabilityRoomPanAndVisitingCast() {
        const auto input = qEnvironmentVariable("LORDLY_TEST_ROM");
        if (input.isEmpty())
            QSKIP("US Rev 0 ROM required");
        const auto shotDir = qEnvironmentVariable("LORDLY_TIMELINE_SCREENSHOT_DIR");
        applyEditorTheme(*qApp);

        auto project = Project::fromRom(Rom::open(input));
        project.loadScenePrograms();
        project.loadDialogues();
        project.loadSceneEvents();

        // 1. Locate Pruflas & Vad scene to verify timeline layout stability and click-to-seek
        SceneId pruflasScene;
        for (const auto &id : project.scenePrograms()->scenes()) {
            const auto prog = project.scenePrograms()->program(id);
            for (const auto &c : prog.commands) {
                if (c.opcode == 0xbf && c.operands.size() == 13 &&
                    (c.operands[1] & 0xffffff00U) != 0x08880000U &&
                    (c.operands[2] & 0xffffff00U) != 0x08880000U) {
                    const quint16 arc = quint16(c.operands[1]);
                    const quint16 raw = quint16(c.operands[2]);
                    const auto tbl =
                        (raw & 0x8000) ? Dialogues::Table::Alternate : Dialogues::Table::Primary;
                    if ((raw & 0x3fff) < project.dialogues()->entryCount(tbl, arc) &&
                        project.dialogues()->entry(tbl, arc, raw & 0x3fff).contains("A Bolmaukan")) {
                        pruflasScene = id;
                        break;
                    }
                }
            }
            if (pruflasScene)
                break;
        }
        QVERIFY(bool(pruflasScene));

        QUndoStack undo;
        CutsceneEditor editor(project.rom(), nullptr, &project, &undo);
        editor.resize(1500, 940);
        editor.show();
        auto *scenesList = editor.findChild<QListWidget *>("cutsceneScenes");
        QTRY_VERIFY_WITH_TIMEOUT(scenesList && scenesList->count() > 1000, 15000);
        editor.setCatalogVisible(false);

        auto selectNativeScene = [&](quint32 nativeKey) {
            for (int i = 0; i < scenesList->count(); ++i) {
                if (scenesList->item(i)->data(Qt::UserRole).toUInt() == nativeKey &&
                    scenesList->item(i)->data(Qt::UserRole + 1).toString().isEmpty()) {
                    scenesList->setCurrentRow(i);
                    return true;
                }
            }
            return false;
        };

        QVERIFY(selectNativeScene(pruflasScene.nativeKey));
        auto *stage = editor.findChild<ScenePreview *>();
        auto *timeline = editor.findChild<SceneTimeline *>();
        auto *playBtn = stage->findChild<QPushButton *>("scenePlay");
        QVERIFY(stage && timeline && playBtn);
        QTRY_VERIFY_WITH_TIMEOUT(!stage->property("scenePreparing").toBool(), 15000);

        auto clipRects = [&]() {
            QMap<int, QRectF> out;
            for (auto *item : timeline->scene()->items()) {
                if (item->data(0).isValid()) {
                    if (auto *r = qgraphicsitem_cast<QGraphicsRectItem *>(item))
                        out.insert(item->data(0).toInt(), r->rect());
                }
            }
            return out;
        };

        const auto initialRects = clipRects();
        const auto &pruflasProg = project.scenePrograms()->program(pruflasScene);
        QVector<int> dialogueCmds;
        for (int i = 0; i < pruflasProg.commands.size(); ++i)
            if (pruflasProg.commands[i].opcode == 0xbf && initialRects.contains(i))
                dialogueCmds << i;
        QVERIFY(dialogueCmds.size() >= 2);
        const int firstDlgCmd = dialogueCmds[0];
        const int secondDlgCmd = dialogueCmds[1];
        // Unreached sequential dialogue clips must already be ordered in time at tick 0
        QVERIFY2(initialRects[secondDlgCmd].x() > initialRects[firstDlgCmd].x() + 80.0,
                 "Sequential unreached dialogue clips should not pile up at the same start X");

        if (auto *rate = stage->findChild<QSpinBox *>("scenePlaybackRate"))
            rate->setValue(120);
        playBtn->click();
        QTRY_VERIFY_WITH_TIMEOUT(stage->property("sceneWaitingForInput").toBool(), 10000);
        const int heldTick = stage->property("sceneTick").toInt();
        const auto heldRects = clipRects();
        // Clip widths must remain completely deterministic when observed
        QCOMPARE(heldRects[firstDlgCmd].width(), initialRects[firstDlgCmd].width());
        QCOMPARE(heldRects[secondDlgCmd].width(), initialRects[secondDlgCmd].width());

        // Clicking the next unreached dialogue clip on the timeline must advance forward
        // from heldTick without rewinding to 0 or wiping observed commandTimes!
        const int firstDlgWord = pruflasProg.commands[firstDlgCmd].word;
        QVERIFY(stage->commandTimes().contains(firstDlgWord));
        timeline->centerOn(heldRects[secondDlgCmd].center());
        QCoreApplication::processEvents();
        QTest::mouseClick(timeline->viewport(), Qt::LeftButton, Qt::NoModifier,
                          timeline->mapFromScene(heldRects[secondDlgCmd].center()));
        QVERIFY2(stage->property("sceneTick").toInt() >= heldTick,
                 "Clicking a forward unreached clip must never rewind below current tick");
        QVERIFY(stage->commandTimes().contains(firstDlgWord));
        QTRY_VERIFY_WITH_TIMEOUT(!playBtn->isChecked(), 10000);
        QVERIFY2(stage->property("sceneTick").toInt() > heldTick,
                 "Clicking a forward unreached clip should advance from current tick, not rewind to 0");
        QVERIFY(stage->commandTimes().contains(firstDlgWord));
        // Observed first dialogue clip width must NOT shrink when the second clip executes!
        const auto afterSecondRects = clipRects();
        QCOMPARE(afterSecondRects[firstDlgCmd].width(), heldRects[firstDlgCmd].width());

        // Clicking empty space at update 60 on the timeline ruler must snap straight to 60 paused
        const QPointF sceneAt60(timeline->sceneXForTick(60), 12.0);
        timeline->centerOn(sceneAt60);
        QCoreApplication::processEvents();
        QTest::mouseClick(timeline->viewport(), Qt::LeftButton, Qt::NoModifier,
                          timeline->mapFromScene(sceneAt60));
        QTRY_COMPARE_WITH_TIMEOUT(stage->property("sceneTick").toInt(), 60, 10000);
        QVERIFY(!playBtn->isChecked());

        // 2. Mode 2 room pan: 01F6AC08 (Row 25 — Kerikov / Odiron)
        const quint32 kerikovKey = 0x01F6AC08U - 0x594284U;
        QVERIFY(selectNativeScene(kerikovKey));
        stage->selectEventLaunch(25, 646);
        QTRY_VERIFY_WITH_TIMEOUT(!stage->property("scenePreparing").toBool(), 20000);

        stage->scrubToUpdate(59);
        QTRY_COMPARE_WITH_TIMEOUT(stage->property("sceneTick").toInt(), 59, 15000);
        stage->selectCastMember(false, 0);
        const QPointF odiron59 = stage->selectedOrigin();
        if (!shotDir.isEmpty()) {
            QCoreApplication::processEvents();
            editor.grab().save(QDir(shotDir).filePath("kerikov_odiron_update_59.png"));
        }

        stage->scrubToUpdate(96);
        QTRY_COMPARE_WITH_TIMEOUT(stage->property("sceneTick").toInt(), 96, 15000);
        stage->selectCastMember(false, 0);
        const QPointF odiron96 = stage->selectedOrigin();
        if (!shotDir.isEmpty()) {
            QCoreApplication::processEvents();
            editor.grab().save(QDir(shotDir).filePath("kerikov_odiron_update_96.png"));
        }

        stage->scrubToUpdate(356);
        QTRY_COMPARE_WITH_TIMEOUT(stage->property("sceneTick").toInt(), 356, 20000);
        stage->selectCastMember(false, 0);
        const QPointF odiron356 = stage->selectedOrigin();
        if (!shotDir.isEmpty()) {
            QCoreApplication::processEvents();
            editor.grab().save(QDir(shotDir).filePath("kerikov_odiron_update_356.png"));
        }

        // Between updates 59, 96, and 356, projection translateY pans from -140 to -25,
        // so Odiron's screen Y must shift upward by ~35px (59->96) and ~50px (96->356)!
        QVERIFY2(odiron96.y() < odiron59.y() - 25.0,
                 qPrintable(QString("Expected Odiron Y at 96 (%1) < Y at 59 (%2) - 25")
                                .arg(odiron96.y())
                                .arg(odiron59.y())));
        QVERIFY2(odiron356.y() < odiron96.y() - 35.0,
                 qPrintable(QString("Expected Odiron Y at 356 (%1) < Y at 96 (%2) - 35")
                                .arg(odiron356.y())
                                .arg(odiron96.y())));

        // 3. Visiting soldier cast: 01F6F00C (Row 37 — Destin asks a visiting soldier to fetch Magnus)
        const quint32 destinSoldierKey = 0x01F6F00CU - 0x594284U;
        QVERIFY(selectNativeScene(destinSoldierKey));
        stage->selectEventLaunch(37, 918);
        QTRY_VERIFY_WITH_TIMEOUT(!stage->property("scenePreparing").toBool(), 15000);
        stage->scrubToUpdate(195);
        QTRY_COMPARE_WITH_TIMEOUT(stage->property("sceneTick").toInt(), 195, 15000);
        stage->selectCastMember(false, 0);
        const QByteArray visitorRecord = stage->selectedObjectRecord();
        QCOMPARE(visitorRecord.size(), 336);
        const quint32 visitorClass = u32(visitorRecord, 0xe8);
        QVERIFY2(visitorClass != 81U, "Visiting soldier in Row 37 (01F6F00C) must not be Magnus (81)");
        QCOMPARE(visitorClass, 2U); // Generic Fighter leader
        if (!shotDir.isEmpty()) {
            QCoreApplication::processEvents();
            editor.grab().save(QDir(shotDir).filePath("destin_soldier_row37_update_195.png"));
        }
    }
};
QTEST_MAIN(StoryAuthoringTests)
#include "story_authoring_tests.moc"
