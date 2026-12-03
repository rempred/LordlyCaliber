#include "app/actor_pose_editor.h"
#include "app/animation_color_comparison.h"
#include "app/animation_sequence_editor.h"
#include "app/combat_animation_editor.h"
#include "app/combat_animation_replace.h"
#include "app/recovery_draft.h"
#include "app/sprite_editor.h"
#include "app/theme.h"
#include "engine/actor_art.h"
#include "engine/actor_pose.h"
#include "engine/animation_file_import.h"
#include "engine/animation_transfer.h"
#include "engine/combat_animation_edit.h"
#include "engine/combat_animation_frames.h"
#include "engine/combat_weapon_layers.h"
#include "engine/recovery_store.h"
#include "engine/sprite_object.h"
#include "engine/sprite_sources.h"
#include "engine/sprite_video.h"
#include "rebuild/compiler.h"
#include <QAction>
#include <QApplication>
#include <QCheckBox>
#include <QColorSpace>
#include <QComboBox>
#include <QCompleter>
#include <QDialog>
#include <QDialogButtonBox>
#include <QDir>
#include <QDoubleSpinBox>
#include <QFileDialog>
#include <QFontDatabase>
#include <QGraphicsPixmapItem>
#include <QGraphicsScene>
#include <QGraphicsView>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QMenu>
#include <QPainter>
#include <QPointer>
#include <QProcess>
#include <QPushButton>
#include <QSlider>
#include <QSpinBox>
#include <QStandardPaths>
#include <QTableWidget>
#include <QTemporaryDir>
#include <QTimer>
#include <QUndoStack>
#include <QtTest>
using namespace lordly;
class SequenceEditorTests : public QObject {
    Q_OBJECT
  private slots:
    void importColorComparison() {
        const auto path = qEnvironmentVariable("LORDLY_TEST_ROM");
        if (path.isEmpty()) QSKIP("Private ROM required");
        applyEditorTheme(*qApp);
        auto asset = SpriteAsset::blank("Soft gradient", {48, 48});
        auto &source = asset.frames[0].layers[0].image;
        source.setColorSpace(QColorSpace::SRgbLinear);
        for (int y = 0; y < 48; ++y)
            for (int x = 0; x < 48; ++x)
                source.setPixelColor(x, y, QColor(60 + x * 3, 60 + x * 3, 60 + x * 3, 64 + y * 4));
        auto second = asset.frames[0];
        second.id = SpriteLibrary::newId();
        second.layers[0].id = SpriteLibrary::newId();
        second.layers[0].image.fill(QColor(36, 93, 149, 128));
        asset.frames << second;
        AnimationColorComparison comparison;
        comparison.setAsset(asset);
        const auto original = comparison.originalImage();
        QVERIFY(original.pixelColor(24, 24).red() > asset.frames[0].layers[0].image.pixelColor(24, 24).red());
        comparison.setFrame(1);
        QVERIFY(comparison.originalImage() != original);
        comparison.setFrame(0);
        QCOMPARE(comparison.originalImage(), original);
        const auto plain = comparison.gameImage();
        comparison.dither()->setChecked(true);
        const auto dithered = comparison.gameImage();
        QVERIFY(plain != dithered);
        QCOMPARE(comparison.originalImage(), original);
        for (int y = 0; y < 48; ++y)
            for (int x = 0; x < 48; ++x)
                QCOMPARE(dithered.pixelColor(x, y).alpha(), asset.frames[0].layers[0].image.pixelColor(x, y).alpha());
        auto project = Project::fromRom(Rom::open(path));
        auto library = project.sprites(); library.replace(asset); project.setSprites(library);
        project = replaceCombatAnimation(project, {2, 0, -1}, asset, false);
        const auto storedSource = project.sprites().asset(asset.id);
        for (bool frame : {false, true}) {
            QTimer driver;
            driver.setInterval(40);
            QElapsedTimer elapsed; elapsed.start();
            int stage = 0;
            QString problem;
            connect(&driver, &QTimer::timeout, [&] {
                auto dialog = qobject_cast<QDialog *>(QApplication::activeModalWidget());
                if (!dialog) return;
                try {
                    if (elapsed.elapsed() > 15000) throw Error("Color comparison dialog timed out");
                    if (stage == 0) {
                        dialog->findChild<QComboBox *>(frame ? "combatFrameSource" : "combatReplacementSource")
                            ->setCurrentIndex(2);
                        stage = 1; return;
                    }
                    auto buttons = dialog->findChild<QDialogButtonBox *>(frame ? "combatFrameButtons" : "combatReplacementButtons");
                    if (!buttons->button(QDialogButtonBox::Ok)->isEnabled()) return;
                    auto colors = dialog->findChild<AnimationColorComparison *>();
                    if (!colors || colors->originalImage() != original)
                        throw Error("Comparison did not normalize the source profile");
                    if (stage == 1) {
                        if (colors->gameImage() != plain) throw Error("Plain comparison differs from conversion");
                        colors->dither()->setChecked(true); stage = 2; return;
                    }
                    if (colors->gameImage() != dithered) throw Error("Dither comparison differs from conversion");
                    if (!dialog->grab().save(frame ? "native/build/frame-import-colors.png" : "native/build/animation-import-colors.png"))
                        throw Error("Could not save color comparison screenshot");
                    driver.stop(); buttons->button(QDialogButtonBox::Ok)->click();
                } catch (const std::exception &e) {
                    problem = QString::fromUtf8(e.what()); driver.stop(); dialog->reject();
                }
            });
            driver.start();
            const auto next = frame ? chooseCombatAnimationFrames(project, 2, 0, 0, 0, true, nullptr)
                                    : chooseCombatAnimationReplacement(project, {2, 0, -1}, false, nullptr);
            driver.stop();
            QVERIFY2(problem.isEmpty(), qPrintable(problem)); QVERIFY(next);
            const auto descriptor = next->animationSequences()->find(2, 0);
            const auto record = descriptor->poses().effective(0).records[0];
            const int token = u8(record.operands, 0) + (record.opcode == 21 ? 256 * u8(record.operands, 1) : 0);
            const auto pixels = SpriteObject::decode(descriptor->sprite(u16(descriptor->frame(token), 2))).frame(0).image;
            const QImage result(reinterpret_cast<const uchar *>(pixels.rgba.constData()), pixels.width, pixels.height, QImage::Format_RGBA8888);
            QCOMPARE(result, dithered);
            QCOMPARE(project.sprites().asset(asset.id), storedSource);
        }
    }
    void libraryPlaybackTiming() {
        const auto path = qEnvironmentVariable("LORDLY_TEST_ROM");
        if (path.isEmpty())
            QSKIP("Private ROM required");
        try {
            auto project = Project::fromRom(Rom::open(path));
            auto asset = SpriteAsset::blank("Timing source", {8, 8});
            asset.frames[0].ticks = 2;
            asset.frames[0].layers[0].image.fill(Qt::red);
            auto next = asset.frames[0];
            next.id = SpriteLibrary::newId();
            next.ticks = 3;
            next.layers[0].image.fill(Qt::green);
            asset.frames << next;
            project = replaceCombatAnimation(project, {2, 0, -1}, asset, true);
            QUndoStack undo;
            CombatAnimationEditor editor(&project, &undo, [] {});
            auto actions = editor.findChild<QComboBox *>("combatAnimationAction");
            actions->setCurrentIndex(actions->findData(-1));
            auto sequence = editor.findChild<AnimationSequenceEditor *>();
            auto speed = editor.findChild<QComboBox *>("sequencePlaybackSpeed");
            const auto before = project.animationSequences()->json();
            for (double rate : {1., .5, 2.}) {
                speed->setCurrentIndex(speed->findData(rate));
                sequence->copyToLibrary();
                const auto saved = project.sprites().assets().last();
                QVERIFY(saved.name.contains("Idle"));
                QVERIFY(!saved.name.contains("Pose "));
                int ticks = 0;
                for (const auto &frame : saved.frames)
                    ticks += frame.ticks;
                QCOMPARE(ticks, qRound(5 / rate));
                auto imported = replaceCombatAnimation(project, {3, 0, -1}, saved, true);
                const auto art =
                    ActorArt::loadBody(imported.rom(), 3, 3, 0, 0, imported.bodyAnimationData());
                PosePlaybackSource playback{imported.rom(), art, 0};
                const auto played = playback.capture();
                QVERIFY(played);
                QCOMPARE(played->frames.size(), saved.frames.size());
                for (int i = 0; i < saved.frames.size(); ++i) {
                    QCOMPARE(played->frames[i].ticks, saved.frames[i].ticks);
                    QCOMPARE(played->composite(i), saved.composite(i));
                }
                QCOMPARE(project.animationSequences()->json(), before);
                undo.undo();
                QCOMPARE(project.sprites().assets().size(), 0);
            }
        } catch (const std::exception &e) {
            QFAIL(e.what());
        }
    }
    void frameImportEngine() {
        const auto path = qEnvironmentVariable("LORDLY_TEST_ROM");
        if (path.isEmpty())
            QSKIP("Private ROM required");
        try {
            auto base = Project::fromRom(Rom::open(path));
            base.loadAnimationRoutes();
            base.loadAnimationOverrides();
            base.loadCombatArtwork();
            const auto originalState = base.manifest();
            const auto art = ActorArt::loadBody(base.rom(), 2, 2, 0, 0, base.bodyAnimationData());
            const auto original = AnimationDescriptor::load(base.rom(), art.descriptorKey());
            const auto before = original.poses().effective(40).records;
            const auto isFrame = [](const PoseRecord &r) {
                return r.opcode == 1 || r.opcode == 21;
            };
            const auto token = [](const PoseRecord &r) {
                return u8(r.operands, 0) + (r.opcode == 21 ? 256 * u8(r.operands, 1) : 0);
            };
            int first = 0;
            while (first < before.size() && !isFrame(before[first]))
                ++first;
            QVERIFY(first < before.size());
            auto asset = SpriteAsset::blank("Import fixture", {8, 8});
            asset.anchor = {3, 7};
            asset.frames[0].ticks = 3;
            asset.frames[0].layers[0].image.fill(Qt::red);
            auto green = asset.frames[0];
            green.id = SpriteLibrary::newId();
            green.ticks = 5;
            green.layers[0].image.fill(Qt::green);
            asset.frames << green;
            auto added = importCombatAnimationFrames(base, {2, 0, 40, first, false}, asset, {0, 1});
            auto descriptor = *added.animationSequences()->find(2, 0);
            auto after = descriptor.poses().effective(40).records;
            QCOMPARE(after.size(), before.size() + 2);
            for (int i = 0; i < before.size(); ++i) {
                const auto &actual = after[i + (i > first ? 2 : 0)];
                QCOMPARE(actual.opcode, before[i].opcode);
                auto expected = before[i].operands;
                if (before[i].opcode == 4 && u8(expected, 0) > first)
                    put8(expected, 0, quint8(u8(expected, 0) + 2));
                QCOMPARE(actual.operands, expected);
            }
            QCOMPARE(int(u8(after[first + 1].operands, after[first + 1].operands.size() - 1)), 6);
            QCOMPARE(int(u8(after[first + 2].operands, after[first + 2].operands.size() - 1)), 10);
            const auto image = [&](const AnimationDescriptor &d, const PoseRecord &r) {
                const auto row = d.frame(token(r));
                const auto pixels = SpriteObject::decode(d.sprite(u16(row, 2))).frame(0).image;
                return QImage(reinterpret_cast<const uchar *>(pixels.rgba.constData()),
                              pixels.width, pixels.height, pixels.width * 4,
                              QImage::Format_RGBA8888)
                    .copy();
            };
            QCOMPARE(image(descriptor, after[first + 1]), asset.composite(0));
            QCOMPARE(image(descriptor, after[first + 2]), asset.composite(1));
            QCOMPARE(qint16(u16(descriptor.frame(token(after[first + 1])), 4)), -3);
            QCOMPARE(qint16(u16(descriptor.frame(token(after[first + 1])), 6)), -7);
            auto replaced = importCombatAnimationFrames(added, {2, 0, 40, first, true}, asset, {1});
            descriptor = *replaced.animationSequences()->find(2, 0);
            after = descriptor.poses().effective(40).records;
            QCOMPARE(after.size(), before.size() + 2);
            QCOMPARE(int(u8(after[first].operands, after[first].operands.size() - 1)),
                     int(u8(before[first].operands, before[first].operands.size() - 1)));
            QCOMPARE(image(descriptor, after[first]), asset.composite(1));
            QCOMPARE(replaced.animationOverrides()->json(), base.animationOverrides()->json());
            QCOMPARE(base.manifest(), originalState);
            QVERIFY(!replaced.animationSequences()->find(2, 1));
            QVERIFY(!replaced.animationSequences()->find(3, 0));
            QVERIFY_THROWS_EXCEPTION(
                Error, importCombatAnimationFrames(base, {2, 0, 40, first, true}, asset, {0, 1}));
            QVERIFY_THROWS_EXCEPTION(
                Error, importCombatAnimationFrames(base, {2, 0, 40, first, false}, asset, {}));
            QVERIFY_THROWS_EXCEPTION(
                Error, importCombatAnimationFrames(base, {2, 0, 40, first, false}, asset, {0, 0}));
            QVERIFY_THROWS_EXCEPTION(
                Error, importCombatAnimationFrames(base, {2, 0, 40, 999, true}, asset, {0}));
            QVERIFY_THROWS_EXCEPTION(
                Error, importCombatAnimationFrames(base, {2, 0, 40, -2, false}, asset, {0}));
            auto native =
                copyCombatAnimationFrames(base, {2, 0, 40, first, false}, 2, 0, 40, {first});
            const auto nativeDescriptor = *native.animationSequences()->find(2, 0);
            const auto nativeRecord = nativeDescriptor.poses().effective(40).records[first + 1];
            const auto expectedLayers =
                art.bodyFrame(base.rom(), token(before[first]), art.defaultAppearance(base.rom()));
            const auto actualLayers =
                art.withDescriptor(nativeDescriptor)
                    .bodyFrame(base.rom(), token(nativeRecord), art.defaultAppearance(base.rom()));
            QCOMPARE(actualLayers.size(), expectedLayers.size());
            for (int i = 0; i < actualLayers.size(); ++i) {
                QCOMPARE(actualLayers[i].pixels.image.rgba, expectedLayers[i].pixels.image.rgba);
                QCOMPARE(actualLayers[i].metadata.origin, expectedLayers[i].metadata.origin);
                QCOMPARE(actualLayers[i].metadata.flags, expectedLayers[i].metadata.flags);
            }
            auto sequences = *added.animationSequences();
            auto empty = *sequences.find(2, 0);
            auto bank = empty.poses();
            bank.setProgram(23, PoseBank::encodeProgram({{0, {}}}));
            empty.setPoses(bank);
            sequences.setDescriptor(2, 0, empty);
            auto emptyBase = base;
            emptyBase.setAnimationSequences(sequences.json());
            auto filled = importCombatAnimationFrames(emptyBase, {2, 0, 23, -1, false}, asset, {0});
            QCOMPARE(filled.animationSequences()->find(2, 0)->poses().effective(23).records.size(),
                     2);
            auto huge = asset;
            huge.frames.clear();
            QVector<int> allFrames;
            for (int i = 0; i < 100; ++i) {
                auto frame = asset.frames[0];
                frame.id = SpriteLibrary::newId();
                frame.ticks = 255;
                huge.frames << frame;
                allFrames << i;
            }
            huge.validate();
            QString capacityError;
            try {
                importCombatAnimationFrames(base, {2, 0, 40, first, false}, huge, allFrames);
            } catch (const Error &e) {
                capacityError = QString::fromUtf8(e.what());
            }
            QVERIFY2(capacityError.contains("255-instruction"), qPrintable(capacityError));
            QCOMPARE(base.manifest(), originalState);
            QTemporaryDir work;
            replaced.saveFolder(work.filePath("project"));
            auto reopened = Project::fromRom(base.rom());
            reopened.applyManifest(Project::readProject(work.filePath("project")));
            QCOMPARE(reopened.animationSequences()->json(), replaced.animationSequences()->json());
            const auto tools = qEnvironmentVariable("LORDLY_N64_TOOLCHAIN");
            if (!tools.isEmpty()) {
                const auto built = rebuild(reopened, tools, work.path());
                QTemporaryDir candidates(QDir(QFileInfo(path).absolutePath())
                                             .filePath("Test ROMs/combat-frame-import-XXXXXX"));
                QVERIFY(candidates.isValid());
                candidates.setAutoRemove(false);
                const auto output = candidates.filePath(QFileInfo(path).fileName());
                exportRom(reopened, built, output);
                const auto rom = Rom::open(output);
                const auto runtime = BodyAnimationData::load(rom);
                const auto exportedArt = ActorArt::loadBody(rom, 2, 2, 0, 0, runtime);
                const auto exported = AnimationDescriptor::load(rom, exportedArt.descriptorKey());
                const auto records = exported.poses().effective(40).records;
                QCOMPARE(records.size(), after.size());
                for (int i = 0; i < records.size(); ++i) {
                    QCOMPARE(records[i].opcode, after[i].opcode);
                    QCOMPARE(records[i].operands, after[i].operands);
                }
                QCOMPARE(image(exported, records[first]), asset.composite(1));
                QCOMPARE(image(exported, records[first + 1]), asset.composite(0));
                qInfo().noquote() << "Frame import export candidate:" << output;
            }
        } catch (const std::exception &e) {
            QFAIL(e.what());
        }
    }
    void frameSourceWorkflow() {
        const auto path = qEnvironmentVariable("LORDLY_TEST_ROM");
        if (path.isEmpty())
            QSKIP("Private ROM required");
        try {
            QApplication::setAttribute(Qt::AA_DontUseNativeDialogs);
            applyEditorTheme(*qApp);
            auto project = Project::fromRom(Rom::open(path));
            auto asset = SpriteAsset::blank("Red and green", {8, 8});
            asset.frames[0].layers[0].image.fill(Qt::red);
            auto second = asset.frames[0];
            second.id = SpriteLibrary::newId();
            second.layers[0].image.fill(Qt::green);
            asset.frames << second;
            auto library = project.sprites();
            library.replace(asset);
            project.setSprites(library);
            QTemporaryDir work;
            const auto zip = work.filePath("frames.zip");
            QVERIFY(exportSpriteFramesZip(asset, zip, 30));
            QUndoStack undo;
            CombatAnimationEditor editor(&project, &undo, [] {});
            editor.resize(1100, 780);
            editor.show();
            auto frames = editor.findChild<QListWidget *>("sequenceFrames");
            auto actions = editor.findChild<QComboBox *>("combatAnimationAction");
            auto options = editor.findChild<QCheckBox *>("combatAnimationAdvanced");
            QVERIFY(!options->isChecked());
            const auto before = project.animationSequences()->json();
            QJsonArray draft;
            const auto interact = [&](int source, bool replace, bool cancel) {
                QTimer driver;
                driver.setInterval(40);
                QElapsedTimer elapsed;
                elapsed.start();
                bool configured = false, done = false;
                QString error;
                connect(&driver, &QTimer::timeout, &editor, [&] {
                    auto dialog = qobject_cast<QDialog *>(QApplication::activeModalWidget());
                    if (!dialog || dialog->objectName() != "combatAnimationFramesDialog")
                        return;
                    try {
                        if (elapsed.elapsed() > 20000)
                            throw Error("Frame import timed out: " +
                                        dialog->findChild<QLabel *>("combatFrameStatus")->text());
                        if (!configured) {
                            configured = true;
                            dialog->findChild<QComboBox *>("combatFrameSource")
                                ->setCurrentIndex(source);
                            if (source == 1) {
                                auto donor = dialog->findChild<QComboBox *>("combatFrameClass");
                                const auto chosen = donor->currentText();
                                donor->setEditText("No matching animation class");
                                if (dialog->findChild<QDialogButtonBox *>("combatFrameButtons")
                                        ->button(QDialogButtonBox::Ok)
                                        ->isEnabled() ||
                                    dialog->findChild<QListWidget *>("combatFrameChoices")->count())
                                    throw Error(
                                        "Incomplete source search retained an import candidate");
                                donor->setEditText(chosen);
                            }
                            if (source == 0) {
                                QTimer::singleShot(0, [&] {
                                    if (auto picker = qobject_cast<QFileDialog *>(
                                            QApplication::activeModalWidget())) {
                                        picker->selectFile(zip);
                                        QMetaObject::invokeMethod(picker, "accept");
                                    }
                                });
                                dialog->findChild<QPushButton *>("combatFrameFiles")->click();
                            }
                            if (!replace && source != 1)
                                dialog->findChild<QPushButton *>("combatFrameSelectAll")->click();
                            return;
                        }
                        auto buttons = dialog->findChild<QDialogButtonBox *>("combatFrameButtons");
                        if (!buttons->button(QDialogButtonBox::Ok)->isEnabled())
                            return;
                        if (source == 2 && cancel) {
                            draft = captureRecoveryDrafts(&editor, project);
                            dialog->grab().save("native/build/combat-frame-import-dialog.png");
                        }
                        done = true;
                        buttons->button(cancel ? QDialogButtonBox::Cancel : QDialogButtonBox::Ok)
                            ->click();
                    } catch (const std::exception &e) {
                        error = QString::fromUtf8(e.what());
                        dialog->reject();
                    }
                });
                driver.start();
                editor.findChild<QPushButton *>(replace ? "sequenceCopyArtwork" : "sequenceAdd")
                    ->click();
                driver.stop();
                if (!error.isEmpty())
                    throw Error(error);
                if (!done)
                    throw Error("Frame import dialog did not complete");
            };
            frames->setCurrentRow(0, QItemSelectionModel::ClearAndSelect);
            interact(2, true, true);
            QCOMPARE(project.animationSequences()->json(), before);
            QCOMPARE(undo.count(), 0);
            QCOMPARE(draft.size(), 1);
            for (bool replace : {true, false})
                for (int source : {2, 0, 1}) {
                    frames->setCurrentRow(0, QItemSelectionModel::ClearAndSelect);
                    const auto original = project.animationSequences()->json();
                    const int count = frames->count();
                    const int ticks = frames->item(0)->data(Qt::UserRole + 3).toInt();
                    interact(source, replace, false);
                    if (replace) {
                        QCOMPARE(frames->count(), count);
                        QCOMPARE(frames->item(0)->data(Qt::UserRole + 3).toInt(), ticks);
                    } else
                        QVERIFY(frames->count() > count);
                    const auto changed = project.animationSequences()->json();
                    QVERIFY(changed != original);
                    undo.undo();
                    QCOMPARE(project.animationSequences()->json(), original);
                    undo.redo();
                    QCOMPARE(project.animationSequences()->json(), changed);
                }
            auto recovered = Project::fromRom(project.rom());
            QUndoStack recoveryUndo;
            restoreRecoveryDrafts(&recovered, &recoveryUndo, draft);
            QVERIFY(recovered.animationSequences()->find(2, 0));
            recoveryUndo.undo();
            QVERIFY(!recovered.animationSequences()->find(2, 0));
            actions->setCurrentIndex(actions->findText("Dodge"));
            QCOMPARE(frames->count(), 0);
            QVERIFY(editor.findChild<QLabel *>("sequenceEmptyPreview")->isVisible());
            QVERIFY(editor.findChild<QPushButton *>("sequenceAdd")->isEnabled());
            interact(2, false, false);
            QVERIFY(frames->count() > 0);
            undo.undo();
            QCOMPARE(frames->count(), 0);
            actions->setCurrentIndex(0);
            frames->setCurrentRow(0, QItemSelectionModel::ClearAndSelect);
            frames->scrollToItem(frames->item(0));
            const int contextCount = frames->count();
            bool duplicated = false;
            QTimer::singleShot(50, [&] {
                auto menu = editor.findChild<QMenu *>("sequenceFrameMenu");
                if (!menu || !menu->isVisible())
                    return;
                for (auto action : menu->actions())
                    if (action->text() == "Duplicate") {
                        duplicated = action->isEnabled();
                        action->trigger();
                        break;
                    }
                menu->close();
            });
            QMetaObject::invokeMethod(
                frames, "customContextMenuRequested", Qt::DirectConnection,
                Q_ARG(QPoint, frames->visualItemRect(frames->item(0)).center()));
            QVERIFY(duplicated);
            QCOMPARE(frames->count(), contextCount + 1);
            undo.undo();
            QCOMPARE(frames->count(), contextCount);
            for (const auto size : {QSize(960, 700), QSize(1100, 780), QSize(1440, 900)}) {
                editor.resize(size);
                QTest::qWait(30);
                QCOMPARE(editor.size(), size);
                for (const char *name : {"sequencePaint", "sequenceCopyArtwork", "sequenceAdd",
                                         "combatAnimationReplace"}) {
                    auto button = editor.findChild<QPushButton *>(name);
                    QVERIFY(button->isVisible());
                    QVERIFY(editor.rect().contains(
                        QRect(button->mapTo(&editor, QPoint(0, 0)), button->size())));
                    QVERIFY(button->width() >=
                            button->fontMetrics().horizontalAdvance(button->text()) + 12);
                }
                QVERIFY(editor.grab().save(
                    QString("native/build/combat-workflow-%1.png").arg(size.width())));
            }
        } catch (const std::exception &e) {
            QFAIL(e.what());
        }
    }
    void inlineFrameDurations() {
        const auto path = qEnvironmentVariable("LORDLY_TEST_ROM");
        if (path.isEmpty())
            QSKIP("Private ROM required");
        try {
            auto asset = SpriteAsset::blank("Timing controls", {8, 8});
            asset.frames[0].ticks = 2;
            asset.frames[0].layers[0].image.fill(Qt::red);
            auto second = asset.frames[0];
            second.id = SpriteLibrary::newId();
            second.layers[0].id = SpriteLibrary::newId();
            second.layers[0].image.fill(Qt::blue);
            asset.frames << second;
            auto project =
                replaceCombatAnimation(Project::fromRom(Rom::open(path)), {2, 0, -1}, asset, true);
            QUndoStack undo;
            CombatAnimationEditor editor(&project, &undo, [] {});
            editor.resize(1200, 900);
            editor.show();
            auto classes = editor.findChild<QComboBox *>("combatAnimationClass");
            classes->setCurrentIndex(classes->findData(2));
            auto actions = editor.findChild<QComboBox *>("combatAnimationAction");
            actions->setCurrentIndex(actions->findData(-1));
            auto frames = editor.findChild<QListWidget *>("sequenceFrames");
            const auto value = [&](int row) {
                const auto records =
                    project.animationSequences()->find(2, 0)->poses().effective(0).records;
                return int(u8(records[row].operands, records[row].operands.size() - 1));
            };
            const auto control = [&](int row) {
                return qobject_cast<QSpinBox *>(frames->itemWidget(frames->item(row)));
            };
            QVERIFY(!editor.findChild<QSpinBox *>("sequenceDuration"));
            QPointer<QSpinBox> first = control(0);
            QVERIFY(first && control(1));
            const auto icon = frames->item(0)->icon().cacheKey();
            first->setFocus(); first->selectAll();
            QTest::keyClicks(first, "12");
            QVERIFY(first->findChild<QLineEdit *>()->text().startsWith("12"));
            QCOMPARE(value(0), 4); // Incomplete typing must not rebuild the board.
            QTest::keyClick(first, Qt::Key_Return);
            QTRY_COMPARE(value(0), 12);
            QVERIFY(first && first == control(0));
            QCOMPARE(frames->item(0)->icon().cacheKey(), icon);
            QCOMPARE(value(1), 4);
            QCOMPARE(undo.count(), 1);
            for (int n = 0; n < 10; ++n) QTest::keyClick(first, Qt::Key_Up);
            QTest::mouseClick(first, Qt::LeftButton, Qt::NoModifier, QPoint(first->width() - 8, 6));
            QTRY_COMPARE(value(0), 23);
            QVERIFY(first && first == control(0));
            QCOMPARE(undo.count(), 2); // A burst is committed once, not once per arrow.
            QCOMPARE(frames->item(0)->icon().cacheKey(), icon);
            first->setFocus(); first->selectAll(); QTest::keyClicks(first, "17");
            control(1)->setFocus();
            QTRY_COMPARE(value(0), 17);
            QCOMPARE(value(1), 4);
            undo.undo(); QCOMPARE(value(0), 23);
            undo.redo(); QCOMPARE(value(0), 17);
            QVERIFY(control(0) && control(1));
            QCOMPARE(control(0)->value(), 17);
            editor.grab().save("native/build/combat-inline-ticks.png");
        } catch (const std::exception &e) {
            QFAIL(e.what());
        }
    }
    void replacementRestart() {
        const auto path = qEnvironmentVariable("LORDLY_TEST_ROM");
        if (path.isEmpty()) QSKIP("Private ROM required");
        try {
            auto asset = SpriteAsset::blank("Restart regression", {8, 8});
            asset.anchor = {4, 8};
            asset.frames[0].ticks = 2;
            asset.frames[0].layers[0].image.fill(Qt::red);
            for (const auto color : {Qt::blue, Qt::green}) {
                auto frame = asset.frames[0];
                frame.id = SpriteLibrary::newId();
                frame.layers[0].id = SpriteLibrary::newId();
                frame.layers[0].image.fill(color);
                asset.frames << frame;
            }
            auto project = replaceCombatAnimation(Project::fromRom(Rom::open(path)),
                                                  {2, 0, -1}, asset, true);
            const auto before = project.manifest();
            QUndoStack undo;
            CombatAnimationEditor editor(&project, &undo, [] {});
            editor.resize(1200, 900);
            editor.show();
            auto classes = editor.findChild<QComboBox *>("combatAnimationClass");
            classes->setCurrentIndex(classes->findData(2));
            auto animations = editor.findChild<QComboBox *>("combatAnimationAction");
            animations->setCurrentIndex(animations->findData(-1));
            auto preview = editor.findChild<ActorPoseEditor *>();
            auto frames = editor.findChild<QListWidget *>("sequenceFrames");
            auto position = preview->findChild<QSpinBox *>("actorPosition");
            auto play = preview->findChild<QPushButton *>("actorPlay");
            auto restart = preview->findChild<QPushButton *>("actorRestart");
            auto step = preview->findChild<QPushButton *>("actorStep");
            auto view = preview->findChild<QGraphicsView *>();
            const auto displayed = [&] {
                QImage image(asset.size, QImage::Format_RGBA8888);
                image.fill(Qt::transparent);
                QPainter painter(&image);
                view->scene()->render(&painter, QRectF(QPointF(), asset.size),
                                      QRectF(-asset.anchor, asset.size), Qt::IgnoreAspectRatio);
                return image;
            };
            QCOMPARE(frames->count(), 3);
            frames->setCurrentRow(1);
            QCOMPARE(displayed(), asset.composite(1));
            play->click();
            // Inspect the live canvas immediately, before the first timer tick.
            QCOMPARE(displayed(), asset.composite(0));
            QTRY_VERIFY(position->value() >= 4);
            restart->click();
            QVERIFY(!play->isChecked());
            QCOMPARE(displayed(), asset.composite(0));
            QCOMPARE(position->value(), 1);
            // Two steps per frame, including the primed first step, and no extra
            // frame or skipped hold at the loop boundary.
            for (int tick = 2; tick <= 8; ++tick) {
                step->click();
                QCOMPARE(position->value(), tick);
                QCOMPARE(displayed(), asset.composite(((tick - 1) / 2) % 3));
            }
            restart->click();
            QCOMPARE(displayed(), asset.composite(0));
            position->setValue(5);
            QCOMPARE(displayed(), asset.composite(2));
            position->setValue(0);
            QCOMPARE(displayed(), asset.composite(0));
            QCOMPARE(project.manifest(), before);
            QCOMPARE(undo.count(), 0);
        } catch (const std::exception &e) { QFAIL(e.what()); }
    }
    void replacementEngine() {
        const auto path = qEnvironmentVariable("LORDLY_TEST_ROM"),
                   tools = qEnvironmentVariable("LORDLY_N64_TOOLCHAIN");
        if (path.isEmpty() || tools.isEmpty())
            QSKIP("Private ROM and compiler required");
        try {
            auto p = Project::fromRom(Rom::open(path));
            p.loadAnimationRoutes();
            p.loadAnimationOverrides();
            p.loadCombatArtwork();
            const auto before = p.animationSequences()->json();
            auto asset = SpriteAsset::blank("Replacement", {8, 8});
            asset.anchor = {3, 7};
            asset.frames[0].ticks = 2;
            asset.frames[0].layers[0].image.fill(Qt::red);
            auto second = asset.frames[0];
            second.id = SpriteLibrary::newId();
            second.ticks = 3;
            second.layers[0].id = SpriteLibrary::newId();
            second.layers[0].image.fill(Qt::blue);
            asset.frames << second;
            QTemporaryDir work;
            const auto zip = work.filePath("sequence.zip");
            QVERIFY(exportSpriteFramesZip(asset, zip, 15));
            const auto imported = importAnimationFiles({zip});
            const auto capture = [&](Project &project, CombatAnimationTarget t) {
                const int o = u8(project.record(Table::Classes, t.classId).bytes, 69);
                const auto body =
                    ActorArt::loadBody(project.rom(), t.classId, o ? o : t.classId, t.flags >> 1,
                                       t.flags & 1, project.bodyAnimationData());
                return PosePlaybackSource{project.rom(), body, combatAnimationPose(project, t)}
                    .capture();
            };
            const int action = u8(p.record(Table::Classes, 2).bytes, 55);
            const CombatAnimationTarget attack{2, 0, action, false};
            const int old = combatAnimationPose(p, attack),
                      blocked = combatAnimationPose(p, {2, 0, action, true});
            auto replaced = replaceCombatAnimation(p, attack, imported, false);
            QCOMPARE(p.animationSequences()->json(), before);
            QVERIFY(combatAnimationPose(replaced, attack) != old);
            QCOMPARE(combatAnimationPose(replaced, {2, 0, action, true}), blocked);
            QCOMPARE(combatAnimationPose(replaced, {2, 1, action, false}),
                     combatAnimationPose(p, {2, 1, action, false}));
            const auto played = capture(replaced, attack);
            QVERIFY(played);
            QCOMPARE(played->frames.size(), 2);
            QCOMPARE(played->anchor, imported.anchor);
            for (int i = 0; i < 2; ++i) {
                QCOMPARE(played->composite(i), imported.composite(i));
                QCOMPARE(played->frames[i].ticks, imported.frames[i].ticks);
            }
            // A second replacement remains independent and can still allocate a one-byte attack
            // selector.
            replaced = replaceCombatAnimation(replaced, attack, imported, true);
            QCOMPARE(capture(replaced, attack)->provenance["stoppedAt"].toString(), "cycle");
            auto copied = copyCombatAnimation(p, {2, 0, -2, false}, {5, 0, -2, false});
            const auto donorArt = ActorArt::loadBody(p.rom(), 5, 5, 0, 0, p.bodyAnimationData());
            const auto copyArt =
                ActorArt::loadBody(copied.rom(), 2, 2, 0, 0, copied.bodyAnimationData());
            PosePlaybackSource donorSource{p.rom(), donorArt, 5};
            donorSource.appearance =
                copyArt.defaultAppearance(p.rom()); // Equipment remains the destination's.
            auto donor = donorSource.capture(), copy = capture(copied, {2, 0, -2, false});
            QVERIFY(donor && copy);
            QCOMPARE(copy->frames.size(), donor->frames.size());
            for (int i = 0; i < copy->frames.size(); ++i) {
                QCOMPARE(copy->composite(i), donor->composite(i));
                QCOMPARE(copy->frames[i].ticks, donor->frames[i].ticks);
            }
            auto linked = replaceCombatAnimation(p, {10, 0, -1, false}, imported, true);
            QVERIFY(capture(linked, {10, 0, -1, false}));
            // Long imports are split across valid native programs, preserving the timeline.
            auto longAsset = asset;
            longAsset.frames.clear();
            for (int i = 0; i < 270; ++i) {
                auto f = asset.frames[i % 2];
                f.id = SpriteLibrary::newId();
                f.ticks = 1;
                longAsset.frames << f;
            }
            auto longProject = replaceCombatAnimation(p, {2, 0, -1, false}, longAsset, false);
            const auto longPlayed = capture(longProject, {2, 0, -1, false});
            QVERIFY(longPlayed);
            QCOMPARE(longPlayed->frames.size(), 270);
            for (int i = 0; i < 270; ++i)
                QCOMPARE(longPlayed->composite(i), longAsset.composite(i));
            // Changing a long clip's ending must keep every frame and leave a
            // different animation that shares the same continuation independent.
            auto tracks = *longProject.animationSequences();
            auto longDescriptor = *tracks.find(2, 0);
            auto longBank = longDescriptor.poses();
            longBank.setProgram(5, longBank.effective(0).source);
            longDescriptor.setPoses(longBank);
            tracks.setDescriptor(2, 0, longDescriptor);
            longProject.setAnimationSequences(tracks.json());
            auto looping = setCombatFrameLoop(longProject, 2, 0, 5, true);
            QCOMPARE(combatFrameLoop(looping, 2, 0, 5), std::optional<bool>(true));
            QCOMPARE(combatFrameLoop(looping, 2, 0, 0), std::optional<bool>(false));
            const auto repeated = capture(looping, {2, 0, -2});
            QVERIFY(repeated);
            QCOMPARE(repeated->frames.size(), longPlayed->frames.size());
            for (int i = 0; i < repeated->frames.size(); ++i)
                QCOMPARE(repeated->composite(i), longPlayed->composite(i));
            const auto exclusive = looping.animationSequences()->find(2, 0)->poses().programs().size();
            looping = setCombatFrameLoop(looping, 2, 0, 5, false);
            QCOMPARE(looping.animationSequences()->find(2, 0)->poses().programs().size(), exclusive);
            const int created = replaced.createClass("Animation test class");
            replaced = replaceCombatAnimation(replaced, {created, 0, -1, false}, imported, true);
            QCOMPARE(capture(replaced, {created, 0, -1, false})->composite(0),
                     imported.composite(0));
            replaced = replaceCombatAnimation(replaced, {10,0,-1,false}, imported, true);
            // Native dispatch uses these reaction/status slots. Petrification
            // also supplies frame-substitution markers, including wide tokens.
            const QVector<int> reactionPoses{18, 21, 22, 23, 24, 25, 26, 29, 32, 33, 34, 35, 38, 39};
            QMap<int, SpriteAsset> reactionPlayback;
            for (int pose : reactionPoses) {
                const CombatAnimationTarget reaction{2, 0, -100 - pose};
                replaced = replaceCombatAnimation(replaced, reaction, imported, false);
                const auto playback = capture(replaced, reaction);
                QVERIFY(playback);
                reactionPlayback[pose] = *playback;
            }
            QVERIFY(replaced.animationSequences()->requiresMarkerRuntime());
            replaced.saveFolder(work.filePath("project"));
            auto reopened = Project::fromRom(p.rom());
            reopened.applyManifest(Project::readProject(work.filePath("project")));
            QCOMPARE(reopened.animationSequences()->json(), replaced.animationSequences()->json());
            QCOMPARE(reopened.animationOverrides()->json(), replaced.animationOverrides()->json());
            const auto built = rebuild(reopened, tools, work.path());
            QTemporaryDir candidates(QDir(QFileInfo(path).absolutePath())
                                         .filePath("Test ROMs/combat-replacement-XXXXXX"));
            QVERIFY(candidates.isValid());
            candidates.setAutoRemove(false);
            const auto output = candidates.filePath(QFileInfo(path).fileName());
            exportRom(reopened, built, output);
            auto exported = Project::fromRom(Rom::open(output));
            exported.loadAnimationRoutes();
            exported.loadAnimationOverrides();
            exported.loadCombatArtwork();
            for (int pose : reactionPoses) {
                const auto actual = capture(exported, {2, 0, -100 - pose});
                QVERIFY(actual);
                const auto &expected = reactionPlayback[pose];
                QCOMPARE(actual->frames.size(), expected.frames.size());
                for (int frame = 0; frame < expected.frames.size(); ++frame) {
                    QCOMPARE(actual->composite(frame), expected.composite(frame));
                    QCOMPARE(actual->frames[frame].ticks, expected.frames[frame].ticks);
                }
            }
            QCOMPARE(capture(exported, attack)->composite(1), imported.composite(1));
            QCOMPARE(capture(exported, {created, 0, -1, false})->composite(0),
                     imported.composite(0));
            QCOMPARE(capture(exported, {10,0,-1,false})->composite(0), imported.composite(0));
            qInfo().noquote() << "Replacement export candidate:" << output;
        } catch (const std::exception &e) {
            QFAIL(e.what());
        }
    }
    void combatAssignmentVisibility() {
        const auto path = qEnvironmentVariable("LORDLY_TEST_ROM");
        if (path.isEmpty())
            QSKIP("Private ROM required");
        try {
            auto p = Project::fromRom(Rom::open(path));
            p.loadAnimationRoutes();
            p.loadAnimationOverrides();
            p.loadCombatArtwork();
            const auto classRecord = p.record(Table::Classes, 8).bytes;
            for (int offset : {55, 57, 59})
                QCOMPARE(u8(classRecord, offset), 3);
            const auto donor = ActorArt::loadBody(p.rom(), 8, 8, 0, 0, p.bodyAnimationData());
            const auto before = AnimationDescriptor::load(p.rom(), donor.descriptorKey()).poses();
            auto art = SpriteAsset::blank("Rider breath", {8, 8});
            art.frames[0].layers[0].image.fill(Qt::red);
            p = replaceCombatAnimation(p, {8, 0, -1}, art, true);
            p = replaceCombatAnimation(p, {8, 0, 40}, art, false);
            auto reopened = Project::fromRom(p.rom());
            reopened.applyManifest(p.manifest());
            QCOMPARE(reopened.record(Table::Classes, 8).bytes, classRecord);
            const auto bank = reopened.animationSequences()->find(8, 0)->poses();
            for (int pose : {1, 2, 3, 4, 40})
                QCOMPARE(bank.effective(pose).source, before.effective(pose).source);
            const auto saved = reopened.manifest();
            auto entry = [](const QJsonArray &rows, int attack, int mode) {
                for (const auto &item : rows) {
                    const auto row = item.toObject();
                    if (row.contains("attack") && row["attack"].toInt() == attack &&
                        row["mode"].toInt() == mode)
                        return row;
                }
                return QJsonObject{};
            };
            const auto player = combatAssignments(reopened, 8, 0);
            const auto enemy = combatAssignments(reopened, 8, 3);
            for (int mode : {0, 1, 2}) {
                const auto pierce = entry(player, 3, mode);
                QCOMPARE(pierce["formation"].toArray(), (QJsonArray{"Front", "Middle", "Rear"}));
                QCOMPARE(pierce["sequence"].toInt(), mode == 2 ? 41 : 40);
                QCOMPARE(pierce["artwork"].toString(), "Source ROM sprites");
            }
            const auto normal = entry(player, 40, 0);
            QCOMPARE(normal["formation"].toArray().size(), 0);
            QCOMPARE(normal["importedFrom"].toString(), "Rider breath");
            QCOMPARE(normal["artwork"].toString(), "Project sprites");
            QVERIFY(normal["sequence"].toInt() != 40);
            QCOMPARE(entry(player, 40, 1)["sequence"], normal["sequence"]);
            QCOMPARE(entry(player, 40, 2)["sequence"].toInt(), 40);
            QCOMPARE(entry(enemy, 40, 0)["artwork"].toString(), "Source ROM sprites");
            QUndoStack undo;
            CombatAnimationEditor editor(&reopened, &undo, [] {});
            editor.selectAttack(8, 3);
            QVERIFY(editor.findChild<QLabel *>("combatFormationAssignments")
                        ->text()
                        .contains("Pierce"));
            bool found = false;
            QTimer::singleShot(0, [&] {
                auto dlg = qobject_cast<QDialog *>(QApplication::activeModalWidget());
                if (!dlg)
                    return;
                auto table = dlg->findChild<QTableWidget *>("combatAssignmentTable");
                for (int i = 0; table && i < table->rowCount(); ++i) {
                    if (table->item(i, 1)->text().contains("Crimson Note") &&
                        table->item(i, 2)->text() == "Normal (1)" &&
                        table->item(i, 5)->text() == "Rider breath") {
                        found = true;
                        table->selectRow(i);
                        dlg->accept();
                        return;
                    }
                }
                dlg->reject();
            });
            editor.findChild<QPushButton *>("combatAssignmentOverview")->click();
            QVERIFY(found);
            QCOMPARE(editor.findChild<QComboBox *>("combatAnimationAction")->currentData().toInt(),
                     40);
            QCOMPARE(editor.findChild<QComboBox *>("combatAnimationMode")->currentData().toInt(),
                     1);
            QVERIFY(editor.findChild<QLabel *>("combatAnimationAssignment")
                        ->text()
                        .contains("Rider breath"));
            QCOMPARE(undo.count(), 0);
            QCOMPARE(reopened.manifest(), saved);
        } catch (const std::exception &e) {
            QFAIL(e.what());
        }
    }
    void weaponLayerControls() {
        const auto path = qEnvironmentVariable("LORDLY_TEST_ROM");
        if (path.isEmpty())
            QSKIP("Private ROM required");
        try {
            auto p = Project::fromRom(Rom::open(path));
            const int id = p.appendClass(8, "Test spear class");
            p.loadAnimationRoutes();
            p.loadAnimationOverrides();
            p.loadCombatArtwork();
            const CombatAnimationTarget target{id, 3, -1};
            const auto source = ActorArt::loadBody(p.rom(), id, 8, 1, 1, p.bodyAnimationData());
            const auto original = AnimationDescriptor::load(p.rom(), source.descriptorKey());
            const auto prior = original.poses().effective(0).records;
            auto image = SpriteAsset::blank("Purple weapon", {11, 9});
            image.frames[0].layers[0].image.fill(Qt::magenta);
            image.anchor = {3, 7};
            CombatWeaponLayers input;
            input.behind = true;
            input.weapons << CombatWeaponTrack{{75}, image};
            const auto base = p.manifest();
            auto edited = importCombatWeaponLayers(p, target, input);
            const auto *d = edited.animationSequences()->find(id, 3);
            QVERIFY(d);
            QVERIFY(!edited.animationSequences()->find(8, 3));
            const auto after = d->poses().effective(0).records;
            QCOMPARE(after.size(), prior.size());
            int checked = 0;
            for (int i = 0; i < prior.size(); ++i) {
                const auto before = prior[i];
                const auto current = after[i];
                if (before.opcode != 1 && before.opcode != 21) {
                    QCOMPARE(before.opcode, current.opcode);
                    QCOMPARE(before.operands, current.operands);
                    continue;
                }
                auto token = [](const PoseRecord &r) {
                    return int(u8(r.operands, 0)) + (r.opcode == 21 ? 256 * u8(r.operands, 1) : 0);
                };
                const auto old = original.frame(token(before)), row = d->frame(token(current));
                QCOMPARE(before.operands.back(), current.operands.back());
                QCOMPARE(qint16(u16(row, 4)), -3);
                QCOMPARE(qint16(u16(row, 6)), -7);
                QByteArray retained;
                for (int j = 0; j < u16(old, 0); ++j) {
                    const auto layer = old.mid(2 + j * 16, 16);
                    if (u8(original.controls()[2], 32 + u16(layer, 0)) != 1)
                        retained += layer;
                }
                QCOMPARE(row.mid(18), retained);
                ++checked;
            }
            QVERIFY(checked > 0);
            input.weapons << CombatWeaponTrack{{75}, image};
            QVERIFY_THROWS_EXCEPTION(Error, importCombatWeaponLayers(p, target, input));
            QCOMPARE(p.manifest(), base);
        } catch (const std::exception &e) {
            QFAIL(e.what());
        }
    }
    void weaponLayerWorkflow() {
        const auto path = qEnvironmentVariable("LORDLY_TEST_ROM");
        if (path.isEmpty())
            QSKIP("Private ROM required");
        try {
            QApplication::setAttribute(Qt::AA_DontUseNativeDialogs);
            QTemporaryDir dir;
            QImage image(5, 5, QImage::Format_RGBA8888);
            const QStringList files{"body.png", "leaf.png", "bronze.png", "trident.png"};
            const QColor colors[]{Qt::white, Qt::red, Qt::green, Qt::blue};
            for (int i = 0; i < 4; ++i) {
                image.fill(Qt::transparent);
                image.setPixelColor(i, 1, colors[i]);
                QVERIFY(image.save(dir.filePath(files[i])));
            }
            QJsonArray weapons;
            const QVector<int> items{73, 75, 76};
            for (int i = 0; i < 3; ++i)
                weapons << QJsonObject{{"items", QJsonArray{items[i]}}, {"path", files[i + 1]}};
            const QJsonObject index{{"format", "lordly-class-animations"},
                                    {"version", 1},
                                    {"sequences", QJsonArray{QJsonObject{{"motion", 0},
                                                                         {"side", "player"},
                                                                         {"body", files[0]},
                                                                         {"weapons", weapons},
                                                                         {"loop", true}}}}};
            atomicWrite(dir.filePath("class-animations.json"), QJsonDocument(index).toJson());
            auto p = Project::fromRom(Rom::open(path));
            QUndoStack undo;
            CombatAnimationEditor editor(&p, &undo, [] {});
            editor.show();
            auto classes = editor.findChild<QComboBox *>("combatAnimationClass");
            classes->setCurrentIndex(classes->findData(64)); // fixed equipment at retail
            auto actions = editor.findChild<QComboBox *>("combatAnimationAction");
            actions->setCurrentIndex(actions->findData(-1));
            const auto baseline = p.animationSequences()->json();
            for (bool indexed : {false, true}) {
                QString error;
                QTimer::singleShot(0, [&] {
                    auto *dlg = qobject_cast<QDialog *>(QApplication::activeModalWidget());
                    if (!dlg)
                        return;
                    auto selectFile = [&](const char *button, const QString &file) {
                        QTimer::singleShot(0, [file] {
                            auto picker =
                                qobject_cast<QFileDialog *>(QApplication::activeModalWidget());
                            if (picker) {
                                picker->selectFile(file);
                                QMetaObject::invokeMethod(picker, "accept");
                            }
                        });
                        dlg->findChild<QPushButton *>(button)->click();
                    };
                    if (indexed)
                        selectFile("weaponLayerIndex", dir.filePath("class-animations.json"));
                    else {
                        selectFile("weaponLayerBodyFiles", dir.filePath(files[0]));
                        for (int i = 0; i < 3; ++i) {
                            auto box = dlg->findChild<QComboBox *>("weaponLayerItem");
                            box->setCurrentIndex(box->findData(items[i]));
                            selectFile("weaponLayerFiles", dir.filePath(files[i + 1]));
                        }
                    }
                    if (dlg->findChild<QListWidget *>("weaponLayerTracks")->count() != 3) {
                        error = "Three weapon tracks were not selected";
                        dlg->reject();
                        return;
                    }
                    dlg->findChild<QDialogButtonBox *>()->button(QDialogButtonBox::Ok)->click();
                    if (dlg->isVisible()) {
                        error = dlg->findChild<QLabel *>("weaponLayerStatus")->text();
                        dlg->reject();
                    }
                });
                editor.findChild<QPushButton *>("combatWeaponLayers")->click();
                QVERIFY2(error.isEmpty(), qPrintable(error));
                QCOMPARE(p.animationRoutes()->entry(64).equipmentArt, -1);
                const auto *d = p.animationSequences()->find(64, 0);
                QVERIFY(d);
                const auto frame = d->poses().effective(0).records.first();
                const int token = u8(frame.operands, 0) + u8(frame.operands, 1) * 256;
                const auto row = d->frame(token);
                QCOMPARE(u16(row, 0), 2);
                QCOMPARE(SpriteObject::decode(d->sprite(u16(row, 18))).children().size(), 3);
                auto render = ActorArt::loadBody(p.rom(), 64, 64, 0, 0, p.bodyAnimationData());
                for (int i = 0; i < 3; ++i) {
                    auto parts = render.bodyFrame(p.rom(), token, {quint16(items[i]), quint8(0)});
                    QCOMPARE(parts.size(), 2);
                    QCOMPARE(parts.last().pixels.child, i);
                    const auto &weapon = parts.last().pixels.image;
                    QVERIFY2(u8(weapon.rgba, 4 * i + i) == 255,
                             qPrintable(QString("variant %1 item %2 %3x%4 rgba %5")
                                            .arg(i)
                                            .arg(items[i])
                                            .arg(weapon.width)
                                            .arg(weapon.height)
                                            .arg(QString(weapon.rgba.toHex()))));
                    QCOMPARE(u8(weapon.rgba, 4 * i + 3), 255);
                }
                auto ending = editor.findChild<QComboBox *>("combatFrameEnding");
                QVERIFY(ending && ending->isVisible());
                QCOMPARE(ending->currentText(), QString("Loop frames"));
                const auto looped = p.animationSequences()->json();
                QTest::keyClick(ending, Qt::Key_Home);
                QCOMPARE(ending->currentText(), QString("Play once"));
                const auto *once = p.animationSequences()->find(64, 0);
                QCOMPARE(once->poses().effective(0).records.last().opcode, 0);
                QCOMPARE(once->frame(token), row);
                QCOMPARE(once->poses().effective(0).records.first().operands, frame.operands);
                const auto saved = dir.filePath("once.json");
                p.saveJsonFile(saved);
                auto reopened = Project::fromRom(p.rom());
                reopened.applyManifest(Project::readProject(saved));
                QCOMPARE(combatFrameLoop(reopened, 64, 0, 0), std::optional<bool>(false));
                undo.undo();
                QCOMPARE(p.animationSequences()->json(), looped);
                undo.undo();
                QCOMPARE(p.animationSequences()->json(), baseline);
                QCOMPARE(p.animationRoutes()->entry(64).equipmentArt, 2);
                undo.redo();
                QCOMPARE(p.animationRoutes()->entry(64).equipmentArt, -1);
                undo.undo();
            }
        } catch (const std::exception &e) {
            QFAIL(e.what());
        }
    }
    void replacementWorkflow() {
        const auto path = qEnvironmentVariable("LORDLY_TEST_ROM");
        if (path.isEmpty())
            QSKIP("Private ROM required");
        try {
            QApplication::setAttribute(Qt::AA_DontUseNativeDialogs);
            applyEditorTheme(*qApp);
            auto p = Project::fromRom(Rom::open(path));
            auto asset = SpriteAsset::blank("Bright replacement", {8, 8});
            asset.frames[0].layers[0].image.fill(Qt::red);
            auto library = p.sprites();
            library.replace(asset);
            p.setSprites(library);
            const int newClass = p.createClass("New animation class");
            QTemporaryDir work;
            const auto zip = work.filePath("replacement.zip");
            QVERIFY(exportSpriteFramesZip(asset, zip, 30));
            QUndoStack undo;
            CombatAnimationEditor editor(&p, &undo, [] {});
            editor.resize(1200, 900);
            editor.show();
            auto classes = editor.findChild<QComboBox *>("combatAnimationClass");
            classes->setCurrentIndex(classes->findData(newClass));
            auto actions = editor.findChild<QComboBox *>("combatAnimationAction");
            actions->setCurrentIndex(actions->findData(-1));
            auto replace = editor.findChild<QPushButton *>("combatAnimationReplace");
            QVERIFY(replace);
            QCOMPARE(replace->text(), "Create animation…");
            const auto before = p.animationSequences()->json();
            const auto overrides = p.animationOverrides()->json();
            QJsonArray recoveredDraft;
            for (int source : {2, 0, 1}) {
                bool selected = false, done = false;
                QString error;
                QTimer driver;
                driver.setInterval(40);
                QElapsedTimer elapsed;
                elapsed.start();
                connect(&driver, &QTimer::timeout, &editor, [&] {
                    auto dialog = qobject_cast<QDialog *>(QApplication::activeModalWidget());
                    if (!dialog)
                        return;
                    if (dialog->objectName() != "combatAnimationReplaceDialog")
                        return;
                    try {
                        if (elapsed.elapsed() > 20000)
                            throw Error(
                                "Replacement dialog timed out: " +
                                dialog->findChild<QLabel *>("combatReplacementStatus")->text());
                        if (!selected) {
                            selected = true;
                            dialog->findChild<QComboBox *>("combatReplacementSource")
                                ->setCurrentIndex(source);
                            if (source == 0) {
                                QTimer::singleShot(0, [&] {
                                    auto picker = qobject_cast<QFileDialog *>(
                                        QApplication::activeModalWidget());
                                    if (picker) {
                                        picker->selectFile(zip);
                                        QMetaObject::invokeMethod(picker, "accept");
                                    }
                                });
                                dialog->findChild<QPushButton *>("combatReplacementFiles")->click();
                            }
                            if (source == 1) {
                                auto donor =
                                    dialog->findChild<QComboBox *>("combatReplacementClass");
                                donor->setCurrentIndex(donor->findData(2));
                                auto names =
                                    dialog->findChild<QComboBox *>("combatReplacementAnimation");
                                for (int i = 0; i < names->count(); ++i)
                                    if (names->itemText(i).contains("Pose "))
                                        throw Error("Unnamed source animation");
                            }
                            return;
                        }
                        auto buttons =
                            dialog->findChild<QDialogButtonBox *>("combatReplacementButtons");
                        if (!buttons->button(QDialogButtonBox::Ok)->isEnabled())
                            return;
                        if (source == 2) {
                            recoveredDraft = captureRecoveryDrafts(&editor, p);
                            auto preview =
                                dialog->findChild<ActorPoseEditor *>("combatReplacementPreview");
                            const auto frame = preview->playbackSource().capture();
                            if (!frame || frame->composite(0).pixelColor(0, 0) != QColor(Qt::red))
                                throw Error("New-class preview did not use replacement artwork");
                            dialog->grab().save("native/build/combat-replacement-dialog.png");
                        }
                        done = true;
                        buttons
                            ->button(source == 2 ? QDialogButtonBox::Cancel : QDialogButtonBox::Ok)
                            ->click();
                    } catch (const std::exception &e) {
                        error = QString::fromUtf8(e.what());
                        dialog->reject();
                    }
                });
                driver.start();
                replace->click();
                driver.stop();
                QVERIFY2(error.isEmpty(), qPrintable(error));
                QVERIFY(done);
                if (source == 2) {
                    QCOMPARE(p.animationSequences()->json(), before);
                    QCOMPARE(undo.count(), 0);
                    QCOMPARE(recoveredDraft.size(), 1);
                }
            }
            QCOMPARE(undo.count(), 2);
            const auto after = p.animationSequences()->json();
            undo.undo();
            undo.undo();
            QCOMPARE(p.animationSequences()->json(), before);
            QCOMPARE(p.animationOverrides()->json(), overrides);
            undo.redo();
            undo.redo();
            QCOMPARE(p.animationSequences()->json(), after);
            auto restored = Project::fromRom(p.rom());
            restored.createClass("New animation class");
            QUndoStack recoveryUndo;
            restoreRecoveryDrafts(&restored, &recoveryUndo, recoveredDraft);
            QVERIFY(restored.animationSequences()->find(newClass, 0));
            recoveryUndo.undo();
            QVERIFY(!restored.animationSequences()->find(newClass, 0));
            recoveryUndo.redo();
            editor.grab().save("native/build/combat-replacement-main.png");
        } catch (const std::exception &e) {
            QFAIL(e.what());
        }
    }
    void combatSearchAndExport() {
        const auto path = qEnvironmentVariable("LORDLY_TEST_ROM");
        if (path.isEmpty())
            QSKIP("Private ROM required");
        try {
            auto project = Project::fromRom(Rom::open(path));
            QUndoStack undo;
            CombatAnimationEditor editor(&project, &undo, [] {});
            editor.resize(1300, 900);
            editor.show();
            auto classes = editor.findChild<QComboBox *>("combatAnimationClass");
            auto sequence = editor.findChild<AnimationSequenceEditor *>();
            auto frames = editor.findChild<QListWidget *>("sequenceFrames");
            const auto baseline = project.manifest();
            classes->setCurrentIndex(classes->findData(2));
            auto edit = classes->lineEdit();
            edit->setFocus();
            edit->selectAll();
            QTest::keyClicks(edit, "KYR");
            auto popup = classes->completer()->popup();
            QTRY_VERIFY(popup->isVisible());
            QVERIFY(popup->model()->rowCount() > 0);
            for (int i = 0; i < popup->model()->rowCount(); ++i)
                QVERIFY(popup->model()->index(i, 0).data().toString().contains(
                    "kyr", Qt::CaseInsensitive));
            QVERIFY(!sequence->isEnabled());
            // Activate a filtered result through the actual popup, not setCurrentIndex.
            auto result = popup->model()->index(0, 0);
            const auto chosen = result.data().toString();
            QTest::mouseClick(popup->viewport(), Qt::LeftButton, Qt::NoModifier,
                              popup->visualRect(result).center());
            QTRY_COMPARE(classes->currentText(), chosen);
            QVERIFY(sequence->isEnabled());
            QCOMPARE(classes->currentData().toInt(), 15);
            edit->setFocus();
            edit->selectAll();
            QTest::keyClicks(edit, "no-such-class");
            QCOMPARE(classes->completer()->completionCount(), 0);
            QVERIFY(!sequence->isEnabled());
            QVERIFY(!editor.findChild<QPushButton *>("sequenceExport")->isEnabled());
            edit->selectAll();
            QTest::keyClicks(edit, "123");
            QTRY_VERIFY(popup->isVisible());
            QTest::keyClick(popup, Qt::Key_Down);
            QTest::keyClick(popup, Qt::Key_Return);
            QTRY_COMPARE(classes->currentData().toInt(), 123);
            QVERIFY(sequence->isEnabled());
            // Clearing a query and choosing a class still restores its complete animation list.
            edit->clear();
            QVERIFY(!sequence->isEnabled());
            classes->setCurrentIndex(classes->findData(2));
            auto choices = editor.findChild<QComboBox *>("combatAnimationChoice");
            choices->setCurrentIndex(choices->findData(40));
            QVERIFY(frames->count() > 1);
            frames->setCurrentRow(1);
            QTemporaryDir work;
            const auto png = work.filePath("selected frame.png");
            sequence->exportFrame(png);
            const auto art =
                ActorArt::loadBody(project.rom(), 2, 2, 0, 0, project.bodyAnimationData());
            const auto expected = spriteAssetFromPose(project.rom(), art, 40, "Expected");
            QCOMPARE(QImage(png).convertToFormat(QImage::Format_RGBA8888), expected.composite(1));
            QVERIFY_THROWS_EXCEPTION(Error, sequence->exportFrame(path));
            QVERIFY_THROWS_EXCEPTION(Error, sequence->exportWebm(path));
            QCOMPARE(project.manifest(), baseline);
            QCOMPARE(undo.count(), 0);
            // An authored move must appear in the export and Undo must restore its pixels.
            const int record = frames->currentItem()->data(Qt::UserRole).toInt();
            sequence->translateFrames({{40, {record}}}, QPoint(7, 3));
            const auto editedManifest = project.manifest();
            const int undoCount = undo.count();
            const auto moved = work.filePath("edited frame.png");
            sequence->exportFrame(moved);
            QVERIFY(QImage(moved) != QImage(png));
            if (!QStandardPaths::findExecutable("ffprobe").isEmpty()) {
                const auto webm = work.filePath("combat sequence.webm");
                QVERIFY(sequence->exportWebm(webm));
                QProcess probe;
                probe.start(
                    QStandardPaths::findExecutable("ffprobe"),
                    {"-v", "error", "-show_entries", "stream=codec_name", "-of", "csv=p=0", webm});
                QVERIFY(probe.waitForFinished(30000));
                QCOMPARE(probe.exitCode(), 0);
                QCOMPARE(probe.readAllStandardOutput().trimmed(), QByteArray("vp9"));
            }
            QCOMPARE(project.manifest(), editedManifest);
            QCOMPARE(undo.count(), undoCount);
            undo.undo();
            frames->setCurrentRow(1);
            sequence->exportFrame(work.filePath("restored.png"));
            QCOMPARE(QImage(work.filePath("restored.png")), QImage(png));
            QTest::qWait(30);
            QVERIFY(editor.grab().save(QCoreApplication::applicationDirPath() +
                                       "/combat-search-export.png"));
        } catch (const std::exception &e) {
            QFAIL(e.what());
        }
    }
    void initTestCase() {
        QFontDatabase::addApplicationFont("C:/Windows/Fonts/segoeui.ttf");
    }
    void playbackExportsMatchPreview() {
        const auto path = qEnvironmentVariable("LORDLY_TEST_ROM");
        if (path.isEmpty()) QSKIP("Private ROM required");
        try {
            auto project = Project::fromRom(Rom::open(path));
            project.loadAnimationRoutes(); project.loadAnimationSequences(); project.loadCombatArtwork();
            auto sequences = *project.animationSequences();
            sequences.create(2, 0, *project.animationRoutes());
            auto descriptor = *sequences.find(2, 0);
            auto bank = descriptor.poses();
            int token = -1;
            for (const auto &record : bank.effective(40).records)
                if (record.opcode == 1) { token = u8(record.operands, 0); break; }
            QVERIFY(token >= 0);
            // Two held steps, move, then three fading steps (frame + wait), then loop.
            const auto operands = [](std::initializer_list<int> values) {
                QByteArray bytes;
                for (int value : values) bytes.append(char(value));
                return bytes;
            };
            const QVector<PoseRecord> program{{1, operands({token, 4})},
                {12, operands({10, 6, 0})}, {13, operands({255, 192})},
                {16, operands({255, 224})}, {1, operands({token, 2})},
                {3, operands({4})}, {4, operands({0})}};
            bank.setProgram(40, PoseBank::encodeProgram(program));
            descriptor.setPoses(bank); sequences.setDescriptor(2, 0, descriptor);
            project.setAnimationSequences(sequences.json());
            QUndoStack undo;
            CombatAnimationEditor editor(&project, &undo, [] {});
            editor.resize(1300, 900); editor.show();
            auto classes = editor.findChild<QComboBox *>("combatAnimationClass");
            classes->setCurrentIndex(classes->findData(2));
            auto choices = editor.findChild<QComboBox *>("combatAnimationChoice");
            choices->setCurrentIndex(choices->findData(40));
            auto sequence = editor.findChild<AnimationSequenceEditor *>();
            auto preview = editor.findChild<ActorPoseEditor *>();
            auto menu = editor.findChild<QPushButton *>("sequenceExport")->menu();
            for (const char *name : {"sequenceExportPng", "sequenceExportApng", "sequenceExportZip",
                                     "sequenceExportWebm"})
                QVERIFY(menu->findChild<QAction *>(name));
            auto source = preview->playbackSource();
            const auto asset = source.capture();
            QVERIFY(asset.has_value());
            QCOMPARE(asset->provenance["steps"].toInt(), 5);
            QCOMPARE(asset->provenance["stoppedAt"].toString(), QString("cycle"));
            QCOMPARE(asset->frames.size(), 4);
            QCOMPARE(asset->frames[0].ticks, 2);
            QVERIFY(!source.capture([](int step) { return step < 2; }));
            auto position = preview->findChild<QSpinBox *>("actorPosition");
            auto view = preview->findChild<QGraphicsView *>();
            const QRect crop(-asset->anchor, asset->size);
            int tick = 0;
            for (int f = 0; f < asset->frames.size(); ++f) {
                for (int hold = 0; hold < asset->frames[f].ticks; ++hold) {
                    position->setValue(++tick);
                    QImage displayed(asset->size, QImage::Format_RGBA8888);
                    displayed.fill(Qt::transparent);
                    { QPainter painter(&displayed);
                      view->scene()->render(&painter, QRectF(QPointF(0, 0), asset->size), crop,
                                            Qt::IgnoreAspectRatio); }
                    const auto captured = asset->composite(f);
                    if (displayed != captured) {
                        const auto output = QCoreApplication::applicationDirPath();
                        displayed.save(output + "/capture-actual.png");
                        captured.save(output + "/capture-expected.png");
                        qInfo() << "Capture mismatch at step" << tick << "bounds" << crop;
                    }
                    QCOMPARE(displayed, captured);
                }
            }
            QCOMPARE(preview->property("poseX").toDouble(), 10.);
            QCOMPARE(preview->property("poseY").toDouble(), 6.);
            preview->setPlaybackRate(.5);
            const auto before = project.manifest();
            QTemporaryDir work;
            QVERIFY(sequence->exportAnimation(work.filePath("playback.apng"), AnimationSequenceEditor::AnimationExport::AnimatedPng));
            QVERIFY(sequence->exportAnimation(work.filePath("playback.zip"), AnimationSequenceEditor::AnimationExport::FramesZip));
            QVERIFY_THROWS_EXCEPTION(Error, sequence->exportAnimation(path, AnimationSequenceEditor::AnimationExport::AnimatedPng));
            QVERIFY_THROWS_EXCEPTION(Error, sequence->exportAnimation(path, AnimationSequenceEditor::AnimationExport::FramesZip));
            QFile zip(work.filePath("playback.zip")); QVERIFY(zip.open(QIODevice::ReadOnly));
            const auto originalZip = zip.readAll(); zip.close();
            QVERIFY(!exportSpriteFramesZip(*asset, zip.fileName(), 15,
                [](int done, int) { return done < 2; }));
            QVERIFY(zip.open(QIODevice::ReadOnly)); QCOMPARE(zip.readAll(), originalZip); zip.close();
            QVERIFY(!exportSpriteFramesZip(*asset, zip.fileName(), 15,
                [](int done, int total) { return done < total; }));
            QVERIFY(zip.open(QIODevice::ReadOnly)); QCOMPARE(zip.readAll(), originalZip); zip.close();
            QCOMPARE(position->value(), tick); // Export uses a copy, not live seeking.
            QCOMPARE(project.manifest(), before); QCOMPARE(undo.count(), 0);
            QFile apng(work.filePath("playback.apng")); QVERIFY(apng.open(QIODevice::ReadOnly));
            const auto bytes = apng.readAll();
            int controls = 0, duration = 0;
            for (qsizetype at = 8; at + 12 <= bytes.size(); at += u32(bytes, at) + 12)
                if (bytes.mid(at + 4, 4) == "fcTL") {
                    QCOMPARE(u16(bytes, at + 8 + 22), 15);
                    duration += u16(bytes, at + 8 + 20); ++controls;
                }
            QCOMPARE(controls, 4); QCOMPARE(duration, 5);
            // Save inspectable, ignored outputs for independent decoding and visual QA.
            const auto output = QCoreApplication::applicationDirPath();
            QFile::remove(output + "/combat-playback.apng");
            QFile::remove(output + "/combat-playback.zip");
            QVERIFY(QFile::copy(work.filePath("playback.apng"), output + "/combat-playback.apng"));
            QVERIFY(QFile::copy(work.filePath("playback.zip"), output + "/combat-playback.zip"));
            for (int f = 0; f < asset->frames.size(); ++f)
                QVERIFY(asset->composite(f).save(output + QString("/combat-playback-%1.png").arg(f)));
            if (!QStandardPaths::findExecutable("ffmpeg").isEmpty())
                QVERIFY(sequence->exportWebm(output + "/combat-playback.webm"));
            // An explicit end exports exactly the final frame's hold.
            bank.setProgram(40, PoseBank::encodeProgram({{1, operands({token, 4})}, {0, {}}}));
            descriptor.setPoses(bank); sequences.setDescriptor(2, 0, descriptor);
            project.setAnimationSequences(sequences.json());
            const auto endedArt = ActorArt::loadBody(project.rom(), 2, 2, 0, 0, project.bodyAnimationData());
            PosePlaybackSource ended{project.rom(), endedArt, 40};
            const auto finite = ended.capture();
            QCOMPARE(finite->provenance["stoppedAt"].toString(), QString("end"));
            QCOMPARE(finite->provenance["steps"].toInt(), 2);
            QVERIFY(editor.grab().save(output + "/combat-export-menu.png"));
        } catch (const std::exception &e) { QFAIL(e.what()); }
    }
    void combatAnimationChoices() {
        try {
            const auto path = qEnvironmentVariable("LORDLY_TEST_ROM");
            if (path.isEmpty())
                QSKIP("Private ROM required");
            auto project = Project::fromRom(Rom::open(path));
            QUndoStack undo;
            CombatAnimationEditor editor(&project, &undo, [] {});
            auto classes = editor.findChild<QComboBox *>("combatAnimationClass");
            auto side = editor.findChild<QComboBox *>("combatAnimationSide");
            auto variant = editor.findChild<QComboBox *>("combatAnimationVariant");
            auto choices = editor.findChild<QComboBox *>("combatAnimationChoice");
            auto actions = editor.findChild<QComboBox *>("combatAnimationAction");
            QVERIFY(classes && side && variant && choices);
            const auto baseline = project.manifest();
            for (int id : {2, 10, 15, 30, 123}) {
                classes->setCurrentIndex(classes->findData(id));
                const auto record = project.record(Table::Classes, id).bytes;
                const int copy = u8(record, 69), owner = copy ? copy : id;
                auto selectors = project.animationRoutes()->entry(id).selectors;
                if (copy != owner || selectors.isEmpty())
                    selectors = project.animationRoutes()->entry(owner).selectors;
                QSet<int> combat;
                for (int pose = 0; pose < 40; ++pose) combat.insert(pose);
                for (int at = 0; at + 3 < selectors.size(); at += 4)
                    for (int mode = 1; mode <= 3; ++mode)
                        combat.insert(u8(selectors, at + mode));
                for (int route = 0; route < 4; ++route) {
                    side->setCurrentIndex(route & 1);
                    variant->setCurrentIndex(route >> 1);
                    for (int row = 0; row < 3; ++row) {
                        int action = u8(record, 55 + row * 2);
                        if (action == 255)
                            action = u8(project.record(Table::Classes, owner).bytes, 55 + row * 2);
                        if (action != 255)
                            for (int mode = 0; mode < 3; ++mode)
                                combat.insert(project.bodyAnimationData()->selector(
                                    id, owner, action, mode, route));
                    }
                    const int actualRoute = route ^ (((route & 1) && (owner == 15 || owner == 30)) ? 2 : 0);
                    for (int mode = 0; mode < 3; ++mode)
                        combat.insert(project.bodyAnimationData()->selector(id, owner,
                            actions->currentData().toInt(), mode, actualRoute));
                    QVERIFY(choices->count() > 0);
                    for (int row = 0; row < choices->count(); ++row)
                        QVERIFY2(combat.contains(choices->itemData(row).toInt()),
                                 qPrintable(choices->itemText(row)));
                    QVERIFY(choices->findData(38) >= 0); // Native Petrification is playable.
                    QCOMPARE(choices->findData(88), -1);
                }
            }
            QCOMPARE(project.manifest(),
                     baseline); // Filtering and previewing never rewrite programs.
            classes->setCurrentIndex(classes->findData(2));
            // Check the named main and donor choices against native call sites.
            const QMap<QString, int> reactions{{"Guard", 21}, {"Dodge", 23}, {"Death", 29},
                {"Paralysis", 32}, {"Recover from paralysis", 33}, {"Sleep", 34},
                {"Wake up", 35}, {"Petrification", 38}, {"Recover from petrification", 39}};
            const auto donorChoices = namedCombatAnimations(project, 2, 0);
            const auto donorArt = ActorArt::loadBody(project.rom(), 2, 2, 0, 0, project.bodyAnimationData());
            const auto donorBank = AnimationDescriptor::load(project.rom(), donorArt.descriptorKey()).poses();
            for (auto it = reactions.cbegin(); it != reactions.cend(); ++it) {
                const int row = actions->findText(it.key());
                QVERIFY2(row >= 0, qPrintable(it.key()));
                actions->setCurrentIndex(row);
                QCOMPARE(choices->currentData().toInt(), it.value());
                const bool available = std::any_of(donorChoices.cbegin(), donorChoices.cend(), [&](const auto &choice) {
                    return choice.name == it.key() && choice.pose == it.value();
                });
                // Fighter guards instead of dodging: empty native slots still
                // appear as destinations, but cannot supply a donor animation.
                QCOMPARE(available, !donorBank.effective(it.value()).records.isEmpty());
            }
            for (const auto &entry : AnimationOverrideImage::definition()["actions"].toArray())
                QVERIFY(actions->findData(entry.toObject()["id"].toInt()) >= 0);
            const auto art =
                ActorArt::loadBody(project.rom(), 2, 2, 0, 0, project.bodyAnimationData());
            const auto bank = AnimationDescriptor::load(project.rom(), art.descriptorKey()).poses();
            QVERIFY(choices->count() < bank.programs().size());
            // Newly assigned private attack sequences remain combat choices.
            const int action = u8(project.record(Table::Classes, 2).bytes, 55);
            auto sequences = *project.animationSequences();
            sequences.create(2, 0, *project.animationRoutes(),
                             project.combatArtwork()->previewEdits());
            project.setAnimationSequences(sequences.json());
            const int assigned = project.assignPrivateAttack(2, 0, action, false, 5);
            CombatAnimationEditor edited(&project, &undo, [] {});
            auto editedClasses = edited.findChild<QComboBox *>("combatAnimationClass");
            editedClasses->setCurrentIndex(editedClasses->findData(2));
            QVERIFY(edited.findChild<QComboBox *>("combatAnimationChoice")->findData(assigned) >=
                    0);
            edited.resize(1440, 950);
            edited.show();
            QTest::qWait(30);
            QVERIFY(edited.grab().save(QCoreApplication::applicationDirPath() +
                                       "/combat-only-choices.png"));
        } catch (const std::exception &error) {
            QFAIL(error.what());
        }
    }
    void visualCombatFrames() {
        const auto path = qEnvironmentVariable("LORDLY_TEST_ROM");
        if (path.isEmpty()) QSKIP("Private ROM required");
        try {
            applyEditorTheme(*qApp);
            auto project = Project::fromRom(Rom::open(path));
            QUndoStack undo;
            CombatAnimationEditor editor(&project, &undo, [] {});
            editor.resize(1100, 780); editor.show();
            auto classes = editor.findChild<QComboBox *>("combatAnimationClass");
            classes->setCurrentIndex(classes->findData(2));
            auto choice = editor.findChild<QComboBox *>("combatAnimationChoice");
            QVERIFY(choice->findData(40) >= 0); choice->setCurrentIndex(choice->findData(40));
            auto sequence = editor.findChild<AnimationSequenceEditor *>();
            auto frames = editor.findChild<QListWidget *>("sequenceFrames");
            const auto frameTicks = [&](int index) {
                return qobject_cast<QSpinBox *>(frames->itemWidget(frames->item(index)));
            };
            auto preview = editor.findChild<QWidget *>("sequencePreview");
            const auto button = [&](const char *name) { return editor.findChild<QPushButton *>(name); };
            const auto art = ActorArt::loadBody(project.rom(), 2, 2, 0, 0, project.bodyAnimationData());
            const auto original = AnimationDescriptor::load(project.rom(), art.descriptorKey());
            const auto originalRecords = original.poses().effective(40).records;
            QVector<int> frameRows;
            const auto token = [](const PoseRecord &r) { return u8(r.operands, 0) + (r.opcode == 21 ? 256 * u8(r.operands, 1) : 0); };
            for (int i = 0; i < originalRecords.size(); ++i)
                if (originalRecords[i].opcode == 1 || originalRecords[i].opcode == 21) frameRows << i;
            QCOMPARE(frames->count(), frameRows.size()); QVERIFY(frames->count() > 2);
            QTest::qWait(30);
            QVERIFY(frames->isVisible()); QVERIFY(!editor.findChild<QTableWidget *>("sequenceRecords")->isVisible());
            QVERIFY(editor.grab().save("native/build/combat-frames-initial.png"));
            const auto initial = project.animationSequences()->json();
            for (int i = 0; i < frames->count(); ++i) {
                frames->scrollToItem(frames->item(i));
                QTest::mouseClick(frames->viewport(), Qt::LeftButton, Qt::NoModifier, frames->visualItemRect(frames->item(i)).center());
                QCOMPARE(frames->selectedItems().size(), 1);
                QCOMPARE(preview->property("frameToken").toInt(), token(originalRecords[frameRows[i]]));
                QVERIFY(frameTicks(i));
                QCOMPARE(frameTicks(i)->value(), int(u8(originalRecords[frameRows[i]].operands, originalRecords[frameRows[i]].operands.size() - 1)));
                QVERIFY(!frames->item(i)->icon().isNull());
            }
            QCOMPARE(project.animationSequences()->json(), initial); QCOMPARE(undo.count(), 0);
            frames->setCurrentRow(0, QItemSelectionModel::ClearAndSelect);
            // A click is navigation only, even before this class has a private copy.
            auto untouchedCanvas = editor.findChild<QGraphicsView *>("actorCanvas");
            QTest::mouseClick(untouchedCanvas->viewport(), Qt::LeftButton, Qt::NoModifier,
                              untouchedCanvas->viewport()->rect().center());
            QCOMPARE(project.animationSequences()->json(), initial); QCOMPARE(undo.count(), 0);
            // Cancel the first painting operation: even automatic isolation must be atomic.
            bool painterOpened = false;
            QTimer::singleShot(30, [&] {
                if (auto dialog = editor.findChild<QDialog *>("sequenceSpriteDialog")) { painterOpened = true; dialog->reject(); }
            });
            button("sequencePaint")->click(); QVERIFY(painterOpened);
            QCOMPARE(project.animationSequences()->json(), initial); QCOMPARE(undo.count(), 0);
            const int editedTicks = (frameTicks(0)->value() + 5) % 255 + 1;
            frameTicks(0)->setValue(editedTicks);
            QTRY_VERIFY(project.animationSequences()->find(2, 0));
            QCOMPARE(undo.count(), 1);
            QVERIFY(!project.animationSequences()->find(3, 0)); QVERIFY(!project.animationSequences()->find(2, 1));
            const auto afterTiming = project.animationSequences()->json();
            auto records = project.animationSequences()->find(2, 0)->poses().effective(40).records;
            QCOMPARE(int(u8(records[frameRows[0]].operands, records[frameRows[0]].operands.size() - 1)), editedTicks);
            for (int i = 0; i < records.size(); ++i) if (i != frameRows[0]) {
                QCOMPARE(records[i].opcode, originalRecords[i].opcode); QCOMPARE(records[i].operands, originalRecords[i].operands);
            }
            undo.undo(); QCOMPARE(project.animationSequences()->json(), initial);
            undo.redo(); QCOMPARE(project.animationSequences()->json(), afterTiming);
            frames->setCurrentRow(0, QItemSelectionModel::ClearAndSelect); frames->item(1)->setSelected(true);
            QCOMPARE(frames->selectedItems().size(), 2);
            QCOMPARE(frameTicks(0)->value(), editedTicks);
            frameTicks(0)->setFocus(); frames->setFocus();
            QCOMPARE(project.animationSequences()->json(), afterTiming);
            frameTicks(1)->setFocus();
            frameTicks(1)->findChild<QLineEdit *>()->selectAll();
            QTest::keyClicks(frameTicks(1), QString::number(editedTicks));
            QTest::keyClick(frameTicks(1), Qt::Key_Return);
            QTRY_COMPARE(undo.count(), 2);
            records = project.animationSequences()->find(2, 0)->poses().effective(40).records;
            for (int i : {0, 1}) QCOMPARE(int(u8(records[frameRows[i]].operands, records[frameRows[i]].operands.size() - 1)), editedTicks);
            const auto afterBatch = project.animationSequences()->json();
            undo.undo(); QCOMPARE(project.animationSequences()->json(), afterTiming);
            undo.redo(); QCOMPARE(project.animationSequences()->json(), afterBatch);
            frames->setCurrentRow(0, QItemSelectionModel::ClearAndSelect);
            const QPoint secondCard = frames->visualItemRect(frames->item(1)).center();
            QTest::mouseClick(frames->viewport(), Qt::LeftButton, Qt::ControlModifier, secondCard);
            QTest::mouseClick(frames->viewport(), Qt::LeftButton, Qt::ControlModifier, secondCard);
            QCOMPARE(frames->selectedItems().size(), 1);
            QCOMPARE(frames->currentRow(), 0);
            QVERIFY(button("sequencePaint")->isEnabled());
            QCOMPARE(project.animationSequences()->json(), afterBatch);
            const int count = frames->count();
            button("sequenceDuplicate")->click(); QCOMPARE(frames->count(), count + 1);
            QCOMPARE(frames->currentRow(), 1);
            const auto beforeMove = project.animationSequences()->json();
            QVector<int> order;
            for (int i = 0; i < frames->count(); ++i) order << frames->item(i)->data(Qt::UserRole + 2).toInt();
            sequence->moveVisibleFrame(1, count); order.move(1, count);
            for (int i = 0; i < frames->count(); ++i) QCOMPARE(frames->item(i)->data(Qt::UserRole + 2).toInt(), order[i]);
            QCOMPARE(frames->currentRow(), count);
            undo.undo(); QCOMPARE(project.animationSequences()->json(), beforeMove); undo.redo();
            button("sequenceDelete")->click(); QCOMPARE(frames->count(), count);
            frames->setCurrentRow(1, QItemSelectionModel::ClearAndSelect);
            const int row = frames->currentItem()->data(Qt::UserRole).toInt();
            const auto beforeNudge = *project.animationSequences()->find(2, 0);
            const int oldToken = token(beforeNudge.poses().effective(40).records[row]);
            const auto oldFrame = beforeNudge.frame(oldToken);
            // Non-default layer scales use scene-space displacement without changing the
            // existing advanced editor's native-coordinate translation behavior.
            auto scaled = beforeNudge;
            auto scaledFrame = oldFrame;
            put16(scaledFrame, 14, 512); put16(scaledFrame, 16, 2048);
            const int scaledToken = scaled.appendFrame(scaledFrame);
            auto scaledBank = scaled.poses(); scaledBank.setFrame(40, row, scaledToken, 4);
            scaled.setPoses(scaledBank);
            const auto scaledResult = translateAnimationFrames(scaled, {{40, {row}}}, {3, -2}, -1, true);
            const auto resultFrame = scaledResult.frame(token(scaledResult.poses().effective(40).records[row]));
            QCOMPARE(qint16(u16(resultFrame, 4)), qint16(u16(scaledFrame, 4)) + 6);
            QCOMPARE(qint16(u16(resultFrame, 6)), qint16(u16(scaledFrame, 6)) - 1);
            auto canvas = editor.findChild<QGraphicsView *>("actorCanvas");
            const auto artPoint = [&](int onlyLayer = -1) {
                for (auto item : canvas->scene()->items()) {
                    auto image = dynamic_cast<QGraphicsPixmapItem *>(item);
                    if (!image || !(image->flags() & QGraphicsItem::ItemIsSelectable) ||
                        (onlyLayer >= 0 && image->zValue() != onlyLayer)) continue;
                    const auto pixels = image->pixmap().toImage();
                    for (int y = 0; y < pixels.height(); ++y)
                        for (int x = 0; x < pixels.width(); ++x) if (pixels.pixelColor(x, y).alpha() > 0) {
                            const auto point = canvas->mapFromScene(image->mapToScene(QPointF(x + .5, y + .5)));
                            if (canvas->viewport()->rect().contains(point)) return point;
                        }
                }
                return QPoint(-1, -1);
            };
            canvas->setTransform(QTransform::fromScale(4, 4));
            const QPoint start = artPoint(); QVERIFY(start.x() >= 0);
            const auto beforeDrag = project.animationSequences()->json();
            const int undoIndex = undo.index();
            QTest::mouseClick(canvas->viewport(), Qt::LeftButton, Qt::NoModifier, start);
            QCOMPARE(project.animationSequences()->json(), beforeDrag);
            QTest::mousePress(canvas->viewport(), Qt::LeftButton, Qt::NoModifier, start);
            QTest::mouseMove(canvas->viewport(), start + QPoint(12, -8));
            QCOMPARE(project.animationSequences()->json(), beforeDrag); // Only a live preview so far.
            QTest::keyClick(canvas, Qt::Key_Escape);
            QTest::mouseRelease(canvas->viewport(), Qt::LeftButton, Qt::NoModifier, start + QPoint(12, -8));
            QCOMPARE(project.animationSequences()->json(), beforeDrag); QCOMPARE(undo.index(), undoIndex);
            QTest::mousePress(canvas->viewport(), Qt::LeftButton, Qt::NoModifier, start);
            QTest::mouseMove(canvas->viewport(), start + QPoint(12, -8));
            QTest::mouseRelease(canvas->viewport(), Qt::LeftButton, Qt::NoModifier, start + QPoint(12, -8));
            QCOMPARE(undo.index(), undoIndex + 1);
            QCOMPARE(canvas->transform().m11(), 4.);
            const auto nudged = *project.animationSequences()->find(2, 0);
            const auto newFrame = nudged.frame(token(nudged.poses().effective(40).records[row]));
            QCOMPARE(nudged.frame(oldToken), oldFrame);
            for (int i = 0; i < u16(oldFrame, 0); ++i) {
                const int at = 2 + i * 16;
                QCOMPARE(qint16(u16(newFrame, at + 2)), qint16(u16(oldFrame, at + 2)) + qRound(3. * 1024 / u16(oldFrame, at + 12)));
                QCOMPARE(qint16(u16(newFrame, at + 4)), qint16(u16(oldFrame, at + 4)) + qRound(-2. * 1024 / u16(oldFrame, at + 14)));
            }
            const auto afterDrag = project.animationSequences()->json();
            undo.undo(); QCOMPARE(project.animationSequences()->json(), beforeDrag);
            undo.redo(); QCOMPARE(project.animationSequences()->json(), afterDrag);
            // A second zoom level must produce the same world-space move, and multi-selection
            // must move each selected frame rather than a shared frame used elsewhere.
            frames->item(2)->setSelected(true);
            canvas->setTransform(QTransform::fromScale(2, 2));
            const auto start2 = artPoint(); QVERIFY(start2.x() >= 0);
            const auto batchBefore = *project.animationSequences()->find(2, 0);
            QTest::mousePress(canvas->viewport(), Qt::LeftButton, Qt::NoModifier, start2);
            QTest::mouseMove(canvas->viewport(), start2 + QPoint(-6, 4));
            QTest::mouseRelease(canvas->viewport(), Qt::LeftButton, Qt::NoModifier, start2 + QPoint(-6, 4));
            QCOMPARE(canvas->transform().m11(), 2.);
            const auto batchAfter = *project.animationSequences()->find(2, 0);
            for (int selected : {1, 2}) {
                const int record = frames->item(selected)->data(Qt::UserRole).toInt();
                const auto previous = batchBefore.frame(token(batchBefore.poses().effective(40).records[record]));
                const auto moved = batchAfter.frame(token(batchAfter.poses().effective(40).records[record]));
                for (int i = 0; i < u16(previous, 0); ++i) {
                    const int at = 2 + i * 16;
                    QCOMPARE(qint16(u16(moved, at + 2)), qint16(u16(previous, at + 2)) + qRound(-3. * 1024 / u16(previous, at + 12)));
                    QCOMPARE(qint16(u16(moved, at + 4)), qint16(u16(previous, at + 4)) + qRound(2. * 1024 / u16(previous, at + 14)));
                }
            }
            frames->setCurrentRow(1, QItemSelectionModel::ClearAndSelect);
            auto onion = editor.findChild<QCheckBox *>("sequenceOnionSkin"); onion->setChecked(true);
            auto scene = editor.findChild<QGraphicsView *>("actorCanvas")->scene();
            bool ghost = false; for (auto item : scene->items()) ghost |= qFuzzyCompare(item->opacity(), .25);
            QVERIFY(ghost);
            auto positionLayer = editor.findChild<QComboBox *>("actorPositionLayer");
            QVERIFY(positionLayer && positionLayer->isVisible());
            QCOMPARE(positionLayer->currentData().toInt(), -1);
            QVERIFY(positionLayer->findData(1) >= 0);
            positionLayer->setCurrentIndex(positionLayer->findData(1));
            button("actorFit")->click();
            const auto origin = canvas->mapFromScene(QPointF(0, 0));
            QVERIFY(canvas->viewport()->rect().contains(origin));
            const auto originColor = canvas->viewport()->grab().toImage().pixelColor(origin);
            QVERIFY(originColor.red() > 220 && originColor.green() > 190);
            const auto layerBefore = *project.animationSequences()->find(2, 0);
            const auto layerFrame = layerBefore.frame(token(layerBefore.poses().effective(40).records[row]));
            canvas->setTransform(QTransform::fromScale(4, 4));
            const auto fixedOrigin = canvas->mapFromScene(QPointF(0, 0));
            const auto layerStart = artPoint(1); QVERIFY(layerStart.x() >= 0);
            QMap<QGraphicsItem *, QPointF> positions;
            for (auto item : canvas->scene()->items()) positions[item] = item->pos();
            QTest::mousePress(canvas->viewport(), Qt::LeftButton, Qt::NoModifier, layerStart);
            QTest::mouseMove(canvas->viewport(), layerStart + QPoint(16, 8));
            for (auto item : canvas->scene()->items())
                if (item->zValue() != 1) QCOMPARE(item->pos(), positions[item]);
            QTest::mouseRelease(canvas->viewport(), Qt::LeftButton, Qt::NoModifier, layerStart + QPoint(16, 8));
            QCOMPARE(canvas->mapFromScene(QPointF(0, 0)), fixedOrigin);
            const auto layerAfter = *project.animationSequences()->find(2, 0);
            const auto movedLayerFrame = layerAfter.frame(token(layerAfter.poses().effective(40).records[row]));
            for (int i = 0; i < u16(layerFrame, 0); ++i) {
                const int at = 2 + i * 16;
                if (i != 1) QCOMPARE(movedLayerFrame.mid(at, 16), layerFrame.mid(at, 16));
                else {
                    QCOMPARE(qint16(u16(movedLayerFrame, at + 2)), qint16(u16(layerFrame, at + 2)) + qRound(4. * 1024 / u16(layerFrame, at + 12)));
                    QCOMPARE(qint16(u16(movedLayerFrame, at + 4)), qint16(u16(layerFrame, at + 4)) + qRound(2. * 1024 / u16(layerFrame, at + 14)));
                }
            }
            undo.undo();
            // Compare the descriptor: the surrounding project contains other animation routes.
            QCOMPARE(project.animationSequences()->find(2, 0)->json(), layerBefore.json());
            undo.redo(); QCOMPARE(project.animationSequences()->find(2, 0)->json(), layerAfter.json());
            positionLayer->setCurrentIndex(0);
            button("actorFit")->click();
            QTest::qWait(30);
            QCOMPARE(editor.size(), QSize(1100, 780));
            QVERIFY(frames->viewport()->height() > 150);
            QVERIFY(editor.grab().save("native/build/combat-frames-1100.png"));
            editor.resize(1440, 900); QTest::qWait(30);
            QVERIFY(editor.grab().save("native/build/combat-frames-1440.png"));
            frames->setCurrentRow(0, QItemSelectionModel::ClearAndSelect);
            const auto beforePlayback = project.animationSequences()->json();
            button("actorRestart")->click(); button("actorStep")->click();
            bool highlighted = false;
            for (int i = 0; i < frames->count(); ++i) highlighted |= frames->item(i)->data(Qt::UserRole + 1).toBool();
            QVERIFY(highlighted); QCOMPARE(frames->currentRow(), 0);
            QCOMPARE(project.animationSequences()->json(), beforePlayback);
            // Selecting every card cannot delete the complete playable animation.
            frames->selectAll(); const auto beforeDeleteAll = project.animationSequences()->json();
            button("sequenceDelete")->click(); QCOMPARE(project.animationSequences()->json(), beforeDeleteAll);
            QVERIFY(editor.findChild<QLabel *>("sequenceNotice")->text().contains("at least one frame"));
        } catch (const std::exception &e) { QFAIL(e.what()); }
    }
    void guidedCombatWorkflow() {
        const auto path = qEnvironmentVariable("LORDLY_TEST_ROM"), tools = qEnvironmentVariable("LORDLY_N64_TOOLCHAIN");
        if (path.isEmpty() || tools.isEmpty()) QSKIP("Private ROM and compiler required");
        try {
            applyEditorTheme(*qApp);
            auto project = Project::fromRom(Rom::open(path)); QUndoStack undo;
            CombatAnimationEditor editor(&project, &undo, [] {}); editor.resize(1440, 960); editor.show();
            const auto combo = [&](const char *name) { return editor.findChild<QComboBox *>(name); };
            const auto button = [&](const char *name) { return editor.findChild<QPushButton *>(name); };
            auto classes = combo("combatAnimationClass"), actions = combo("combatAnimationAction"),
                 choice = combo("combatAnimationChoice"), side = combo("combatAnimationSide"), mode = combo("combatAnimationMode");
            classes->setCurrentIndex(classes->findData(2));
            const int action = u8(project.record(Table::Classes, 2).bytes, 55);
            QVERIFY(actions->findData(action) >= 0);
            actions->setCurrentIndex(actions->findData(action)); side->setCurrentIndex(1); mode->setCurrentIndex(1);
            const auto initial = project.animationSequences()->json(), overrides = project.animationOverrides()->json();
            const auto body = project.bodyAnimationData();
            const int old = body->selector(2, 2, action, 2, 3), normal = body->selector(2, 2, action, 0, 3), player = body->selector(2, 2, action, 2, 0);
            QCOMPARE(choice->currentData().toInt(), old);
            const int replacement = old == 0 ? 40 : 0;
            QVERIFY(choice->findData(replacement) >= 0); choice->setCurrentIndex(choice->findData(replacement));
            QCOMPARE(project.animationSequences()->json(), initial); QCOMPARE(project.animationOverrides()->json(), overrides); QCOMPARE(undo.count(), 0);
            const auto classText = classes->currentText(); classes->setEditText("unfinished class search");
            QVERIFY(!button("combatAnimationAssign")->isEnabled());
            QVERIFY(!editor.findChild<AnimationSequenceEditor *>()->isEnabled());
            QCOMPARE(project.animationSequences()->json(), initial);
            classes->setEditText(classText);
            button("combatAnimationAssign")->click();
            QVERIFY2(project.animationSequences()->find(2, 3), qPrintable(editor.findChild<QLabel *>("combatAnimationNotice")->text()));
            QCOMPARE(undo.count(), 1);
            QCOMPARE(project.bodyAnimationData()->selector(2, 2, action, 2, 3), replacement);
            QCOMPARE(project.bodyAnimationData()->selector(2, 2, action, 0, 3), normal);
            QCOMPARE(project.bodyAnimationData()->selector(2, 2, action, 2, 0), player);
            const auto assigned = project.animationSequences()->json();
            undo.undo(); QCOMPARE(project.animationSequences()->json(), initial); QCOMPARE(project.animationOverrides()->json(), overrides);
            undo.redo(); QCOMPARE(project.animationSequences()->json(), assigned);
            auto records = editor.findChild<QTableWidget *>("sequenceRecords");
            int selected = -1;
            for (int i = 0; i < records->rowCount(); ++i) if (records->item(i, 0)->text() == "Frame") { selected = i; break; }
            QVERIFY(selected >= 0); records->selectRow(selected);
            const auto original = *project.animationSequences()->find(2, 3);
            const auto command = original.poses().effective(replacement).records[selected];
            const auto frameToken = [](const PoseRecord &r) { return u8(r.operands, 0) + (r.opcode == 21 ? 256 * u8(r.operands, 1) : 0); };
            const auto frame = original.frame(frameToken(command)); const int artId = u16(frame, 2);
            const auto sprite = SpriteObject::decode(original.sprite(artId));
            const auto config = original.controls()[2];
            const auto palette = original.controls()[3].mid(u8(config, u32(config, 0x1c) + artId) * 512, 512);
            const auto pixels = sprite.frame(0, palette).image;
            QPoint painted(-1, -1);
            for (int y = 0; y < pixels.height && painted.x() < 0; ++y)
                for (int x = 0; x < pixels.width; ++x) if (u8(pixels.rgba, (y * pixels.width + x) * 4 + 3)) { painted = {x, y}; break; }
            QVERIFY(painted.x() >= 0);
            QString problem;
            QJsonArray paintedDraft;
            const auto respond = [&](bool accept) {
                QTimer::singleShot(50, [&editor, &problem, &paintedDraft, &project, painted, accept] {
                    auto dialog = editor.findChild<QDialog *>("sequenceSpriteDialog");
                    if (!dialog) { problem = "Missing sprite painter"; return; }
                    QTimer::singleShot(5000, dialog, &QDialog::reject);
                    auto canvas = dialog->findChild<SpriteCanvas *>("sequenceSpriteCanvas");
                    if (!canvas || !canvas->isEnabled()) { problem = "Sprite canvas is unavailable"; dialog->reject(); return; }
                    canvas->setTool(SpriteCanvas::Tool::Eraser);
                    QTest::mouseClick(canvas, Qt::LeftButton, Qt::NoModifier, painted * canvas->zoom() + QPoint(2, 2));
                    auto ok = dialog->findChild<QDialogButtonBox *>("sequenceSpriteButtons")->button(QDialogButtonBox::Ok);
                    if (!ok->isEnabled()) { problem = "Painting produced no editable frame"; dialog->reject(); return; }
                    paintedDraft=captureRecoveryDrafts(&editor,project);
                    if(paintedDraft.size()!=1){problem="Missing unfinished paint snapshot";dialog->reject();return;}
                    dialog->grab().save("native/build/combat-sprite-painter.png");
                    if (accept) ok->click(); else dialog->reject();
                });
            };
            respond(false); button("sequenceEditSprite")->click();
            QVERIFY2(problem.isEmpty(), qPrintable(problem)); QCOMPARE(project.animationSequences()->json(), assigned); QCOMPARE(undo.count(), 1);
            QTemporaryDir recoveryDir;RecoveryStore recovery(recoveryDir.path());
            auto saved=project.manifest();saved["editorRecoveryDrafts"]=paintedDraft;
            const auto recoveryPath=recovery.save("painting",saved,"Animation");
            auto recoveredManifest=recovery.load(recoveryPath);const auto pending=recoveredManifest.take("editorRecoveryDrafts").toArray();
            auto recovered=Project::fromRom(project.rom());recovered.applyManifest(recoveredManifest);QUndoStack recoveryUndo;
            restoreRecoveryDrafts(&recovered,&recoveryUndo,pending);
            const auto recoveredPaint=recovered.animationSequences()->json();QVERIFY(recoveredPaint!=assigned);
            recoveryUndo.undo();QCOMPARE(recovered.animationSequences()->json(),assigned);recoveryUndo.redo();
            respond(true); button("sequenceEditSprite")->click();
            QVERIFY2(problem.isEmpty(), qPrintable(problem)); QCOMPARE(undo.count(), 2);
            QCOMPARE(project.animationSequences()->json(),recoveredPaint);
            const auto changed = *project.animationSequences()->find(2, 3);
            const auto changedFrame = changed.frame(frameToken(changed.poses().effective(replacement).records[selected]));
            QCOMPARE(editor.findChild<QWidget *>("sequencePreview")->property("frameToken").toInt(),
                     frameToken(changed.poses().effective(replacement).records[selected]));
            const int newArt = u16(changedFrame, 2); QVERIFY(newArt != artId);
            QCOMPARE(changed.sprite(artId), original.sprite(artId));
            const auto changedSprite = SpriteObject::decode(changed.sprite(newArt));
            QVERIFY(changedSprite.pixels(0) != sprite.pixels(0));
            for (int i = 1; i < sprite.children().size(); ++i) QCOMPARE(changedSprite.pixels(i), sprite.pixels(i));
            const auto after = project.animationSequences()->json();
            undo.undo(); QCOMPARE(project.animationSequences()->json(), assigned);
            undo.redo(); QCOMPARE(project.animationSequences()->json(), after);
            QTest::qWait(30); QVERIFY(editor.grab().save("native/build/combat-animation-workflow.png"));
            button("actorStep")->click();
            QVERIFY(!editor.findChild<QLabel *>("actorStatus")->text().startsWith("Selected frame"));
            QCOMPARE(project.animationSequences()->json(), after);
            // A linked class has two pose programs for every fixed combat motion.
            classes->setCurrentIndex(classes->findData(10)); side->setCurrentIndex(0);
            actions->setCurrentIndex(actions->findData(-1)); choice->setCurrentIndex(choice->findData(5));
            const auto linkedArt = ActorArt::loadBody(project.rom(), 10, 10, 0, 0, project.bodyAnimationData());
            const auto linkedSource = AnimationDescriptor::load(project.rom(), linkedArt.descriptorKey());
            button("combatAnimationAssign")->click();
            QVERIFY2(project.animationSequences()->find(10, 0), qPrintable(editor.findChild<QLabel *>("combatAnimationNotice")->text()));
            const auto linkedTarget = *project.animationSequences()->find(10, 0);
            const auto targetArt = linkedArt.withDescriptor(linkedTarget);
            const auto appearance = linkedArt.defaultAppearance(project.rom());
            for (int offset : {0, 50}) {
                const auto from = linkedSource.poses().effective(5 + offset).records;
                const auto to = linkedTarget.poses().effective(offset).records;
                QCOMPARE(from.size(), to.size());
                for (int i = 0; i < from.size(); ++i) if (from[i].opcode == 1 || from[i].opcode == 21) {
                    const auto expected = linkedArt.bodyFrame(project.rom(), frameToken(from[i]), appearance);
                    const auto actual = targetArt.bodyFrame(project.rom(), frameToken(to[i]), appearance);
                    QCOMPARE(actual.size(), expected.size());
                    for (int j = 0; j < actual.size(); ++j) {
                        QCOMPARE(actual[j].pixels.image.rgba, expected[j].pixels.image.rgba);
                        QCOMPARE(actual[j].metadata.origin, expected[j].metadata.origin);
                    }
                }
            }
            const auto finalSequences = project.animationSequences()->json();
            QTemporaryDir work; project.saveFolder(work.filePath("project"));
            auto reopened = Project::fromRom(project.rom()); reopened.applyManifest(Project::readProject(work.filePath("project")));
            QCOMPARE(reopened.animationSequences()->json(), finalSequences);
            const auto built = rebuild(reopened, tools, work.path());
            QTemporaryDir candidates(QDir(QFileInfo(path).absolutePath()).filePath("Test ROMs/native-guided-combat-XXXXXX"));
            QVERIFY(candidates.isValid()); candidates.setAutoRemove(false);
            const auto output = candidates.filePath(QFileInfo(path).fileName()); exportRom(reopened, built, output);
            const auto exported = Rom::open(output); const auto runtime = BodyAnimationData::load(exported);
            QCOMPARE(runtime->selector(2, 2, action, 2, 3), replacement);
            QCOMPARE(runtime->selector(2, 2, action, 0, 3), normal); QCOMPARE(runtime->selector(2, 2, action, 2, 0), player);
            const auto exportedArt = ActorArt::loadBody(exported, 2, 2, 1, 1, runtime);
            const auto exportedDescriptor = AnimationDescriptor::load(exported, exportedArt.descriptorKey());
            QCOMPARE(exportedDescriptor.sprite(newArt), changed.sprite(newArt));
            qInfo().noquote() << "Guided combat candidate:" << output;
        } catch (const Error &e) { QFAIL(e.what()); }
    }
    void shortKnightIdleImport() {
        const auto path = qEnvironmentVariable("LORDLY_TEST_ROM");
        if (path.isEmpty()) QSKIP("Private ROM required");
        try {
            auto project = Project::fromRom(Rom::open(path));
            QUndoStack undo;
            AnimationSequenceEditor editor(&project, &undo, [] {});
            editor.setContext(5, 0, 0);
            const auto before = project.animationSequences()->json();
            const auto retail = ActorArt::loadBody(project.rom(), 5, 5, 0, 0);
            QCOMPARE(retail.poses()[0].source, QByteArray::fromHex("0601000001000e01011001020801010a0401"));

            auto asset = SpriteAsset::blank("One frame for Knight", {3, 2});
            asset.frames[0].ticks = 4;
            asset.frames[0].layers[0].image.fill(Qt::red);
            const auto import = [&] {
                QTimer::singleShot(0, [] {
                    auto dialog = qobject_cast<QDialog *>(QApplication::activeModalWidget());
                    QVERIFY(dialog);
                    QCOMPARE(dialog->objectName(), "sequenceBatchPreparation");
                    dialog->findChild<QDialogButtonBox *>("sequenceBatchButtons")
                        ->button(QDialogButtonBox::Ok)->click();
                });
                editor.importSequence(asset);
            };
            const auto verify = [&](Project &candidate, int count) {
                const auto art = ActorArt::loadBody(candidate.rom(), 5, 5, 0, 0,
                                                    candidate.bodyAnimationData());
                const auto &records = art.poses()[0].records;
                QCOMPARE(records.size(), count + 2);
                QCOMPARE(records[0].operands.right(1), QByteArray(1, 0));
                QCOMPARE(records[0].operands.chopped(1), records[1].operands.chopped(1));
                QCOMPARE(records.last().opcode, 4);
                QCOMPARE(records.last().operands, QByteArray(1, 1));
                const auto played = PosePlaybackSource{candidate.rom(), art, 0}.capture();
                QVERIFY(played);
                QCOMPARE(played->frames.size(), count);
                for (int i = 0; i < count; ++i) {
                    QCOMPARE(played->frames[i].ticks, i ? 3 : 2);
                    QCOMPARE(played->composite(i).pixelColor(1, 1), QColor(i ? Qt::blue : Qt::red));
                }
                QCOMPARE(played->provenance["stoppedAt"].toString(), QString("cycle"));
            };
            import();
            QCOMPARE(undo.count(), 1);
            verify(project, 1);
            undo.undo();
            QCOMPARE(project.animationSequences()->json(), before);
            undo.redo();
            verify(project, 1);

            auto second = asset.frames.first();
            second.id = SpriteLibrary::newId();
            second.ticks = 6;
            second.layers[0].id = SpriteLibrary::newId();
            second.layers[0].image.fill(Qt::blue);
            asset.frames.append(second);
            import();
            QCOMPARE(undo.count(), 2);
            verify(project, 2);
            auto reopened = Project::fromRom(project.rom());
            reopened.applyManifest(project.manifest());
            verify(reopened, 2);
        } catch (const Error &e) {
            QFAIL(e.what());
        }
    }
    void completeSequenceReplacement() {
        const auto path = qEnvironmentVariable("LORDLY_TEST_ROM"), tools = qEnvironmentVariable("LORDLY_N64_TOOLCHAIN");
        if (path.isEmpty() || tools.isEmpty()) QSKIP("Private ROM and compiler required");
        try {
            auto project = Project::fromRom(Rom::open(path));
            QUndoStack undo;
            AnimationSequenceEditor editor(&project, &undo, [] {});
            auto asset = SpriteAsset::blank("Two distinct frames", {3, 2});
            asset.anchor = {1, 2};
            asset.frames[0].ticks = 3;
            asset.frames[0].layers[0].image.fill(Qt::red);
            auto second = asset.frames[0];
            second.id = SpriteLibrary::newId(); second.ticks = 7;
            second.layers[0].id = SpriteLibrary::newId(); second.layers[0].image.fill(Qt::blue);
            asset.frames << second;
            const auto before = project.animationSequences()->json();
            auto recoveryBase=project;QJsonArray batchDraft;
            const auto respond = [&](bool accept) {
                QTimer::singleShot(0, [&,accept] {
                    auto dialog = qobject_cast<QDialog *>(QApplication::activeModalWidget());
                    QVERIFY(dialog);
                    QCOMPARE(dialog->objectName(), "sequenceBatchPreparation");
                    dialog->findChild<QSpinBox *>("sequenceBatchFrame")->setValue(2);
                    QVERIFY(dialog->findChild<QLabel *>("sequenceBatchStatus")->text().contains("7 ticks"));
                    if(undo.count()==0){batchDraft=captureRecoveryDrafts(&editor,project);QCOMPARE(batchDraft.size(),1);}
                    dialog->findChild<QDialogButtonBox *>("sequenceBatchButtons")
                        ->button(accept ? QDialogButtonBox::Ok : QDialogButtonBox::Cancel)->click();
                });
            };
            respond(false); editor.importSequence(asset);
            QCOMPARE(project.animationSequences()->json(), before); QCOMPARE(undo.count(), 0);
            respond(true); editor.importSequence(asset);
            QCOMPARE(undo.count(), 1);
            const auto after = project.animationSequences()->json();
            QUndoStack restoredUndo;restoreRecoveryDrafts(&recoveryBase,&restoredUndo,batchDraft);
            QCOMPARE(recoveryBase.animationSequences()->json(),after);
            restoredUndo.undo();QCOMPARE(recoveryBase.animationSequences()->json(),before);
            const auto descriptor = *project.animationSequences()->find(2, 0);
            const auto original = AnimationDescriptor::load(project.rom(), descriptor.key());
            QCOMPARE(descriptor.poses().effective(0).source, original.poses().effective(0).source);
            const auto verify = [&](const Rom &rom, const ActorArt &art) {
                int ordinal = 0;
                for (const auto &record : art.poses()[40].records) {
                    if (record.opcode != 1 && record.opcode != 21) continue;
                    QVERIFY(ordinal < 2);
                    QCOMPARE(u8(record.operands, record.operands.size() - 1), ordinal ? 7 : 3);
                    const int token = u8(record.operands, 0) + (record.opcode == 21 ? 256 * u8(record.operands, 1) : 0);
                    const auto layers = art.bodyFrame(rom, token, art.defaultAppearance(rom));
                    QCOMPARE(layers.size(), 1);
                    QCOMPARE(layers[0].metadata.origin, QPoint(-1, -2));
                    QByteArray expected;
                    for (int pixel = 0; pixel < 6; ++pixel) expected += QByteArray::fromHex(ordinal ? "0000ffff" : "ff0000ff");
                    QCOMPARE(layers[0].pixels.image.rgba, expected);
                    ++ordinal;
                }
                QCOMPARE(ordinal, 2);
            };
            verify(project.rom(), ActorArt::loadBody(project.rom(), 2, 2, 0, 0, project.bodyAnimationData()));
            undo.undo(); QCOMPARE(project.animationSequences()->json(), before);
            undo.redo(); QCOMPARE(project.animationSequences()->json(), after);
            // Too many replacement records must not leave appended resources or another Undo entry.
            auto tooLong = asset;
            while (tooLong.frames.size() < 255) {
                auto frame = tooLong.frames.first(); frame.id = SpriteLibrary::newId();
                frame.layers[0].id = SpriteLibrary::newId(); tooLong.frames << frame;
            }
            respond(true);
            QVERIFY_THROWS_EXCEPTION(Error, editor.importSequence(tooLong));
            QCOMPARE(project.animationSequences()->json(), after); QCOMPARE(undo.count(), 1);
            QTemporaryDir work;
            project.saveFolder(work.filePath("project"));
            auto restored = Project::fromRom(project.rom());
            restored.applyManifest(Project::readProject(work.filePath("project")));
            QCOMPARE(restored.animationSequences()->json(), after);
            const auto built = rebuild(restored, tools, work.path());
            QTemporaryDir candidates(QDir(QFileInfo(path).absolutePath()).filePath("Test ROMs/native-sequence-batch-XXXXXX"));
            QVERIFY(candidates.isValid()); candidates.setAutoRemove(false);
            const auto output = candidates.filePath(QFileInfo(path).fileName());
            exportRom(restored, built, output);
            const auto exported = Rom::open(output);
            verify(exported, ActorArt::loadBody(exported, 2, 2, 0, 0));
            qInfo().noquote() << "Complete sequence candidate:" << output;
        } catch (const Error &e) { QFAIL(e.what()); }
    }
    void copyCompareAndTranslate() {
        const auto path = qEnvironmentVariable("LORDLY_TEST_ROM"), tools = qEnvironmentVariable("LORDLY_N64_TOOLCHAIN");
        if (path.isEmpty() || tools.isEmpty()) QSKIP("Private ROM and compiler required");
        try {
            auto project = Project::fromRom(Rom::open(path));
            QUndoStack undo;
            AnimationSequenceEditor editor(&project, &undo, [] {});
            const auto source = ActorArt::loadBody(project.rom(), 3, 3, 0, 0, project.bodyAnimationData());
            const auto sourceBytes = source.contentIdentity();
            editor.copySequence(3, 0, 40);
            QCOMPARE(undo.count(), 1);
            auto target = ActorArt::loadBody(project.rom(), 2, 2, 0, 0, project.bodyAnimationData());
            const auto token = [](const PoseRecord &r) { return u8(r.operands, 0) + (r.opcode == 21 ? 256 * u8(r.operands, 1) : 0); };
            const auto expectedRecords = AnimationDescriptor::load(project.rom(), source.descriptorKey()).poses().effective(40).records;
            const auto copied = *project.animationSequences()->find(2, 0);
            const auto records = copied.poses().effective(40).records;
            QCOMPARE(records.size(), expectedRecords.size());
            QSet<int> frameRows;
            for (int row = 0; row < records.size(); ++row) {
                if (expectedRecords[row].opcode != 1 && expectedRecords[row].opcode != 21) continue;
                frameRows.insert(row);
                for (int equipment : {1, 8}) {
                    const BodyAppearance appearance{quint16(equipment), quint8(0)};
                    const auto a = source.bodyFrame(project.rom(), token(expectedRecords[row]), appearance);
                    const auto b = target.bodyFrame(project.rom(), token(records[row]), appearance);
                    QCOMPARE(a.size(), b.size());
                    for (int layer = 0; layer < a.size(); ++layer) {
                        QCOMPARE(a[layer].pixels.image.rgba, b[layer].pixels.image.rgba);
                        QCOMPARE(a[layer].metadata.origin, b[layer].metadata.origin);
                    }
                }
            }
            QVERIFY(frameRows.size() > 1);
            // A donor can transfer into another pose. Copying must follow that
            // control graph without changing an existing destination pose.
            auto dependent = AnimationDescriptor::load(project.rom(), source.descriptorKey());
            auto dependencyBank = dependent.poses();
            const int child = dependencyBank.appendProgram(QByteArray(1, 0));
            const auto shown = expectedRecords[*frameRows.cbegin()];
            const QByteArray jump(1, char(child)), high(1, char(child >> 8));
            dependencyBank.setProgram(child, PoseBank::encodeProgram({shown, {22, jump + high}}));
            dependencyBank.setProgram(40, PoseBank::encodeProgram({{22, jump + high}}));
            dependent.setPoses(dependencyBank);
            const auto donor = source.withDescriptor(dependent);
            const auto transferred = copyAnimationPose(project.rom(), copied, 40, dependent, donor, 40, true);
            const auto targetArt = target.withDescriptor(transferred);
            ActorPosePlayer sourcePlayer(project.rom(), donor, 40), targetPlayer(project.rom(), targetArt, 40);
            sourcePlayer.setLinkedObjectKnownAbsent(true); targetPlayer.setLinkedObjectKnownAbsent(true);
            for (int tick = 0; tick < 6; ++tick) {
                QCOMPARE(sourcePlayer.advance(), int(LORDLY_POSE_OK)); QCOMPARE(targetPlayer.advance(), int(LORDLY_POSE_OK));
                const BodyAppearance appearance{1, quint8(0)};
                const auto a = donor.bodyFrame(project.rom(), sourcePlayer.actor().frame, appearance);
                const auto b = targetArt.bodyFrame(project.rom(), targetPlayer.actor().frame, appearance);
                QCOMPARE(a.size(), b.size());
                for (int i = 0; i < a.size(); ++i) QCOMPARE(a[i].pixels.image.rgba, b[i].pixels.image.rgba);
            }
            QCOMPARE(transferred.poses().effective(0).source, copied.poses().effective(0).source);
            auto sorted = frameRows.values(); std::sort(sorted.begin(), sorted.end());
            const int selected = sorted.first(), untouched = sorted.last();
            const auto before = project.animationSequences()->json();
            editor.translateFrames({{40, {selected}}}, {5, -2});
            QCOMPARE(undo.count(), 2);
            const auto translated = *project.animationSequences()->find(2, 0);
            const auto translatedRecords = translated.poses().effective(40).records;
            QCOMPARE(token(translatedRecords[untouched]), token(records[untouched]));
            auto expected = copied.frame(token(records[selected]));
            for (int i = 0; i < u16(expected, 0); ++i) {
                const int at = 2 + i * 16;
                put16(expected, at + 2, quint16(qint16(u16(expected, at + 2)) + 5));
                put16(expected, at + 4, quint16(qint16(u16(expected, at + 4)) - 2));
            }
            QCOMPARE(translated.frame(token(translatedRecords[selected])), expected);
            QCOMPARE(ActorArt::loadBody(project.rom(), 3, 3, 0, 0, project.bodyAnimationData()).contentIdentity(), sourceBytes);
            const auto after = project.animationSequences()->json();
            undo.undo(); QCOMPARE(project.animationSequences()->json(), before);
            undo.redo(); QCOMPARE(project.animationSequences()->json(), after);
            QVERIFY_THROWS_EXCEPTION(Error, editor.translateFrames({{40, frameRows}}, {1, 1}, 4095));
            QCOMPARE(project.animationSequences()->json(), after); QCOMPARE(undo.count(), 2);
            auto canvas = editor.findChild<QGraphicsView *>("actorCanvas");
            QVERIFY(!editor.findChild<QCheckBox *>("actorAutomaticFit")->isChecked());
            editor.findChild<QSpinBox *>("actorPosition")->setValue(1);
            const auto origin = canvas->mapFromScene(QPointF(0, 0));
            const auto scale = canvas->transform();
            editor.findChild<QSpinBox *>("actorPosition")->setValue(12);
            QCOMPARE(canvas->mapFromScene(QPointF(0, 0)), origin); QCOMPARE(canvas->transform(), scale);
            editor.findChild<QTableWidget *>("sequenceRecords")->selectRow(selected);
            editor.findChild<QSpinBox *>("sequenceTicks")->setValue(99);
            editor.findChild<QPushButton *>("sequenceApplyFrame")->click();
            const auto copyOne = [&](const char *button) {
                QTimer::singleShot(0, [] {
                    auto dialog = qobject_cast<QDialog *>(QApplication::activeModalWidget()); QVERIFY(dialog);
                    auto classes = dialog->findChild<QComboBox *>("sequenceSourceClass");
                    classes->setCurrentIndex(classes->findData(3));
                    auto frame = dialog->findChild<QComboBox *>("sequenceSourceFrame");
                    QVERIFY(frame && frame->count() > 0); frame->setCurrentIndex(0);
                    dialog->findChild<QDialogButtonBox *>("sequenceSourceButtons")->button(QDialogButtonBox::Ok)->click();
                });
                editor.findChild<QPushButton *>(button)->click();
                const auto notice = editor.findChild<QLabel *>("sequenceNotice");
                QVERIFY2(notice->text().isEmpty(), qPrintable(notice->text()));
            };
            copyOne("sequenceCopyFrameArt");
            QCOMPARE(u8(project.animationSequences()->find(2, 0)->poses().effective(40).records[selected].operands.right(1), 0), 99);
            copyOne("sequenceCopyFrameTiming");
            QCOMPARE(project.animationSequences()->find(2, 0)->poses().effective(40).records[selected].operands.right(1), expectedRecords[selected].operands.right(1));
            undo.undo(); undo.undo(); undo.undo();
            QCOMPARE(project.animationSequences()->json(), after);
            QTimer::singleShot(0, [] {
                auto sourceDialog = qobject_cast<QDialog *>(QApplication::activeModalWidget());
                QVERIFY(sourceDialog);
                sourceDialog->findChild<QDialogButtonBox *>("sequenceSourceButtons")->button(QDialogButtonBox::Ok)->click();
                QTimer::singleShot(20, [] {
                    auto dialog = qobject_cast<QDialog *>(QApplication::activeModalWidget());
                    QVERIFY(dialog); QCOMPARE(dialog->objectName(), "sequenceComparison");
                    auto left = dialog->findChild<QGraphicsView *>("sequenceCompareLeft");
                    auto right = dialog->findChild<QGraphicsView *>("sequenceCompareRight");
                    QCOMPARE(left->sceneRect(), right->sceneRect()); QCOMPARE(left->transform(), right->transform());
                    dialog->findChild<QSlider *>("sequenceCompareTick")->setValue(2);
                    QCOMPARE(left->property("frameIndex"), right->property("frameIndex"));
                    QVERIFY(dialog->grab().save(QDir::current().filePath("sequence-comparison.png")));
                    dialog->reject();
                });
            });
            editor.findChild<QPushButton *>("sequenceCompare")->click();
            QVERIFY2(editor.findChild<QLabel *>("sequenceNotice")->text().isEmpty(), qPrintable(editor.findChild<QLabel *>("sequenceNotice")->text()));
            QCOMPARE(project.animationSequences()->json(), after); QCOMPARE(undo.index(), 2);
            QTemporaryDir work;
            const auto built = rebuild(project, tools, work.path());
            QTemporaryDir candidates(QDir(QFileInfo(path).absolutePath()).filePath("Test ROMs/native-sequence-copy-XXXXXX"));
            QVERIFY(candidates.isValid()); candidates.setAutoRemove(false);
            const auto output = candidates.filePath(QFileInfo(path).fileName());
            exportRom(project, built, output);
            const auto exported = Rom::open(output);
            const auto reopened = ActorArt::loadBody(exported, 2, 2, 0, 0);
            const auto reopenedRecords = AnimationSequences::load(exported).find(2, 0)->poses().effective(40).records;
            QCOMPARE(reopenedRecords[selected].operands, translatedRecords[selected].operands);
            const auto liveArt = ActorArt::loadBody(project.rom(), 2, 2, 0, 0, project.bodyAnimationData());
            const auto live = liveArt.bodyFrame(project.rom(), token(translatedRecords[selected]), liveArt.defaultAppearance(project.rom()));
            const auto disk = reopened.bodyFrame(exported, token(reopenedRecords[selected]), reopened.defaultAppearance(exported));
            QCOMPARE(disk.size(), live.size());
            for (int i = 0; i < disk.size(); ++i) {
                QCOMPARE(disk[i].metadata.origin, live[i].metadata.origin);
                QCOMPARE(disk[i].pixels.image.rgba, live[i].pixels.image.rgba);
            }
            qInfo().noquote() << "Copied sequence candidate:" << output;
        } catch (const Error &e) { QFAIL(e.what()); }
    }
    void copyFramesToLibrary() {
        const auto path = qEnvironmentVariable("LORDLY_TEST_ROM");
        if (path.isEmpty()) QSKIP("Private ROM required");
        try {
            auto project = Project::fromRom(Rom::open(path));
            QUndoStack undo;
            AnimationSequenceEditor editor(&project, &undo, [] {});
            editor.resize(1400, 1000); editor.show();
            const auto copy = editor.findChild<QPushButton *>("sequenceCopyToLibrary");
            QVERIFY(copy && copy->isEnabled());
            const auto sequences = project.animationSequences()->json();
            copy->click();
            auto notice = editor.findChild<QLabel *>("sequenceNotice");
            QVERIFY2(notice->text().isEmpty(), qPrintable(notice->text()));
            QCOMPARE(project.sprites().assets().size(), 1);
            const auto retail = project.sprites().assets().first();
            QVERIFY(retail.frames.size() > 1);
            QCOMPARE(project.animationSequences()->json(), sequences);
            undo.undo(); QVERIFY(project.sprites().assets().isEmpty());
            undo.redo(); QCOMPARE(project.sprites().assets().first(), retail);
            editor.findChild<QPushButton *>("sequenceCreate")->click();
            auto changed = *project.animationSequences();
            auto descriptor = *changed.find(2, 0);
            auto bank = descriptor.poses();
            const auto records = bank.effective(40).records;
            for (int i = 0; i < records.size(); ++i) if (records[i].opcode == 1) {
                bank.setFrame(40, i, u8(records[i].operands, 0), 37); break;
            }
            descriptor.setPoses(bank); changed.setDescriptor(2, 0, descriptor);
            project.setAnimationSequences(changed.json());
            copy->click();
            QVERIFY2(notice->text().isEmpty(), qPrintable(notice->text()));
            QCOMPARE(project.sprites().assets().size(), 2);
            const auto edited = project.sprites().assets().last();
            QCOMPARE(edited.frames.first().ticks, 37);
            QCOMPARE(edited.composite(0), retail.composite(0));
            QVERIFY(edited.id != retail.id);
            QCOMPARE(editor.findChild<QComboBox *>("sequenceLibrary")->currentData().toString(), edited.id);
            undo.undo(); QCOMPARE(project.sprites().assets().size(), 1);
            QCOMPARE(project.animationSequences()->json(), changed.json());
            undo.redo();
            QTemporaryDir work; project.saveFolder(work.path());
            auto restored = Project::fromRom(project.rom());
            restored.applyManifest(Project::readProject(work.path()));
            QCOMPARE(restored.sprites().json(), project.sprites().json());
            QVERIFY(editor.grab().save(QDir::current().filePath("sequence-library-copy.png")));
        } catch (const Error &e) { QFAIL(e.what()); }
    }
    void attackAssignmentsAndUndo() {
        const auto path = qEnvironmentVariable("LORDLY_TEST_ROM");
        if (path.isEmpty())
            QSKIP("Private ROM required");
        try {
            auto project = Project::fromRom(Rom::open(path));
            QUndoStack undo;
            AnimationSequenceEditor editor(&project, &undo, [] {});
            editor.resize(1400, 1000);
            editor.show();
            const auto button = [&](const char *key) {
                return editor.findChild<QPushButton *>(key);
            };
            button("sequenceCreate")->click();
            auto actions = editor.findChild<QComboBox *>("sequenceAttack");
            actions->setCurrentIndex(actions->findData(4));
            const auto before = project.animationOverrides()->json();
            button("sequenceAssignAttack")->click();
            auto notice = editor.findChild<QLabel *>("sequenceNotice");
            QVERIFY2(notice->text().isEmpty(), qPrintable(notice->text()));
            QCOMPARE(editor.findChild<QComboBox *>("sequencePose")->currentData().toInt(), 100);
            QCOMPARE(project.bodyAnimationData()->selector(2, 2, 4, 0, 0), 100);
            undo.undo();
            QCOMPARE(project.animationOverrides()->json(), before);
            undo.redo();
            QCOMPARE(project.bodyAnimationData()->selector(2, 2, 4, 0, 0), 100);
            editor.findChild<QComboBox *>("sequenceAttackMode")->setCurrentIndex(1);
            button("sequenceAssignAttack")->click();
            QCOMPARE(project.bodyAnimationData()->selector(2, 2, 4, 2, 0), 101);
            const auto assigned = project.animationSequences()->json(),
                       overrides = project.animationOverrides()->json();
            button("sequenceRestoreAttack")->click();
            QCOMPARE(project.animationOverrides()->json(), before);
            undo.undo();
            QCOMPARE(project.animationOverrides()->json(), overrides);
            button("sequenceRemoveCopy")->click();
            QVERIFY(!project.animationSequences()->find(2, 0));
            QCOMPARE(project.animationOverrides()->json(), before);
            undo.undo();
            QCOMPARE(project.animationSequences()->json(), assigned);
            QCOMPARE(project.animationOverrides()->json(), overrides);
            QCOMPARE(editor.findChild<QComboBox *>("sequencePose")->currentData().toInt(), 101);
            QVERIFY2(notice->text().isEmpty(), qPrintable(notice->text()));
            QVERIFY(editor.grab().save(QDir::current().filePath("private-attack-assignment.png")));
        } catch (const Error &e) {
            QFAIL(e.what());
        }
    }
    void linkedCompanionEditing() {
        const auto path = qEnvironmentVariable("LORDLY_TEST_ROM");
        if (path.isEmpty()) QSKIP("Private ROM required");
        try {
            auto project = Project::fromRom(Rom::open(path));
            QUndoStack undo;
            AnimationSequenceEditor editor(&project, &undo, [] {});
            editor.resize(1400, 1000); editor.show();
            auto classes = editor.findChild<QComboBox *>("sequenceClass");
            classes->setCurrentIndex(classes->findData(10));
            editor.findChild<QPushButton *>("sequenceCreate")->click();
            auto poses = editor.findChild<QComboBox *>("sequencePose");
            poses->setCurrentIndex(poses->findData(40));
            auto actions = editor.findChild<QComboBox *>("sequenceAttack");
            actions->setCurrentIndex(actions->findData(4));
            editor.findChild<QPushButton *>("sequenceAssignAttack")->click();
            const auto notice = editor.findChild<QLabel *>("sequenceNotice");
            QVERIFY2(notice->text().isEmpty(), qPrintable(notice->text()));
            QCOMPARE(poses->currentData().toInt(), 100);
            QVERIFY(editor.findChild<QLabel *>("sequenceAssignmentSummary")->text().contains("linked pose 256"));
            poses->setCurrentIndex(poses->findData(256));
            QCOMPARE(poses->currentData().toInt(), 256);
            const auto before = project.animationSequences()->json();
            auto rows = editor.findChild<QTableWidget *>("sequenceRecords");
            int frame = 0;
            const auto program = project.animationSequences()->find(10, 0)->poses().effective(256);
            while (frame < program.records.size() && program.records[frame].opcode != 1 && program.records[frame].opcode != 21) ++frame;
            QVERIFY(frame < program.records.size()); rows->selectRow(frame);
            auto ticks = editor.findChild<QSpinBox *>("sequenceTicks");
            ticks->setValue(ticks->value() == 19 ? 20 : 19);
            editor.findChild<QPushButton *>("sequenceApplyFrame")->click();
            QVERIFY2(notice->text().isEmpty(), qPrintable(notice->text()));
            QVERIFY(project.animationSequences()->json() != before);
            const auto bank = project.animationSequences()->find(10, 0)->poses();
            QCOMPARE(bank.effective(90).source, program.source);
            QCOMPARE(project.bodyAnimationData()->routes().privatePose(10, 10, 0, 100), 256);
            undo.undo(); QCOMPARE(project.animationSequences()->json(), before);
            undo.redo();
            editor.findChild<QSpinBox *>("actorPosition")->setValue(1);
            QApplication::processEvents();
            QVERIFY(editor.grab().save(QDir::current().filePath("linked-private-attack.png")));
            editor.findChild<QPushButton *>("sequenceRemoveCopy")->click();
            QVERIFY(!project.animationSequences()->find(10, 0));
            undo.undo();
            QCOMPARE(project.bodyAnimationData()->routes().privatePose(10, 10, 0, 100), 256);
        } catch (const Error &e) { QFAIL(e.what()); }
    }
    void fixedOwnerPreview() {
        const auto path = qEnvironmentVariable("LORDLY_TEST_ROM");
        if (path.isEmpty()) QSKIP("Private ROM required");
        try {
            auto project = Project::fromRom(Rom::open(path));
            QUndoStack undo;
            AnimationSequenceEditor editor(&project, &undo, [] {});
            editor.resize(1400, 1000); editor.show();
            auto classes = editor.findChild<QComboBox *>("sequenceClass");
            for (int id : {135, 161, 160}) {
                classes->setCurrentIndex(classes->findData(id));
                editor.findChild<QPushButton *>("sequenceCreate")->click();
                auto poses = editor.findChild<QComboBox *>("sequencePose");
                poses->setCurrentIndex(poses->findData(0));
                auto actions = editor.findChild<QComboBox *>("sequenceAttack");
                actions->setCurrentIndex(actions->findData(4));
                editor.findChild<QPushButton *>("sequenceAssignAttack")->click();
                const auto notice = editor.findChild<QLabel *>("sequenceNotice");
                QVERIFY2(notice->text().isEmpty(), qPrintable(notice->text()));
                QCOMPARE(poses->currentData().toInt(), 100);
                editor.findChild<QSpinBox *>("actorPosition")->setValue(1);
                const auto status = editor.findChild<QLabel *>("actorStatus")->text();
                QVERIFY2(status.contains("state 100"), qPrintable(status));
                QCOMPARE(editor.findChild<QComboBox *>("actorOwner")->currentData().toInt(), id == 160 ? 19 : -1);
                undo.undo();
                QVERIFY(project.animationSequences()->groups().value(id * 4).pairedPoses.isEmpty());
                undo.redo();
                QCOMPARE(project.animationSequences()->groups().value(id * 4).pairedPoses.value(100, -2), -1);
            }
            editor.findChild<QSpinBox *>("actorPosition")->setValue(1);
            QApplication::processEvents();
            QVERIFY(editor.grab().save(QDir::current().filePath("fixed-private-attack.png")));
        } catch (const Error &e) { QFAIL(e.what()); }
    }
    void importedFrameAndUndo() {
        const auto path = qEnvironmentVariable("LORDLY_TEST_ROM");
        if (path.isEmpty())
            QSKIP("Private ROM required");
        try {
            auto project = Project::fromRom(Rom::open(path));
            QUndoStack undo;
            AnimationSequenceEditor editor(&project, &undo, [] {});
            editor.resize(1300, 880);
            editor.show();
            editor.findChild<QPushButton *>("sequenceCreate")->click();
            auto rows = editor.findChild<QTableWidget *>("sequenceRecords");
            rows->selectRow(0);
            const auto before = project.animationSequences()->json();
            const int beforeUndo = undo.count(), beforeRows = rows->rowCount();
            QTemporaryDir folder;
            const auto file = folder.filePath("new.png");
            QImage input(3, 2, QImage::Format_RGBA8888);
            input.fill(QColor(171, 205, 239, 128));
            QVERIFY(input.save(file));
            const auto respond = [](bool accept, bool dither = false) {
                QTimer::singleShot(50, [accept, dither] {
                    auto dialog = qobject_cast<QDialog *>(QApplication::activeModalWidget());
                    if (!dialog)
                        return;
                    auto check = dialog->findChild<QCheckBox *>("sequenceImportDither");
                    QVERIFY(check);
                    QVERIFY(!check->isChecked());
                    check->setChecked(dither);
                    auto buttons = dialog->findChild<QDialogButtonBox *>();
                    buttons->button(accept ? QDialogButtonBox::Ok : QDialogButtonBox::Cancel)
                        ->click();
                });
            };
            respond(false);
            editor.importImage(file);
            QCOMPARE(project.animationSequences()->json(), before);
            QCOMPARE(undo.count(), beforeUndo);
            respond(true);
            editor.importImage(file);
            QCOMPARE(undo.count(), beforeUndo + 1);
            QCOMPARE(rows->rowCount(), beforeRows + 1);
            QCOMPARE(rows->item(0, 1)->text(), "32");
            QCOMPARE(rows->item(1, 1)->text(), "17");
            const auto *value = project.animationSequences()->find(2, 0);
            QCOMPARE(value->members().size(), 112);
            QCOMPARE(u16(value->frame(32), 2), 107);
            QCOMPARE(SpriteObject::decode(value->sprite(107)).frame(0).image.rgba,
                     QByteArray::fromHex("adceef80adceef80adceef80adceef80adceef80adceef80"));
            const auto imported = project.animationSequences()->json();
            editor.findChild<QSpinBox *>("actorPosition")->setValue(1);
            auto layers = editor.findChild<QListWidget *>("actorLayers");
            QCOMPARE(layers->count(), 1);
            QVERIFY(layers->item(0)->text().contains("art 107"));
            undo.undo();
            QCOMPARE(project.animationSequences()->json(), before);
            undo.redo();
            QCOMPARE(project.animationSequences()->json(), imported);
            auto library = project.sprites();
            library.replace(SpriteAsset::fromImage("Imported example", input));
            project.setSprites(library);
            undo.undo();
            undo.redo(); // Refresh the asset choices through the shared undo path.
            respond(true, true);
            editor.findChild<QPushButton *>("sequenceImportLibrary")->click();
            auto notice = editor.findChild<QLabel *>("sequenceNotice");
            QVERIFY2(notice->text().isEmpty(), qPrintable(notice->text()));
            QCOMPARE(project.animationSequences()->find(2, 0)->members().size(), 113);
            QCOMPARE(layers->count(), 1);
            QVERIFY(layers->item(0)->text().contains("art 108"));
            const auto expected = SpriteObject::fromImage(
                {3, 2,
                 QByteArray(reinterpret_cast<const char *>(input.constBits()),
                            input.sizeInBytes())},
                true);
            QCOMPARE(project.animationSequences()->find(2, 0)->sprite(108), expected.source());
            QVERIFY(expected.source() != project.animationSequences()->find(2, 0)->sprite(107));
            project.saveFolder(folder.filePath("project"));
            auto reopened = Project::fromRom(project.rom());
            reopened.applyManifest(Project::readProject(folder.filePath("project")));
            QCOMPARE(reopened.animationSequences()->json(), project.animationSequences()->json());
            QVERIFY(editor.grab().save(QDir::current().filePath("private-frame-import.png")));
        } catch (const Error &e) {
            QFAIL(e.what());
        }
    }
    void markerLayerPreviewAndUndo() {
        const auto path = qEnvironmentVariable("LORDLY_TEST_ROM");
        if (path.isEmpty())
            QSKIP("Private ROM required");
        try {
            auto project = Project::fromRom(Rom::open(path));
            project.loadAnimationRoutes();
            auto sequences = *project.animationSequences();
            sequences.create(2, 0, *project.animationRoutes());
            auto snapshot = *sequences.find(2, 0);
            auto bank = snapshot.poses();
            bank.setProgram(38, PoseBank::encodeProgram({{1, QByteArray::fromHex("0002")},
                                                         {1, QByteArray::fromHex("1102")}}));
            snapshot.setPoses(bank);
            sequences.setDescriptor(2, 0, snapshot);
            project.setAnimationSequences(sequences.json());
            const auto art =
                ActorArt::loadBody(project.rom(), 2, 2, 0, 0, project.bodyAnimationData());
            const auto expected =
                art.bodyFrame(project.rom(), 17, art.defaultAppearance(project.rom()));
            QVERIFY(!expected.isEmpty());
            const auto before = sequences.json();
            QUndoStack undo;
            AnimationSequenceEditor editor(&project, &undo, [] {});
            editor.resize(1300, 880);
            editor.show();
            auto poses = editor.findChild<QComboBox *>("sequencePose");
            poses->setCurrentIndex(poses->findData(38));
            QVERIFY(editor.findChild<QLabel *>("sequenceSummary")->text().contains("warm tint"));
            editor.findChild<QTableWidget *>("sequenceRecords")->selectRow(1);
            auto recoveryBase=project;QJsonArray layerDraft;
            QString error;
            QTimer::singleShot(50, [&] {
                auto dialog = qobject_cast<QDialog *>(QApplication::activeModalWidget());
                if (!dialog) {
                    error = "Missing substitution-layer dialog";
                    return;
                }
                try {
                    auto x = dialog->findChild<QSpinBox *>("layerField0_1");
                    x->setValue(x->value() + 7);
                    auto scene = dialog->findChild<QGraphicsView *>("layerPreview")->scene();
                    int layer = 0;
                    for (auto item : scene->items(Qt::AscendingOrder)) {
                        auto pixels = qgraphicsitem_cast<QGraphicsPixmapItem *>(item);
                        if (!pixels)
                            continue;
                        if (layer >= expected.size())
                            throw Error("Unexpected substituted layer");
                        const auto &want = expected[layer++];
                        const auto &image = want.pixels.image;
                        const QImage expectedImage(
                            reinterpret_cast<const uchar *>(image.rgba.constData()), image.width,
                            image.height, image.width * 4, QImage::Format_RGBA8888);
                        if (pixels->pixmap().toImage() !=
                            QPixmap::fromImage(expectedImage).toImage())
                            throw Error("Draft pixels differ from the substituted body frame");
                        if (pixels->pos() !=
                            QPointF(want.metadata.origin.x() * want.metadata.scaleX / 1024.,
                                    want.metadata.origin.y() * want.metadata.scaleY / 1024.))
                            throw Error("Draft position differs from the substituted body frame");
                    }
                    if (layer != expected.size())
                        throw Error("Missing substituted layer");
                    layerDraft=captureRecoveryDrafts(&editor,project);
                    if(layerDraft.size()!=1||project.animationSequences()->json()!=before)throw Error("Layer draft was not isolated from the live project");
                    dialog->findChild<QDialogButtonBox *>("layerDialogButtons")
                        ->button(QDialogButtonBox::Ok)
                        ->click();
                } catch (const std::exception &e) {
                    error = QString::fromUtf8(e.what());
                    dialog->reject();
                }
            });
            editor.findChild<QPushButton *>("sequenceEditLayers")->click();
            QVERIFY2(error.isEmpty(), qPrintable(error));
            QCOMPARE(undo.count(), 1);
            const auto *edited = project.animationSequences()->find(2, 0);
            QUndoStack restoredUndo;restoreRecoveryDrafts(&recoveryBase,&restoredUndo,layerDraft);
            QCOMPARE(recoveryBase.animationSequences()->json(),project.animationSequences()->json());
            restoredUndo.undo();QCOMPARE(recoveryBase.animationSequences()->json(),before);
            QCOMPARE(edited->poses().effective(38).records.last().operands,
                     QByteArray::fromHex("2002"));
            const auto updated = art.withDescriptor(*edited);
            QCOMPARE(updated.bodyFrame(project.rom(), 32, updated.defaultAppearance(project.rom()))
                         .first()
                         .pixels.image.rgba,
                     expected.first().pixels.image.rgba);
            undo.undo();
            QCOMPARE(project.animationSequences()->json(), before);
        } catch (const Error &e) {
            QFAIL(e.what());
        }
    }
    void editPreviewAndUndo() {
        const auto path = qEnvironmentVariable("LORDLY_TEST_ROM");
        if (path.isEmpty())
            QSKIP("Private ROM required");
        try {
            QFontDatabase::addApplicationFont("C:/Windows/Fonts/segoeui.ttf");
            auto project = Project::fromRom(Rom::open(path));
            QUndoStack undo;
            int changes = 0;
            AnimationSequenceEditor editor(&project, &undo, [&] { ++changes; });
            editor.resize(1300, 880);
            editor.show();
            QTest::qWait(50);
            const auto box = [&](const char *name) { return editor.findChild<QComboBox *>(name); };
            const auto button = [&](const char *name) {
                return editor.findChild<QPushButton *>(name);
            };
            const auto spin = [&](const char *name) { return editor.findChild<QSpinBox *>(name); };
            auto notice = editor.findChild<QLabel *>("sequenceNotice");
            auto rows = editor.findChild<QTableWidget *>("sequenceRecords");
            QVERIFY(rows);
            QVERIFY(notice);
            QVERIFY2(notice->text().isEmpty(), qPrintable(notice->text()));
            QCOMPARE(box("sequenceClass")->currentData().toInt(), 2);
            QCOMPARE(box("sequencePose")->currentData().toInt(), 40);
            QCOMPARE(rows->item(0, 1)->text(), "17");
            QCOMPARE(rows->item(0, 2)->text(), "6");
            QVERIFY(!button("sequenceApplyFrame")->isEnabled());
            QTest::mouseClick(button("sequenceCreate"), Qt::LeftButton);
            QVERIFY2(project.animationSequences()->find(2, 0), qPrintable(notice->text()));
            QCOMPARE(undo.count(), 1);
            spin("actorPosition")->setValue(2);
            QCOMPARE(spin("actorPosition")->value(), 2);
            rows->selectRow(0);
            spin("sequenceTicks")->setValue(2);
            QTest::mouseClick(button("sequenceApplyFrame"), Qt::LeftButton);
            QVERIFY2(notice->text().isEmpty(), qPrintable(notice->text()));
            QCOMPARE(undo.count(), 2);
            QCOMPARE(rows->item(0, 2)->text(), "2");
            QCOMPARE(spin("actorPosition")->value(), 2);
            QCOMPARE(project.animationSequences()
                         ->find(2, 0)
                         ->poses()
                         .effective(40)
                         .records.first()
                         .operands,
                     QByteArray::fromHex("1102"));
            undo.undo();
            QCOMPARE(rows->item(0, 2)->text(), "6");
            QCOMPARE(spin("actorPosition")->value(), 2);
            undo.redo();
            QCOMPARE(rows->item(0, 2)->text(), "2");
            const int count = rows->rowCount();
            QTest::mouseClick(button("sequenceDuplicateFrame"), Qt::LeftButton);
            QCOMPARE(rows->rowCount(), count + 1);
            QCOMPARE(rows->item(1, 1)->text(), "17");
            rows->selectRow(1);
            QTest::mouseClick(button("sequenceMoveDown"), Qt::LeftButton);
            QCOMPARE(rows->item(1, 1)->text(), "18");
            QCOMPARE(rows->item(2, 1)->text(), "17");
            rows->selectRow(2);
            QTest::mouseClick(button("sequenceRemoveFrame"), Qt::LeftButton);
            QCOMPARE(rows->rowCount(), count);
            QCOMPARE(rows->item(1, 1)->text(), "18");
            rows->selectRow(2);
            const int retained = undo.count();
            const auto safe = project.animationSequences()->json();
            QTest::mouseClick(button("sequenceRemoveFrame"), Qt::LeftButton);
            QCOMPARE(undo.count(), retained);
            QCOMPARE(project.animationSequences()->json(), safe);
            QVERIFY(!notice->text().isEmpty());
            box("sequenceClass")->setEditText("Not a class");
            QTest::mouseClick(button("sequenceRemoveCopy"), Qt::LeftButton);
            QCOMPARE(undo.count(), retained);
            QCOMPARE(project.animationSequences()->json(), safe);
            box("sequenceClass")
                ->setCurrentText(box("sequenceClass")->itemText(box("sequenceClass")->findData(2)));
            QTest::mouseClick(button("sequenceRemoveCopy"), Qt::LeftButton);
            QVERIFY(!project.animationSequences()->find(2, 0));
            QVERIFY(!button("sequenceApplyFrame")->isEnabled());
            undo.undo();
            QVERIFY(project.animationSequences()->find(2, 0));
            box("sequenceRoute")->setCurrentIndex(1);
            QVERIFY(button("sequenceCreate")->isEnabled());
            QVERIFY(!button("sequenceRemoveCopy")->isEnabled());
            box("sequenceRoute")->setCurrentIndex(0);
            QTemporaryDir folder;
            project.saveFolder(folder.path());
            auto reopened = Project::fromRom(project.rom());
            reopened.applyManifest(Project::readProject(folder.path()));
            QCOMPARE(reopened.animationSequences()->json(), project.animationSequences()->json());
            QCOMPARE(reopened.appendClass(2, "Private clone"), 165);
            QCOMPARE(reopened.animationSequences()->find(165, 0)->controls(),
                     project.animationSequences()->find(2, 0)->controls());
            QVERIFY(changes >= 6);
            QVERIFY2(notice->text().isEmpty(), qPrintable(notice->text()));
            rows->selectRow(0);
            const auto sourceFrame = project.animationSequences()->find(2, 0)->frame(17);
            const int x = qint16(u16(sourceFrame, 4)), oldFlags = u16(sourceFrame, 12);
            QString dialogError;
            QTimer::singleShot(50, [&] {
                auto dialog = qobject_cast<QDialog *>(QApplication::activeModalWidget());
                if (!dialog) {
                    dialogError = "Missing layer dialog";
                    return;
                }
                try {
                    auto table = dialog->findChild<QTableWidget *>("frameLayers");
                    auto view = dialog->findChild<QGraphicsView *>("layerPreview");
                    if (!table || !view)
                        throw Error("Missing layer controls");
                    const auto image = view->grab().toImage();
                    dialog->findChild<QSpinBox *>("layerField0_1")->setValue(x + 9);
                    dialog->findChild<QCheckBox *>("layerFlip0_0")->toggle();
                    dialog->findChild<QDoubleSpinBox *>("layerScale0_0")->setValue(.5);
                    if (image == view->grab().toImage())
                        throw Error("Layer preview did not change");
                    const int count = table->rowCount();
                    for (const char *name : {"layerDuplicate", "layerMoveDown", "layerRemove",
                                             "layerAdd", "layerMoveUp", "layerRemove"})
                        dialog->findChild<QPushButton *>(name)->click();
                    if (table->rowCount() != count)
                        throw Error("Layer editing lost an original layer");
                    if (!dialog->findChild<QLabel *>("layerNotice")->text().isEmpty())
                        throw Error(dialog->findChild<QLabel *>("layerNotice")->text());
                    if (!dialog->grab().save(QDir::current().filePath("private-frame-layers.png")))
                        throw Error("Layer screenshot failed");
                    dialog->findChild<QDialogButtonBox *>("layerDialogButtons")
                        ->button(QDialogButtonBox::Ok)
                        ->click();
                } catch (const std::exception &e) {
                    dialogError = QString::fromUtf8(e.what());
                    dialog->reject();
                }
            });
            QTest::mouseClick(button("sequenceEditLayers"), Qt::LeftButton);
            QVERIFY2(dialogError.isEmpty(), qPrintable(dialogError));
            QVERIFY2(notice->text().isEmpty(), qPrintable(notice->text()));
            const auto *edited = project.animationSequences()->find(2, 0);
            QCOMPARE(edited->frame(17), sourceFrame);
            QCOMPARE(edited->poses().effective(40).records.first().operands,
                     QByteArray::fromHex("2002"));
            const auto privateFrame = edited->frame(32);
            QCOMPARE(qint16(u16(privateFrame, 4)), x + 9);
            QCOMPARE(u16(privateFrame, 12), oldFlags ^ 1);
            QCOMPARE(u16(privateFrame, 14), 512);
            const auto afterLayers = project.animationSequences()->json();
            const int afterCount = undo.count();
            QTimer::singleShot(50, [&] {
                auto dialog = qobject_cast<QDialog *>(QApplication::activeModalWidget());
                if (!dialog) {
                    dialogError = "Missing validation dialog";
                    return;
                }
                dialog->findChild<QSpinBox *>("layerField0_3")->setValue(65535);
                dialog->findChild<QSpinBox *>("layerField0_4")->setValue(65535);
                dialog->findChild<QDialogButtonBox *>("layerDialogButtons")
                    ->button(QDialogButtonBox::Ok)
                    ->click();
                if (!dialog->isVisible() ||
                    dialog->findChild<QLabel *>("layerNotice")->text().isEmpty())
                    dialogError = "Oversized layer was accepted";
                dialog->reject();
            });
            QTest::mouseClick(button("sequenceEditLayers"), Qt::LeftButton);
            QVERIFY2(dialogError.isEmpty(), qPrintable(dialogError));
            QCOMPARE(project.animationSequences()->json(), afterLayers);
            QCOMPARE(undo.count(), afterCount);
            undo.undo();
            QCOMPARE(project.animationSequences()->find(2, 0)->frameCount(), 32);
            undo.redo();
            QCOMPARE(project.animationSequences()->json(), afterLayers);
            QVERIFY(editor.grab().save(QDir::current().filePath("private-sequence-editor.png")));
        } catch (const Error &e) {
            QFAIL(e.what());
        }
    }
    void studioRosterPillsAndBodySettings() {
        const auto path = qEnvironmentVariable("LORDLY_TEST_ROM");
        if (path.isEmpty()) QSKIP("Private ROM required");
        try {
            applyEditorTheme(*qApp);
            auto project = Project::fromRom(Rom::open(path));
            QUndoStack undo;
            CombatAnimationEditor editor(&project, &undo, [] {});
            editor.resize(1280, 820);
            editor.show();

            auto frames = editor.findChild<QListWidget *>("sequenceFrames");
            auto moveList = editor.findChild<QListWidget *>("combatAnimationMoveList");
            auto actions = editor.findChild<QComboBox *>("combatAnimationAction");
            auto side = editor.findChild<QComboBox *>("combatAnimationSide");
            auto variant = editor.findChild<QComboBox *>("combatAnimationVariant");
            auto mode = editor.findChild<QComboBox *>("combatAnimationMode");
            QVERIFY(frames && moveList && actions && side && variant && mode);
            QVERIFY(!frames->isWrapping());
            QCOMPARE(frames->flow(), QListView::LeftToRight);

            // Empty, "Unidentified animation", and "Idle variation 1–4" slots are hidden by default until raw toggle is checked.
            auto showRaw = editor.findChild<QCheckBox *>("combatShowRawSlots");
            QVERIFY(showRaw && !showRaw->isChecked());
            for (int i = 0; i < moveList->count(); ++i) {
                QVERIFY(!moveList->item(i)->text().startsWith("Unidentified animation"));
                QVERIFY(!moveList->item(i)->text().startsWith("Idle variation "));
            }
            const int defaultMoveCount = moveList->count();
            showRaw->setChecked(true);
            QVERIFY(moveList->count() > defaultMoveCount);
            bool sawIdleVar = false;
            for (int i = 0; i < moveList->count(); ++i)
                sawIdleVar |= moveList->item(i)->text() == "Idle variation 1";
            QVERIFY(sawIdleVar);
            showRaw->setChecked(false);
            QCOMPARE(moveList->count(), defaultMoveCount);

            // Duplicate Current move combo and advanced Use-pose-in-body clip picker are hidden by default.
            QVERIFY(!actions->isVisible());
            auto reuseToggle = editor.findChild<QCheckBox *>("combatReuseClipToggle");
            auto poseBox = editor.findChild<QWidget *>("combatAnimationOptions");
            QVERIFY(reuseToggle && poseBox && !reuseToggle->isChecked() && !poseBox->isVisible());
            reuseToggle->setChecked(true);
            QVERIFY(poseBox->isVisible());
            reuseToggle->setChecked(false);
            QVERIFY(!poseBox->isVisible());

            // Clicking a motion in the left roster updates the active move without mutating the project,
            // and hides attack-only Swing [Normal / If blocked] pills on body motions.
            int idleRow = -1;
            for (int i = 0; i < moveList->count(); ++i)
                if (moveList->item(i)->data(Qt::UserRole).toInt() == -1) { idleRow = i; break; }
            QVERIFY(idleRow >= 0);
            moveList->setCurrentRow(idleRow);
            QCoreApplication::processEvents();
            QCOMPARE(actions->currentData().toInt(), -1);
            QVERIFY(editor.findChild<QPushButton *>("combatPillPlayer")->isVisible());
            QVERIFY(editor.findChild<QWidget *>("sequenceStageHeader")->height() >= 20);
            QVERIFY(!editor.findChild<QPushButton *>("combatPillBlocked")->isVisible());
            QCOMPARE(editor.findChild<QLabel *>("combatActiveMoveTitle")->text(), QString("Idle"));

            // Editing Idle while raw slots are hidden synchronizes Idle variations 1–4 (poses 1..4) in one Undo step.
            const auto beforeIdleSeqs = project.animationSequences()->json();
            auto sequence = editor.findChild<AnimationSequenceEditor *>();
            QVERIFY(sequence);
            auto idleAsset = SpriteAsset::blank("Unified idle", {8, 8});
            idleAsset.frames[0].ticks = 3;
            idleAsset.frames[0].layers[0].image.fill(Qt::cyan);
            sequence->applyReplacement(replaceCombatAnimation(project, {2, 0, -1}, idleAsset, true));
            QCOMPARE(undo.count(), 1);
            const auto *syncedDesc = project.animationSequences()->find(2, 0);
            QVERIFY(syncedDesc);
            const auto syncedBank = syncedDesc->poses();
            for (int v = 1; v <= 4; ++v)
                QCOMPARE(syncedBank.effective(v).source, syncedBank.effective(0).source);
            undo.undo();
            QCOMPARE(project.animationSequences()->json(), beforeIdleSeqs);
            undo.clear();

            // Stage pills synchronize bidirectionally with backing side/variant/mode state.
            editor.findChild<QPushButton *>("combatPillEnemy")->click();
            QCOMPARE(side->currentIndex(), 1);
            editor.findChild<QPushButton *>("combatPillAltArt")->click();
            QCOMPARE(variant->currentIndex(), 1);
            editor.findChild<QPushButton *>("combatPillPlayer")->click();
            editor.findChild<QPushButton *>("combatPillDefaultArt")->click();
            QCOMPARE(side->currentIndex(), 0);
            QCOMPARE(variant->currentIndex(), 0);

            int attackRow = -1;
            for (int i = 0; i < moveList->count(); ++i)
                if (moveList->item(i)->data(Qt::UserRole).toInt() > 0) { attackRow = i; break; }
            QVERIFY(attackRow >= 0);
            moveList->setCurrentRow(attackRow);
            QVERIFY(editor.findChild<QPushButton *>("combatPillBlocked")->isVisible());
            editor.findChild<QPushButton *>("combatPillBlocked")->click();
            QCOMPARE(mode->currentData().toInt(), 2);
            editor.findChild<QPushButton *>("combatPillNormal")->click();
            QCOMPARE(mode->currentData().toInt(), 0);

            // Inspector frame duration spinbox stays synced with selected frame and edits ticks with Undo/Redo.
            frames->setCurrentRow(0, QItemSelectionModel::ClearAndSelect);
            auto inspectorTicks = editor.findChild<QSpinBox *>("combatInspectorTicks");
            QVERIFY(inspectorTicks && inspectorTicks->isEnabled());
            const int origTicks = frames->item(0)->data(Qt::UserRole + 3).toInt();
            QCOMPARE(inspectorTicks->value(), origTicks);
            const int newTicks = origTicks == 10 ? 14 : 10;
            inspectorTicks->setValue(newTicks);
            QCOMPARE(frames->item(0)->data(Qt::UserRole + 3).toInt(), newTicks);
            QCOMPARE(undo.count(), 1);
            undo.undo();
            QCOMPARE(frames->item(0)->data(Qt::UserRole + 3).toInt(), origTicks);
            undo.clear();

            // Stage weapon preview updates ActorPoseEditor without mutating project records.
            auto weaponPreview = editor.findChild<QComboBox *>("combatPreviewWeapon");
            QVERIFY(weaponPreview && weaponPreview->count() > 2);
            weaponPreview->setCurrentIndex(2);
            QCOMPARE(project.changedRecords(), 0);
            QVERIFY(undo.isClean());

            // Collapsible Class body & speeds section edits AnimationRoutes with Undo/Redo.
            auto bodyToggle = editor.findChild<QCheckBox *>("combatAnimationAdvanced");
            auto bodyBox = editor.findChild<QWidget *>("combatBodySettings");
            QVERIFY(bodyToggle && bodyBox && !bodyBox->isVisible());
            bodyToggle->setChecked(true);
            QVERIFY(bodyBox->isVisible());
            auto speed0 = editor.findChild<QSpinBox *>("combatBodySpeed0");
            QVERIFY(speed0);
            const int beforeSpeed = speed0->value();
            const int nextSpeed = beforeSpeed == 64 ? 72 : 64;
            speed0->setValue(nextSpeed);
            QCOMPARE(int(project.animationRoutes()->entry(2).speeds[0]), nextSpeed);
            QCOMPARE(undo.count(), 1);
            undo.undo();
            QCOMPARE(int(project.animationRoutes()->entry(2).speeds[0]), beforeSpeed);
            undo.redo();
            QCOMPARE(int(project.animationRoutes()->entry(2).speeds[0]), nextSpeed);
        } catch (const std::exception &e) {
            QFAIL(e.what());
        }
    }
};
QTEST_MAIN(SequenceEditorTests)
#include "sequence_editor_tests.moc"
