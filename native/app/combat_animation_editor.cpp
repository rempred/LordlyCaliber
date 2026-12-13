#include "app/combat_animation_editor.h"
#include "app/animation_sequence_editor.h"
#include "app/combat_animation_replace.h"
#include "app/combat_weapon_import.h"
#include "app/content_refresh.h"
#include "engine/actor_art.h"
#include "engine/text.h"
#include <QAction>
#include <QButtonGroup>
#include <QCheckBox>
#include <QComboBox>
#include <QCompleter>
#include <QDialog>
#include <QDialogButtonBox>
#include <QFormLayout>
#include <QFrame>
#include <QGridLayout>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QJsonArray>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QPushButton>
#include <QScrollArea>
#include <QScopedValueRollback>
#include <QSet>
#include <QSignalBlocker>
#include <QSpinBox>
#include <QSplitter>
#include <QTableWidget>
#include <QUndoCommand>
#include <QUndoStack>
#include <QVBoxLayout>
#include <algorithm>
namespace lordly {
namespace {
const auto motions = combatMotions();
const auto motionNames = combatMotionNames();

class BodyRouteCommand final : public QUndoCommand {
  public:
    BodyRouteCommand(Project *project, QString label, QJsonObject after)
        : QUndoCommand(std::move(label)), project_(project),
          before_(project->animationRoutes()->json()), after_(std::move(after)) {}
    void undo() override { project_->setAnimationRoutes(before_); }
    void redo() override { project_->setAnimationRoutes(after_); }

  private:
    Project *project_;
    QJsonObject before_, after_;
};

QString sequenceText(const QJsonObject &row) {
    const int sequence = row["sequence"].toInt(), program = row["program"].toInt(sequence);
    auto text = sequence == program ? QString::number(sequence)
                                    : QString("%1 (reads %2)").arg(sequence).arg(program);
    if (row.contains("companion"))
        text += " + linked " + sequenceText(row["companion"].toObject());
    return text;
}
QString formationText(const QJsonObject &row) {
    QStringList labels;
    for (const auto &value : row["formation"].toArray())
        labels << value.toString();
    return labels.join(" / ");
}
QString artworkText(const QJsonObject &row) {
    auto text = row["artwork"].toString();
    if (text.contains("ROM")) {
        const auto users = row["sourceClasses"].toArray();
        if (users.isEmpty())
            text += QString(" (bank %1)").arg(row["baseHandle"].toInt());
        else if (users.size() == 1)
            text += " (" + users.first().toString() + ")";
        else
            text += QString(" (%1 + %2 more)").arg(users.first().toString()).arg(users.size() - 1);
    }
    if (row.contains("companion"))
        text += " / linked: " + row["companion"].toObject()["artwork"].toString();
    return text;
}
QMap<int, QString> actionNames(Project *project) {
    QMap<int, QString> result;
    for (const auto &entry : AnimationOverrideImage::definition()["actions"].toArray()) {
        const auto row = entry.toObject();
        result[row["id"].toInt()] = row["name"].toString();
    }
    const auto names = project->catalog()["ACTION_NAMES"].toObject();
    for (auto it = names.begin(); it != names.end(); ++it)
        result[it.key().toInt()] = it->toString();
    return result;
}
QPushButton *makePill(const QString &text, const char *name, QWidget *parent = nullptr) {
    auto btn = new QPushButton(text, parent);
    btn->setObjectName(name);
    btn->setCheckable(true);
    return btn;
}
void addSectionHeader(QListWidget *list, const QString &title) {
    auto item = new QListWidgetItem(title, list);
    item->setFlags(Qt::NoItemFlags);
    QFont font = item->font();
    font.setBold(true);
    item->setFont(font);
    item->setForeground(QColor("#852c24"));
    item->setBackground(QColor("#e9d5a8"));
    item->setData(Qt::UserRole, -99999);
}
} // namespace

void CombatAnimationEditor::selectClassVariant(int id, int flags) {
    classes_->setCurrentIndex(classes_->findData(id));
    if (flags >= 0) {
        side_->setCurrentIndex(flags & 1);
        variant_->setCurrentIndex(flags >> 1);
    }
}

void CombatAnimationEditor::selectAttack(int classId, int actionId) {
    classes_->setCurrentIndex(classes_->findData(classId));
    refresh(true);
    actions_->setCurrentIndex(actions_->findData(actionId));
    refresh(true);
}

CombatAnimationEditor::CombatAnimationEditor(Project *project, QUndoStack *undo,
                                             std::function<void()> changed, QWidget *parent)
    : QWidget(parent), project_(project), undo_(undo), changed_(changed) {
    setObjectName("combatAnimationEditor");
    auto root = new QVBoxLayout(this);
    root->setContentsMargins(6, 6, 6, 6);
    root->setSpacing(4);

    notice_ = new QLabel;
    notice_->setObjectName("combatAnimationNotice");
    notice_->setWordWrap(true);
    notice_->hide();
    root->addWidget(notice_);

    // Backing selectors kept synchronized with the Studio roster & stage pills.
    actions_ = new QComboBox(this);
    actions_->setObjectName("combatAnimationAction");
    actions_->hide();
    side_ = new QComboBox(this);
    side_->setObjectName("combatAnimationSide");
    side_->addItems({"Player", "Enemy"});
    side_->hide();
    mode_ = new QComboBox(this);
    mode_->setObjectName("combatAnimationMode");
    mode_->addItem("Normal (mode 0)", 0);
    mode_->addItem("Blocked (mode 2)", 2);
    mode_->addItem("Normal (mode 1)", 1);
    mode_->hide();
    variant_ = new QComboBox(this);
    variant_->setObjectName("combatAnimationVariant");
    variant_->addItems({"Game default", "Alternate"});
    variant_->hide();

    auto studioSplit = new QSplitter(Qt::Horizontal);
    studioSplit->setObjectName("combatStudioSplit");
    studioSplit->setChildrenCollapsible(false);
    root->addWidget(studioSplit, 1);

    // Zone 1: Left Class & Move Roster
    auto rosterPane = new QWidget;
    rosterPane->setMinimumWidth(165);
    auto rosterLayout = new QVBoxLayout(rosterPane);
    rosterLayout->setContentsMargins(0, 0, 0, 0);
    rosterLayout->setSpacing(4);

    auto classLabel = new QLabel("<b>Class</b>");
    rosterLayout->addWidget(classLabel);
    classes_ = new QComboBox;
    classes_->setObjectName("combatAnimationClass");
    classes_->setSizeAdjustPolicy(QComboBox::AdjustToMinimumContentsLengthWithIcon);
    classes_->setMinimumContentsLength(10);
    classes_->setEditable(true);
    classes_->setInsertPolicy(QComboBox::NoInsert);
    classes_->completer()->setFilterMode(Qt::MatchContains);
    classes_->completer()->setCompletionMode(QCompleter::PopupCompletion);
    classes_->completer()->setCaseSensitivity(Qt::CaseInsensitive);
    classes_->lineEdit()->setPlaceholderText("Search class name or ID…");
    classes_->lineEdit()->setClearButtonEnabled(true);
    rosterLayout->addWidget(classes_);

    rosterLayout->addWidget(new QLabel("<b>Moves & Motions</b>"));
    moveFilter_ = new QLineEdit;
    moveFilter_->setObjectName("combatMoveFilter");
    moveFilter_->setPlaceholderText("Filter moves…");
    moveFilter_->setClearButtonEnabled(true);
    rosterLayout->addWidget(moveFilter_);

    moveList_ = new QListWidget;
    moveList_->setObjectName("combatAnimationMoveList");
    moveList_->setSelectionMode(QAbstractItemView::SingleSelection);
    rosterLayout->addWidget(moveList_, 1);

    showAllActions_ = new QCheckBox("Show unequipped attacks");
    showAllActions_->setObjectName("combatShowAllActions");
    showAllActions_->setToolTip("Also list game attacks not currently equipped by this class.");
    rosterLayout->addWidget(showAllActions_);

    showRawSlots_ = new QCheckBox("Show unused / raw slots");
    showRawSlots_->setObjectName("combatShowRawSlots");
    showRawSlots_->setToolTip("Show empty N64 table slots and separate Idle variations 1–4 (when unchecked, editing Idle updates all 5 random idle variations together).");
    rosterLayout->addWidget(showRawSlots_);

    auto overview = new QPushButton("All assignments…");
    overview->setObjectName("combatAssignmentOverview");
    overview->setToolTip("Inspect all moves, modes, sequence numbers, and import sources for this class.");
    rosterLayout->addWidget(overview);
    connect(overview, &QPushButton::clicked, this, &CombatAnimationEditor::showAssignments);

    studioSplit->addWidget(rosterPane);

    // Build Sequence Editor (Zone 2 Stage + Zone 4 Horizontal Timeline + Zone 3 Right Inspector slot)
    replace_ = new QPushButton("Replace animation…", this);
    replace_->setObjectName("combatAnimationReplace");
    ending_ = new QComboBox(this);
    ending_->setObjectName("combatFrameEnding");
    ending_->addItems({"Play once", "Loop frames"});
    ending_->setAccessibleName("Sequence playback");
    ending_->setToolTip("Set how the displayed frame sequence plays on this side. All uses of this sequence share the setting.");

    try {
        project_->loadAnimationRoutes();
        project_->loadAnimationOverrides();
        project_->loadCombatArtwork();
        sequence_ = new AnimationSequenceEditor(project_, undo, changed_);
        sequence_->setGuided(true);
        studioSplit->addWidget(sequence_);
    } catch (const std::exception &e) {
        notice_->setText(QString::fromUtf8(e.what()));
        notice_->show();
        setEnabled(false);
        return;
    }

    // Zone 2 Header: Stage Pill Bar above Battle Stage Canvas
    if (auto stageHeader = sequence_->stageHeaderHost()) {
        stageHeader->setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Fixed);
        auto bar = qobject_cast<QHBoxLayout *>(stageHeader->layout());
        auto sideGroup = new QButtonGroup(this);
        sidePills_[0] = makePill("Player", "combatPillPlayer", stageHeader);
        sidePills_[1] = makePill("Enemy", "combatPillEnemy", stageHeader);
        sidePills_[0]->setChecked(true);
        for (int i = 0; i < 2; ++i) {
            sideGroup->addButton(sidePills_[i], i);
            bar->addWidget(sidePills_[i]);
            sidePills_[i]->show();
        }
        connect(sideGroup, &QButtonGroup::idClicked, this, [this](int index) {
            if (side_->currentIndex() != index) side_->setCurrentIndex(index);
        });

        auto sep1 = new QFrame(stageHeader);
        sep1->setFrameShape(QFrame::VLine);
        bar->addWidget(sep1);
        sep1->show();

        auto variantGroup = new QButtonGroup(this);
        variantPills_[0] = makePill("Default", "combatPillDefaultArt", stageHeader);
        variantPills_[1] = makePill("Alt", "combatPillAltArt", stageHeader);
        variantPills_[0]->setChecked(true);
        variantPills_[0]->setToolTip("Default artwork selected when the game creates this unit on this side.");
        variantPills_[1]->setToolTip("Preview or edit the alternate color/body bank.");
        for (int i = 0; i < 2; ++i) {
            variantGroup->addButton(variantPills_[i], i);
            bar->addWidget(variantPills_[i]);
            variantPills_[i]->show();
        }
        connect(variantGroup, &QButtonGroup::idClicked, this, [this](int index) {
            if (variant_->currentIndex() != index) variant_->setCurrentIndex(index);
        });

        modePillHost_ = new QWidget(stageHeader);
        auto modeLayout = new QHBoxLayout(modePillHost_);
        modeLayout->setContentsMargins(0, 0, 0, 0);
        modeLayout->setSpacing(4);
        auto sep2 = new QFrame(modePillHost_);
        sep2->setFrameShape(QFrame::VLine);
        modeLayout->addWidget(sep2);
        auto swingLabel = new QLabel("Swing:", modePillHost_);
        swingLabel->setStyleSheet("color: #6a5233;");
        modeLayout->addWidget(swingLabel);
        auto modeGroup = new QButtonGroup(this);
        modePills_[0] = makePill("Normal", "combatPillNormal", modePillHost_);
        modePills_[1] = makePill("Blocked", "combatPillBlocked", modePillHost_);
        modePills_[0]->setChecked(true);
        modePills_[0]->setToolTip("Normal attack motion played when this attack is used.");
        modePills_[1]->setToolTip("Alternate motion played if the defender blocks this attack.");
        for (int i = 0; i < 2; ++i) {
            modeGroup->addButton(modePills_[i], i);
            modeLayout->addWidget(modePills_[i]);
        }
        connect(modeGroup, &QButtonGroup::idClicked, this, [this](int index) {
            const int targetMode = index == 1 ? 2 : 0;
            const int comboIdx = mode_->findData(targetMode);
            if (comboIdx >= 0 && mode_->currentIndex() != comboIdx) mode_->setCurrentIndex(comboIdx);
        });
        bar->addWidget(modePillHost_);
        bar->addStretch(1);

        previewWeapon_ = new QComboBox;
        previewWeapon_->setObjectName("combatPreviewWeapon");
        previewWeapon_->setSizeAdjustPolicy(QComboBox::AdjustToMinimumContentsLengthWithIcon);
        previewWeapon_->setMinimumContentsLength(15);
        previewWeapon_->setToolTip("Preview different equipped weapons on the stage without changing class stats.");
        previewWeapon_->addItem("Weapon: Default", -1);
        previewWeapon_->addItem("0 · Unarmed", 0);
        for (const auto &item : project_->records(Table::Items))
            if (item.id > 0 && !project_->contentDeleted("items", item.id))
                previewWeapon_->addItem(QString("%1 · %2").arg(item.id).arg(item.name.simplified()), item.id);
        if (auto footer = sequence_->findChild<QHBoxLayout *>("sequenceStageFooter"))
            footer->insertWidget(1, previewWeapon_);
        else
            bar->addWidget(previewWeapon_);
        connect(previewWeapon_, &QComboBox::currentIndexChanged, this, [this] {
            if (auto actorEquip = sequence_->findChild<QComboBox *>("actorEquipment")) {
                const int idx = actorEquip->findData(previewWeapon_->currentData().toInt());
                if (idx >= 0) actorEquip->setCurrentIndex(idx);
            }
        });
    }

    connect(ending_, &QComboBox::activated, this, [this](int index) {
        try {
            const int pose = animations_->currentData().toInt();
            auto candidate = setCombatFrameLoop(*project_, classId(), flags(), pose, index == 1);
            sequence_->applyReplacement(candidate, index == 1 ? "Loop combat sequence" : "Play combat sequence once");
            refresh(true);
        } catch (const std::exception &e) {
            refresh(true);
            notice_->setText(QString::fromUtf8(e.what()));
            notice_->show();
        }
    });

    // Zone 3: Right Context Inspector (1. Selected Frame, 2. Whole Move, Collapsible Body & Speeds)
    auto inspectorPane = new QWidget;
    inspectorPane->setObjectName("combatStudioInspector");
    inspectorPane->setMinimumWidth(264);
    auto inspectorOuter = new QVBoxLayout(inspectorPane);
    inspectorOuter->setContentsMargins(2, 0, 0, 0);
    inspectorOuter->setSpacing(5);

    auto inspectorScroll = new QScrollArea;
    inspectorScroll->setWidgetResizable(true);
    inspectorScroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    inspectorScroll->setFrameShape(QFrame::NoFrame);
    auto inspectorBody = new QWidget;
    auto inspectorLayout = new QVBoxLayout(inspectorBody);
    inspectorLayout->setContentsMargins(0, 0, 6, 0);
    inspectorLayout->setSpacing(6);

    // Compact header showing the selected move & sprite source (no duplicate dropdown)
    auto summaryHeader = new QWidget;
    auto summaryLayout = new QVBoxLayout(summaryHeader);
    summaryLayout->setContentsMargins(2, 0, 2, 2);
    summaryLayout->setSpacing(2);
    activeMoveTitle_ = new QLabel;
    activeMoveTitle_->setObjectName("combatActiveMoveTitle");
    activeMoveTitle_->setWordWrap(true);
    auto titleFont = activeMoveTitle_->font();
    titleFont.setBold(true);
    titleFont.setPointSize(titleFont.pointSize() + 1);
    activeMoveTitle_->setFont(titleFont);
    summaryLayout->addWidget(activeMoveTitle_);
    activeMoveSource_ = new QLabel;
    activeMoveSource_->setObjectName("combatActiveMoveSource");
    activeMoveSource_->setWordWrap(true);
    activeMoveSource_->setStyleSheet("color: #6a5233;");
    summaryLayout->addWidget(activeMoveSource_);
    inspectorLayout->addWidget(summaryHeader);

    formation_ = new QLabel(this);
    formation_->setObjectName("combatFormationAssignments");
    formation_->setWordWrap(true);
    formation_->hide();

    // Card 1: Edit Selected Frame
    auto frameBox = new QGroupBox("1. Edit Selected Frame");
    frameBox->setObjectName("combatFrameEditBox");
    auto frameBoxLayout = new QVBoxLayout(frameBox);
    frameBoxLayout->setSpacing(5);
    frameCardHint_ = new QLabel("Select a frame card below (or double-click it to paint).");
    frameCardHint_->setWordWrap(true);
    frameCardHint_->setStyleSheet("color: #6a5233;");
    frameBoxLayout->addWidget(frameCardHint_);

    framePaintBtn_ = new QPushButton("Paint Frame Pixels…");
    framePaintBtn_->setObjectName("combatInspectorPaint");
    framePaintBtn_->setToolTip("Open the pixel editor to draw or recolor the selected frame.");
    frameBoxLayout->addWidget(framePaintBtn_);
    connect(framePaintBtn_, &QPushButton::clicked, this, [this] {
        if (auto b = sequence_->findChild<QPushButton *>("sequencePaint")) b->click();
    });

    auto frameGrid = new QGridLayout;
    frameGrid->setHorizontalSpacing(4);
    frameGrid->setVerticalSpacing(4);
    frameReplaceBtn_ = new QPushButton("Replace Image…");
    frameReplaceBtn_->setObjectName("combatInspectorReplaceFrame");
    frameReplaceBtn_->setToolTip("Swap this frame's image from a PNG, Library, or another class.");
    frameAddBtn_ = new QPushButton("+ Add Frames…");
    frameAddBtn_->setObjectName("combatInspectorAddFrames");
    frameAddBtn_->setToolTip("Insert new frames after the selected frame.");
    frameDupBtn_ = new QPushButton("Duplicate");
    frameDupBtn_->setObjectName("combatInspectorDuplicate");
    frameDelBtn_ = new QPushButton("Delete");
    frameDelBtn_->setObjectName("combatInspectorDelete");
    frameGrid->addWidget(frameReplaceBtn_, 0, 0);
    frameGrid->addWidget(frameAddBtn_, 0, 1);
    frameGrid->addWidget(frameDupBtn_, 1, 0);
    frameGrid->addWidget(frameDelBtn_, 1, 1);
    frameBoxLayout->addLayout(frameGrid);

    connect(frameReplaceBtn_, &QPushButton::clicked, this, [this] {
        if (auto b = sequence_->findChild<QPushButton *>("sequenceCopyArtwork")) b->click();
    });
    connect(frameAddBtn_, &QPushButton::clicked, this, [this] {
        if (auto b = sequence_->findChild<QPushButton *>("sequenceAdd")) b->click();
    });
    connect(frameDupBtn_, &QPushButton::clicked, this, [this] {
        if (auto b = sequence_->findChild<QPushButton *>("sequenceDuplicate")) b->click();
    });
    connect(frameDelBtn_, &QPushButton::clicked, this, [this] {
        if (auto b = sequence_->findChild<QPushButton *>("sequenceDelete")) b->click();
    });

    auto frameExtraRow = new QHBoxLayout;
    frameLayersBtn_ = new QPushButton("Frame Layers…");
    frameLayersBtn_->setObjectName("combatInspectorLayers");
    frameLayersBtn_->setToolTip("Adjust X/Y offset or multi-part sprite layers on this frame.");
    frameExtraRow->addWidget(frameLayersBtn_);
    connect(frameLayersBtn_, &QPushButton::clicked, this, [this] {
        if (auto act = sequence_->findChild<QAction *>("sequenceLayers")) act->trigger();
    });
    inspectorTicks_ = new QSpinBox;
    inspectorTicks_->setObjectName("combatInspectorTicks");
    inspectorTicks_->setRange(0, 255);
    inspectorTicks_->setSuffix(" ticks");
    inspectorTicks_->setKeyboardTracking(false);
    inspectorTicks_->setToolTip("How long the selected frame stays on screen (60 ticks = 1 second).");
    frameExtraRow->addWidget(inspectorTicks_);
    frameBoxLayout->addLayout(frameExtraRow);
    connect(inspectorTicks_, &QSpinBox::valueChanged, this, [this](int val) {
        if (!refreshing_ && sequence_) sequence_->setSelectedFrameTicks(val);
    });
    inspectorLayout->addWidget(frameBox);

    // Card 2: Change Whole Move
    auto wholeMoveBox = new QGroupBox("2. Change Whole Move");
    wholeMoveBox->setObjectName("combatWholeMoveBox");
    auto wholeMoveLayout = new QVBoxLayout(wholeMoveBox);
    wholeMoveLayout->setSpacing(5);
    wholeMoveLayout->addWidget(replace_);
    auto replaceHint = new QLabel("Copy from another class, import PNGs / ZIP, or pick from Library.");
    replaceHint->setWordWrap(true);
    replaceHint->setStyleSheet("color: #6a5233;");
    wholeMoveLayout->addWidget(replaceHint);

    auto weapons = new QPushButton("Weapon Sprite Layers…");
    weapons->setObjectName("combatWeaponLayers");
    weapons->setToolTip("Attach per-weapon sprite variants to this animation.");
    wholeMoveLayout->addWidget(weapons);

    auto playbackRow = new QHBoxLayout;
    playbackRow->addWidget(new QLabel("Playback:"));
    playbackRow->addWidget(ending_, 1);
    endingFixedLabel_ = new QLabel("Native script timing");
    endingFixedLabel_->setStyleSheet("color: #6a5233;");
    playbackRow->addWidget(endingFixedLabel_, 1);
    wholeMoveLayout->addLayout(playbackRow);

    auto reuseToggle = new QCheckBox("Reuse another clip on this class");
    reuseToggle->setObjectName("combatReuseClipToggle");
    reuseToggle->setToolTip("Point this move at a different existing animation clip inside this class's own sprite bank.");
    wholeMoveLayout->addWidget(reuseToggle);

    auto poseBox = new QWidget;
    poseBox->setObjectName("combatAnimationOptions");
    auto poseBoxLayout = new QVBoxLayout(poseBox);
    poseBoxLayout->setContentsMargins(0, 2, 0, 0);
    poseBoxLayout->setSpacing(4);
    animations_ = new QComboBox;
    animations_->setObjectName("combatAnimationChoice");
    animations_->setSizeAdjustPolicy(QComboBox::AdjustToMinimumContentsLengthWithIcon);
    animations_->setMinimumContentsLength(14);
    poseBoxLayout->addWidget(animations_);
    auto poseButtons = new QHBoxLayout;
    assign_ = new QPushButton("Apply clip");
    assign_->setObjectName("combatAnimationAssign");
    auto current = new QPushButton("Reset preview");
    current->setObjectName("combatAnimationShowAssigned");
    poseButtons->addWidget(assign_);
    poseButtons->addWidget(current);
    poseBoxLayout->addLayout(poseButtons);
    assignment_ = new QLabel;
    assignment_->setObjectName("combatAnimationAssignment");
    assignment_->setWordWrap(true);
    assignment_->setStyleSheet("color: #55391a;");
    poseBoxLayout->addWidget(assignment_);
    poseBox->hide();
    wholeMoveLayout->addWidget(poseBox);
    connect(reuseToggle, &QCheckBox::toggled, this, [this, poseBox](bool checked) {
        poseBox->setVisible(checked);
        if (!checked && animations_->currentIndex() >= 0 &&
            animations_->currentData().toInt() != assignedPose(mode_->currentData().toInt()))
            refresh(true);
    });
    inspectorLayout->addWidget(wholeMoveBox);

    connect(sequence_, &AnimationSequenceEditor::frameStateChanged, this,
            [this](int totalFrames, int selectedCount, int currentTicks) {
                const bool hasSingle = selectedCount == 1 && totalFrames > 0;
                const bool hasSelection = selectedCount > 0 && totalFrames > 0;
                if (framePaintBtn_) framePaintBtn_->setEnabled(hasSingle);
                if (frameReplaceBtn_) frameReplaceBtn_->setEnabled(hasSingle);
                if (frameLayersBtn_) frameLayersBtn_->setEnabled(hasSingle);
                if (frameAddBtn_) frameAddBtn_->setEnabled(true);
                if (frameDupBtn_) frameDupBtn_->setEnabled(hasSelection);
                if (frameDelBtn_) frameDelBtn_->setEnabled(hasSelection && totalFrames > selectedCount);
                if (inspectorTicks_) {
                    const QSignalBlocker block(inspectorTicks_);
                    inspectorTicks_->setEnabled(hasSingle);
                    if (hasSingle) inspectorTicks_->setValue(currentTicks);
                }
                if (frameCardHint_) {
                    frameCardHint_->setText(
                        totalFrames == 0
                            ? "No frames in this slot yet — click Create animation… below or + Add Frames…."
                            : selectedCount == 1
                                  ? QString("Editing selected frame (%1 total · double-click card to paint)").arg(totalFrames)
                                  : QString("%1 of %2 frames selected").arg(selectedCount).arg(totalFrames));
                }
            });

    auto advanced = new QCheckBox("Class body && speeds");
    advanced->setObjectName("combatAnimationAdvanced");
    advanced->setToolTip("Adjust class movement speeds, weapon layer source, or copy another class's full animation body.");
    inspectorLayout->addWidget(advanced);

    auto bodyBox = new QGroupBox("Class body && speeds");
    bodyBox->setObjectName("combatBodySettings");
    auto bodyForm = new QFormLayout(bodyBox);
    for (int dir = 0; dir < 2; ++dir) {
        auto spin = new QSpinBox;
        bodySpeeds_[dir] = spin;
        spin->setObjectName(QString("combatBodySpeed%1").arg(dir));
        spin->setRange(0, 255);
        spin->setKeyboardTracking(false);
        spin->setToolTip("Stored speed (×16). 255 inherits the owner class speed.");
        bodyForm->addRow(dir ? "Return speed" : "Advance speed", spin);
        connect(spin, &QSpinBox::valueChanged, this, [this, dir](int value) {
            if (refreshing_ || !undo_) return;
            try {
                const int id = classId();
                auto next = *project_->animationRoutes();
                auto entry = next.entry(id);
                entry.speeds[dir] = quint8(value);
                next.setEntry(id, entry);
                if (next.json() != project_->animationRoutes()->json()) {
                    undo_->push(new BodyRouteCommand(project_, "Change class animation speed", next.json()));
                    if (changed_) changed_();
                }
            } catch (const std::exception &e) {
                notice_->setText(QString::fromUtf8(e.what()));
                notice_->show();
            }
        });
    }
    bodyEquipmentArt_ = new QComboBox;
    bodyEquipmentArt_->setObjectName("combatBodyEquipmentArt");
    bodyEquipmentArt_->setSizeAdjustPolicy(QComboBox::AdjustToMinimumContentsLengthWithIcon);
    bodyEquipmentArt_->setMinimumContentsLength(12);
    bodyForm->addRow("Weapon art", bodyEquipmentArt_);
    connect(bodyEquipmentArt_, &QComboBox::activated, this, [this] {
        if (refreshing_ || !undo_) return;
        try {
            const int id = classId();
            auto next = *project_->animationRoutes();
            auto entry = next.entry(id);
            entry.equipmentArt = qint16(bodyEquipmentArt_->currentData().toInt());
            next.setEntry(id, entry);
            if (next.json() != project_->animationRoutes()->json()) {
                undo_->push(new BodyRouteCommand(project_, "Change equipment artwork source", next.json()));
                if (changed_) changed_();
                refresh(true);
            }
        } catch (const std::exception &e) {
            notice_->setText(QString::fromUtf8(e.what()));
            notice_->show();
        }
    });

    bodyCopySource_ = new QComboBox;
    bodyCopySource_->setObjectName("combatBodySourceClass");
    bodyCopySource_->setSizeAdjustPolicy(QComboBox::AdjustToMinimumContentsLengthWithIcon);
    bodyCopySource_->setMinimumContentsLength(12);
    bodyForm->addRow("Copy from", bodyCopySource_);
    auto copyBodyBtn = new QPushButton("Copy full body set");
    copyBodyBtn->setObjectName("combatBodyCopy");
    bodyForm->addRow(copyBodyBtn);
    connect(copyBodyBtn, &QPushButton::clicked, this, [this] {
        if (!undo_ || bodyCopySource_->currentIndex() < 0) return;
        try {
            const int dst = classId(), src = bodyCopySource_->currentData().toInt();
            auto next = *project_->animationRoutes();
            next.cloneClass(src, dst);
            if (next.json() != project_->animationRoutes()->json()) {
                undo_->push(new BodyRouteCommand(project_, "Copy class animation set", next.json()));
                if (changed_) changed_();
                refresh(true);
            }
        } catch (const std::exception &e) {
            notice_->setText(QString::fromUtf8(e.what()));
            notice_->show();
        }
    });

    bodyBox->hide();
    inspectorLayout->addWidget(bodyBox);
    connect(advanced, &QCheckBox::toggled, bodyBox, &QWidget::setVisible);

    inspectorLayout->addStretch(1);
    inspectorScroll->setWidget(inspectorBody);
    inspectorOuter->addWidget(inspectorScroll, 1);

    sequence_->setInspectorWidget(inspectorPane);
    studioSplit->setStretchFactor(0, 0);
    studioSplit->setStretchFactor(1, 1);
    studioSplit->setSizes({225, 975});

    // Signal wiring
    for (auto value : {classes_, actions_, side_, mode_, variant_})
        connect(value, &QComboBox::currentIndexChanged, this, [this] {
            if (!refreshing_) refresh(true);
        });
    connect(moveFilter_, &QLineEdit::textChanged, this, [this] {
        if (!refreshing_) populateMoveList();
    });
    connect(showAllActions_, &QCheckBox::toggled, this, [this] {
        if (!refreshing_) populateMoveList();
    });
    connect(showRawSlots_, &QCheckBox::toggled, this, [this](bool checked) {
        if (refreshing_) return;
        const int act = actions_->currentData().toInt();
        if (!checked && act <= -101 && act >= -104) {
            const int idleIdx = actions_->findData(-1);
            if (idleIdx >= 0) {
                actions_->setCurrentIndex(idleIdx);
                return;
            }
        }
        if (sequence_)
            sequence_->setSyncIdleVariations(act == -1 && !checked);
        populateMoveList();
    });
    connect(moveList_, &QListWidget::currentItemChanged, this, [this](QListWidgetItem *item) {
        if (refreshing_ || !item) return;
        const int action = item->data(Qt::UserRole).toInt();
        if (action == -99999) return;
        const int idx = actions_->findData(action);
        if (idx >= 0 && actions_->currentIndex() != idx)
            actions_->setCurrentIndex(idx);
    });
    connect(classes_, &QComboBox::editTextChanged, this, [this] {
        if (refreshing_) return;
        const bool chosen = classes_->currentIndex() >= 0 &&
                            classes_->currentText() == classes_->itemText(classes_->currentIndex());
        setEditingEnabled(chosen);
        replace_->setEnabled(chosen);
        moveList_->setEnabled(chosen);
        if (!chosen)
            assign_->setEnabled(false);
        else
            preview();
        findChild<QPushButton *>("combatAssignmentOverview")->setEnabled(chosen);
        if (!chosen) {
            ending_->hide();
            if (endingFixedLabel_) endingFixedLabel_->show();
            formation_->clear();
            assignment_->clear();
            if (activeMoveTitle_) activeMoveTitle_->setText("Select a class");
            if (activeMoveSource_) activeMoveSource_->clear();
        }
    });
    connect(animations_, &QComboBox::currentIndexChanged, this, [this] {
        if (!refreshing_) preview();
    });
    connect(current, &QPushButton::clicked, this, [this] { refresh(true); });
    connect(assign_, &QPushButton::clicked, this, [this] {
        try {
            sequence_->setContext(classId(), flags(), animations_->currentData().toInt());
            sequence_->assignAnimation(actions_->currentData().toInt(), mode_->currentData().toInt() == 2,
                                       animations_->currentData().toInt());
            refresh(true);
        } catch (const std::exception &e) {
            notice_->setText(QString::fromUtf8(e.what()));
            notice_->show();
        }
    });
    connect(weapons, &QPushButton::clicked, this, [this] {
        try {
            const CombatAnimationTarget target{classId(), flags(), actions_->currentData().toInt(),
                                               mode_->isEnabled() && mode_->currentData().toInt() == 2};
            const auto sequences = project_->animationSequences()->json();
            const auto overrides = project_->animationOverrides()->json();
            const auto routes = project_->animationRoutes()->json();
            const auto candidate = chooseCombatWeaponLayers(*project_, target, this);
            if (candidate && (sequences != project_->animationSequences()->json() ||
                              overrides != project_->animationOverrides()->json() ||
                              routes != project_->animationRoutes()->json()))
                throw Error("Class animations changed while importing. Reopen the dialog to use "
                            "the current artwork.");
            if (candidate) {
                sequence_->applyReplacement(*candidate, "Import combat weapon layers");
                refresh(true);
            }
        } catch (const std::exception &e) {
            notice_->setText(QString::fromUtf8(e.what()));
            notice_->show();
        }
    });
    connect(replace_, &QPushButton::clicked, this, [this] {
        try {
            const CombatAnimationTarget target{classId(), flags(), actions_->currentData().toInt(),
                                               mode_->isEnabled() && mode_->currentData().toInt() == 2};
            const auto before = project_->animationSequences()->json(),
                       overrides = project_->animationOverrides()->json();
            const bool create = replace_->property("createAnimation").toBool();
            const auto next = chooseCombatAnimationReplacement(*project_, target, create, this);
            if (!next) return;
            if (project_->animationSequences()->json() != before ||
                project_->animationOverrides()->json() != overrides)
                throw Error("Animations changed while the replacement dialog was open. Reopen it to use the latest version.");
            sequence_->applyReplacement(*next);
            refresh(true);
        } catch (const std::exception &e) {
            notice_->setText(QString::fromUtf8(e.what()));
            notice_->show();
        }
    });
    watchContentChanges(undo, this, [this] {
        mapClass_ = -1;
        refresh();
    });
    refresh(true);
}

int CombatAnimationEditor::classId() const {
    if (classes_->currentIndex() < 0 || classes_->currentText() != classes_->itemText(classes_->currentIndex()))
        throw Error("Choose a class from the search results");
    return classes_->currentData().toInt();
}

void CombatAnimationEditor::setEditingEnabled(bool enabled) {
    sequence_->setEnabled(enabled);
    if (auto w = findChild<QPushButton *>("combatWeaponLayers"))
        w->setEnabled(enabled);
    if (auto box = findChild<QWidget *>("combatFrameEditBox"))
        box->setEnabled(enabled);
    if (frameAddBtn_)
        frameAddBtn_->setEnabled(enabled);
    findChild<QPushButton *>("sequenceExport")
        ->setEnabled(enabled && sequence_->findChild<QListWidget *>("sequenceFrames")->count() > 0);
    findChild<QPushButton *>("sequenceAnimationTools")->setEnabled(enabled);
}

int CombatAnimationEditor::owner() const {
    return project_->bodyAnimationData()->classes().initialCurrentClass(classId());
}

int CombatAnimationEditor::flags() const {
    // Retail func_0020DB10 sets both actor bits 10/8 for the enemy-facing
    // side, and clears both for the player-facing side. No class exception.
    const int side = side_->currentIndex();
    return ((variant_->currentIndex() ^ side) << 1) | side;
}

int CombatAnimationEditor::assignedPose(int mode) const {
    const int action = actions_->currentData().toInt();
    return action < 0 ? motions.value(action)
                      : project_->bodyAnimationData()->attackSelector(classId(), owner(), action, mode, flags());
}

void CombatAnimationEditor::syncStagePills() {
    if (sidePills_[0] && sidePills_[1]) {
        const QSignalBlocker b0(sidePills_[0]), b1(sidePills_[1]);
        sidePills_[0]->setChecked(side_->currentIndex() == 0);
        sidePills_[1]->setChecked(side_->currentIndex() == 1);
    }
    if (variantPills_[0] && variantPills_[1]) {
        const QSignalBlocker b0(variantPills_[0]), b1(variantPills_[1]);
        variantPills_[0]->setChecked(variant_->currentIndex() == 0);
        variantPills_[1]->setChecked(variant_->currentIndex() == 1);
    }
    const bool isAttack = actions_->currentData().toInt() >= 0;
    if (modePillHost_) modePillHost_->setVisible(isAttack);
    if (modePills_[0] && modePills_[1]) {
        const QSignalBlocker b0(modePills_[0]), b1(modePills_[1]);
        const bool blocked = mode_->currentData().toInt() == 2;
        modePills_[0]->setChecked(!blocked);
        modePills_[1]->setChecked(blocked);
    }
}

void CombatAnimationEditor::populateMoveList() {
    if (!moveList_ || !actions_) return;
    const QSignalBlocker block(moveList_);
    moveList_->clear();
    const QString query = moveFilter_ ? moveFilter_->text().trimmed() : QString();
    const int currentAction = actions_->currentData().toInt();

    int section = 0;
    bool sectionHeaderAdded = false;
    const QStringList sectionTitles{"Equipped attacks", "Body motions & reactions", "Other catalog attacks"};
    QListWidgetItem *selectedItem = nullptr;

    for (int i = 0; i < actions_->count(); ++i) {
        const auto itemValue = actions_->itemData(i);
        if (!itemValue.isValid()) {
            ++section;
            sectionHeaderAdded = false;
            continue;
        }
        const int action = itemValue.toInt();
        if (section == 2 && !showAllActions_->isChecked() && action != currentAction)
            continue;
        const QString label = actions_->itemText(i);
        const bool isEmptyMotion = section == 1 && emptyMotionActions_.contains(action);
        const bool isUnidentified = section == 1 && label.startsWith("Unidentified animation");
        const bool isIdleVariation = section == 1 && label.startsWith("Idle variation ");
        if ((isEmptyMotion || isUnidentified || isIdleVariation) &&
            (!showRawSlots_ || !showRawSlots_->isChecked()) && action != currentAction)
            continue;
        const QString displayLabel = isEmptyMotion ? label + " (empty)" : label;
        if (!query.isEmpty() && !displayLabel.contains(query, Qt::CaseInsensitive))
            continue;
        if (!sectionHeaderAdded && section < sectionTitles.size()) {
            addSectionHeader(moveList_, sectionTitles[section]);
            sectionHeaderAdded = true;
        }
        auto item = new QListWidgetItem(displayLabel, moveList_);
        if (isEmptyMotion)
            item->setForeground(QColor("#7a6850"));
        item->setData(Qt::UserRole, action);
        if (action == currentAction)
            selectedItem = item;
    }
    if (selectedItem) {
        moveList_->setCurrentItem(selectedItem);
        moveList_->scrollToItem(selectedItem);
    }
}

void CombatAnimationEditor::refreshBodySettings() {
    if (!bodySpeeds_[0] || !bodyEquipmentArt_ || !bodyCopySource_) return;
    const QSignalBlocker s0(bodySpeeds_[0]), s1(bodySpeeds_[1]),
                         eq(bodyEquipmentArt_), cp(bodyCopySource_);
    const int id = classId();
    const auto entry = project_->animationRoutes()->entry(id);
    bodySpeeds_[0]->setValue(entry.speeds[0]);
    bodySpeeds_[1]->setValue(entry.speeds[1]);

    const int prevEquip = entry.equipmentArt;
    bodyEquipmentArt_->clear();
    bodyEquipmentArt_->addItem("Use equipped item", -1);
    for (const auto &record : project_->records(Table::Items))
        if (!project_->contentDeleted("items", record.id))
            bodyEquipmentArt_->addItem(QString("%1 · %2").arg(record.id).arg(record.name.simplified()), record.id);
    bodyEquipmentArt_->setCurrentIndex(std::max(0, bodyEquipmentArt_->findData(prevEquip)));

    const int prevCopy = bodyCopySource_->currentData().toInt();
    bodyCopySource_->clear();
    for (const auto &row : project_->records(Table::Classes))
        if (row.id > 0 && !project_->contentDeleted("classes", row.id))
            bodyCopySource_->addItem(QString("%1 · %2").arg(row.id).arg(row.name.simplified()), row.id);
    bodyCopySource_->setCurrentIndex(std::max(0, bodyCopySource_->findData(prevCopy > 0 ? prevCopy : id)));
}

void CombatAnimationEditor::refresh(bool assigned) {
    if (refreshing_ || !sequence_) return;
    QScopedValueRollback guard(refreshing_, true);
    ending_->hide();
    if (endingFixedLabel_) endingFixedLabel_->show();
    setEditingEnabled(false);
    auto overview = findChild<QPushButton *>("combatAssignmentOverview");
    overview->setEnabled(false);
    formation_->clear();
    assignment_->clear();
    try {
        notice_->clear();
        notice_->hide();
        const int id = classes_->currentIndex() < 0 ? 2 : classId();
        const int previousAction = actions_->currentIndex() < 0 ? -999 : actions_->currentData().toInt();
        const int previousPose = animations_->currentData().toInt();
        // Keep the completion model alive while Qt activates a search result.
        // Rebuild only when the actual class catalog changes (for example after Undo).
        const auto catalog = project_->records(Table::Classes);
        bool changed = false;
        int index = 0;
        for (const auto &row : catalog) {
            if (!row.id || project_->contentDeleted("classes", row.id)) continue;
            if (classes_->itemData(index).toInt() != row.id ||
                classes_->itemText(index) != QString("%1 · %2").arg(row.id).arg(row.name))
                changed = true;
            ++index;
        }
        if (changed || classes_->count() != index) {
            classes_->clear();
            for (const auto &row : catalog)
                if (row.id && !project_->contentDeleted("classes", row.id))
                    classes_->addItem(QString("%1 · %2").arg(row.id).arg(row.name), row.id);
        }
        classes_->setCurrentIndex(std::max(0, classes_->findData(id)));
        actions_->clear();
        const auto names = actionNames(project_);
        const auto record = project_->record(Table::Classes, classId()).bytes;
        const auto base = project_->record(Table::Classes, owner()).bytes;
        QMap<int, QStringList> used;
        const QStringList rows{"Front", "Middle", "Rear"};
        for (int row = 0; row < 3; ++row) {
            int action = u8(record, 55 + row * 2);
            if (action == 255) action = u8(base, 55 + row * 2);
            if (action != 255) used[action] << rows[row];
        }
        for (auto it = used.cbegin(); it != used.cend(); ++it)
            actions_->addItem(names.value(it.key(), QString("Action %1").arg(it.key())) + " · " + it->join(" / "), it.key());
        actions_->insertSeparator(actions_->count());
        for (const auto &motion : combatMotionTypes()) actions_->addItem(motion.name, motion.action);
        actions_->insertSeparator(actions_->count());
        for (auto it = names.cbegin(); it != names.cend(); ++it)
            if (!used.contains(it.key())) actions_->addItem(it.value(), it.key());
        actions_->setCurrentIndex(std::max(0, actions_->findData(previousAction)));

        const int route = flags();
        const auto art = ActorArt::loadBody(project_->rom(), classId(), owner(), route >> 1, route & 1, project_->bodyAnimationData());
        const auto privateData = project_->animationSequences()->find(classId(), route);
        const auto descriptor = privateData ? *privateData : AnimationDescriptor::load(project_->rom(), art.descriptorKey(), project_->combatArtwork()->previewEdits().value(art.descriptorKey()));
        const auto bank = descriptor.poses();

        emptyMotionActions_.clear();
        for (const auto &motion : combatMotionTypes()) {
            bool emptySlot = motion.pose < 0 || motion.pose >= bank.programs().size();
            if (!emptySlot) {
                try {
                    bank.validateEntry(motion.pose);
                    emptySlot = bank.effective(motion.pose).records.isEmpty();
                } catch (const Error &) {
                    emptySlot = true;
                }
            }
            if (emptySlot)
                emptyMotionActions_.insert(motion.action);
        }

        // If the previously selected motion is now hidden & empty (e.g. after switching classes), fall back to first playable row.
        if (actions_->currentData().toInt() < 0 && emptyMotionActions_.contains(actions_->currentData().toInt()) &&
            (!showRawSlots_ || !showRawSlots_->isChecked()) && previousAction == -999) {
            actions_->setCurrentIndex(0);
        }

        populateMoveList();
        syncStagePills();
        refreshBodySettings();

        const int action = actions_->currentData().toInt();
        if (mapClass_ != classId() || mapFlags_ != route) {
            assignments_ = combatAssignments(*project_, classId(), route);
            mapClass_ = classId();
            mapFlags_ = route;
        }
        QStringList summaryRows;
        for (const auto &value : assignments_) {
            const auto row = value.toObject();
            const int formationMode = action < 0 ? 0 : mode_->currentData().toInt();
            if (row["formation"].toArray().isEmpty() || row["mode"].toInt() != formationMode)
                continue;
            summaryRows << QString("%1: %2 (#%3) — seq %4")
                               .arg(formationText(row), row["name"].toString())
                               .arg(row["attack"].toInt())
                               .arg(sequenceText(row));
        }
        formation_->setText(summaryRows.isEmpty() ? "No formation attack assigned"
                                                  : summaryRows.join("\n"));
        overview->setEnabled(true);
        mode_->setEnabled(action >= 0);
        const int active = assignedPose(mode_->currentData().toInt());
        QMap<int, QStringList> labels;
        for (auto it = motions.cbegin(); it != motions.cend(); ++it) labels[it.value()] << motionNames[it.key()];
        if (action >= 0) labels[active] << names.value(action, QString("Action %1").arg(action));
        auto selectors = project_->animationRoutes()->entry(classId()).selectors;
        if (u8(record, 69) != owner() || selectors.isEmpty()) selectors = project_->animationRoutes()->entry(owner()).selectors;
        const auto body = project_->bodyAnimationData();
        QSet<int> combatActions;
        for (auto it = used.cbegin(); it != used.cend(); ++it)
            combatActions.insert(it.key());
        for (int at = 0; at + 3 < selectors.size(); at += 4) {
            const int key = u8(selectors, at);
            combatActions.insert(key);
            for (int mode = 0; mode < 3; ++mode) {
                const int pose = u8(selectors, at + 1 + mode);
                const auto label =
                    "Base selector: " + names.value(key, QString("Action %1").arg(key)) +
                    (mode == 2 ? " (blocked)" : "");
                if (!labels[pose].contains(label)) labels[pose] << label;
            }
        }
        for (const auto &entry : project_->animationOverrides()->entries()) {
            const auto row = entry.toObject();
            if (row["classId"].toInt() == classId())
                combatActions.insert(row["actionId"].toInt());
        }
        for (int key : combatActions) {
            for (int mode = 0; mode < 3; ++mode) {
                const int pose = body->attackSelector(classId(), owner(), key, mode, route);
                const auto label = names.value(key, QString("Action %1").arg(key)) + (mode == 2 ? " (blocked)" : "");
                if (!labels[pose].contains(label)) labels[pose] << label;
            }
        }
        animations_->clear();
        for (int pose = 0; pose < bank.programs().size(); ++pose) {
            if (!labels.contains(pose)) continue;
            try { bank.validateEntry(pose); } catch (const Error &) { continue; }
            auto label = labels[pose].join(", ");
            if (pose == active) label += " — assigned";
            animations_->addItem(QString("%1 - %2").arg(pose).arg(label), pose);
        }
        int selection = animations_->findData(assigned ? active : previousPose);
        if (selection < 0) selection = animations_->findData(active);
        animations_->setCurrentIndex(selection);
        auto summary =
            QString("Assigned sequence %1 has no editable program in this bank.").arg(active);
        QString details =
            "Frame edits affect this class, side and artwork variant. Animations using the same "
            "sequence within this class share frame edits. Replace animation replaces just "
            "the selected animation. Changes are saved with your project.";
        if (action >= 0 && mode_->currentData().toInt() != 2 && assignedPose(0) != assignedPose(1))
            details += " The two normal modes currently differ; importing or assigning an "
                       "animation updates both.";
        if (action >= 0)
            details += " Attack assignment exports require the Expansion Pak patch.";
        assignment_->setText(summary);
        assignment_->setToolTip(details);
        const bool empty = active < 0 || active >= bank.programs().size() || bank.effective(active).records.isEmpty();
        const bool create = empty || (classId() >= ClassData::loadRetail(project_->rom()).entries().size() && !privateData);
        replace_->setProperty("createAnimation", create);
        replace_->setText(create ? "Create animation…" : "Replace animation…");
        replace_->setToolTip("Replace the whole animation with one from another class, Art Library "
                             "or files. Preview before applying.");
        replace_->setEnabled(true);
        if (activeMoveTitle_)
            activeMoveTitle_->setText(actions_->currentText());
        if (activeMoveSource_)
            activeMoveSource_->setText(empty ? "Unused slot — click Create animation… below"
                                             : QString());
        if (frameCardHint_ && selection < 0)
            frameCardHint_->setText("No animation program in this slot yet — click Create animation… below.");
        assign_->setEnabled(selection >= 0 && (active != animations_->currentData().toInt() ||
                                               (action >= 0 && mode_->currentData().toInt() != 2 &&
                                                assignedPose(0) != assignedPose(1))));
        preview();
    } catch (const std::exception &e) {
        notice_->setText(QString::fromUtf8(e.what()));
        notice_->show();
        assign_->setEnabled(false);
        replace_->setEnabled(false);
        setEditingEnabled(false);
    }
}

void CombatAnimationEditor::showAssignments() {
    if (classes_->currentIndex() < 0 || mapClass_ < 0)
        return;
    QDialog dialog(this);
    dialog.setWindowTitle(
        QString("Combat assignments - %1 - %2 - %3")
            .arg(classes_->currentText(), side_->currentText(), variant_->currentText()));
    auto layout = new QVBoxLayout(&dialog);
    auto search = new QLineEdit;
    search->setPlaceholderText("Find an attack, motion, sequence number or import name");
    layout->addWidget(search);
    auto all = new QCheckBox("Include other attacks from the game catalog");
    layout->addWidget(all);
    auto table = new QTableWidget(0, 6);
    table->setObjectName("combatAssignmentTable");
    table->setHorizontalHeaderLabels(
        {"Used by", "Attack or motion", "Mode", "Sequence", "Sprites", "Imported from"});
    table->setEditTriggers(QAbstractItemView::NoEditTriggers);
    table->setSelectionBehavior(QAbstractItemView::SelectRows);
    table->setSelectionMode(QAbstractItemView::SingleSelection);
    table->verticalHeader()->hide();
    layout->addWidget(table);
    auto buttons = new QDialogButtonBox(QDialogButtonBox::Close);
    auto inspect = buttons->addButton("Show in editor", QDialogButtonBox::ActionRole);
    layout->addWidget(buttons);
    connect(buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
    auto populate = [&] {
        table->setRowCount(0);
        for (int section = 0; section < 3; ++section)
            for (const auto &value : assignments_) {
                const auto row = value.toObject();
                const bool attack = row.contains("attack");
                const auto formation = formationText(row);
                if ((formation.isEmpty() ? attack ? 1 : 2 : 0) != section)
                    continue;
                if (attack && !row["classAction"].toBool() && !all->isChecked())
                    continue;
                const int mode = row["mode"].toInt();
                const auto role = !formation.isEmpty() ? formation
                                  : attack             ? QString("No formation row")
                                                       : QString("Motion");
                const QStringList cells{
                    role,
                    row["name"].toString() +
                        (attack ? QString(" (#%1)").arg(row["attack"].toInt()) : ""),
                    attack ? (mode == 2 ? QString("Blocked (2)") : QString("Normal (%1)").arg(mode))
                           : QString(),
                    sequenceText(row),
                    artworkText(row),
                    row["importedFrom"].toString()};
                if (!cells.join(" ").contains(search->text().trimmed(), Qt::CaseInsensitive))
                    continue;
                const int i = table->rowCount();
                table->insertRow(i);
                for (int column = 0; column < cells.size(); ++column) {
                    auto cell = new QTableWidgetItem(cells[column]);
                    cell->setToolTip(row["detail"].toString(cells[column]));
                    if (column == 4 && row["artwork"].toString().contains("ROM")) {
                        QStringList users;
                        for (const auto &name : row["sourceClasses"].toArray())
                            users << name.toString();
                        cell->setToolTip(QString("Source ROM bank %1\n%2")
                                             .arg(row["baseHandle"].toInt())
                                             .arg(users.join(", ")));
                    }
                    if (column == 5 && cells[column].isEmpty())
                        cell->setToolTip("No import name recorded");
                    table->setItem(i, column, cell);
                }
                table->item(i, 0)->setData(Qt::UserRole, row);
            }
        table->resizeColumnsToContents();
        table->horizontalHeader()->setStretchLastSection(true);
        if (table->rowCount())
            table->selectRow(0);
        inspect->setEnabled(table->currentRow() >= 0);
    };
    connect(search, &QLineEdit::textChanged, &dialog, populate);
    connect(all, &QCheckBox::toggled, &dialog, populate);
    connect(inspect, &QPushButton::clicked, &dialog, &QDialog::accept);
    connect(table, &QTableWidget::cellDoubleClicked, &dialog, &QDialog::accept);
    populate();
    dialog.resize(930, 580);
    if (dialog.exec() != QDialog::Accepted || table->currentRow() < 0)
        return;
    const auto row = table->item(table->currentRow(), 0)->data(Qt::UserRole).toJsonObject();
    const int action =
        row.contains("attack") ? row["attack"].toInt() : motions.key(row["motion"].toInt());
    {
        QScopedValueRollback guard(refreshing_, true);
        actions_->setCurrentIndex(actions_->findData(action));
        mode_->setCurrentIndex(mode_->findData(row["mode"].toInt()));
    }
    refresh(true);
}

void CombatAnimationEditor::preview() {
    ending_->hide();
    if (endingFixedLabel_) endingFixedLabel_->show();
    try {
        if (animations_->currentIndex() < 0)
            return;
        notice_->clear();
        notice_->hide();
        const int pose = animations_->currentData().toInt();
        sequence_->setSyncIdleVariations(actions_->currentData().toInt() == -1 && pose == 0 &&
                                         (!showRawSlots_ || !showRawSlots_->isChecked()));
        sequence_->setProperty("animationName", pose == assignedPose(mode_->currentData().toInt())
                                                    ? actions_->currentText()
                                                    : animations_->currentText());
        sequence_->setContext(classId(), flags(), pose);
        if (previewWeapon_ && previewWeapon_->currentData().toInt() != -1) {
            if (auto actorEquip = sequence_->findChild<QComboBox *>("actorEquipment")) {
                const int idx = actorEquip->findData(previewWeapon_->currentData().toInt());
                if (idx >= 0) actorEquip->setCurrentIndex(idx);
            }
        }
        if (const auto loop = combatFrameLoop(*project_, classId(), flags(), pose)) {
            ending_->setCurrentIndex(*loop ? 1 : 0);
            ending_->show();
            if (endingFixedLabel_) endingFixedLabel_->hide();
        }
        setEditingEnabled(true);
        const int active = assignedPose(mode_->currentData().toInt());
        assign_->setEnabled(pose != active ||
                            (actions_->currentData().toInt() >= 0 && mode_->currentData().toInt() != 2 &&
                             assignedPose(0) != assignedPose(1)));
        assign_->setToolTip({});
        const int action = actions_->currentData().toInt();
        QJsonObject info;
        for (const auto &value : assignments_) {
            const auto row = value.toObject();
            if (row["sequence"].toInt() == pose) {
                info = row;
                break;
            }
        }
        if (activeMoveTitle_)
            activeMoveTitle_->setText(actions_->currentText());
        if (activeMoveSource_) {
            const int frameCount =
                sequence_->findChild<QListWidget *>("sequenceFrames")->count();
            QString sourceSummary;
            if (pose != active)
                sourceSummary = QString("Previewing clip %1 (click Apply clip below to save)").arg(pose);
            else if (frameCount == 0)
                sourceSummary = "Unused slot — no frames yet";
            else if (!info["importedFrom"].toString().isEmpty())
                sourceSummary = "Imported from " + info["importedFrom"].toString();
            else if (!info.isEmpty())
                sourceSummary = artworkText(info);
            else
                sourceSummary = "Custom animation";
            activeMoveSource_->setText(sourceSummary);
        }
        QString label =
            pose == active
                ? actions_->currentText()
                : QString("Previewing sequence %1; assigned sequence %2").arg(pose).arg(active);
        label += QString("\nSequence %1 · %2")
                     .arg(info.isEmpty() ? QString::number(pose) : sequenceText(info),
                          info.isEmpty() ? QString("Preview only") : artworkText(info));
        if (!info["importedFrom"].toString().isEmpty())
            label += "\nImported from " + info["importedFrom"].toString();
        if (action >= 0 && mode_->currentData().toInt() != 2 && assignedPose(0) != assignedPose(1))
            label += QString("\nMode 0 uses %1, mode 1 uses %2. Applying a normal assignment "
                             "changes both.")
                         .arg(assignedPose(0))
                         .arg(assignedPose(1));
        assignment_->setText(label);
        const bool linked = owner() == 10 || owner() == 25 || owner() == 123;
        const auto pairs = project_->animationSequences()->groups().value(classId() * 4 + flags()).pairedPoses;
        if (linked && pose >= 50 && pairs.value(pose, -1) < 256) {
            assign_->setEnabled(false);
            assign_->setToolTip("This is a linked companion animation. Assign its primary animation to keep both parts together.");
        } else if (pose > 255 && actions_->currentData().toInt() >= 0) {
            assign_->setEnabled(false);
            assign_->setToolTip("Attack assignments use animation IDs 0–255. This animation can still be previewed and edited.");
        }
    } catch (const std::exception &e) {
        notice_->setText(QString::fromUtf8(e.what()));
        notice_->show();
        assign_->setEnabled(false);
        setEditingEnabled(false);
    }
}
} // namespace lordly
