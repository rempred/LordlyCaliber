#include "app/scene_pose_dialog.h"
#include "app/scene_key_picker.h"
#include "engine/actor_art.h"
#include "engine/actor_pose.h"
#include "engine/pose_preview.h"
#include "engine/project.h"
#include "engine/scene_insertion_planner.h"
#include "engine/sprite_pose.h"
#include <QCheckBox>
#include <QComboBox>
#include <QCompleter>
#include <QDialogButtonBox>
#include <QDoubleSpinBox>
#include <QFormLayout>
#include <QGroupBox>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QVBoxLayout>
#include <array>
#include <cmath>

namespace lordly {
QString compassFacingShort(int f) {
    static const char *const kShort[4] = {"SE · F0", "NE · F1", "NW · F2", "SW · F3"};
    return (f >= 0 && f < 4) ? QString::fromUtf8(kShort[f]) : QString("F%1").arg(f);
}

QString compassFacingLong(int f) {
    static const char *const kLong[4] = {"SE · Front-Right (0)", "NE · Back-Right (1)",
                                         "NW · Back-Left (2)", "SW · Front-Left (3)"};
    return (f >= 0 && f < 4) ? QString::fromUtf8(kLong[f]) : QString("Facing %1").arg(f);
}

QImage renderPoseThumbnail(Project *project, bool isSprite, bool isBody, int bankOrClass,
                           int appearanceOrFlags, int keyOrPose, int facing, int *outFrames,
                           bool *outLoops) {
    if (!project || bankOrClass <= 0 || keyOrPose < 0)
        return {};
    try {
        const auto edits = project->combatArtwork() ? project->combatArtwork()->previewEdits()
                                                    : ActorArtworkEdits{};
        ActorArt art = isBody
                           ? ActorArt::loadBody(project->rom(), bankOrClass, bankOrClass,
                                                appearanceOrFlags & 1, (appearanceOrFlags >> 1) & 1,
                                                project->bodyAnimationData())
                           : ActorArt::load(project->rom(), bankOrClass);
        const int state = isBody ? keyOrPose : art.resolve(keyOrPose, isSprite ? 0 : facing);
        if (state < 0 || state >= art.poses().size())
            return {};
        const int variant = qMax(0, appearanceOrFlags);
        auto paintFrame = [&](int token, const QByteArray &material) -> QImage {
            if (token < 0)
                return {};
            const auto fl = art.isBody() ? art.bodyFrame(project->rom(), token,
                                                         art.defaultAppearance(project->rom()), 0,
                                                         edits.value(art.descriptorKey()))
                                         : art.frame(project->rom(), token, variant, 0, {},
                                                     edits.value(art.descriptorKey()));
            const auto layers = posePreviewLayers(fl, 0, 0, material);
            QRectF bounds;
            for (const auto &l : layers)
                bounds |= l.bounds();
            if (bounds.isEmpty())
                return {};
            return paintPosePreview(layers, bounds.toAlignedRect());
        };
        QImage firstImg;
        QSet<int> frames;
        QSet<QString> visited;
        bool loops = false;
        if (isSprite) {
            SpritePosePlayer player(project->rom(), art, state, variant);
            for (int tick = 0; tick < 4096; ++tick) {
                if (player.advance() != LORDLY_POSE_OK)
                    break;
                const auto &s = player.sprite();
                const auto step = QString("%1/%2/%3").arg(s.state).arg(s.cursor).arg(s.delay);
                if (visited.contains(step)) {
                    loops = true;
                    break;
                }
                visited.insert(step);
                if (s.frame >= 0) {
                    frames.insert(s.frame);
                    if (firstImg.isNull())
                        firstImg = paintFrame(
                            s.frame, QByteArray(reinterpret_cast<const char *>(s.color), 16));
                }
                if (player.result() == 0)
                    break;
            }
        } else {
            ActorPosePlayer player(project->rom(), art, state,
                                   art.isBody() ? art.bodyVariant() : variant);
            player.setLinkedObjectKnownAbsent(true);
            for (int tick = 0; tick < 4096; ++tick) {
                if (player.advance() != LORDLY_POSE_OK)
                    break;
                const auto &a = player.actor();
                const auto step = QString("%1/%2/%3").arg(a.state).arg(a.cursor).arg(a.delay);
                if (visited.contains(step)) {
                    loops = true;
                    break;
                }
                visited.insert(step);
                if (a.frame >= 0) {
                    frames.insert(a.frame);
                    if (firstImg.isNull())
                        firstImg = paintFrame(
                            a.frame, QByteArray(reinterpret_cast<const char *>(a.material), 16));
                }
                if (player.result() == 0)
                    break;
            }
        }
        if (outFrames)
            *outFrames = int(frames.size());
        if (outLoops)
            *outLoops = loops;
        return firstImg;
    } catch (const std::exception &) {
        return {};
    }
}

std::optional<ScenePoseResult> ScenePoseDialog::compose(Project *project_,
                                                        const DirectorProgram &program,
                                                        int targetCmd, bool startAsNewActor,
                                                        const QVector<SceneCastMember> &cast,
                                                        const SceneAction *selected) {
    auto &dialog = *this;
    ScenePoseResult result;
    const auto states = SceneActions::objectStatesBefore(program, targetCmd);
    QMap<int, QString> castNames;
    for (const auto &m : cast)
        if (m.slot >= 0 && !m.displayName.isEmpty())
            castNames.insert(m.slot, m.displayName);

    const auto suggestedMark = SceneActions::suggestedActorPlacement(program, targetCmd);

    dialog.setObjectName("scenePoseComposerDialog");
    dialog.setWindowTitle(startAsNewActor ? "Add character / actor to stage"
                                          : "Add animation / pose step");
    dialog.resize(740, 680);
    auto outer = new QVBoxLayout(&dialog);
    auto topForm = new QFormLayout;
    auto targetCombo = new QComboBox;
    targetCombo->setObjectName("scenePoseTarget");
    struct TargetEntry {
        bool isNew = false;
        bool isSprite = false;
        bool isClassBody = false;
        int slot = 0;
        SceneObjectState state;
    };
    QVector<TargetEntry> targets;
    for (const auto &st : states) {
        if (st.sprite) {
            targets << TargetEntry{false, true, false, st.slot, st};
            targetCombo->addItem(QString("Sprite %1 · Bank %2 (Key %3)")
                                     .arg(st.slot)
                                     .arg(st.bank)
                                     .arg(qMax(0, st.animation)),
                                 targets.size() - 1);
        } else {
            targets << TargetEntry{false, false, st.classBody, st.slot, st};
            const auto who = castNames.value(st.slot);
            const auto prefix = who.isEmpty() ? QString("Actor %1").arg(st.slot) : who;
            targetCombo->addItem(st.classBody ? QString("%1 · Class %2 (Pose %3)")
                                                    .arg(prefix)
                                                    .arg(st.bank)
                                                    .arg(qMax(0, st.animation))
                                              : QString("%1 · Bank %2 (Key %3, %4)")
                                                    .arg(prefix)
                                                    .arg(st.bank)
                                                    .arg(qMax(0, st.animation))
                                                    .arg(compassFacingShort(qMax(0, st.facing))),
                                 targets.size() - 1);
        }
    }
    const SceneInsertionTarget boundary{SceneDestination::Boundary, targetCmd};
    const auto actorPlan = SceneInsertionPlanner::plan(program, 0x14, boundary);
    const auto spritePlan = SceneInsertionPlanner::plan(program, 0x46, boundary);
    const auto posePlan = SceneInsertionPlanner::plan(program, 3, boundary);
    // A slot absent from this frame can still be referenced later in the scene.
    auto plannedSlot = [targetCmd](const SceneInsertionPlan &plan) {
        return plan.eligible ? int(plan.program.commands[targetCmd].operands[0]) : -1;
    };
    const int freeActor = plannedSlot(actorPlan), freeSprite = plannedSlot(spritePlan);
    if (startAsNewActor && !actorPlan.eligible)
        throw Error(actorPlan.explanation);
    if (!posePlan.eligible)
        throw Error(posePlan.explanation);
    SceneObjectState defActor;
    defActor.present = true;
    defActor.slot = freeActor;
    defActor.bank = 30;
    defActor.variant = 0;
    defActor.animation = 0;
    defActor.facing = suggestedMark.facing;
    const int newActorTargetIndex = targets.size();
    if (actorPlan.eligible) {
        targets << TargetEntry{true, false, false, freeActor, defActor};
        targetCombo->addItem(QString("+ New Cutscene Actor (Slot %1)").arg(freeActor),
                             newActorTargetIndex);
    }
    if (spritePlan.eligible) {
        SceneObjectState defSprite;
        defSprite.present = true;
        defSprite.sprite = true;
        defSprite.slot = freeSprite;
        defSprite.bank = 30;
        targets << TargetEntry{true, true, false, freeSprite, defSprite};
        targetCombo->addItem(QString("+ New Scene Sprite (Slot %1)").arg(freeSprite),
                             targets.size() - 1);
    }
    if (targets.isEmpty())
        throw Error(tr("No editable cast member or unused actor or sprite slot is available."));
    topForm->addRow("Target on stage", targetCombo);

    const auto charPresets = SceneActions::characterPresets(project_->rom());
    auto *charPresetCombo = new QComboBox;
    charPresetCombo->setObjectName("scenePoseCharacterPreset");
    charPresetCombo->setEditable(true);
    charPresetCombo->setInsertPolicy(QComboBox::NoInsert);
    charPresetCombo->setIconSize({26, 30});
    if (auto *comp = charPresetCombo->completer()) {
        comp->setFilterMode(Qt::MatchContains);
        comp->setCaseSensitivity(Qt::CaseInsensitive);
        comp->setCompletionMode(QCompleter::PopupCompletion);
    }
    charPresetCombo->addItem("Custom bank / appearance below", -1);
    try {
        project_->loadAvatarArtwork();
        const auto classes = project_->classData();
        for (int pi = 0; pi < charPresets.size(); ++pi) {
            const auto &cp = charPresets[pi];
            QIcon icon;
            if (cp.portraitId > 0) {
                auto px = project_->avatarArtwork()->dialogueWords(classes, cp.portraitId,
                                                                   cp.portraitVariant ? 1 : 0);
                if (px.isEmpty())
                    px = project_->avatarArtwork()->dialogueWords(classes, cp.portraitId, 0);
                if (!px.isEmpty())
                    icon = QPixmap::fromImage(AvatarArtwork::render(px));
            }
            charPresetCombo->addItem(icon,
                                     QString("%1  [Bank %2 · App %3]")
                                         .arg(cp.displayName)
                                         .arg(cp.bank)
                                         .arg(cp.appearance),
                                     pi);
        }
    } catch (const std::exception &) {
        for (int pi = 0; pi < charPresets.size(); ++pi) {
            const auto &cp = charPresets[pi];
            charPresetCombo->addItem(cp.displayName, pi);
        }
    }
    topForm->addRow("Character preset", charPresetCombo);

    auto *facingRowWidget = new QWidget;
    auto *facingRowLayout = new QHBoxLayout(facingRowWidget);
    facingRowLayout->setContentsMargins(0, 0, 0, 0);
    facingRowLayout->setSpacing(6);
    std::array<QPushButton *, 4> compassBtns{};
    for (int f = 0; f < 4; ++f) {
        auto *btn = new QPushButton(compassFacingLong(f));
        btn->setObjectName(QString("sceneComposerFacing%1").arg(f));
        btn->setCheckable(true);
        btn->setIconSize({28, 28});
        btn->setToolTip(QString("Set isometric direction to %1 and filter matching animation keys.")
                            .arg(compassFacingLong(f)));
        compassBtns[f] = btn;
        facingRowLayout->addWidget(btn);
    }
    facingRowLayout->addStretch();
    topForm->addRow("Direction", facingRowWidget);

    auto *stageMarkWidget = new QWidget;
    auto *stageMarkLayout = new QHBoxLayout(stageMarkWidget);
    stageMarkLayout->setContentsMargins(0, 0, 0, 0);
    stageMarkLayout->setSpacing(6);
    auto *startXSpin = new QDoubleSpinBox;
    startXSpin->setObjectName("scenePoseStartX");
    startXSpin->setDecimals(1);
    startXSpin->setRange(-500.0, 500.0);
    startXSpin->setValue(suggestedMark.x);
    auto *startZSpin = new QDoubleSpinBox;
    startZSpin->setObjectName("scenePoseStartZ");
    startZSpin->setDecimals(1);
    startZSpin->setRange(-500.0, 500.0);
    startZSpin->setValue(suggestedMark.z);
    stageMarkLayout->addWidget(new QLabel("X:"));
    stageMarkLayout->addWidget(startXSpin);
    stageMarkLayout->addWidget(new QLabel("Z:"));
    stageMarkLayout->addWidget(startZSpin);
    stageMarkLayout->addWidget(
        new QLabel("(Auto-staggered so new actors don't overlap; drag directly on Stage later)"));
    stageMarkLayout->addStretch();
    topForm->addRow("Stage position", stageMarkWidget);

    auto keepBank = new QCheckBox("Keep current bank and appearance (-1) when unchanged");
    keepBank->setObjectName("scenePoseKeepBank");
    keepBank->setChecked(true);
    topForm->addRow(keepBank);

    auto waitFinish = new QCheckBox("Wait until animation finishes before the next step");
    waitFinish->setObjectName("scenePoseWaitFinish");
    bool waitAllowedHere = false;
    try {
        SceneActions::setCompletion(posePlan.program, targetCmd, true);
        waitAllowedHere = true;
    } catch (const Error &error) {
        waitFinish->setToolTip(QString::fromUtf8(error.what()));
    }
    topForm->addRow(waitFinish);
    outer->addLayout(topForm);

    auto *picker = new SceneKeyPicker(project_->rom(), &dialog);
    picker->setObjectName("scenePoseKeyPicker");
    if (project_->combatArtwork())
        picker->setArtwork(project_->combatArtwork()->previewEdits());
    picker->setBodyAnimations(project_->bodyAnimationData());
    outer->addWidget(picker, 1);
    outer->addWidget(picker->auditionWidget());

    auto *kindBox = picker->findChild<QComboBox *>("sceneKeyKind");
    auto *buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel);
    auto *okBtn = buttons->button(QDialogButtonBox::Ok);
    okBtn->setText(startAsNewActor ? "Place actor on stage" : "Insert animation step");
    outer->addWidget(buttons);

    bool userToggledWait = false;
    int activeCharacterPresetIdx = -1;
    connect(waitFinish, &QCheckBox::clicked, &dialog, [&] { userToggledWait = true; });

    auto refreshCompassButtons = [&] {
        const auto sel = picker->selectedKey();
        const int curBank = sel.size() >= 5 ? sel[1] : 1;
        const int curKey = sel.size() >= 5 ? sel[2] : 0;
        const int curFacing = sel.size() >= 5 ? sel[3] : suggestedMark.facing;
        const int curVar = sel.size() >= 5 ? sel[4] : 0;
        const auto &t = targets[targetCombo->currentData().toInt()];
        const bool showCompass = !t.isClassBody && !t.isSprite;
        facingRowWidget->setVisible(showCompass);
        if (auto *lbl = topForm->labelForField(facingRowWidget))
            lbl->setVisible(showCompass);
        if (!showCompass)
            return;
        for (int f = 0; f < 4; ++f) {
            const QSignalBlocker b(compassBtns[f]);
            compassBtns[f]->setChecked(curFacing == f);
            const auto img =
                renderPoseThumbnail(project_, false, false, curBank, curVar, qMax(0, curKey), f);
            if (!img.isNull())
                compassBtns[f]->setIcon(QPixmap::fromImage(
                    img.scaled(28, 28, Qt::KeepAspectRatio, Qt::FastTransformation)));
        }
    };

    for (int f = 0; f < 4; ++f) {
        connect(compassBtns[f], &QPushButton::clicked, &dialog, [&, f] {
            const auto sel = picker->selectedKey();
            const int curBank = sel.size() >= 5 ? sel[1] : 1;
            const int curKey = sel.size() >= 5 ? sel[2] : 0;
            const int curVar = sel.size() >= 5 ? sel[4] : 0;
            picker->openLibrary(false);
            picker->selectArtwork(qMax(1, curBank), qMax(0, curVar), qMax(0, curKey), f);
            refreshCompassButtons();
        });
    }

    connect(charPresetCombo, &QComboBox::activated, &dialog, [&](int comboIdx) {
        const int pi = charPresetCombo->itemData(comboIdx).toInt();
        activeCharacterPresetIdx = pi;
        if (pi < 0 || pi >= charPresets.size())
            return;
        const auto &cp = charPresets[pi];
        const auto sel = picker->selectedKey();
        const int curFacing = sel.size() >= 5 ? sel[3] : suggestedMark.facing;
        picker->openLibrary(false);
        picker->selectArtwork(cp.bank, cp.appearance, 0, qBound(0, curFacing, 3));
        refreshCompassButtons();
        okBtn->setEnabled(!picker->selectedKey().isEmpty());
    });

    auto syncFromTarget = [&] {
        const auto &t = targets[targetCombo->currentData().toInt()];
        if (kindBox) {
            kindBox->setCurrentIndex(t.isClassBody ? 2 : t.isSprite ? 1 : 0);
            kindBox->setEnabled(t.isNew);
        }
        const bool showCharPreset = !t.isSprite && !t.isClassBody;
        charPresetCombo->setVisible(showCharPreset);
        if (auto *lbl = topForm->labelForField(charPresetCombo))
            lbl->setVisible(showCharPreset);
        const bool showStageMark = t.isNew && !t.isSprite;
        stageMarkWidget->setVisible(showStageMark);
        if (auto *lbl = topForm->labelForField(stageMarkWidget))
            lbl->setVisible(showStageMark);
        okBtn->setText(t.isNew ? (t.isSprite ? "Place sprite on stage" : "Place actor on stage")
                               : "Insert animation step");
        keepBank->setVisible(!t.isNew && !t.isClassBody);
        const bool canActorWait = !t.isNew && !t.isSprite && !t.isClassBody && waitAllowedHere;
        waitFinish->setEnabled(canActorWait);
        if (!canActorWait)
            waitFinish->setChecked(false);
        if (t.isClassBody && t.state.bank > 0)
            picker->selectBodyPose(t.state.bank, t.state.variant, qMax(0, t.state.animation));
        else if (t.state.bank > 0)
            picker->selectArtwork(t.state.bank, qMax(0, t.state.variant),
                                  qMax(0, t.state.animation), qMax(0, t.state.facing));
        // Stay directly on the Animation & Facing picker when adding a character actor!
        picker->openLibrary(t.isNew && t.isSprite);
        refreshCompassButtons();
        okBtn->setEnabled(!picker->selectedKey().isEmpty());
    };
    connect(targetCombo, &QComboBox::currentIndexChanged, &dialog, syncFromTarget);
    connect(picker, &SceneKeyPicker::keySelected, &dialog, [&] {
        okBtn->setEnabled(!picker->selectedKey().isEmpty());
        if (!userToggledWait && waitFinish->isEnabled())
            waitFinish->setChecked(!picker->selectedKeyLoops());
        refreshCompassButtons();
    });
    connect(picker, &SceneKeyPicker::placementCancelled, &dialog,
            [&] { okBtn->setEnabled(false); });
    connect(buttons, &QDialogButtonBox::accepted, &dialog, &QDialog::accept);
    connect(buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);

    if (startAsNewActor) {
        targetCombo->setCurrentIndex(targetCombo->findData(newActorTargetIndex));
    } else {
        if (selected && selected->actorOperand >= 0) {
            const auto &stepCmd = program.commands[selected->command];
            const int stepSlot =
                qint32(SceneActions::actorSlotWord(stepCmd, selected->actorOperand));
            for (int i = 0; i < targets.size(); ++i)
                if (!targets[i].isNew && !targets[i].isSprite && targets[i].slot == stepSlot) {
                    targetCombo->setCurrentIndex(i);
                    break;
                }
        }
    }
    syncFromTarget();

    if (dialog.exec() != QDialog::Accepted)
        return {};
    const auto sel = picker->selectedKey();
    if (sel.size() < 5)
        return {};
    const auto &t = targets[targetCombo->currentData().toInt()];
    const int chosenBankOrClass = sel[1];
    const int chosenKeyOrPose = sel[2];
    const int chosenFacing = sel[3];
    const int chosenVariantOrFlags = sel[4];

    if (!t.isSprite && !t.isClassBody && activeCharacterPresetIdx >= 0 &&
        activeCharacterPresetIdx < charPresets.size()) {
        const auto &cp = charPresets[activeCharacterPresetIdx];
        if (cp.bank == chosenBankOrClass && cp.appearance == chosenVariantOrFlags) {
            result.actorSlot = t.slot;
            result.preset = cp;
        }
    }

    DirectorProgram edited;
    const int insertedAt = targetCmd;
    if (t.isNew) {
        edited = t.isSprite ? spritePlan.program : actorPlan.program;
        auto &args = edited.commands[insertedAt].operands;
        args[0] = quint32(t.slot);
        args[1] = quint32(chosenBankOrClass);
        args[2] = quint32(chosenKeyOrPose);
        args[3] = quint32(chosenFacing);
        if (!t.isSprite) {
            args[4] = quint32(qint32(std::llround(startXSpin->value() * 1000.0)));
            args[5] = quint32(qint32(std::llround(suggestedMark.y * 1000.0)));
            args[6] = quint32(qint32(std::llround(startZSpin->value() * 1000.0)));
        }
        args[8] = quint32(chosenVariantOrFlags);
        if (!t.isSprite && edited.resourceClass() == 5) {
            bool hasLaterChannel = false;
            int priorChannel = -1, priorScale = -1, priorOpacity = -1;
            for (int ci = 0; ci < edited.commands.size(); ++ci) {
                const auto &cmd = edited.commands[ci];
                if (cmd.operands.size() != 2)
                    continue;
                const bool matchesSlot =
                    cmd.operands[0] == 0xffffffffU || qint32(cmd.operands[0]) == t.slot;
                if (!matchesSlot)
                    continue;
                if (ci > insertedAt && cmd.opcode == 0x1c)
                    hasLaterChannel = true;
                if (ci < insertedAt) {
                    if (cmd.opcode == 0x1c)
                        priorChannel = int(cmd.operands[1]);
                    else if (cmd.opcode == 0x1d)
                        priorScale = int(cmd.operands[1]);
                    else if (cmd.opcode == 0x48)
                        priorOpacity = int(cmd.operands[1]);
                }
            }
            int extraAt = insertedAt + 1;
            if (!hasLaterChannel && priorChannel >= 0)
                edited.commands.insert(extraAt++,
                                       {0, 0x1c, {quint32(t.slot), quint32(priorChannel)}});
            if (!hasLaterChannel && priorScale > 0)
                edited.commands.insert(extraAt++,
                                       {0, 0x1d, {quint32(t.slot), quint32(priorScale)}});
            if (!hasLaterChannel && priorOpacity > 0)
                edited.commands.insert(extraAt++,
                                       {0, 0x48, {quint32(t.slot), quint32(priorOpacity)}});
        }
        edited = DirectorProgram::decode(edited.encode());
    } else if (t.isClassBody) {
        edited = posePlan.program;
        const bool sameClass = keepBank->isChecked() && chosenBankOrClass == t.state.bank;
        edited.commands[insertedAt].opcode = 0x2a;
        edited.commands[insertedAt].operands = {
            quint32(t.slot),
            sameClass ? quint32(-1) : quint32(chosenBankOrClass),
            quint32(chosenKeyOrPose),
            quint32(chosenVariantOrFlags & 1),
            quint32((chosenVariantOrFlags >> 1) & 1),
            sameClass ? quint32(-1) : quint32(chosenBankOrClass)};
        edited = DirectorProgram::decode(edited.encode());
    } else if (t.isSprite) {
        const bool canUse64 = chosenFacing == 0;
        // Reusing a sprite never requires allocating a new slot.
        const auto plan = SceneInsertionPlanner::plan(program, 0x64, boundary);
        if (!plan.eligible)
            throw Error(plan.explanation);
        edited = plan.program;
        if (canUse64) {
            const bool sameBank = keepBank->isChecked() && chosenBankOrClass == t.state.bank;
            edited.commands[insertedAt].operands = {
                quint32(t.slot), sameBank ? quint32(-1) : quint32(chosenBankOrClass),
                quint32(chosenKeyOrPose), quint32(chosenVariantOrFlags)};
        } else {
            edited.commands[insertedAt].opcode = 0x46;
            edited.commands[insertedAt].operands = {quint32(t.slot),
                                                    quint32(chosenBankOrClass),
                                                    quint32(chosenKeyOrPose),
                                                    quint32(chosenFacing),
                                                    quint32(-1),
                                                    quint32(-1),
                                                    0,
                                                    100,
                                                    quint32(chosenVariantOrFlags)};
        }
        edited = DirectorProgram::decode(edited.encode());
    } else {
        edited = posePlan.program;
        const bool sameBank = keepBank->isChecked() && chosenBankOrClass == t.state.bank;
        const bool sameVar = keepBank->isChecked() && chosenVariantOrFlags == t.state.variant;
        edited.commands[insertedAt].operands = {quint32(t.slot),
                                                sameBank ? quint32(-1) : quint32(chosenBankOrClass),
                                                quint32(chosenKeyOrPose),
                                                quint32(chosenFacing),
                                                quint32(-1000),
                                                quint32(-1000),
                                                0,
                                                sameVar ? quint32(-1)
                                                        : quint32(chosenVariantOrFlags)};
        edited = DirectorProgram::decode(edited.encode());
        if (waitFinish->isEnabled() && waitFinish->isChecked())
            edited = SceneActions::setCompletion(edited, insertedAt, true);
    }

    result.program = std::move(edited);
    return result;
}

std::optional<DirectorProgram> ScenePoseDialog::change(Project *project_, DirectorProgram program,
                                                       const SceneAction &action) {
    auto &dialog = *this;
    const int cmdIdx = action.command;
    const auto &cmd = program.commands[cmdIdx];
    const quint32 op = cmd.opcode;
    const bool isBody = action.kind == SceneActionKind::CreateClassActor || op == 0x2a;
    const bool isSprite = op == 0x46 || op == 0x64;
    const auto states = SceneActions::objectStatesBefore(program, cmdIdx);
    const int slot = isBody && action.kind == SceneActionKind::CreateClassActor
                         ? qint32(cmd.operands[0])
                         : (isSprite ? int(quint8(cmd.operands[0])) : qint32(cmd.operands[0]));
    SceneObjectState prior;
    for (const auto &s : states)
        if (s.sprite == isSprite && s.slot == slot)
            prior = s;

    int effBankOrClass = prior.bank;
    int effVarOrFlags = prior.variant;
    int effKeyOrPose = prior.animation;
    int effFacing = prior.facing;
    if (action.kind == SceneActionKind::CreateClassActor) {
        const auto &bodyCmd = program.commands[cmdIdx + 1];
        if ((bodyCmd.operands[1] & 0xffffff00U) != 0x08880000U && qint32(bodyCmd.operands[1]) > 0)
            effBankOrClass = qint32(bodyCmd.operands[1]);
        effKeyOrPose = qint32(bodyCmd.operands[2]);
        effVarOrFlags = (bodyCmd.operands[3] ? 1 : 0) | (bodyCmd.operands[4] ? 2 : 0);
    } else if (op == 0x2a) {
        if ((cmd.operands[1] & 0xffffff00U) != 0x08880000U && qint32(cmd.operands[1]) > 0)
            effBankOrClass = qint32(cmd.operands[1]);
        if (qint32(cmd.operands[2]) >= 0)
            effKeyOrPose = qint32(cmd.operands[2]);
        effVarOrFlags = (cmd.operands[3] ? 1 : 0) | (cmd.operands[4] ? 2 : 0);
    } else if (op == 0x64) {
        if (qint32(cmd.operands[1]) > 0)
            effBankOrClass = qint32(cmd.operands[1]);
        if (qint32(cmd.operands[2]) >= 0)
            effKeyOrPose = qint32(cmd.operands[2]);
        effVarOrFlags = int(cmd.operands[3]);
        effFacing = 0;
    } else {
        if (qint32(cmd.operands[1]) > 0)
            effBankOrClass = qint32(cmd.operands[1]);
        if (qint32(cmd.operands[2]) >= 0)
            effKeyOrPose = qint32(cmd.operands[2]);
        if (qint32(cmd.operands[3]) >= 0)
            effFacing = qint32(cmd.operands[3]);
        const int varOperand = (op == 3) ? 7 : 8;
        if (varOperand < cmd.operands.size() && qint32(cmd.operands[varOperand]) >= 0)
            effVarOrFlags = qint32(cmd.operands[varOperand]);
    }

    dialog.setObjectName("sceneChangePoseDialog");
    dialog.setWindowTitle(QString("Change animation key · %1").arg(action.name));
    dialog.resize(700, 560);
    auto outer = new QVBoxLayout(&dialog);
    auto *picker = new SceneKeyPicker(project_->rom(), &dialog);
    picker->setObjectName("sceneChangePosePicker");
    if (project_->combatArtwork())
        picker->setArtwork(project_->combatArtwork()->previewEdits());
    picker->setBodyAnimations(project_->bodyAnimationData());
    outer->addWidget(picker, 1);
    outer->addWidget(picker->auditionWidget());
    auto *kindBox = picker->findChild<QComboBox *>("sceneKeyKind");
    if (kindBox) {
        kindBox->setCurrentIndex(isBody ? 2 : isSprite ? 1 : 0);
        kindBox->setEnabled(false);
    }
    if (isBody)
        picker->selectBodyPose(qMax(1, effBankOrClass), qMax(0, effVarOrFlags),
                               qMax(0, effKeyOrPose));
    else
        picker->selectArtwork(qMax(1, effBankOrClass), qMax(0, effVarOrFlags),
                              qMax(0, effKeyOrPose), qMax(0, effFacing));
    picker->openLibrary(false);

    auto *buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel);
    auto *okBtn = buttons->button(QDialogButtonBox::Ok);
    okBtn->setText("Apply animation key");
    okBtn->setEnabled(!picker->selectedKey().isEmpty());
    connect(picker, &SceneKeyPicker::keySelected, &dialog,
            [&] { okBtn->setEnabled(!picker->selectedKey().isEmpty()); });
    connect(picker, &SceneKeyPicker::placementCancelled, &dialog,
            [&] { okBtn->setEnabled(false); });
    connect(buttons, &QDialogButtonBox::accepted, &dialog, &QDialog::accept);
    connect(buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
    outer->addWidget(buttons);

    if (dialog.exec() != QDialog::Accepted)
        return {};
    const auto sel = picker->selectedKey();
    if (sel.size() < 5)
        return {};
    const int chosenBankOrClass = sel[1];
    const int chosenKeyOrPose = sel[2];
    const int chosenFacing = sel[3];
    const int chosenVariantOrFlags = sel[4];

    if (action.kind == SceneActionKind::CreateClassActor) {
        auto &bodyArgs = program.commands[cmdIdx + 1].operands;
        const quint32 origPrimary = bodyArgs[1];
        if ((bodyArgs[1] & 0xffffff00U) != 0x08880000U)
            bodyArgs[1] = quint32(chosenBankOrClass);
        if ((bodyArgs[5] & 0xffffff00U) != 0x08880000U && bodyArgs[5] == origPrimary)
            bodyArgs[5] = quint32(chosenBankOrClass);
        bodyArgs[2] = quint32(chosenKeyOrPose);
        bodyArgs[3] = quint32(chosenVariantOrFlags & 1);
        bodyArgs[4] = quint32((chosenVariantOrFlags >> 1) & 1);
    } else if (op == 0x2a) {
        auto &args = program.commands[cmdIdx].operands;
        if ((args[1] & 0xffffff00U) != 0x08880000U) {
            const bool kept = qint32(args[1]) == -1 && chosenBankOrClass == prior.bank;
            args[1] = kept ? quint32(-1) : quint32(chosenBankOrClass);
        }
        args[2] = quint32(chosenKeyOrPose);
        args[3] = quint32(chosenVariantOrFlags & 1);
        args[4] = quint32((chosenVariantOrFlags >> 1) & 1);
    } else if (op == 0x64) {
        auto &args = program.commands[cmdIdx].operands;
        const bool kept = qint32(args[1]) == -1 && chosenBankOrClass == prior.bank;
        args[1] = kept ? quint32(-1) : quint32(chosenBankOrClass);
        args[2] = quint32(chosenKeyOrPose);
        args[3] = quint32(chosenVariantOrFlags);
    } else {
        auto &args = program.commands[cmdIdx].operands;
        const bool keptBank = op == 3 && qint32(args[1]) == -1 && chosenBankOrClass == prior.bank;
        args[1] = keptBank ? quint32(-1) : quint32(chosenBankOrClass);
        args[2] = quint32(chosenKeyOrPose);
        args[3] = quint32(chosenFacing);
        const int varOp = (op == 3) ? 7 : 8;
        if (varOp < args.size()) {
            const bool keptVar =
                op == 3 && qint32(args[varOp]) == -1 && chosenVariantOrFlags == prior.variant;
            args[varOp] = keptVar ? quint32(-1) : quint32(chosenVariantOrFlags);
        }
    }
    program = DirectorProgram::decode(program.encode());

    return program;
}
} // namespace lordly
