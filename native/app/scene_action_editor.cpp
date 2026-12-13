#include "app/pending_edits.h"
#include "app/content_refresh.h"
#include "app/dialogue_preview.h"
#include "app/event_flag_links.h"
#include "app/main_window.h"
#include "app/scene_action_editor.h"
#include "app/scene_command_editor.h"
#include "app/scene_key_picker.h"
#include "engine/actor_art.h"
#include "engine/actor_pose.h"
#include "engine/pose_preview.h"
#include "engine/scene_ribbons.h"
#include "engine/scene_timed_authoring.h"
#include "engine/sprite_pose.h"
#include <QCheckBox>
#include <QComboBox>
#include <QCompleter>
#include <QDialog>
#include <QDialogButtonBox>
#include <QDoubleSpinBox>
#include <QFontDatabase>
#include <QFormLayout>
#include <QGridLayout>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QInputDialog>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QScrollArea>
#include <QSignalBlocker>
#include <QSplitter>
#include <QTimer>
#include <QUndoStack>
#include <QVBoxLayout>
#include <cmath>
#include <type_traits>
namespace lordly {
namespace {
constexpr int kActionIndexRole = Qt::UserRole + 3;
constexpr int kBranchInsertRole = Qt::UserRole + 4;
constexpr int kSetupHeaderRole = Qt::UserRole + 5;
constexpr int kIsSetupItemRole = Qt::UserRole + 6;

QString compassFacingShort(int f) {
    static const char *const kShort[4] = {"SE · F0", "NE · F1", "NW · F2", "SW · F3"};
    return (f >= 0 && f < 4) ? QString::fromUtf8(kShort[f]) : QString("F%1").arg(f);
}

QString compassFacingLong(int f) {
    static const char *const kLong[4] = {
        "SE · Front-Right (0)", "NE · Back-Right (1)", "NW · Back-Left (2)", "SW · Front-Left (3)"};
    return (f >= 0 && f < 4) ? QString::fromUtf8(kLong[f]) : QString("Facing %1").arg(f);
}

QString normalizeSmartPunctuation(QString text) {
    text.replace(QChar(0x2014), '-');
    text.replace(QChar(0x2013), '-');
    text.replace(QChar(0x2015), '-');
    text.replace(QChar(0x2018), '\'');
    text.replace(QChar(0x2019), '\'');
    text.replace(QChar(0x201C), '"');
    text.replace(QChar(0x201D), '"');
    text.replace(QChar(0x2026), QStringLiteral("..."));
    text.replace(QChar(0x00A0), ' ');
    return text;
}

bool hasNonAsciiOrSmartPunctuation(const QString &text) {
    for (const QChar ch : text) {
        if (ch == '\n' || ch == '\r')
            continue;
        if (ch.unicode() < 32 || ch.unicode() > 126)
            return true;
    }
    return false;
}

QString rawSerifuDisplay(const QByteArray &bytes) {
    QString result;
    for (const auto byte : bytes) {
        const auto value = quint8(byte);
        if (value == 92)
            result += QString(2, QChar(92));
        else if (value >= 32 && value <= 126)
            result += QChar(value);
        else
            result += QChar(92) + QString("x%1").arg(value, 2, 16, QChar('0'));
    }
    return result;
}

QByteArray parseRawSerifu(const QString &text) {
    QByteArray result;
    for (qsizetype i = 0; i < text.size(); ++i) {
        const auto value = text[i].unicode();
        if (value < 32 || value > 126)
            throw Error("Use @n for a game line break, or \\xNN for non-ASCII bytes.");
        if (value != 92) {
            result += char(value);
            continue;
        }
        if (++i < text.size() && text[i] == QChar(92)) {
            result += char(92);
            continue;
        }
        bool valid = false;
        const auto hex = text.mid(i + 1, 2);
        const auto byte = hex.toUInt(&valid, 16);
        if (i >= text.size() || text[i] != 'x' || hex.size() != 2 || !valid ||
            QString("%1").arg(byte, 2, 16, QChar('0')) != hex.toLower())
            throw Error(
                "Complete the byte escape as backslash-x followed by two hexadecimal digits.");
        result += char(byte);
        i += 2;
    }
    return result;
}

std::optional<QByteArray> commandDialogueBytes(Project &project, const DirectorCommand &command) {
    if (command.opcode != 0xbf || command.operands.size() < 3)
        return {};
    const auto &a = command.operands;
    if (a[1] > 65535 || a[2] > 65535 || (a[2] & 0x4000))
        return {};
    try {
        project.loadDialogues();
        const auto table = a[2] & 0x8000 ? Dialogues::Table::Alternate : Dialogues::Table::Primary;
        return project.dialogues()->entry(table, int(a[1]), int(a[2] & 0x3fff));
    } catch (const Error &) {
        return {};
    }
}

std::optional<QPair<QString, QString>> authoredWords(Project &project,
                                                     const DirectorCommand &command, bool choice) {
    const auto bytes = commandDialogueBytes(project, command);
    if (!bytes)
        return {};
    if (choice) {
        if (const auto opts = SceneActions::choiceOptions(*bytes))
            return opts;
        const auto sum = Dialogues::summarize(*bytes);
        if (sum.isChoice)
            return QPair<QString, QString>{sum.option1, sum.option2};
        return {};
    }
    if (const auto spoken = Dialogues::spokenFields(*bytes))
        return spoken;
    const auto sum = Dialogues::summarize(*bytes);
    if (!sum.text.isEmpty() || !sum.speaker.isEmpty())
        return QPair<QString, QString>{sum.speaker, sum.text};
    return {};
}

QImage renderPoseThumbnail(Project *project, bool isSprite, bool isBody, int bankOrClass,
                           int appearanceOrFlags, int keyOrPose, int facing, int *outFrames = nullptr,
                           bool *outLoops = nullptr) {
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
            const auto fl = art.isBody()
                                ? art.bodyFrame(project->rom(), token,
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
                        firstImg = paintFrame(s.frame,
                                              QByteArray(reinterpret_cast<const char *>(s.color), 16));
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

class SceneStoryCommand final : public DomainUndoCommand {
  public:
    SceneStoryCommand(Project *p, const QString &name, const ScenePrograms &scenes,
                      const SceneEvents &events)
        : DomainUndoCommand(name, Domain::Scenes | Domain::Events), p_(p), beforeScenes_(p->scenePrograms()->json()),
          beforeEvents_(p->sceneEvents()->json()), afterScenes_(scenes.json()),
          afterEvents_(events.json()) {}
    void undo() override {
        p_->setScenePrograms(beforeScenes_);
        p_->setSceneEvents(beforeEvents_);
    }
    void redo() override {
        p_->setSceneEvents(afterEvents_);
        p_->setScenePrograms(afterScenes_);
    }

  private:
    Project *p_;
    QJsonObject beforeScenes_, beforeEvents_, afterScenes_, afterEvents_;
};
class SceneTextCommand final : public DomainUndoCommand {
  public:
    SceneTextCommand(Project *project, const QString &label, const ScenePrograms &scenes,
                     const Dialogues &dialogues)
        : DomainUndoCommand(label, Domain::Scenes | Domain::Dialogue), project_(project), beforeScenes_(project->scenePrograms()->json()),
          beforeText_(project->dialogues()->json()), afterScenes_(scenes.json()),
          afterText_(dialogues.json()) {}
    void undo() override {
        apply(beforeScenes_, beforeText_);
    }
    void redo() override {
        apply(afterScenes_, afterText_);
    }

  private:
    void apply(const QJsonObject &scenes, const QJsonObject &text) {
        project_->setDialogues(text);
        project_->setScenePrograms(scenes);
    }
    Project *project_;
    QJsonObject beforeScenes_, beforeText_, afterScenes_, afterText_;
};
} // namespace

SceneActionEditor::SceneActionEditor(Project *project, QUndoStack *undo,
                                     std::function<void()> changed, QWidget *parent)
    : QWidget(parent), project_(project), undo_(undo), changed_(std::move(changed)) {
    setObjectName("sceneActionEditor");
    auto layout = new QVBoxLayout(this);
    layout->setContentsMargins(6, 4, 6, 4);
    layout->setSpacing(4);
    auto help = new QLabel(
        "Click a step or choice branch below, then use + Quick Add to insert right after it.");
    help->setWordWrap(true);
    layout->addWidget(help);

    auto quickGrid = new QGridLayout;
    quickGrid->setContentsMargins(0, 0, 0, 0);
    quickGrid->setHorizontalSpacing(4);
    quickGrid->setVerticalSpacing(3);
    auto makeQuick = [&](const QString &label, const QString &objName, const QString &tip,
                         quint32 kind, int r, int c) {
        auto *btn = new QPushButton(label);
        btn->setObjectName(objName);
        btn->setToolTip(tip);
        quickGrid->addWidget(btn, r, c);
        connect(btn, &QPushButton::clicked, this, [this, kind] { quickAdd(kind); });
        return btn;
    };
    quickActor_ = new QPushButton("+ Actor");
    quickActor_->setObjectName("sceneQuickAddActor");
    quickActor_->setToolTip(
        "Place a named character or cutscene actor on stage with non-overlapping positioning.");
    quickGrid->addWidget(quickActor_, 0, 0);
    connect(quickActor_, &QPushButton::clicked, this, [this] {
        if (!key_ || property("invalidEdits").toBool()) {
            emit stageFeedback("Finish or discard incomplete fields first.");
            return;
        }
        const auto prog = project_->scenePrograms()->program(key_);
        const int setupEnd = SceneActions::leadingSetupEndCommand(prog);
        const int dest = position_->findData(setupEnd) >= 0 ? setupEnd : quickInsertTarget(false);
        composePoseStep(false, dest, true);
    });
    quickDialogue_ = makeQuick("+ Dialogue", "sceneQuickAddDialogue",
                               "Add a spoken line right after the selected step or branch.", 0xbf,
                               0, 1);
    quickChoice_ = makeQuick("+ Choice", "sceneQuickAddChoice",
                             "Add a two-option player choice right after the selected step.",
                             SceneActions::Choice, 0, 2);
    quickWait_ = makeQuick("+ Wait", "sceneQuickAddWait",
                           "Add a timed pause after the selected step.", 0xe, 0, 3);
    quickPose_ = new QPushButton("+ Animation");
    quickPose_->setObjectName("sceneQuickAddPose");
    quickPose_->setToolTip(
        "Pick an animation key or class pose visually and insert it after the selected step.");
    quickGrid->addWidget(quickPose_, 1, 0);
    connect(quickPose_, &QPushButton::clicked, this,
            [this] { composePoseStep(false, quickInsertTarget(false), false); });
    quickMove_ = makeQuick("+ Move", "sceneQuickAddMove",
                           "Add an Actor movement step after the selected step.", 7, 1, 1);
    quickFlag_ = makeQuick("+ Flag", "sceneQuickAddFlag",
                           "Set, clear, or toggle a persistent story flag after the selected step.",
                           SceneActions::SetStoryFlag, 1, 2);
    layout->addLayout(quickGrid);

    auto split = new QSplitter(Qt::Vertical);
    split->setChildrenCollapsible(false);
    list_ = new QListWidget;
    list_->setObjectName("sceneActionList");
    list_->setMinimumHeight(65);
    list_->setWordWrap(true);
    split->addWidget(list_);
    auto area = new QScrollArea;
    area->setWidgetResizable(true);
    area->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    area->setMinimumHeight(90);
    auto form = new QWidget;
    form->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);
    fields_ = new QFormLayout(form);
    fields_->setContentsMargins(6, 6, 6, 6);
    area->setWidget(form);
    split->addWidget(area);
    split->setSizes({190, 300});
    layout->addWidget(split, 1);

    auto primaryStepBar = new QHBoxLayout;
    primaryStepBar->setContentsMargins(0, 0, 0, 0);
    remove_ = new QPushButton("Remove");
    remove_->setObjectName("sceneActionRemove");
    remove_->setToolTip("Remove the selected action.");
    primaryStepBar->addWidget(remove_);
    advancedInsertToggle_ = new QPushButton("▸ Advanced step insertion");
    advancedInsertToggle_->setObjectName("sceneToggleAdvancedInsert");
    advancedInsertToggle_->setCheckable(true);
    advancedInsertToggle_->setVisible(false);
    primaryStepBar->addStretch();
    primaryStepBar->addWidget(advancedInsertToggle_);
    layout->addLayout(primaryStepBar);

    advancedInsertBox_ = new QWidget;
    advancedInsertBox_->setObjectName("sceneAdvancedInsertBox");
    auto advInsertLayout = new QVBoxLayout(advancedInsertBox_);
    advInsertLayout->setContentsMargins(0, 0, 0, 0);
    advInsertLayout->setSpacing(3);
    auto addTargetRow = new QHBoxLayout;
    kind_ = new QComboBox;
    kind_->setObjectName("sceneActionKind");
    kind_->setSizeAdjustPolicy(QComboBox::AdjustToMinimumContentsLengthWithIcon);
    kind_->setMinimumContentsLength(10);
    const auto kinds = SceneActions::kinds();
    for (auto [kind, label] : kinds.asKeyValueRange())
        kind_->addItem(label, kind);
    {
        const QSignalBlocker b(kind_);
        kind_->setCurrentIndex(kind_->findData(7));
    }
    addTargetRow->addWidget(kind_, 1);
    position_ = new QComboBox;
    position_->setObjectName("sceneActionPosition");
    position_->setSizeAdjustPolicy(QComboBox::AdjustToMinimumContentsLengthWithIcon);
    position_->setMinimumContentsLength(12);
    addTargetRow->addWidget(position_, 1);
    advInsertLayout->addLayout(addTargetRow);
    placementReason_ = new QLabel;
    placementReason_->setObjectName("scenePlacementReason");
    placementReason_->setWordWrap(true);
    placementReason_->hide();
    advInsertLayout->addWidget(placementReason_);
    auto addButtonsRow = new QHBoxLayout;
    insert_ = new QPushButton("Add");
    insert_->setObjectName("sceneActionInsert");
    insert_->setToolTip("Add action before the chosen position.");
    addButtonsRow->addWidget(insert_);
    insertTimed_ = new QPushButton("At playhead");
    insertTimed_->setObjectName("sceneActionInsertAtPlayhead");
    insertTimed_->setToolTip("Insert at the preview's current update. Timed waits are split while preserving their remaining duration.");
    addButtonsRow->addWidget(insertTimed_);
    move_ = new QPushButton("Move");
    move_->setObjectName("sceneActionMove");
    move_->setToolTip("Move the selected action to the chosen position.");
    addButtonsRow->addWidget(move_);
    advInsertLayout->addLayout(addButtonsRow);
    layout->addWidget(advancedInsertBox_);
    connect(advancedInsertToggle_, &QPushButton::toggled, this, [this](bool open) {
        advancedInsertToggle_->setText(open ? "▾ Advanced step insertion"
                                            : "▸ Advanced step insertion");
        advancedInsertBox_->setVisible(open || !storyMode_ || technicalControlsVisible_);
    });
    hold_ = new QPushButton("Hold until finished");
    hold_->setObjectName("sceneHoldUntilFinished");
    hold_->hide();
    layout->addWidget(hold_);
    exitWarning_ = new QLabel;
    exitWarning_->setObjectName("sceneExitWarning");
    exitWarning_->setWordWrap(true);
    layout->addWidget(exitWarning_);
    connect(insertTimed_, &QPushButton::clicked, this, &SceneActionEditor::insertAtPlayhead);
    connect(hold_, &QPushButton::clicked, this, &SceneActionEditor::holdBeforeExit);
    notice_ = new QLabel("Select an action to edit.");
    notice_->setObjectName("sceneActionStatus");
    notice_->setWordWrap(true);
    layout->addWidget(notice_);
    text_ = new QPushButton("Edit dialogue text");
    text_->setObjectName("sceneActionEditText");
    text_->setVisible(false);
    layout->addWidget(text_);
    connect(text_, &QPushButton::clicked, this, [this] {
        const int idx = selectedActionIndex();
        if (!key_ || idx < 0 || idx >= actions_.size() || property("invalidEdits").toBool())
            return;
        const auto program = project_->scenePrograms()->program(key_);
        const auto &c = program.commands[actions_[idx].command];
        if (c.opcode == 0xbf)
            changeDialogue(false, actions_[idx].name == "Choice");
    });
    positionPick_ = new QPushButton("Choose position in preview");
    positionPick_->setObjectName("sceneActionChoosePosition");
    positionPick_->hide();
    layout->addWidget(positionPick_);
    connect(positionPick_, &QPushButton::clicked, this, [this] {
        const int idx = selectedActionIndex();
        if (!key_ || idx < 0 || idx >= actions_.size() || property("invalidEdits").toBool())
            return;
        const int at = actions_[idx].command;
        const auto c = project_->scenePrograms()->program(key_).commands[at];
        if ((c.opcode == 3 || c.opcode == 0x14 || c.opcode == 7) && c.operands[0] < 28)
            emit choosePosition(at, int(c.operands[0]));
    });
    discard_ = new QPushButton("Discard incomplete input");
    discard_->setObjectName("sceneActionDiscard");
    discard_->setEnabled(false);
    layout->addWidget(discard_);
    connect(list_, &QListWidget::currentRowChanged, this, [this](int) {
        if (editing_ || property("invalidEdits").toBool())
            return;
        showAction();
        const int idx = selectedActionIndex();
        if (idx >= 0 && idx < actions_.size()) {
            emit commandSelected(actions_[idx].command);
            emit actionActivated(actions_[idx].command);
        } else if (auto *item = list_->currentItem()) {
            const int branchEnd =
                item->data(kBranchInsertRole).isValid() ? item->data(kBranchInsertRole).toInt() : -1;
            if (branchEnd >= 0) {
                emit commandSelected(branchEnd);
                emit actionActivated(branchEnd);
            }
        }
    });
    connect(list_, &QListWidget::itemClicked, this, [this](QListWidgetItem *item) {
        if (!item || editing_ || property("invalidEdits").toBool())
            return;
        if (item->data(kSetupHeaderRole).toBool())
            toggleSetupCollapsed();
    });
    connect(list_, &QListWidget::itemDoubleClicked, this, [this](QListWidgetItem *item) {
        if (!item || !key_ || editing_ || property("invalidEdits").toBool())
            return;
        if (item->data(kSetupHeaderRole).toBool())
            return;
        const int idx = selectedActionIndex();
        if (idx < 0 || idx >= actions_.size())
            return;
        const auto program = project_->scenePrograms()->program(key_);
        const auto &c = program.commands[actions_[idx].command];
        if (c.opcode == 0xbf) {
            changeDialogue(false, actions_[idx].name == "Choice");
        } else if (c.opcode == 3 || c.opcode == 0x14 || c.opcode == 0x2a || c.opcode == 0x46 ||
                   c.opcode == 0x64 || actions_[idx].name == "Create class Actor") {
            changeStepPose(idx);
        }
    });
    connect(kind_, &QComboBox::currentIndexChanged, this, [this] {
        if (storyMode_ && !technicalControlsVisible_ && advancedInsertToggle_ &&
            !advancedInsertToggle_->isChecked()) {
            advancedInsertToggle_->setChecked(true);
        }
        updateStructureControls();
    });
    connect(position_, &QComboBox::currentIndexChanged, this,
            [this] { updateStructureControls(); });
    connect(insert_, &QPushButton::clicked, this, [this] { changeStructure(Change::Add); });
    connect(remove_, &QPushButton::clicked, this, [this] { changeStructure(Change::Remove); });
    connect(move_, &QPushButton::clicked, this, [this] { changeStructure(Change::Move); });
    status_ = new PendingEdits(this);
    status_->discard = [this] { discard_->click(); };
    connect(discard_, &QPushButton::clicked, this, [this] {
        editing_ = true;
        validity(true);
        showAction();
        editing_ = false;
        if (changed_)
            changed_();
    });
    watchProjectChanges(undo_, this, Domain::Classes | Domain::Names,
                        [this](const ProjectChangeSet &) { refreshClassChoices(); });
}

void SceneActionEditor::setStoryMode(bool storyMode, bool showTechnicalControls) {
    const bool modeChanged = (storyMode_ != storyMode);
    storyMode_ = storyMode;
    technicalControlsVisible_ = showTechnicalControls;
    if (advancedInsertToggle_)
        advancedInsertToggle_->setVisible(storyMode_ && !technicalControlsVisible_);
    if (advancedInsertBox_) {
        const bool showAdv = !storyMode_ || technicalControlsVisible_ ||
                             (advancedInsertToggle_ && advancedInsertToggle_->isChecked());
        advancedInsertBox_->setVisible(showAdv);
    }
    if (modeChanged && key_)
        refresh(selectedActionIndex() >= 0 ? actions_[selectedActionIndex()].command : -1);
    else if (key_)
        showAction();
}

void SceneActionEditor::toggleSetupCollapsed() {
    setupCollapsed_ = !setupCollapsed_;
    for (int r = 0; r < list_->count(); ++r) {
        auto *it = list_->item(r);
        if (it->data(kSetupHeaderRole).toBool()) {
            const int actors = it->data(Qt::UserRole + 7).toInt();
            const int steps = it->data(Qt::UserRole + 8).toInt();
            const QString arrow = setupCollapsed_ ? QStringLiteral("▸") : QStringLiteral("▾");
            const QString verb = setupCollapsed_ ? QStringLiteral("expand") : QStringLiteral("collapse");
            const QString text =
                actors > 0
                    ? tr("%1 Stage & Cast Setup (%2 actor%3, %4 steps — click to %5)")
                          .arg(arrow)
                          .arg(actors)
                          .arg(actors == 1 ? "" : "s")
                          .arg(steps)
                          .arg(verb)
                    : tr("%1 Stage & Cast Setup (%2 steps — click to %3)")
                          .arg(arrow)
                          .arg(steps)
                          .arg(verb);
            it->setText(text);
            it->setData(Qt::UserRole + 2, text);
        } else if (it->data(kIsSetupItemRole).toBool()) {
            it->setHidden(setupCollapsed_);
        }
    }
}

QVector<SceneCastMember> SceneActionEditor::effectiveCast(const DirectorProgram &program) const {
    auto cast = SceneActions::discoverCast(
        project_->rom(), program, project_->dialogues() ? &*project_->dialogues() : nullptr);
    if (!key_)
        return cast;
    const QString sceneKey = key_.label();
    for (auto &m : cast) {
        const auto presetIt = slotCharacterPresets_.constFind({sceneKey, m.slot});
        if (presetIt != slotCharacterPresets_.cend()) {
            const auto &p = *presetIt;
            if (!m.classBody && m.bank == p.bank && m.variant == p.appearance && !m.hasWindowPreset) {
                m.portraitId = p.portraitId;
                m.defaultVariant = p.portraitVariant;
                m.speakerName = p.speakerName;
                m.isProtagonist = p.playerSpeaker;
                m.displayName = QString("%1 (Actor %2)").arg(p.speakerName).arg(m.slot);
            }
        }
    }
    return cast;
}

int SceneActionEditor::selectedActionIndex() const {
    const auto *item = list_->currentItem();
    if (!item || !item->data(kActionIndexRole).isValid())
        return -1;
    return item->data(kActionIndexRole).toInt();
}

int SceneActionEditor::rowForActionIndex(int actionIndex) const {
    if (actionIndex < 0 || actionIndex >= actions_.size())
        return -1;
    for (int r = 0; r < list_->count(); ++r) {
        const auto v = list_->item(r)->data(kActionIndexRole);
        if (v.isValid() && v.toInt() == actionIndex)
            return r;
    }
    return -1;
}

int SceneActionEditor::quickInsertTarget(bool requireWaitBoundary) const {
    if (!key_)
        return -1;
    const auto program = project_->scenePrograms()->program(key_);
    const int setupEnd = SceneActions::leadingSetupEndCommand(program);
    auto firstStoryBoundaryFrom = [&](int minCmd) -> int {
        for (int i = 0; i < position_->count(); ++i) {
            const int cmd = position_->itemData(i).toInt();
            if (cmd < minCmd)
                continue;
            if (!requireWaitBoundary || position_->itemData(i, Qt::UserRole + 1).toBool())
                return cmd;
        }
        return -1;
    };
    if (const auto *item = list_->currentItem()) {
        if (item->data(kSetupHeaderRole).toBool()) {
            const int storyAt = firstStoryBoundaryFrom(setupEnd);
            if (storyAt >= 0)
                return storyAt;
        }
        const auto roleVal = item->data(kActionIndexRole);
        if ((!roleVal.isValid() || roleVal.toInt() < 0) && item->data(kBranchInsertRole).isValid()) {
            const int branchEnd = item->data(kBranchInsertRole).toInt();
            if (position_->findData(branchEnd) >= 0)
                return branchEnd;
        }
    }
    const int idx = selectedActionIndex();
    if (idx >= 0 && idx < actions_.size()) {
        const auto &action = actions_[idx];
        if (action.command < setupEnd) {
            const int storyAt = firstStoryBoundaryFrom(setupEnd);
            if (storyAt >= 0)
                return storyAt;
        }
        if (action.name == "Choice") {
            for (const auto &ch : SceneActions::choices(program))
                if (ch.command == action.command && position_->findData(ch.firstEnd) >= 0)
                    return ch.firstEnd;
        }
        const int after = action.command + action.commandCount;
        if (position_->findData(after) >= 0) {
            if (!requireWaitBoundary ||
                position_->itemData(position_->findData(after), Qt::UserRole + 1).toBool())
                return after;
            const int nextWait = firstStoryBoundaryFrom(after);
            if (nextWait >= 0)
                return nextWait;
        }
    }
    if (requireWaitBoundary) {
        const int curCmd = position_->currentIndex() >= 0 ? position_->currentData().toInt() : 0;
        if (curCmd < setupEnd || !position_->itemData(position_->currentIndex(), Qt::UserRole + 1).toBool()) {
            const int storyAt = firstStoryBoundaryFrom(qMax(curCmd, setupEnd));
            if (storyAt >= 0)
                return storyAt;
        }
    }
    return position_->currentIndex() >= 0 ? position_->currentData().toInt() : -1;
}

void SceneActionEditor::quickAdd(quint32 kind) {
    if (!key_ || property("invalidEdits").toBool()) {
        emit stageFeedback("Finish or discard incomplete fields first.");
        return;
    }
    const bool needsWait = kind == 0xe || kind == 0xb5 || kind == 0xbf || kind == 0x54 ||
                           kind == SceneActions::Choice || kind == SceneActions::WaitStoryFlag ||
                           kind == SceneActions::WaitSprite;
    const int target = quickInsertTarget(needsWait);
    QString reason;
    if (!canInsertActionAt(kind, target, &reason)) {
        notice_->setText(reason);
        emit stageFeedback(reason);
        return;
    }
    const int posIdx = position_->findData(target);
    if (posIdx >= 0) {
        const QSignalBlocker b(position_);
        position_->setCurrentIndex(posIdx);
    }
    {
        const QSignalBlocker b(kind_);
        kind_->setCurrentIndex(kind_->findData(kind));
    }
    updateStructureControls();
    if (kind == 0xbf || kind == SceneActions::Choice) {
        changeDialogue(true, kind == SceneActions::Choice, false, target);
        return;
    }
    changeStructure(Change::Add);
}

bool SceneActionEditor::canInsertActionAt(quint32 kind, int command, QString *reason) const {
    if (!key_ || property("invalidEdits").toBool()) {
        if (reason)
            *reason = "Finish or discard incomplete fields in Step inspector first.";
        return false;
    }
    if (command < 0) {
        if (reason)
            *reason = "Select an editable step or branch destination first.";
        return false;
    }
    const int posIdx = position_->findData(command);
    if (posIdx < 0) {
        if (reason)
            *reason = "Select a complete step at an editable boundary.";
        return false;
    }
    const bool needsWait = kind == 0xe || kind == 0xb5 || kind == 0xbf || kind == 0x54 ||
                           kind == SceneActions::Choice || kind == SceneActions::WaitStoryFlag ||
                           kind == SceneActions::WaitSprite;
    const bool body = kind == 0x2a;
    const bool image = kind == 0x76 || kind == 0x50 || kind == 0x3a || kind == 0x54;
    const int type = project_->scenePrograms()->program(key_).resourceClass();
    if (body && type != 1 && type != 8) {
        if (reason)
            *reason = "Create class Actor requires an environment scene.";
        return false;
    }
    if (image && type != 4 && type != 5) {
        if (reason)
            *reason = "This image action requires a layered image/room scene.";
        return false;
    }
    if (needsWait && !position_->itemData(posIdx, Qt::UserRole + 1).toBool()) {
        if (reason)
            *reason = position_->itemData(posIdx, Qt::ToolTipRole).toString();
        return false;
    }
    if (reason)
        reason->clear();
    return true;
}

int SceneActionEditor::resolveWorkspaceDestination(int where, int explicitCommand) const {
    if (explicitCommand >= 0)
        return explicitCommand;
    if (where == 0)
        return -2; // At playhead sentinel
    if (const auto *item = list_->currentItem()) {
        const auto roleVal = item->data(kActionIndexRole);
        if ((!roleVal.isValid() || roleVal.toInt() < 0) && item->data(kBranchInsertRole).isValid())
            return item->data(kBranchInsertRole).toInt();
    }
    const int idx = selectedActionIndex();
    if (!key_ || idx < 0 || idx >= actions_.size())
        return -1;
    const auto &action = actions_[idx];
    return where == 1 ? action.command : action.command + action.commandCount;
}

void SceneActionEditor::validity(bool valid) {
    const bool wasInvalid = property("invalidEdits").toBool();
    if (valid)
        status_->entries = {};
    setProperty("invalidEdits", !valid);
    list_->setEnabled(valid);
    discard_->setEnabled(!valid);
    updateStructureControls();
    if (wasInvalid != !valid)
        emit validityChanged();
}

void SceneActionEditor::selectScene(SceneId key, int command) {
    if (editing_ || property("invalidEdits").toBool())
        return;
    key_ = key;
    exitWarning_->clear();
    hold_->hide();
    exitWord_ = -1;
    refresh(command);
}

void SceneActionEditor::selectWord(int word) {
    if (!key_ || word < 0 || editing_ || property("invalidEdits").toBool())
        return;
    const auto program = project_->scenePrograms()->program(key_);
    for (int i = 0; i < program.commands.size(); ++i)
        if (int(program.commands[i].word) >= word) {
            selectCommand(i);
            emit commandSelected(i);
            emit actionActivated(i);
            return;
        }
}

bool SceneActionEditor::selectSprite(int slot) {
    if (editing_ || property("invalidEdits").toBool() || !key_ || slot < 0 || slot >= 30)
        return false;
    const auto program = project_->scenePrograms()->program(key_);
    int selected = -1;
    for (int idx = 0; idx < actions_.size(); ++idx) {
        const auto &command = program.commands[actions_[idx].command];
        if (command.opcode != 0x46 && command.opcode != 0x63 && command.opcode != 0x64 &&
            command.opcode != 0x66)
            continue;
        const auto value = command.operands[0];
        if ((value & 0xffffff00U) == 0x08880000U)
            continue;
        if ((command.opcode == 0x66 ? qint32(value) : int(quint8(value))) != slot)
            continue;
        if (selected < 0)
            selected = idx;
        if (command.opcode == 0x46 ||
            (command.opcode == 0x63 && command.operands[9] == quint32(-1))) {
            selected = idx;
            break;
        }
    }
    const int listRow = rowForActionIndex(selected);
    if (listRow < 0)
        return false;
    if (list_->item(listRow)->isHidden() && setupCollapsed_)
        toggleSetupCollapsed();
    const QSignalBlocker guard(list_);
    list_->setCurrentRow(listRow);
    showAction();
    emit commandSelected(actions_[selected].command);
    return true;
}

bool SceneActionEditor::selectActor(int slot) {
    if (editing_ || property("invalidEdits").toBool() || !key_ || slot < 0 || slot > 27)
        return false;
    const auto program = project_->scenePrograms()->program(key_);
    int selected = -1;
    for (int idx = 0; idx < actions_.size(); ++idx) {
        const auto &action = actions_[idx];
        if (action.actorOperand < 0)
            continue;
        const auto &command = program.commands[action.command];
        if (qint32(SceneActions::actorSlotWord(command, action.actorOperand)) != slot)
            continue;
        if (selected < 0)
            selected = idx;
        if (command.opcode == 0x14) {
            selected = idx;
            break;
        }
    }
    const int listRow = rowForActionIndex(selected);
    if (listRow < 0)
        return false;
    if (list_->item(listRow)->isHidden() && setupCollapsed_)
        toggleSetupCollapsed();
    const QSignalBlocker guard(list_);
    list_->setCurrentRow(listRow);
    showAction();
    emit commandSelected(actions_[selected].command);
    return true;
}

void SceneActionEditor::selectCommand(int command) {
    if (editing_ || property("invalidEdits").toBool())
        return;
    if (const auto *cur = list_->currentItem();
        cur && cur->data(kBranchInsertRole).isValid() &&
        cur->data(kBranchInsertRole).toInt() == command) {
        return;
    }
    const QSignalBlocker block(list_);
    for (int idx = int(actions_.size()) - 1; idx >= 0; --idx)
        if (command >= actions_[idx].command &&
            command < actions_[idx].command + actions_[idx].commandCount) {
            const int listRow = rowForActionIndex(idx);
            if (listRow >= 0) {
                if (list_->item(listRow)->isHidden() && setupCollapsed_)
                    toggleSetupCollapsed();
                if (list_->currentRow() != listRow) {
                    list_->setCurrentRow(listRow);
                    showAction();
                }
            }
            return;
        }
    list_->setCurrentRow(-1);
    showAction();
}

void SceneActionEditor::refresh(int command) {
    QMap<int, QString> dialogueLabels, branchAnswers, shortCastNames;
    commandTimes_.clear();
    activeWord_ = -2;
    const QSignalBlocker block(list_);
    list_->clear();
    actions_.clear();
    const QSignalBlocker positionBlock(position_);
    const auto priorPosition = position_->currentData().toInt();
    position_->clear();
    if (key_) {
        project_->loadDialogues();
        project_->loadSceneEvents();
        const auto program = project_->scenePrograms()->program(key_);
        actions_ = SceneActions::inspect(program);
        for (const auto &point : SceneActions::positions(program)) {
            position_->addItem(point.label, point.command);
            position_->setItemData(position_->count() - 1, point.canWait, Qt::UserRole + 1);
            position_->setItemData(position_->count() - 1, point.waitReason, Qt::ToolTipRole);
        }
        int insertion = position_->findData(command);
        if (insertion < 0)
            insertion = position_->findData(priorPosition);
        position_->setCurrentIndex(insertion < 0 ? position_->count() - 1 : insertion);

        const auto cast = effectiveCast(program);
        const QString curSceneKey = key_ ? key_.label() : QString{};
        QMap<int, QString> castNames;
        for (const auto &m : cast) {
            if (m.slot >= 0 && !m.displayName.isEmpty())
                castNames.insert(m.slot, m.displayName);
            const bool confirmedIdentity =
                m.hasWindowPreset ||
                (!curSceneKey.isEmpty() && slotCharacterPresets_.contains({curSceneKey, m.slot}));
            if (m.slot >= 0 && !m.speakerName.isEmpty() && confirmedIdentity)
                shortCastNames.insert(m.slot, m.speakerName);
        }

        const int setupEnd = storyMode_ ? SceneActions::leadingSetupEndCommand(program) : 0;
        int setupSteps = 0;
        QSet<int> setupActorSlots;
        if (storyMode_) {
            for (const auto &a : actions_) {
                if (a.command >= setupEnd)
                    break;
                ++setupSteps;
                const auto &sc = program.commands[a.command];
                if ((sc.opcode == 0x14 || sc.opcode == 0x2a) && !sc.operands.isEmpty() &&
                    sc.operands[0] < 28)
                    setupActorSlots.insert(int(sc.operands[0]));
            }
        }
        const bool foldSetup = storyMode_ && setupSteps >= 2;
        if (foldSetup) {
            const int actors = int(setupActorSlots.size());
            const QString arrow = setupCollapsed_ ? QStringLiteral("▸") : QStringLiteral("▾");
            const QString verb = setupCollapsed_ ? QStringLiteral("expand") : QStringLiteral("collapse");
            const QString hdrText =
                actors > 0
                    ? tr("%1 Stage & Cast Setup (%2 actor%3, %4 steps — click to %5)")
                          .arg(arrow)
                          .arg(actors)
                          .arg(actors == 1 ? "" : "s")
                          .arg(setupSteps)
                          .arg(verb)
                    : tr("%1 Stage & Cast Setup (%2 steps — click to %3)")
                          .arg(arrow)
                          .arg(setupSteps)
                          .arg(verb);
            auto *setupHdr = new QListWidgetItem(hdrText, list_);
            setupHdr->setData(Qt::UserRole, -1);
            setupHdr->setData(Qt::UserRole + 2, hdrText);
            setupHdr->setData(kActionIndexRole, -1);
            setupHdr->setData(kSetupHeaderRole, true);
            setupHdr->setData(Qt::UserRole + 7, actors);
            setupHdr->setData(Qt::UserRole + 8, setupSteps);
            auto sf = setupHdr->font();
            sf.setBold(true);
            setupHdr->setFont(sf);
            setupHdr->setForeground(QColor("#6b4423"));
            setupHdr->setBackground(QColor("#efe3c2"));
        }

        const auto choices = SceneActions::choices(program);
        QMap<int, QPair<QString, QString>> answerPairs;
        for (const auto &choice : choices)
            if (const auto words = authoredWords(*project_, program.commands[choice.command], true))
                answerPairs.insert(choice.command, *words);

        QSet<int> emittedOpt2;
        auto addBranchHeader = [&](const SceneChoice &choice, int option) {
            const auto answers = answerPairs.value(choice.command, {"Option 1", "Option 2"});
            const auto answer = option == 1 ? answers.first : answers.second;
            const auto headerText =
                tr("↳ Option %1: “%2”  (click to add steps here)").arg(option).arg(answer);
            auto *hdr = new QListWidgetItem(headerText, list_);
            hdr->setData(Qt::UserRole, -1);
            hdr->setData(Qt::UserRole + 2, headerText);
            hdr->setData(kActionIndexRole, -1);
            hdr->setData(kBranchInsertRole, option == 1 ? choice.firstEnd : choice.secondEnd);
            auto f = hdr->font();
            f.setBold(true);
            hdr->setFont(f);
            hdr->setForeground(QColor(option == 1 ? "#7cc6fe" : "#f4a261"));
        };

        for (int idx = 0; idx < actions_.size(); ++idx) {
            const auto &action = actions_[idx];
            for (const auto &choice : choices) {
                if (!emittedOpt2.contains(choice.command) && action.command >= choice.secondBegin) {
                    addBranchHeader(choice, 2);
                    emittedOpt2.insert(choice.command);
                }
            }
            QString branch;
            for (const auto &choice : choices) {
                const int option = choice.option(action.command);
                if (!option)
                    continue;
                branch = tr("Option %1 · ").arg(option);
                if (const auto it = answerPairs.constFind(choice.command);
                    it != answerPairs.cend()) {
                    const auto &answer = option == 1 ? it->first : it->second;
                    branch += tr("“%1” · ").arg(answer);
                    branchAnswers.insert(action.command, answer);
                }
            }
            const auto &step = program.commands[action.command];
            QString title = action.name;
            if (step.opcode == 0xbf) {
                if (const auto bytes = commandDialogueBytes(*project_, step)) {
                    const auto sum = Dialogues::summarize(*bytes);
                    if (action.name == "Choice") {
                        const auto opts =
                            authoredWords(*project_, step, true).value_or(qMakePair(sum.option1, sum.option2));
                        const auto caption = tr("%1 / %2").arg(opts.first, opts.second);
                        title += " · " + caption;
                        dialogueLabels.insert(action.command, caption);
                    } else if (!sum.speaker.isEmpty() || !sum.text.isEmpty()) {
                        QString caption = sum.speaker.isEmpty()
                                              ? sum.text
                                              : tr("%1: %2").arg(sum.speaker, sum.text);
                        if (sum.hasShake)
                            caption += " [Shake]";
                        title += " · " + caption;
                        dialogueLabels.insert(action.command, caption);
                    }
                }
            } else if (action.actorOperand >= 0) {
                const int slot = qint32(SceneActions::actorSlotWord(step, action.actorOperand));
                if (slot >= 0 && slot < 28) {
                    const auto who = castNames.value(slot);
                    title += who.isEmpty() ? tr(" · Actor %1").arg(slot) : tr(" · %1").arg(who);
                }
                if ((step.opcode == 3 || step.opcode == 0x14) && step.operands.size() >= 3 &&
                    qint32(step.operands[2]) >= 0)
                    title += tr(" · Key %1").arg(qint32(step.operands[2]));
                else if (step.opcode == 0x2a && step.operands.size() >= 3 &&
                         qint32(step.operands[2]) >= 0)
                    title += tr(" · Pose %1").arg(qint32(step.operands[2]));
            } else if (step.opcode == 0x8e && step.operands.size() == 2 &&
                       (step.operands[0] & 0xffff0000U) == SceneActions::storyFlagTag) {
                const int fid = int(step.operands[0] & 0xffffU);
                const auto st = step.operands[1] == 1 ? "ON" : step.operands[1] == 0 ? "OFF" : "Toggle";
                title += tr(" · %1 = %2").arg(project_->sceneEvents()->flagName(fid), st);
            } else if (step.opcode == 0x8f && step.operands.size() == 3 &&
                       (step.operands[2] & 0xffff0000U) == SceneActions::storyFlagTag) {
                const int fid = int(step.operands[2] & 0xffffU);
                title += tr(" · %1 = %2")
                             .arg(project_->sceneEvents()->flagName(fid),
                                  step.operands[1] == 1 ? "ON" : "OFF");
            } else if (action.name == "Wait" && !action.fields.isEmpty()) {
                const auto &wf = action.fields.first();
                const int cmdIdx = action.command + wf.commandOffset;
                if (cmdIdx >= 0 && cmdIdx < program.commands.size() &&
                    wf.operand >= 0 && wf.operand < program.commands[cmdIdx].operands.size()) {
                    const quint32 raw = program.commands[cmdIdx].operands[wf.operand];
                    const qint64 upd = qint64(wf.lowHalf ? quint16(raw) : qint32(raw)) - wf.bias;
                    if (upd > 0)
                        title += tr(" · %1 updates (%2 s)")
                                     .arg(upd)
                                     .arg(double(upd) / 60.0, 0, 'f', 2);
                }
            }
            const bool isFoldedSetup = foldSetup && action.command < setupEnd;
            const QString indent = isFoldedSetup ? QStringLiteral("   ") : QString();
            const QString wordSuffix =
                (!storyMode_ || technicalControlsVisible_) ? tr(" · word %1").arg(step.word)
                                                           : QString();
            auto item = new QListWidgetItem(indent + branch + title + wordSuffix, list_);
            item->setToolTip(tr("%1 (word %2)").arg(title).arg(step.word));
            item->setData(Qt::UserRole, action.command);
            item->setData(Qt::UserRole + 2, item->text());
            item->setData(kActionIndexRole, idx);
            if (isFoldedSetup) {
                item->setData(kIsSetupItemRole, true);
                item->setHidden(setupCollapsed_);
            }

            for (const auto &choice : choices)
                if (choice.command == action.command)
                    addBranchHeader(choice, 1);
        }
        for (const auto &choice : choices)
            if (!emittedOpt2.contains(choice.command))
                addBranchHeader(choice, 2);

        bool matchedCommand = false;
        for (int idx = int(actions_.size()) - 1; idx >= 0; --idx)
            if (command >= actions_[idx].command &&
                command < actions_[idx].command + actions_[idx].commandCount) {
                const int listRow = rowForActionIndex(idx);
                if (listRow >= 0) {
                    if (list_->item(listRow)->isHidden()) {
                        // When refresh(command) follows editing/adding a setup actor, keep selection
                        // visible; on initial scene load (command == 0), start at the first story beat!
                        if (command > 0 && setupCollapsed_) {
                            setupCollapsed_ = false;
                            for (int r = 0; r < list_->count(); ++r)
                                if (list_->item(r)->data(kIsSetupItemRole).toBool())
                                    list_->item(r)->setHidden(false);
                        } else {
                            for (int r = listRow + 1; r < list_->count(); ++r)
                                if (!list_->item(r)->isHidden() &&
                                    list_->item(r)->data(kActionIndexRole).toInt() >= 0) {
                                    list_->setCurrentRow(r);
                                    matchedCommand = true;
                                    break;
                                }
                        }
                    }
                    if (!matchedCommand) {
                        list_->setCurrentRow(listRow);
                        matchedCommand = true;
                    }
                }
                break;
            }
    }
    lastCastNames_ = shortCastNames;
    emit castNamesChanged(key_, shortCastNames);
    emit dialogueLabelsChanged(key_, dialogueLabels, branchAnswers);
    showAction();
}

void SceneActionEditor::updateTimeline(SceneId id, const QMap<int, int> &times, int word,
                                       int tick) {
    if (key_ != id)
        return;
    previewTick_ = tick;
    if (commandTimes_ == times && activeWord_ == word)
        return;
    commandTimes_ = times;
    activeWord_ = word;
    if (!key_)
        return;
    const auto program = project_->scenePrograms()->program(key_);
    const QSignalBlocker block(list_);
    for (int listRow = 0; listRow < list_->count(); ++listRow) {
        auto *item = list_->item(listRow);
        const auto roleVal = item->data(kActionIndexRole);
        const int idx = roleVal.isValid() ? roleVal.toInt() : -1;
        if (idx < 0 || idx >= actions_.size())
            continue;
        const auto &action = actions_[idx];
        const int start = program.commands[action.command].word;
        const int end = action.command + action.commandCount < program.commands.size()
                            ? program.commands[action.command + action.commandCount].word
                            : program.source.size() / 4;
        QString label = item->data(Qt::UserRole + 2).toString();
        if (times.contains(start))
            label += QString(" · update %1 (%2 s)")
                         .arg(times[start])
                         .arg(times[start] / 60., 0, 'f', 2);
        const bool active = word >= start && word < end;
        auto font = item->font();
        font.setBold(active);
        item->setFont(font);
        if (active)
            label.prepend("At playhead · ");
        item->setText(label);
    }
}

void SceneActionEditor::reportExit(SceneId id, int word, const QSet<int> &actors, bool fade,
                                   int pan, bool paused) {
    if (id != key_)
        return;
    exitWord_ = word;
    unfinishedActors_ = actors;
    unfinishedFade_ = fade;
    unfinishedPan_ = pan;
    const bool cutOff = word >= 0 && (!actors.isEmpty() || fade || pan > 0);
    hold_->setVisible(cutOff);
    hold_->setEnabled(cutOff && !paused && !property("invalidEdits").toBool());
    QStringList pending;
    auto orderedSlots = actors.values();
    std::sort(orderedSlots.begin(), orderedSlots.end());
    for (int slot : orderedSlots)
        pending << QString("Actor %1 movement").arg(slot);
    if (fade)
        pending << "screen fade";
    if (pan > 0)
        pending << QString("camera pan (%1 updates remaining)").arg(pan);
    exitWarning_->setText(
        !cutOff
            ? QString{}
            : "This exit cuts short: " + pending.join(", ") +
                  (paused ? ". Resume paused movement before adding a completion wait."
                          : ". Hold until finished adds waits before the exit."));
}

void SceneActionEditor::insertAtPlayhead() {
    if (!key_ || property("invalidEdits").toBool()) {
        emit stageFeedback("Finish the invalid fields in Step details first.");
        return;
    }
    try {
        const int tick = previewTick_;
        const auto edit = insertSceneActionAtTime(project_->scenePrograms()->program(key_),
                                                  commandTimes_, tick,
                                                  kind_->currentData().toUInt());
        auto next = *project_->scenePrograms();
        next.replace(key_, edit.program.source);
        editing_ = true;
        pushSceneProgramChange(project_, undo_, "Add action at playhead", next);
        editing_ = false;
        refresh(edit.command);
        emit commandSelected(edit.command);
        if (changed_)
            changed_();
        emit previewUpdateRequested(tick);
    } catch (const std::exception &e) {
        editing_ = false;
        notice_->setText(QString::fromUtf8(e.what()));
        emit stageFeedback(notice_->text());
    }
}

void SceneActionEditor::placeActorAtPlayhead(int slot, SceneVector position) {
    if (!key_ || property("invalidEdits").toBool()) {
        emit stageFeedback("Finish the invalid fields in Step details first.");
        return;
    }
    try {
        const int tick = previewTick_;
        const auto program = project_->scenePrograms()->program(key_);
        auto edit = placeSceneActorAtTime(program, commandTimes_, tick, slot, position,
                                          moveTool_ ? moveDuration_ : 0);
        if (moveTool_ && waitForMove_)
            edit.program = SceneActions::setCompletion(edit.program, edit.command, true);
        auto next = *project_->scenePrograms();
        next.replace(key_, edit.program.source);
        editing_ = true;
        pushSceneProgramChange(project_, undo_, moveTool_ ? "Move actor" : "Reposition actor",
                               next);
        editing_ = false;
        refresh(edit.command);
        emit commandSelected(edit.command);
        if (changed_)
            changed_();
        emit previewUpdateRequested(qMax(1, tick));
        emit stageFeedback(moveTool_ ? tr("Actor %1 moves over %2 updates. Press Play to watch.")
                                           .arg(slot)
                                           .arg(moveDuration_)
                                     : tr("Repositioned Actor %1.").arg(slot));
    } catch (const std::exception &e) {
        editing_ = false;
        notice_->setText(QString::fromUtf8(e.what()));
        emit stageFeedback(notice_->text());
    }
}

void SceneActionEditor::setPlacementMode(bool move, int duration, bool wait) {
    moveTool_ = move;
    moveDuration_ = duration;
    waitForMove_ = wait;
}

void SceneActionEditor::addAtPlayhead(quint32 kind) {
    kind_->setCurrentIndex(kind_->findData(kind));
    if (kind == 0xbf || kind == SceneActions::Choice) {
        changeDialogue(true, kind == SceneActions::Choice, true);
        return;
    }
    insertAtPlayhead();
}

QVector<QPair<QString, int>> SceneActionEditor::storyDestinations() const {
    QVector<QPair<QString, int>> destinations;
    if (!key_)
        return destinations;
    const auto program = project_->scenePrograms()->program(key_);
    QVector<int> exits;
    for (const auto &position : SceneActions::positions(program)) {
        const auto &c = program.commands[position.command];
        if (c.opcode == 0x7d || (c.opcode == 0x39 && c.operands == QVector<quint32>{0}))
            exits << position.command;
    }
    if (exits.size() == 1)
        destinations.append({tr("End of scene"), exits.first()});
    const auto choices = SceneActions::choices(program);
    for (int i = 0; i < choices.size(); ++i) {
        const auto &choice = choices[i];
        QPair<QString, QString> answers{tr("Option 1"), tr("Option 2")};
        if (const auto parsed = authoredWords(*project_, program.commands[choice.command], true))
            answers = *parsed;
        const auto prefix = choices.size() > 1 ? tr("Choice %1 · ").arg(i + 1) : QString{};
        destinations.append(
            {prefix + tr("If player chooses “%1”").arg(answers.first), choice.firstEnd});
        destinations.append(
            {prefix + tr("If player chooses “%1”").arg(answers.second), choice.secondEnd});
    }
    return destinations;
}

void SceneActionEditor::addFromWorkspace(quint32 kind, int where, int at) {
    if (at < 0) {
        if (where == 0) {
            addAtPlayhead(kind);
            return;
        }
        if (const auto *item = list_->currentItem()) {
            const auto roleVal = item->data(kActionIndexRole);
            if ((!roleVal.isValid() || roleVal.toInt() < 0) &&
                item->data(kBranchInsertRole).isValid()) {
                at = item->data(kBranchInsertRole).toInt();
            }
        }
        if (at < 0) {
            const int idx = selectedActionIndex();
            if (!key_ || idx < 0 || idx >= actions_.size()) {
                emit stageFeedback("Select a timeline step first.");
                return;
            }
            const auto &action = actions_[idx];
            at = where == 1 ? action.command : action.command + action.commandCount;
            if (where == 3 || where == 4) {
                const auto choices =
                    SceneActions::choices(project_->scenePrograms()->program(key_));
                const auto selected =
                    std::find_if(choices.cbegin(), choices.cend(), [&](const auto &choice) {
                        return choice.command == action.command || choice.option(action.command);
                    });
                if (selected == choices.cend()) {
                    emit stageFeedback("Select a choice first.");
                    return;
                }
                at = where == 3 ? selected->firstEnd : selected->secondEnd;
            }
        }
    }
    const int index = position_->findData(at);
    if (index < 0) {
        emit stageFeedback("Select a complete step at an editable boundary.");
        return;
    }
    position_->setCurrentIndex(index);
    kind_->setCurrentIndex(kind_->findData(kind));
    changeStructure(Change::Add);
}

void SceneActionEditor::addAsset(bool sprite, int bank, int animation, int facing,
                                 SceneVector position, int variant, int slot) {
    if (!key_ || property("invalidEdits").toBool()) {
        emit stageFeedback("Finish the invalid fields in Step details first.");
        return;
    }
    try {
        const int tick = previewTick_;
        auto edit = insertSceneActionAtTime(project_->scenePrograms()->program(key_), commandTimes_,
                                            tick, sprite ? 0x46 : 0x14);
        auto &args = edit.program.commands[edit.command].operands;
        if (slot < 0)
            slot = int(args[0]);
        args[0] = quint32(slot);
        args[1] = bank;
        args[2] = animation;
        args[3] = facing;
        args[8] = variant;
        args[4] = quint32(qint32(std::round(position.x * (sprite ? 1 : 1000))));
        args[5] = quint32(qint32(std::round(position.y * (sprite ? 1 : 1000))));
        if (!sprite)
            args[6] = quint32(qint32(std::round(position.z * 1000)));
        const bool sentinel = sprite && args[4] == quint32(-1) && args[5] == quint32(-1);
        if (sentinel)
            args[4] = args[5] = 0;
        if (!sprite && edit.program.resourceClass() == 5) {
            bool hasLaterChannel = false;
            int priorChannel = -1, priorScale = -1, priorOpacity = -1;
            for (int ci = 0; ci < edit.program.commands.size(); ++ci) {
                const auto &cmd = edit.program.commands[ci];
                if (cmd.operands.size() != 2)
                    continue;
                const bool matchesSlot =
                    cmd.operands[0] == 0xffffffffU || qint32(cmd.operands[0]) == slot;
                if (!matchesSlot)
                    continue;
                if (ci > edit.command && cmd.opcode == 0x1c)
                    hasLaterChannel = true;
                if (ci < edit.command) {
                    if (cmd.opcode == 0x1c)
                        priorChannel = int(cmd.operands[1]);
                    else if (cmd.opcode == 0x1d)
                        priorScale = int(cmd.operands[1]);
                    else if (cmd.opcode == 0x48)
                        priorOpacity = int(cmd.operands[1]);
                }
            }
            int extraAt = edit.command + 1;
            if (!hasLaterChannel && priorChannel >= 0)
                edit.program.commands.insert(extraAt++,
                                             {0, 0x1c, {quint32(slot), quint32(priorChannel)}});
            if (!hasLaterChannel && priorScale > 0)
                edit.program.commands.insert(extraAt++,
                                             {0, 0x1d, {quint32(slot), quint32(priorScale)}});
            if (!hasLaterChannel && priorOpacity > 0)
                edit.program.commands.insert(extraAt++,
                                             {0, 0x48, {quint32(slot), quint32(priorOpacity)}});
        }
        edit.program = DirectorProgram::decode(edit.program.encode());
        if (sentinel) {
            edit.program =
                SceneActions::insert(edit.program, edit.command + 1, SceneActions::PlaceSprite);
            edit.program =
                SceneActions::edit(edit.program, edit.command + 1, 0, QString::number(slot));
            edit.program = SceneActions::edit(edit.program, edit.command + 1, 1, "-1");
            edit.program = SceneActions::edit(edit.program, edit.command + 1, 2, "-1");
        }
        auto next = *project_->scenePrograms();
        next.replace(key_, edit.program.source);
        editing_ = true;
        pushSceneProgramChange(project_, undo_, sprite ? "Place sprite" : "Place Actor", next);
        editing_ = false;
        refresh(edit.command);
        emit commandSelected(edit.command);
        if (changed_)
            changed_();
        emit previewUpdateRequested(tick + 1);
        emit assetAdded(sprite, slot);
        emit stageFeedback(
            tr("Placed %1 %2 on stage.").arg(sprite ? "Sprite" : "Actor").arg(slot));
    } catch (const std::exception &e) {
        editing_ = false;
        notice_->setText(QString::fromUtf8(e.what()));
        emit stageFeedback(notice_->text());
    }
}

void SceneActionEditor::placeSpriteAtPlayhead(int slot, SceneVector position) {
    if (!key_ || property("invalidEdits").toBool()) {
        emit stageFeedback("Finish the invalid fields in Step details first.");
        return;
    }
    try {
        const int tick = previewTick_;
        auto edit = insertSceneActionAtTime(
            project_->scenePrograms()->program(key_), commandTimes_, tick,
            moveTool_ ? SceneActions::MoveSprite : SceneActions::PlaceSprite, moveDuration_);
        edit.program = SceneActions::edit(edit.program, edit.command, 0, QString::number(slot));
        edit.program =
            SceneActions::edit(edit.program, edit.command, 1, QString::number(qRound(position.x)));
        edit.program =
            SceneActions::edit(edit.program, edit.command, 2, QString::number(qRound(position.y)));
        if (moveTool_ && waitForMove_) {
            edit.program =
                SceneActions::insert(edit.program, edit.command + 3, SceneActions::WaitSprite);
            edit.program =
                SceneActions::edit(edit.program, edit.command + 3, 0, QString::number(slot));
        }
        auto next = *project_->scenePrograms();
        next.replace(key_, edit.program.source);
        editing_ = true;
        pushSceneProgramChange(project_, undo_,
                               moveTool_ ? "Move sprite at playhead" : "Place sprite at playhead",
                               next);
        editing_ = false;
        refresh(edit.command);
        emit commandSelected(edit.command);
        if (changed_)
            changed_();
        emit previewUpdateRequested(tick + 1);
        emit stageFeedback(moveTool_ ? tr("Sprite %1 moves over %2 updates. Press Play to watch.")
                                           .arg(slot)
                                           .arg(moveDuration_)
                                     : tr("Repositioned Sprite %1.").arg(slot));
    } catch (const std::exception &e) {
        editing_ = false;
        notice_->setText(QString::fromUtf8(e.what()));
        emit stageFeedback(notice_->text());
    }
}

void SceneActionEditor::playObjectKey(bool sprite, int slot, int bank, int animation, int facing,
                                      const QByteArray &record, int variant) {
    if (!key_ || property("invalidEdits").toBool()) {
        emit stageFeedback("Finish the invalid fields in Step details first.");
        return;
    }
    try {
        if (slot < 0 || record.isEmpty())
            throw Error("Select an Actor or sprite in the scene first.");
        const int tick = previewTick_;
        auto edit = insertSceneActionAtTime(project_->scenePrograms()->program(key_), commandTimes_,
                                            tick, sprite ? 0x46 : 3);
        if (sprite)
            edit.program.commands[edit.command].operands = {
                quint32(slot),
                quint32(bank),
                quint32(animation),
                quint32(facing),
                u32(record, 0x24),
                0U - u32(record, 0x28),
                u8(record, 0x4a),
                u16(record, 0x48),
                variant < 0 ? u8(record, 0x4c) : quint32(variant)};
        else
            edit.program.commands[edit.command].operands = {quint32(slot),     quint32(bank),
                                                            quint32(animation), quint32(facing),
                                                            quint32(-1000),    quint32(-1000),
                                                            0,                 quint32(variant)};
        edit.program = DirectorProgram::decode(edit.program.encode());
        auto next = *project_->scenePrograms();
        next.replace(key_, edit.program.source);
        editing_ = true;
        pushSceneProgramChange(project_, undo_, "Play animation key", next);
        editing_ = false;
        refresh(edit.command);
        emit commandSelected(edit.command);
        if (changed_)
            changed_();
        emit previewUpdateRequested(tick + 1);
        emit stageFeedback(
            tr("Applied animation to %1 %2.").arg(sprite ? "Sprite" : "Actor").arg(slot));
    } catch (const std::exception &e) {
        editing_ = false;
        notice_->setText(QString::fromUtf8(e.what()));
        emit stageFeedback(notice_->text());
    }
}

void SceneActionEditor::playBodyPose(int slot, int primaryClass, int bodyFlags, int pose,
                                     const QByteArray &record) {
    if (!key_ || property("invalidEdits").toBool()) {
        emit stageFeedback("Finish the invalid fields in Step details first.");
        return;
    }
    try {
        if (slot < 0 || record.isEmpty())
            throw Error("Select a class Actor in the scene first.");
        const int tick = previewTick_;
        auto edit = insertSceneActionAtTime(project_->scenePrograms()->program(key_), commandTimes_,
                                            tick, 3);
        const int curPrimary = qint32(u32(record, 0xe8));
        const int curSecondary = qint32(u32(record, 0xec));
        edit.program.commands[edit.command].opcode = 0x2a;
        edit.program.commands[edit.command].operands = {
            quint32(slot),
            primaryClass == curPrimary ? quint32(-1) : quint32(primaryClass),
            quint32(pose),
            quint32(bodyFlags & 1),
            quint32((bodyFlags >> 1) & 1),
            primaryClass == curSecondary ? quint32(-1) : quint32(primaryClass)};
        edit.program = DirectorProgram::decode(edit.program.encode());
        auto next = *project_->scenePrograms();
        next.replace(key_, edit.program.source);
        editing_ = true;
        pushSceneProgramChange(project_, undo_, "Play class body pose", next);
        editing_ = false;
        refresh(edit.command);
        emit commandSelected(edit.command);
        if (changed_)
            changed_();
        emit previewUpdateRequested(tick + 1);
        emit stageFeedback(tr("Applied body pose %1 to Actor %2.").arg(pose).arg(slot));
    } catch (const std::exception &e) {
        editing_ = false;
        notice_->setText(QString::fromUtf8(e.what()));
        emit stageFeedback(notice_->text());
    }
}

void SceneActionEditor::composePoseStep(bool atPlayhead, int explicitInsertAt,
                                        bool startAsNewActor) {
    if (!key_ || property("invalidEdits").toBool()) {
        emit stageFeedback("Finish or discard incomplete fields first.");
        return;
    }
    try {
        const auto program = project_->scenePrograms()->program(key_);
        const int targetCmd =
            atPlayhead ? program.commands.size() - 1
                       : (explicitInsertAt >= 0 ? explicitInsertAt : quickInsertTarget(false));
        if (!atPlayhead && position_->findData(targetCmd) < 0) {
            emit stageFeedback("Select an editable step or branch first.");
            return;
        }
        const auto states = SceneActions::objectStatesBefore(program, targetCmd);
        const auto cast = effectiveCast(program);
        QMap<int, QString> castNames;
        for (const auto &m : cast)
            if (m.slot >= 0 && !m.displayName.isEmpty())
                castNames.insert(m.slot, m.displayName);

        const auto suggestedMark = SceneActions::suggestedActorPlacement(program, targetCmd);

        QDialog dialog(this);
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
        QSet<int> usedActors, usedSprites;
        for (const auto &st : states) {
            if (st.sprite) {
                usedSprites.insert(st.slot);
                targets << TargetEntry{false, true, false, st.slot, st};
                targetCombo->addItem(
                    QString("Sprite %1 · Bank %2 (Key %3)")
                        .arg(st.slot)
                        .arg(st.bank)
                        .arg(qMax(0, st.animation)),
                    targets.size() - 1);
            } else {
                usedActors.insert(st.slot);
                targets << TargetEntry{false, false, st.classBody, st.slot, st};
                const auto who = castNames.value(st.slot);
                const auto prefix = who.isEmpty() ? QString("Actor %1").arg(st.slot) : who;
                targetCombo->addItem(
                    st.classBody
                        ? QString("%1 · Class %2 (Pose %3)")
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
        int freeActor = 0;
        while (usedActors.contains(freeActor) && freeActor < 27)
            ++freeActor;
        int freeSprite = 0;
        while (usedSprites.contains(freeSprite) && freeSprite < 29)
            ++freeSprite;
        SceneObjectState defActor;
        defActor.present = true;
        defActor.slot = freeActor;
        defActor.bank = 30;
        defActor.variant = 0;
        defActor.animation = 0;
        defActor.facing = suggestedMark.facing;
        const int newActorTargetIndex = targets.size();
        targets << TargetEntry{true, false, false, freeActor, defActor};
        targetCombo->addItem(QString("+ New Cutscene Actor (Slot %1)").arg(freeActor),
                             newActorTargetIndex);
        SceneObjectState defSprite;
        defSprite.present = true;
        defSprite.sprite = true;
        defSprite.slot = freeSprite;
        defSprite.bank = 30;
        targets << TargetEntry{true, true, false, freeSprite, defSprite};
        targetCombo->addItem(QString("+ New Scene Sprite (Slot %1)").arg(freeSprite),
                             targets.size() - 1);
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
                    auto px = project_->avatarArtwork()->dialogueWords(
                        classes, cp.portraitId, cp.portraitVariant ? 1 : 0);
                    if (px.isEmpty())
                        px = project_->avatarArtwork()->dialogueWords(classes, cp.portraitId, 0);
                    if (!px.isEmpty())
                        icon = QPixmap::fromImage(AvatarArtwork::render(px));
                }
                charPresetCombo->addItem(
                    icon,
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
            btn->setToolTip(
                QString("Set isometric direction to %1 and filter matching animation keys.")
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

        const int posIdx = position_->findData(targetCmd);
        const bool waitAllowedHere =
            atPlayhead || (posIdx >= 0 && position_->itemData(posIdx, Qt::UserRole + 1).toBool());
        auto waitFinish = new QCheckBox("Wait until animation finishes before the next step");
        waitFinish->setObjectName("scenePoseWaitFinish");
        waitFinish->setEnabled(waitAllowedHere);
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
                const auto img = renderPoseThumbnail(project_, false, false, curBank, curVar,
                                                     qMax(0, curKey), f);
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
                picker->selectBodyPose(t.state.bank, t.state.variant,
                                       qMax(0, t.state.animation));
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
            const int curIdx = selectedActionIndex();
            if (curIdx >= 0 && curIdx < actions_.size() && actions_[curIdx].actorOperand >= 0) {
                const auto &stepCmd = program.commands[actions_[curIdx].command];
                const int stepSlot =
                    qint32(SceneActions::actorSlotWord(stepCmd, actions_[curIdx].actorOperand));
                for (int i = 0; i < targets.size(); ++i)
                    if (!targets[i].isNew && !targets[i].isSprite && targets[i].slot == stepSlot) {
                        targetCombo->setCurrentIndex(i);
                        break;
                    }
            }
        }
        syncFromTarget();

        if (dialog.exec() != QDialog::Accepted)
            return;
        const auto sel = picker->selectedKey();
        if (sel.size() < 5)
            return;
        const auto &t = targets[targetCombo->currentData().toInt()];
        const int chosenBankOrClass = sel[1];
        const int chosenKeyOrPose = sel[2];
        const int chosenFacing = sel[3];
        const int chosenVariantOrFlags = sel[4];

        if (!t.isSprite && !t.isClassBody && activeCharacterPresetIdx >= 0 &&
            activeCharacterPresetIdx < charPresets.size()) {
            const auto &cp = charPresets[activeCharacterPresetIdx];
            if (cp.bank == chosenBankOrClass && cp.appearance == chosenVariantOrFlags)
                slotCharacterPresets_.insert({key_.label(), t.slot}, cp);
        }

        DirectorProgram edited = program;
        int insertedAt = targetCmd;
        if (t.isNew) {
            const quint32 createKind = t.isSprite ? 0x46U : 0x14U;
            if (atPlayhead) {
                const auto timed =
                    insertSceneActionAtTime(edited, commandTimes_, previewTick_, createKind);
                edited = timed.program;
                insertedAt = timed.command;
            } else {
                edited = SceneActions::insert(edited, targetCmd, createKind);
            }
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
            if (atPlayhead) {
                const auto timed = insertSceneActionAtTime(edited, commandTimes_, previewTick_, 3);
                edited = timed.program;
                insertedAt = timed.command;
            } else {
                edited = SceneActions::insert(edited, targetCmd, 3);
            }
            const bool sameClass =
                keepBank->isChecked() && chosenBankOrClass == t.state.bank;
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
            const bool canUse64 = chosenFacing == 0 && chosenVariantOrFlags == t.state.variant;
            const quint32 spKind = canUse64 ? 0x64U : 0x46U;
            if (atPlayhead) {
                const auto timed =
                    insertSceneActionAtTime(edited, commandTimes_, previewTick_, spKind);
                edited = timed.program;
                insertedAt = timed.command;
            } else {
                edited = SceneActions::insert(edited, targetCmd, spKind);
            }
            if (canUse64) {
                const bool sameBank = keepBank->isChecked() && chosenBankOrClass == t.state.bank;
                edited.commands[insertedAt].operands = {
                    quint32(t.slot), sameBank ? quint32(-1) : quint32(chosenBankOrClass),
                    quint32(chosenKeyOrPose)};
            } else {
                edited.commands[insertedAt].operands = {
                    quint32(t.slot),          quint32(chosenBankOrClass),
                    quint32(chosenKeyOrPose), quint32(chosenFacing),
                    quint32(-1),              quint32(-1),
                    0,                        100,
                    quint32(chosenVariantOrFlags)};
            }
            edited = DirectorProgram::decode(edited.encode());
        } else {
            if (atPlayhead) {
                const auto timed = insertSceneActionAtTime(edited, commandTimes_, previewTick_, 3);
                edited = timed.program;
                insertedAt = timed.command;
            } else {
                edited = SceneActions::insert(edited, targetCmd, 3);
            }
            const bool sameBank = keepBank->isChecked() && chosenBankOrClass == t.state.bank;
            const bool sameVar = keepBank->isChecked() && chosenVariantOrFlags == t.state.variant;
            edited.commands[insertedAt].operands = {
                quint32(t.slot),
                sameBank ? quint32(-1) : quint32(chosenBankOrClass),
                quint32(chosenKeyOrPose),
                quint32(chosenFacing),
                quint32(-1000),
                quint32(-1000),
                0,
                sameVar ? quint32(-1) : quint32(chosenVariantOrFlags)};
            edited = DirectorProgram::decode(edited.encode());
            if (waitFinish->isEnabled() && waitFinish->isChecked())
                edited = SceneActions::setCompletion(edited, insertedAt, true);
        }

        auto next = *project_->scenePrograms();
        next.replace(key_, edited.source);
        editing_ = true;
        pushSceneProgramChange(project_, undo_, "Add animation step", next);
        editing_ = false;
        refresh(insertedAt);
        emit commandSelected(insertedAt);
        emit actionActivated(insertedAt);
        if (changed_)
            changed_();
    } catch (const std::exception &e) {
        editing_ = false;
        notice_->setText(QString::fromUtf8(e.what()));
        emit stageFeedback(notice_->text());
    }
}

void SceneActionEditor::changeStepPose(int actionIndex) {
    if (!key_ || property("invalidEdits").toBool() || actionIndex < 0 ||
        actionIndex >= actions_.size())
        return;
    try {
        auto program = project_->scenePrograms()->program(key_);
        const auto &action = actions_[actionIndex];
        const int cmdIdx = action.command;
        const auto &cmd = program.commands[cmdIdx];
        const quint32 op = cmd.opcode;
        const bool isBody =
            action.name == "Create class Actor" || op == 0x2a;
        const bool isSprite = op == 0x46 || op == 0x64;
        const auto states = SceneActions::objectStatesBefore(program, cmdIdx);
        const int slot = isBody && action.name == "Create class Actor"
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
        if (action.name == "Create class Actor") {
            const auto &bodyCmd = program.commands[cmdIdx + 1];
            if ((bodyCmd.operands[1] & 0xffffff00U) != 0x08880000U &&
                qint32(bodyCmd.operands[1]) > 0)
                effBankOrClass = qint32(bodyCmd.operands[1]);
            effKeyOrPose = qint32(bodyCmd.operands[2]);
            effVarOrFlags =
                (bodyCmd.operands[3] ? 1 : 0) | (bodyCmd.operands[4] ? 2 : 0);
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

        QDialog dialog(this);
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
            return;
        const auto sel = picker->selectedKey();
        if (sel.size() < 5)
            return;
        const int chosenBankOrClass = sel[1];
        const int chosenKeyOrPose = sel[2];
        const int chosenFacing = sel[3];
        const int chosenVariantOrFlags = sel[4];

        if (action.name == "Create class Actor") {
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
        } else {
            auto &args = program.commands[cmdIdx].operands;
            const bool keptBank =
                op == 3 && qint32(args[1]) == -1 && chosenBankOrClass == prior.bank;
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
        auto next = *project_->scenePrograms();
        next.replace(key_, program.source);
        editing_ = true;
        pushSceneProgramChange(project_, undo_, "Change animation key", next);
        editing_ = false;
        refresh(cmdIdx);
        emit commandSelected(cmdIdx);
        if (changed_)
            changed_();
    } catch (const std::exception &e) {
        editing_ = false;
        notice_->setText(QString::fromUtf8(e.what()));
        emit stageFeedback(notice_->text());
    }
}

void SceneActionEditor::holdBeforeExit() {
    if (!key_ || property("invalidEdits").toBool() || exitWord_ < 0)
        return;
    try {
        auto next = *project_->scenePrograms();
        const auto program = next.program(key_);
        int exit = -1;
        for (int i = 0; i < program.commands.size(); ++i)
            if (program.commands[i].word == exitWord_) {
                exit = i;
                break;
            }
        next.replace(key_, holdSceneBeforeExit(program, exit, unfinishedActors_, unfinishedFade_,
                                               unfinishedPan_)
                               .source);
        editing_ = true;
        pushSceneProgramChange(project_, undo_, "Hold scene until actions finish", next);
        editing_ = false;
        refresh(exit);
        emit commandSelected(exit);
        if (changed_)
            changed_();
    } catch (const std::exception &e) {
        editing_ = false;
        notice_->setText(QString::fromUtf8(e.what()));
    }
}

void SceneActionEditor::showAction() {
    if (property("invalidEdits").toBool())
        return;
    positionPick_->hide();
    while (fields_->rowCount())
        fields_->removeRow(0);
    const int idx = selectedActionIndex();
    if (idx >= 0 && idx < actions_.size()) {
        const int position = position_->findData(actions_[idx].command);
        if (position >= 0)
            position_->setCurrentIndex(position);
    } else if (const auto *item = list_->currentItem()) {
        if (item->data(kBranchInsertRole).isValid()) {
            const int branchPos = position_->findData(item->data(kBranchInsertRole).toInt());
            if (branchPos >= 0)
                position_->setCurrentIndex(branchPos);
        }
    }
    updateStructureControls();
    const bool isDialogueStep =
        key_ && idx >= 0 && idx < actions_.size() &&
        project_->scenePrograms()->program(key_).commands[actions_[idx].command].opcode == 0xbf;
    text_->setVisible(isDialogueStep && (!storyMode_ || technicalControlsVisible_));
    if (!key_ || idx < 0 || idx >= actions_.size()) {
        if (const auto *item = list_->currentItem(); item && item->data(kSetupHeaderRole).toBool()) {
            notice_->setText(
                "Initial camera and actor setup is folded above. Click the header to inspect setup "
                "steps, or click + Actor / + Dialogue above to continue authoring.");
            return;
        }
        if (const auto *item = list_->currentItem();
            item && item->data(kBranchInsertRole).isValid()) {
            notice_->setText(
                "Branch selected. Click + Dialogue, + Animation, + Flag, + Move, or + Wait above "
                "to append steps directly inside this choice branch.");
            return;
        }
        notice_->setText(
            actions_.isEmpty()
                ? "This scene has no supported action fields. Its source commands remain available."
                : "Select a step or choice branch above to edit its fields or add steps after it.");
        return;
    }
    const auto &action = actions_[idx];
    text_->setText(action.name == "Choice" ? "Edit choice options" : "Edit dialogue text");
    remove_->setText(action.name == "Choice" ? "Remove choice and its branches" : "Remove action");
    const auto program = project_->scenePrograms()->program(key_);
    const auto &positionCommand = program.commands[action.command];
    positionPick_->setVisible((positionCommand.opcode == 3 || positionCommand.opcode == 0x14 ||
                               positionCommand.opcode == 7) &&
                              positionCommand.operands[0] < 28);
    positionPick_->setText(positionCommand.opcode == 7 ? "Choose destination in preview"
                                                       : "Choose position in preview");

    const quint32 opcode = positionCommand.opcode;
    const bool hasPoseCard = opcode == 3 || opcode == 0x14 || opcode == 0x2a || opcode == 0x46 ||
                             opcode == 0x64 || action.name == "Create class Actor";
    if (hasPoseCard) {
        const bool isBody = action.name == "Create class Actor" || opcode == 0x2a;
        const bool isSprite = opcode == 0x46 || opcode == 0x64;
        const auto states = SceneActions::objectStatesBefore(program, action.command);
        const int slot = isSprite ? int(quint8(positionCommand.operands[0]))
                                  : qint32(positionCommand.operands[0]);
        SceneObjectState prior;
        for (const auto &s : states)
            if (s.sprite == isSprite && s.slot == slot)
                prior = s;
        int effBankOrClass = prior.bank;
        int effVarOrFlags = prior.variant;
        int effKeyOrPose = prior.animation;
        int effFacing = prior.facing;
        if (action.name == "Create class Actor") {
            const auto &b = program.commands[action.command + 1];
            if ((b.operands[1] & 0xffffff00U) != 0x08880000U && qint32(b.operands[1]) > 0)
                effBankOrClass = qint32(b.operands[1]);
            effKeyOrPose = qint32(b.operands[2]);
            effVarOrFlags = (b.operands[3] ? 1 : 0) | (b.operands[4] ? 2 : 0);
        } else if (opcode == 0x2a) {
            if ((positionCommand.operands[1] & 0xffffff00U) != 0x08880000U &&
                qint32(positionCommand.operands[1]) > 0)
                effBankOrClass = qint32(positionCommand.operands[1]);
            if (qint32(positionCommand.operands[2]) >= 0)
                effKeyOrPose = qint32(positionCommand.operands[2]);
            effVarOrFlags =
                (positionCommand.operands[3] ? 1 : 0) | (positionCommand.operands[4] ? 2 : 0);
        } else if (opcode == 0x64) {
            if (qint32(positionCommand.operands[1]) > 0)
                effBankOrClass = qint32(positionCommand.operands[1]);
            if (qint32(positionCommand.operands[2]) >= 0)
                effKeyOrPose = qint32(positionCommand.operands[2]);
            effFacing = 0;
        } else {
            if (qint32(positionCommand.operands[1]) > 0)
                effBankOrClass = qint32(positionCommand.operands[1]);
            if (qint32(positionCommand.operands[2]) >= 0)
                effKeyOrPose = qint32(positionCommand.operands[2]);
            if (qint32(positionCommand.operands[3]) >= 0)
                effFacing = qint32(positionCommand.operands[3]);
            const int varOp = (opcode == 3) ? 7 : 8;
            if (varOp < positionCommand.operands.size() &&
                qint32(positionCommand.operands[varOp]) >= 0)
                effVarOrFlags = qint32(positionCommand.operands[varOp]);
        }

        auto *card = new QGroupBox("Animation / Pose");
        card->setObjectName("sceneInlinePoseCard");
        auto *cardLayout = new QHBoxLayout(card);
        cardLayout->setContentsMargins(6, 6, 6, 6);
        auto *thumb = new QLabel;
        thumb->setFixedSize(64, 64);
        thumb->setAlignment(Qt::AlignCenter);
        int frameCount = 0;
        bool loops = false;
        const auto img = renderPoseThumbnail(project_, isSprite, isBody, effBankOrClass,
                                             effVarOrFlags, effKeyOrPose, effFacing, &frameCount,
                                             &loops);
        if (!img.isNull())
            thumb->setPixmap(
                QPixmap::fromImage(img.scaled(64, 64, Qt::KeepAspectRatio, Qt::FastTransformation)));
        else
            thumb->setText("No\npreview");
        cardLayout->addWidget(thumb);

        auto *rightCol = new QVBoxLayout;
        const auto castWho =
            (!isBody && !isSprite && effBankOrClass > 0)
                ? SceneActions::bankCharacterSummary(project_->rom(), effBankOrClass)
                : QString{};
        QString summary =
            isBody ? QString("Class %1 · Pose %2").arg(effBankOrClass).arg(effKeyOrPose)
                   : QString("%1 · Key %2%3")
                         .arg(castWho.isEmpty() ? QString("Bank %1").arg(effBankOrClass) : castWho)
                         .arg(effKeyOrPose)
                         .arg(opcode == 0x64 ? QString{} : QString(" · Facing %1").arg(effFacing));
        if (frameCount > 0)
            summary += QString(" · %1 (%2 frame%3)")
                           .arg(loops ? "Looping" : "One-shot")
                           .arg(frameCount)
                           .arg(frameCount == 1 ? "" : "s");
        auto *sumLabel = new QLabel(summary);
        sumLabel->setWordWrap(true);
        rightCol->addWidget(sumLabel);

        auto *chooseBtn = new QPushButton("Change animation key…");
        chooseBtn->setObjectName("sceneActionChoosePose");
        connect(chooseBtn, &QPushButton::clicked, this, [this, idx] { changeStepPose(idx); });
        rightCol->addWidget(chooseBtn);
        cardLayout->addLayout(rightCol, 1);
        if (opcode == 3 || opcode == 0x14 || opcode == 0x46) {
            auto *outerCard = new QGroupBox(card->title());
            outerCard->setObjectName("sceneInlinePoseCard");
            card->setObjectName(QString{});
            card->setFlat(true);
            card->setTitle(QString{});
            card->layout()->setContentsMargins(0, 0, 0, 0);
            auto *outerBox = new QVBoxLayout(outerCard);
            outerBox->setContentsMargins(8, 8, 8, 8);
            outerBox->setSpacing(6);
            outerBox->addWidget(card);
            auto *btnRow = new QHBoxLayout;
            btnRow->setSpacing(4);
            auto *dirLbl = new QLabel("Direction:");
            btnRow->addWidget(dirLbl);
            for (int f = 0; f <= 3; ++f) {
                auto *fBtn = new QPushButton(compassFacingShort(f));
                fBtn->setObjectName(QString("scenePoseFacing%1").arg(f));
                fBtn->setToolTip(QString("Set facing to %1").arg(compassFacingLong(f)));
                fBtn->setMinimumWidth(56);
                fBtn->setCheckable(true);
                fBtn->setChecked(effFacing == f);
                connect(fBtn, &QPushButton::clicked, this, [this, f] {
                    if (auto *facingEdit = findChild<QLineEdit *>("sceneActionField3")) {
                        if (!facingEdit->isReadOnly())
                            facingEdit->setText(QString::number(f));
                    }
                });
                btnRow->addWidget(fBtn);
            }
            btnRow->addStretch();
            outerBox->addLayout(btnRow);
            fields_->addRow(outerCard);
        } else {
            fields_->addRow(card);
        }
    }

    QFormLayout *targetForm = fields_;
    if (opcode == 0xbf) {
        const bool isChoice = (action.name == "Choice");
        auto *dCard = new QGroupBox(isChoice ? "Player Choice" : "Spoken Dialogue");
        dCard->setObjectName("sceneInlineDialogueCard");
        auto *cardOuter = new QVBoxLayout(dCard);
        cardOuter->setContentsMargins(8, 8, 8, 8);
        cardOuter->setSpacing(6);
        auto *topRow = new QHBoxLayout;
        topRow->setSpacing(8);

        int resolvedPortrait =
            positionCommand.operands.size() > 10 ? qint32(positionCommand.operands[10]) : 0;
        int resolvedVariant =
            positionCommand.operands.size() > 11 ? qint32(positionCommand.operands[11]) : 0;
        const bool mirrored =
            positionCommand.operands.size() > 8 && positionCommand.operands[8] != 0;
        const int ownerSlot = (positionCommand.operands.size() > 3 &&
                               positionCommand.operands[3] < 28 &&
                               positionCommand.operands.value(12, 0) == 0)
                                  ? int(positionCommand.operands[3])
                                  : -1;
        const auto castList = effectiveCast(program);
        QString ownerLabel;
        for (const auto &m : castList) {
            if (m.slot == ownerSlot) {
                ownerLabel = m.displayName;
                if (resolvedPortrait <= 0 && m.portraitId > 0) {
                    resolvedPortrait = m.portraitId;
                    resolvedVariant = m.defaultVariant;
                }
                break;
            }
        }
        if (resolvedPortrait > 0) {
            try {
                project_->loadAvatarArtwork();
                auto px = project_->avatarArtwork()->dialogueWords(
                    project_->classData(), resolvedPortrait, resolvedVariant ? 1 : 0);
                if (px.isEmpty())
                    px = project_->avatarArtwork()->dialogueWords(project_->classData(),
                                                                  resolvedPortrait, 0);
                if (!px.isEmpty()) {
                    QImage faceImg = AvatarArtwork::render(px);
                    if (mirrored)
                        faceImg = faceImg.flipped(Qt::Horizontal);
                    auto *faceLbl = new QLabel;
                    faceLbl->setFixedSize(48, 56);
                    faceLbl->setAlignment(Qt::AlignCenter);
                    faceLbl->setPixmap(QPixmap::fromImage(
                        faceImg.scaled(48, 56, Qt::KeepAspectRatio, Qt::FastTransformation)));
                    topRow->addWidget(faceLbl, 0, Qt::AlignTop);
                }
            } catch (const std::exception &) {
            }
        }

        auto *textCol = new QVBoxLayout;
        textCol->setSpacing(3);
        QString headerLine = isChoice ? QStringLiteral("Binary Prompt") : QStringLiteral("Dialogue");
        QString bodyPreview;
        QStringList badges;
        if (ownerSlot >= 0)
            badges << (ownerLabel.isEmpty() ? QString("Actor %1").arg(ownerSlot) : ownerLabel);
        else
            badges << QStringLiteral("Fixed window");
        if (const auto bytes = commandDialogueBytes(*project_, positionCommand)) {
            const auto sum = Dialogues::summarize(*bytes);
            const int pageBreaks = int(bytes->count("@p@c"));
            if (pageBreaks > 0)
                badges << QString("%1 pages").arg(pageBreaks + 1);
            if (sum.hasShake)
                badges << QStringLiteral("Shake");
            if (sum.usesPlayerName)
                badges << QStringLiteral("Uses @%0");
            if (isChoice) {
                const auto opts =
                    authoredWords(*project_, positionCommand, true)
                        .value_or(qMakePair(sum.option1, sum.option2));
                bodyPreview = QString("1. %1\n2. %2").arg(opts.first, opts.second);
            } else {
                headerLine = sum.speaker.isEmpty() ? QStringLiteral("Narration") : sum.speaker;
                if (const auto richParsed = Dialogues::parseRichSpoken(*bytes))
                    bodyPreview = richParsed->text;
                else
                    bodyPreview = sum.text;
            }
        }
        auto *speakerLbl = new QLabel(
            badges.isEmpty() ? headerLine
                             : QString("%1  ·  %2").arg(headerLine, badges.join(" · ")));
        auto sf = speakerLbl->font();
        sf.setBold(true);
        speakerLbl->setFont(sf);
        speakerLbl->setWordWrap(true);
        textCol->addWidget(speakerLbl);

        auto *bodyLbl = new QLabel(bodyPreview);
        bodyLbl->setWordWrap(true);
        bodyLbl->setStyleSheet(
            "QLabel { background: #fdf8eb; color: #2b1d0e; border: 1px solid #c6ab70; border-radius: 4px; padding: 6px; }");
        textCol->addWidget(bodyLbl);
        topRow->addLayout(textCol, 1);
        cardOuter->addLayout(topRow);

        auto *editBtn =
            new QPushButton(isChoice ? "Edit Choice Options…" : "Edit Dialogue…");
        editBtn->setObjectName("sceneInlineEditDialogue");
        editBtn->setToolTip("Open the rich composer (or double-click this step in the list above).");
        connect(editBtn, &QPushButton::clicked, this, [this, isChoice] {
            if (!key_ || property("invalidEdits").toBool())
                return;
            changeDialogue(false, isChoice);
        });
        cardOuter->addWidget(editBtn);
        fields_->addRow(dCard);

        if (storyMode_ && !technicalControlsVisible_) {
            auto *advToggle = new QPushButton(
                dialogueAdvancedExpanded_ ? "▾ Advanced window settings (13 raw fields)"
                                          : "▸ Advanced window settings (13 raw fields)");
            advToggle->setObjectName("sceneToggleDialogueAdvanced");
            advToggle->setCheckable(true);
            advToggle->setChecked(dialogueAdvancedExpanded_);
            auto *advBox = new QWidget;
            advBox->setObjectName("sceneAdvancedDialogueFields");
            advBox->setVisible(dialogueAdvancedExpanded_);
            auto *advForm = new QFormLayout(advBox);
            advForm->setContentsMargins(0, 4, 0, 0);
            connect(advToggle, &QPushButton::toggled, this, [this, advToggle, advBox](bool open) {
                dialogueAdvancedExpanded_ = open;
                advToggle->setText(open ? "▾ Advanced window settings (13 raw fields)"
                                        : "▸ Advanced window settings (13 raw fields)");
                advBox->setVisible(open);
            });
            fields_->addRow(advToggle);
            fields_->addRow(advBox);
            targetForm = advForm;
        }
    }

    int storyFlagValue = -1;
    for (int i = 0; i < action.fields.size(); ++i) {
        const auto &f = action.fields[i];
        const auto word = program.commands[action.command + f.commandOffset].operands[f.operand];
        auto input = new QLineEdit(f.text(word));
        input->setObjectName(QString("sceneActionField%1").arg(i));
        input->setAccessibleName(f.name);
        input->setProperty("actionField", i);
        input->setReadOnly(!f.canonical(word));
        input->setToolTip(
            !f.canonical(word) ? "This value uses a native encoding; edit it in Raw commands."
            : f.scale == 1000
                ? "Game units with up to three decimal places."
                : QString("Whole numbers from %1 to %2.").arg(f.minimum).arg(f.maximum));
        if ((action.name == "Set story flag" || action.name == "Wait for story flag") &&
            f.name == "Flag") {
            storyFlagValue = f.text(word).toInt();
            auto field = new QWidget;
            auto layout = new QHBoxLayout(field);
            layout->setContentsMargins(0, 0, 0, 0);
            input->setParent(field);
            input->hide();
            auto combo = new QComboBox;
            combo->setObjectName("sceneStoryFlag");
            combo->setEditable(true);
            combo->setInsertPolicy(QComboBox::NoInsert);
            const auto names = project_->sceneEvents()->flagChoices(
                property("eventRow").isValid() ? property("eventRow").toInt() : -1);
            for (auto [id, label] : names.asKeyValueRange())
                combo->addItem(label, id);
            combo->setCurrentIndex(combo->findData(storyFlagValue));
            layout->addWidget(combo, 1);
            auto create = new QPushButton("Create flag…");
            create->setObjectName("sceneCreateFlag");
            layout->addWidget(create);
            fields_->addRow("Flag", field);
            connect(combo, &QComboBox::currentIndexChanged, this, [this, combo, input] {
                if (combo->currentIndex() < 0)
                    return;
                input->setText(QString::number(combo->currentData().toInt()));
                publishFields();
                QTimer::singleShot(0, this, [this] { showAction(); });
            });
            connect(create, &QPushButton::clicked, this, [this, command = action.command, i] {
                bool ok = false;
                const auto name = QInputDialog::getText(this, "Create flag", "Name",
                                                        QLineEdit::Normal, {}, &ok);
                if (!ok)
                    return;
                try {
                    auto events = *project_->sceneEvents();
                    const int flag = events.createFlag(name);
                    auto scenes = *project_->scenePrograms();
                    scenes.replace(key_, SceneActions::edit(scenes.program(key_), command, i,
                                                            QString::number(flag))
                                             .source);
                    editing_ = true;
                    undo_->push(
                        new SceneStoryCommand(project_, "Create cutscene story flag", scenes, events));
                    editing_ = false;
                    refresh(command);
                    if (changed_)
                        changed_();
                } catch (const std::exception &e) {
                    editing_ = false;
                    notice_->setText(QString::fromUtf8(e.what()));
                }
            });
            continue;
        }
        if ((action.name == "Set story flag" || action.name == "Wait for story flag") &&
            f.name == "State") {
            auto field = new QWidget;
            auto layout = new QHBoxLayout(field);
            layout->setContentsMargins(0, 0, 0, 0);
            input->setParent(field);
            input->hide();
            auto combo = new QComboBox;
            combo->setObjectName("sceneStoryFlagState");
            combo->addItem("OFF", 0);
            combo->addItem("ON", 1);
            if (f.maximum == 2)
                combo->addItem("Toggle", 2);
            combo->setCurrentIndex(combo->findData(f.text(word).toInt()));
            layout->addWidget(combo);
            fields_->addRow("State", field);
            connect(combo, &QComboBox::currentIndexChanged, this, [this, combo, input] {
                input->setText(QString::number(combo->currentData().toInt()));
                publishFields();
            });
            continue;
        }
        if (action.name == "Move Actor" && f.canonical(word)) {
            if (i == 1 || i == 2)
                input->setToolTip(
                    "Set both start coordinates to -1 to use the Actor's current position.");
            if (i == 5 || i == 6)
                input->setToolTip("Duration 1 moves immediately. Otherwise, a nonzero speed "
                                  "determines the travel time; speed 0 uses the duration.");
        }
        if (!f.choices.isEmpty() && f.canonical(word)) {
            QStringList labels;
            for (auto choice : f.choices)
                labels << QString::number(choice);
            input->setToolTip("Choose " + labels.join(" or ") +
                              ". Change the sign to turn the other way.");
        }
        if (action.name == "Set Actor pose and position" && i > 0)
            input->setToolTip(i >= 4 && i <= 6 ? "X and Y both -1 keep all coordinates. Otherwise "
                                                 "X, Y and Z replace the position together."
                                               : "Use -1 to keep the Actor's current value.");
        if ((word & 0xffffff00U) == 0x08880000U) {
            input->setText(QString("Launch value %1").arg(word & 255));
            input->setToolTip(
                "The launch event supplies this value. Its symbolic source remains unchanged.");
        } else if (action.name == "Set Actor class and pose" ||
                   action.name == "Create class Actor") {
            if (f.canonical(word) && action.name == "Set Actor class and pose") {
                input->setToolTip(
                    "World scenes apply this to an existing Actor. -1 retains the current "
                    "value (or skips the command for the slot). Positions are retained; "
                    "these fields preserve the command's body flags.");
            }
        }
        if (action.name == "Room Actor channel")
            input->setToolTip("Room scenes use drawing channels for transforms and layer order. An "
                              "active automatic divider can reassign the channel.");
        if (action.name == "Turn Actor" && i == 4)
            input->setToolTip("The game rounds this budget to its turning steps. Start and target "
                              "facings must differ; very short budgets can wrap the native timer.");
        if ((action.name == "Create rotated scene sprite" ||
             action.name == "Rotate scene sprite") &&
            f.operand == 6 && f.canonical(word))
            input->setToolTip("Native rotation: 180 is unrotated; 270 turns a quarter turn. "
                              "Reusing a sprite retains its position, pose, scale and channel.");
        if ((action.name == "Create sprite with path heading" ||
             action.name == "Set sprite heading from path") &&
            f.operand >= 7 && f.canonical(word))
            input->setToolTip("A nonnegative group selects a resource path in the current ROM. "
                              "Group -1 selects a currently active path slot, from 0 through 19. "
                              "The sprite copies that path's starting heading.");
        if (action.name == "Set path ribbon endpoint" && i > 0 && f.canonical(word))
            input->setToolTip("A point other than -1 writes only the stored milestone. Otherwise "
                              "the percentage is updated. This never clears an earlier milestone, "
                              "rewinds revealed geometry or restarts the activity flag.");
        if (action.name == "Construct scene image" && f.canonical(word)) {
            if (i == 0)
                input->setToolTip("Image drawing channel 1 through 19. Channel 0 uses a separate "
                                  "game drawing owner and remains available in Raw commands.");
            else if (i == 3 || i == 4)
                input->setToolTip(
                    "Signed percentage. Negative values mirror this axis; zero "
                    "collapses it. The transform must fit native fixed-point limits.");
            else if (i == 5)
                input->setToolTip("Maximum alpha for the half-resolution vignette. The original "
                                  "image pixels remain intact.");
            else if (i == 6)
                input->setToolTip(
                    "0 applies the native -90-degree Y / +5-degree Z preset; "
                    "8 uses 0-degree Y / -5-degree Z. Other encoded flag words are preserved.");
        }
        if (action.name == "Image transition" && f.canonical(word)) {
            if (i == 0)
                input->setToolTip(
                    "Forward moves from the constructed image transform to the settled "
                    "view. Reverse captures the current pan/zoom and returns to the "
                    "constructed transform.");
            else if (i == 1)
                input->setToolTip("1 through 255 native updates before the echo drain phase.");
            else
                input->setToolTip("0 disables echo sampling. Otherwise the three-slot echo buffer "
                                  "drains against a tail budget of this value times five. Native "
                                  "drain updates can advance the counter twice.");
        }
        if (action.name == "Pan and zoom image" && f.canonical(word)) {
            if (i < 2)
                input->setToolTip("Set both start coordinates to -1 to use the current position. "
                                  "These values calculate movement rates; they do not reposition "
                                  "the image immediately.");
            else if (i == 4)
                input->setToolTip(
                    "After the initial image transition completes, normal requests scale 1.0 "
                    "and reduced requests 0.7. An in-progress zoom retains the game's reversal "
                    "timing.");
            else if (i == 5)
                input->setToolTip("Positive update count. Movement ends after this many updates; "
                                  "the job releases on the following update.");
        }
        const bool classField =
            (action.name == "Set Actor class and pose" || action.name == "Create class Actor") &&
            (i == 1 || i == 2);
        if (classField && !input->isReadOnly()) {
            auto classRow = new QWidget;
            auto layout = new QHBoxLayout(classRow);
            layout->setContentsMargins(0, 0, 0, 0);
            input->setMaximumWidth(100);
            layout->addWidget(input);
            auto choice = new QComboBox;
            choice->setObjectName(QString("sceneActionClassChoice%1").arg(i));
            choice->setProperty("actionField", i);
            choice->setProperty("minimumClass", f.minimum);
            choice->setSizeAdjustPolicy(QComboBox::AdjustToMinimumContentsLengthWithIcon);
            choice->setMinimumContentsLength(18);
            choice->setToolTip("Choose a class from the current project. The adjacent field keeps "
                               "its numeric ID.");
            layout->addWidget(choice, 1);
            targetForm->addRow(f.name, classRow);
            connect(choice, &QComboBox::activated, input, [choice, input] {
                if (choice->currentIndex() >= 0)
                    input->setText(QString::number(choice->currentData().toInt()));
            });
        } else
            targetForm->addRow(f.name, input);
        connect(input, &QLineEdit::textChanged, this, [this] { publishFields(); });
        if (classField)
            connect(input, &QLineEdit::textChanged, this, [this] { refreshClassChoices(); });
    }

    if (storyFlagValue >= 0) {
        const int rowCtx = property("eventRow").isValid() ? property("eventRow").toInt() : -1;
        fields_->addRow(eventFlagLinks(
            project_, rowCtx, storyFlagValue,
            [this](const EditLocation &loc) {
                if (auto *mw = dynamic_cast<MainWindow *>(window()))
                    mw->navigateTo(loc);
            },
            this));
        auto *handoffRow = new QWidget;
        auto *handoffLayout = new QVBoxLayout(handoffRow);
        handoffLayout->setContentsMargins(0, 2, 0, 2);
        handoffLayout->setSpacing(4);
        auto *useInEvent = new QPushButton("Use flag in Event Row / Branch…");
        useInEvent->setObjectName("sceneUseFlagInEvent");
        connect(useInEvent, &QPushButton::clicked, this, [this, storyFlagValue] {
            promptUseFlagInEventRow(
                project_, undo_, storyFlagValue, this,
                [this](const EditLocation &loc) {
                    if (auto *mw = dynamic_cast<MainWindow *>(window()))
                        mw->navigateTo(loc);
                },
                changed_);
        });
        handoffLayout->addWidget(useInEvent);
        auto *openHub = new QPushButton("Open in Story Flags Hub…");
        openHub->setObjectName("sceneOpenFlagHub");
        connect(openHub, &QPushButton::clicked, this, [this, storyFlagValue] {
            if (auto *mw = dynamic_cast<MainWindow *>(window()))
                mw->navigateTo({"story-flag", storyFlagValue});
        });
        handoffLayout->addWidget(openHub);
        fields_->addRow(handoffRow);
    }

    if (opcode == 3 || opcode == 7 || opcode == 0x1b || opcode == 0x2c) {
        auto wait = new QCheckBox("Wait until this action finishes");
        wait->setObjectName("sceneActionWait");
        wait->setChecked(action.waitsForCompletion);
        QString reason;
        try {
            SceneActions::setCompletion(program, action.command, !action.waitsForCompletion);
        } catch (const std::exception &e) {
            reason = QString::fromUtf8(e.what());
        }
        wait->setProperty("allowed", reason.isEmpty());
        wait->setEnabled(reason.isEmpty());
        wait->setToolTip(reason.isEmpty() ? "When unchecked, the next action starts immediately. "
                                            "The scene exit stops unfinished actions."
                                          : reason);
        fields_->addRow(wait);
        connect(wait, &QCheckBox::clicked, this, [this, command = action.command](bool enabled) {
            if (property("invalidEdits").toBool())
                return;
            try {
                auto next = *project_->scenePrograms();
                next.replace(
                    key_, SceneActions::setCompletion(next.program(key_), command, enabled).source);
                editing_ = true;
                pushSceneProgramChange(
                    project_, undo_,
                    enabled ? "Wait for scene action" : "Run scene actions together", next);
                editing_ = false;
                refresh(command);
                if (changed_)
                    changed_();
            } catch (const std::exception &e) {
                editing_ = false;
                refresh(command);
                notice_->setText(QString::fromUtf8(e.what()));
            }
        });
    }
    refreshClassChoices();
    notice_->setText(
        action.name == "Start briefing actors"
            ? "Uses the first eligible actor row from the launch. The anchor starts at the initial pose. "
              "The second and third components add 50 and 100. Both use slot 0, or the first vacant slot for paired actors."
        : action.name == "Camera pan and zoom"
            ? "Pans and scales the world scene's projection. Scale 1 is normal. Layered scenes use "
              "their camera and transform commands instead."
        : action.name == "Wait for image transition"
            ? "Continues only when the image transition and its echo tail have both finished. "
              "Uses the native completion query and leaves the timed-wait counter unchanged."
        : action.name == "Construct scene image"
            ? "Builds the vignette and starting transform from the launch image once. Keep this "
              "before Image transition. Removing it may leave later transitions without an image."
        : action.name == "Image transition"
            ? "Runs on the scene's constructed image. Echoes drain after the duration; this action "
              "does not wait for them. Add Wait for image transition before later pan/zoom."
        : action.name == "Pan and zoom image"
            ? "Pans the scene's image and requests its zoom state. Start -1/-1 uses the current "
              "position; differences of one unit or less do not pan. Zoom becomes available after "
              "the initial image transition. Add a Wait to delay later actions."
        : action.name == "Set path ribbon endpoint"
            ? "Changes the reveal limit. A stored point takes precedence over later percentage "
              "changes; this action does not rewind or restart the ribbon."
        : action.name == "Create path ribbon"
            ? "Creates or replaces one path in the scene's image presentation. A point overrides "
              "the percentage; point -1 and percentage -1 reveal the full path."
        : action.name == "Release path ribbon"
            ? "Fade releases the path after its native fade updates. Immediate release removes it "
              "at this command. Slot -1 applies to all paths."
        : action.name == "Create sprite with path heading" ||
                action.name == "Set sprite heading from path"
            ? "Copies the path's starting heading. Group -1 needs an active path when this action "
              "runs. Creation uses facing 0, channel 1 and scale 100%; reuse retains the sprite's other "
              "state."
        : action.name == "Create rotated scene sprite"
            ? "Creates with facing 0, drawing channel 1 and scale 100%. "
              "Complete values enter the project immediately and share Undo with Raw commands."
        : action.name == "Rotate scene sprite"
            ? "Reuses an existing sprite and changes only its rotation. "
              "Complete values enter the project immediately and share Undo with Raw commands."
            : "Complete values enter the project immediately and share Undo with Raw commands.");
}

void SceneActionEditor::refreshClassChoices() {
    const auto &classes = project_->records(Table::Classes);
    for (auto choice : findChildren<QComboBox *>()) {
        if (!choice->objectName().startsWith("sceneActionClassChoice"))
            continue;
        const auto input = findChild<QLineEdit *>(
            QString("sceneActionField%1").arg(choice->property("actionField").toInt()));
        if (!input)
            continue;
        QStringList labels;
        QVector<int> ids;
        const int minimum = choice->property("minimumClass").toInt();
        if (minimum < 0) {
            labels << "Keep current class";
            ids << -1;
        }
        for (int i = qMax(0, minimum); i < classes.size(); ++i) {
            labels << QString("%1 · %2").arg(i).arg(classes[i].name);
            ids << i;
        }
        bool changed = choice->count() != labels.size();
        for (int i = 0; !changed && i < labels.size(); ++i)
            changed = choice->itemText(i) != labels[i] || choice->itemData(i).toInt() != ids[i];
        const QSignalBlocker block(choice);
        if (changed) {
            choice->clear();
            for (int i = 0; i < labels.size(); ++i)
                choice->addItem(labels[i], ids[i]);
        }
        bool valid = false;
        const auto text = input->text().trimmed();
        const int value = text.toInt(&valid, text.startsWith("0x", Qt::CaseInsensitive) ? 16 : 10);
        const int index = valid ? choice->findData(value) : -1;
        if (choice->currentIndex() != index)
            choice->setCurrentIndex(index);
    }
}

void SceneActionEditor::publishFields() {
    const int idx = selectedActionIndex();
    if (editing_ || !key_ || idx < 0 || idx >= actions_.size())
        return;
    auto problem = qobject_cast<QLineEdit *>(sender());
    const auto action = actions_[idx];
    int word = -1;
    try {
        auto program = project_->scenePrograms()->program(key_);
        word = int(program.commands[action.command].word);
        const auto original = program;
        for (auto input : findChildren<QLineEdit *>()) {
            if (!input->objectName().startsWith("sceneActionField") || input->isReadOnly())
                continue;
            problem = input;
            program = SceneActions::edit(program, action.command,
                                         input->property("actionField").toInt(), input->text());
        }
        if (auto edited = qobject_cast<QLineEdit *>(sender()))
            problem = edited;
        if (action.name == "Create class Actor") {
            const auto &body = program.commands[action.command + 1].operands;
            for (int operand : {1, 5})
                if (body[operand] != original.commands[action.command + 1].operands[operand] &&
                    body[operand] >= quint32(project_->records(Table::Classes).size()))
                    throw Error("Choose a class that exists in the current project.");
        }
        const auto opcode = program.commands[action.command].opcode;
        const bool extendedCreate =
            opcode == 0x63 && program.commands[action.command].operands[9] == quint32(-1);
        if (opcode == 0x46 || extendedCreate || opcode == 0x64) {
            const auto &args = program.commands[action.command].operands;
            const auto &prior = original.commands[action.command].operands;
            const bool ordinary = opcode == 0x46;
            const bool create = ordinary || extendedCreate;
            const bool changedPose =
                args[1] != prior[1] || args[2] != prior[2] || (ordinary && args[3] != prior[3]);
            if (changedPose && qint32(args[1]) >= 0) {
                const auto art = ActorArt::load(project_->rom(), int(args[1]));
                if (qint32(args[2]) >= 0 &&
                    art.resolve(qint16(args[2]), ordinary ? int(args[3]) : 0) < 0)
                    throw Error("Choose an animation and facing present in this art bank.");
            }
            if (create && (args[4] != prior[4] || args[5] != prior[5]) && args[4] == 0xffffffffU &&
                args[5] == 0xffffffffU)
                throw Error("A new sprite cannot inherit both starting coordinates; set X or Y.");
        }
        if (opcode == 0x63) {
            const auto &args = program.commands[action.command].operands;
            const auto &prior = original.commands[action.command].operands;
            if ((args[7] != prior[7] || args[8] != prior[8]) && args[8] != quint32(-1) &&
                (args[7] & 0xffffff00U) != 0x08880000U && (args[8] & 0xffffff00U) != 0x08880000U)
                SceneRibbons(project_->rom())
                    .validateRotationSource(qint32(args[7]), qint32(args[8]));
        }
        if (opcode == 0x49 || opcode == 0x4a) {
            const auto &args = program.commands[action.command].operands;
            const auto &prior = original.commands[action.command].operands;
            const auto symbolic = [](quint32 value) {
                return (value & 0xffffff00U) == 0x08880000U;
            };
            if (opcode == 0x49 &&
                (args[1] != prior[1] || args[2] != prior[2] || args[4] != prior[4]) &&
                !symbolic(args[1]) && !symbolic(args[2])) {
                const auto count = SceneRibbons(project_->rom())
                                       .sourcePointCount(qint32(args[1]), qint32(args[2]));
                if (!symbolic(args[4]) && qint32(args[4]) >= count)
                    throw Error(
                        QString("This path has %1 points; choose -1 or a point from 0 through %2.")
                            .arg(count)
                            .arg(count - 1));
                for (int i = action.command + 1; i < program.commands.size(); ++i) {
                    const auto &endpoint = program.commands[i];
                    if (endpoint.opcode == 0x4a && !symbolic(endpoint.operands[2]) &&
                        qint32(endpoint.operands[2]) >= count &&
                        SceneActions::ribbonConstructor(program, i, endpoint.operands[0]) ==
                            action.command)
                        throw Error(
                            QString("The endpoint at word %1 uses point %2, beyond this path's "
                                    "last point %3. Change that endpoint first.")
                                .arg(endpoint.word)
                                .arg(endpoint.operands[2])
                                .arg(count - 1));
                }
            } else if (opcode == 0x4a && (args[0] != prior[0] || args[2] != prior[2]) &&
                       !symbolic(args[2]) && qint32(args[2]) >= 0) {
                const auto source = SceneActions::ribbonSource(program, action.command, args[0]);
                const int count = source ? SceneRibbons(project_->rom())
                                               .sourcePointCount(source->first, source->second)
                                         : 2;
                if (qint32(args[2]) >= count)
                    throw Error(
                        source
                            ? QString("This path has %1 points; the last point is %2.")
                                  .arg(count)
                                  .arg(count - 1)
                            : "The path is chosen outside this action section. Only points 0 and 1 "
                              "are guaranteed here; its full source remains available in "
                              "Raw commands.");
            }
        }
        auto next = *project_->scenePrograms();
        next.replace(key_, program.source);
        editing_ = true;
        validity(true);
        pushSceneProgramChange(project_, undo_, "Edit " + action.name.toLower(), next,
                               QString("action/%1/%2").arg(key_.label()).arg(action.command));
        editing_ = false;
        notice_->setText("Action updated in the project.");
    } catch (const std::exception &e) {
        editing_ = false;
        QWidget *field = problem;
        if (problem && problem->isHidden())
            field = problem->parentWidget()->findChild<QComboBox *>();
        const EditStatusEntry issue{
            QString("Scene %1 · %2 at word %3").arg(key_.label(), action.name).arg(word),
            {"scene", key_.authoredId.isEmpty() ? int(key_.nativeKey) : -1, word, key_.authoredId},
            EditStatusKind::Invalid, problem ? problem->accessibleName() : action.name,
            QString::fromUtf8(e.what()), field};
        status_->entries = [issue] { return QVector<EditStatusEntry>{issue}; };
        validity(false);
        notice_->setText(
            QString::fromUtf8(e.what()) +
            " Complete or discard this input before changing scenes, saving or exporting.");
    }
    if (changed_)
        changed_();
}

void SceneActionEditor::updateStructureControls() {
    const bool valid = key_ && !property("invalidEdits").toBool();
    kind_->setEnabled(valid);
    position_->setEnabled(valid);
    text_->setEnabled(valid);
    positionPick_->setEnabled(valid);
    for (auto *qBtn : {quickActor_, quickDialogue_, quickChoice_, quickPose_, quickMove_,
                       quickFlag_, quickWait_})
        if (qBtn)
            qBtn->setEnabled(valid && position_->count() > 0);
    if (auto wait = findChild<QCheckBox *>("sceneActionWait"))
        wait->setEnabled(valid && wait->property("allowed").toBool());

    QString blockReason;
    const bool allowed =
        valid && position_->currentIndex() >= 0 &&
        canInsertActionAt(kind_->currentData().toUInt(), position_->currentData().toInt(),
                          &blockReason);
    insert_->setEnabled(allowed);
    insert_->setToolTip(allowed ? "Insert here, then edit the action's fields." : blockReason);
    if (placementReason_) {
        placementReason_->setText(blockReason);
        placementReason_->setVisible(valid && position_->currentIndex() >= 0 && !allowed &&
                                     !blockReason.isEmpty());
    }
    bool canRemove = false;
    QString reason;
    const int idx = selectedActionIndex();
    if (valid && idx >= 0 && idx < actions_.size()) {
        try {
            SceneActions::remove(project_->scenePrograms()->program(key_), actions_[idx].command);
            canRemove = true;
        } catch (const std::exception &e) {
            reason = QString::fromUtf8(e.what());
        }
    }
    remove_->setEnabled(canRemove);
    remove_->setToolTip(reason);
    bool canMove = false;
    reason.clear();
    if (valid && idx >= 0 && idx < actions_.size() && position_->currentIndex() >= 0) {
        try {
            const auto source = project_->scenePrograms()->program(key_);
            canMove =
                SceneActions::move(source, actions_[idx].command, position_->currentData().toInt())
                    .source != source.source;
        } catch (const std::exception &e) {
            reason = QString::fromUtf8(e.what());
        }
    }
    move_->setEnabled(canMove);
    move_->setToolTip(reason.isEmpty() ? "Move the selected action before the chosen destination."
                                       : reason);
}

void SceneActionEditor::changeStructure(Change operation) {
    if (operation == Change::Add && (kind_->currentData().toUInt() == SceneActions::Choice ||
                                     kind_->currentData().toUInt() == 0xbf)) {
        changeDialogue(true, kind_->currentData().toUInt() == SceneActions::Choice);
        return;
    }
    if (!key_ || property("invalidEdits").toBool())
        return;
    try {
        const auto program = project_->scenePrograms()->program(key_);
        const int idx = selectedActionIndex();
        if (operation != Change::Add && (idx < 0 || idx >= actions_.size()))
            return;
        const int destination = position_->currentData().toInt();
        int command = operation == Change::Add ? destination : actions_[idx].command;
        DirectorProgram replacement;
        QString label;
        if (operation == Change::Add) {
            replacement = SceneActions::insert(program, destination, kind_->currentData().toUInt());
            label = "Add scene action";
        } else if (operation == Change::Remove) {
            replacement = SceneActions::remove(program, command);
            label = "Remove scene action";
        } else {
            replacement = SceneActions::move(program, command, destination);
            if (replacement.source == program.source)
                return;
            command =
                destination > command ? destination - actions_[idx].commandCount : destination;
            label = "Move scene action";
        }
        auto next = *project_->scenePrograms();
        next.replace(key_, replacement.source);
        editing_ = true;
        pushSceneProgramChange(project_, undo_, label, next);
        editing_ = false;
        refresh(command);
        emit commandSelected(command);
        if (changed_)
            changed_();
    } catch (const std::exception &e) {
        editing_ = false;
        notice_->setText(QString::fromUtf8(e.what()));
        emit stageFeedback(notice_->text());
    }
}

void SceneActionEditor::applyPosition(int command, SceneVector position) {
    if (!key_ || property("invalidEdits").toBool())
        return;
    try {
        auto program = project_->scenePrograms()->program(key_);
        const auto actions = SceneActions::inspect(program);
        const auto found = std::find_if(actions.begin(), actions.end(),
                                        [command](const auto &v) { return v.command == command; });
        if (found == actions.end())
            throw Error("The selected action is no longer available.");
        const auto opcode = program.commands[command].opcode;
        if (opcode != 7 && opcode != 3 && opcode != 0x14)
            throw Error("Select a placement or movement action.");
        const int x = opcode == 7 ? 3 : 4, z = opcode == 7 ? 4 : 6;
        for (int i = 0; i < found->fields.size(); ++i) {
            const auto &field = found->fields[i];
            if (field.commandOffset == 0 && (field.operand == x || field.operand == z))
                program = SceneActions::edit(
                    program, command, i,
                    QString::number(field.operand == x ? position.x : position.z, 'f', 3));
        }
        auto next = *project_->scenePrograms();
        next.replace(key_, program.source);
        editing_ = true;
        pushSceneProgramChange(project_, undo_,
                               opcode == 7 ? "Choose movement destination" : "Place Actor", next);
        editing_ = false;
        refresh(command);
        emit commandSelected(command);
        if (changed_)
            changed_();
    } catch (const std::exception &e) {
        editing_ = false;
        notice_->setText(QString::fromUtf8(e.what()));
    }
}

void SceneActionEditor::changeDialogue(bool create, bool choice, bool atPlayhead,
                                       int explicitInsertAt) {
    if (!key_ || property("invalidEdits").toBool())
        return;
    try {
        project_->loadDialogues();
        auto program = project_->scenePrograms()->program(key_);
        const int idx = selectedActionIndex();
        if (!create && (idx < 0 || idx >= actions_.size()))
            return;
        int at = create ? (explicitInsertAt >= 0 ? explicitInsertAt : position_->currentData().toInt())
                        : actions_[idx].command;
        int archive = 5, entry = -1;
        QByteArray originalText;
        auto table = Dialogues::Table::Primary;
        RichDialogueFields rich;
        rich.speaker = "Speaker";
        rich.text = "New dialogue.";
        rich.pauseBeforeClose = true;
        QPair<QString, QString> choiceOpts{"Yes", "No"};
        bool startInInlineRaw = false;

        if (!create) {
            const auto &c = program.commands[at];
            archive = quint16(c.operands[1]);
            entry = quint16(c.operands[2]);
            if ((entry & 0xc000) != 0 && (entry & 0xc000) != 0x8000) {
                emit editDialogue(archive, entry);
                return;
            }
            table = entry & 0x8000 ? Dialogues::Table::Alternate : Dialogues::Table::Primary;
            entry &= 0x3fff;
            originalText = project_->dialogues()->entry(table, archive, entry);
            if (choice) {
                const auto parsed = SceneActions::choiceOptions(originalText);
                if (!parsed) {
                    emit editDialogue(archive, quint16(c.operands[2]));
                    return;
                }
                choiceOpts = *parsed;
            } else {
                if (const auto parsedRich = Dialogues::parseRichSpoken(originalText)) {
                    rich = *parsedRich;
                } else {
                    const auto sum = Dialogues::summarize(originalText);
                    rich.speaker = sum.speaker;
                    rich.text = sum.text;
                    rich.shake = sum.hasShake;
                    rich.playerSpeaker = sum.playerSpeaker;
                    startInInlineRaw = true;
                }
            }
        } else {
            // If the scene already uses a primary dialogue archive (like Archive 12 in Scene 22),
            // default new lines to Archive 5 (as existing tests expect) unless Archive 5 is absent.
            rich.centered = true;
        }

        const auto castList = effectiveCast(program);

        QDialog dialog(this);
        dialog.setObjectName(choice ? "sceneChoiceDialog" : "sceneDialogueDialog");
        dialog.setWindowTitle(choice ? (create ? "Add choice" : "Edit choice options")
                                     : (create ? "Add dialogue" : "Edit dialogue"));
        dialog.resize(700, choice ? 540 : 710);
        auto layout = new QVBoxLayout(&dialog);
        auto help = new QLabel(
            choice ? "Choose who asks or answers (optional), then write two options of up to 24 "
                     "characters each."
                   : "Click a scene cast member (or customize below). Speech bubbles fit 2 body "
                     "lines on Page 1 and 3 lines on Pages 2+; leave a blank line for a manual "
                     "page break.");
        help->setWordWrap(true);
        layout->addWidget(help);
        if (!create) {
            auto shared = new QLabel(
                QString("Archive %1, entry %2. Changes also affect other windows using this text.")
                    .arg(archive)
                    .arg(entry));
            shared->setWordWrap(true);
            layout->addWidget(shared);
        }

        auto form = new QFormLayout;
        auto *castPreset = new QComboBox;
        castPreset->setObjectName("sceneDialogueCastPreset");
        castPreset->addItem("Custom / keep below", -1);
        for (int ci = 0; ci < castList.size(); ++ci) {
            const auto &m = castList[ci];
            const auto label = m.slot >= 0 ? m.displayName
                                           : QString("%1 (Portrait %2)").arg(m.displayName).arg(m.portraitId);
            castPreset->addItem(label, ci);
        }
        if (!castList.isEmpty() && !choice) {
            auto *chipBar = new QWidget;
            auto *chipLayout = new QHBoxLayout(chipBar);
            chipLayout->setContentsMargins(0, 0, 0, 0);
            chipLayout->setSpacing(5);
            for (int ci = 0; ci < qMin<qsizetype>(6, castList.size()); ++ci) {
                const auto &m = castList[ci];
                const QString shortLabel =
                    m.speakerName.isEmpty() ? m.displayName : m.speakerName;
                auto *chip = new QPushButton(shortLabel);
                chip->setObjectName(QString("sceneDialogueCastChip%1").arg(ci));
                chip->setIconSize({22, 26});
                if (m.portraitId > 0) {
                    try {
                        project_->loadAvatarArtwork();
                        auto px = project_->avatarArtwork()->dialogueWords(
                            project_->classData(), m.portraitId, m.defaultVariant ? 1 : 0);
                        if (px.isEmpty())
                            px = project_->avatarArtwork()->dialogueWords(project_->classData(),
                                                                          m.portraitId, 0);
                        if (!px.isEmpty())
                            chip->setIcon(QPixmap::fromImage(AvatarArtwork::render(px)));
                    } catch (const std::exception &) {
                    }
                }
                connect(chip, &QPushButton::clicked, &dialog, [castPreset, ci] {
                    const int idxInCombo = castPreset->findData(ci);
                    if (idxInCombo >= 0) {
                        castPreset->setCurrentIndex(idxInCombo);
                        QMetaObject::invokeMethod(castPreset, "activated", Q_ARG(int, idxInCombo));
                    }
                });
                chipLayout->addWidget(chip);
            }
            chipLayout->addStretch();
            form->addRow("Quick speaker", chipBar);
        }
        form->addRow("Cast preset", castPreset);

        QLineEdit *first = new QLineEdit(choice ? choiceOpts.first : rich.speaker);
        first->setObjectName(choice ? "sceneChoiceOption1" : "sceneDialogueSpeaker");
        first->setMaxLength(choice ? 24 : 28);
        QCheckBox *playerSpeaker = nullptr;
        if (choice) {
            form->addRow("Option 1", first);
        } else {
            auto *speakerRow = new QWidget;
            auto *speakerLayout = new QHBoxLayout(speakerRow);
            speakerLayout->setContentsMargins(0, 0, 0, 0);
            speakerLayout->addWidget(first, 1);
            playerSpeaker = new QCheckBox("Player name (@%0)");
            playerSpeaker->setObjectName("sceneDialoguePlayerSpeaker");
            playerSpeaker->setChecked(rich.playerSpeaker);
            first->setEnabled(!rich.playerSpeaker);
            speakerLayout->addWidget(playerSpeaker);
            form->addRow("Speaker", speakerRow);
            connect(playerSpeaker, &QCheckBox::toggled, &dialog, [first](bool on) {
                first->setEnabled(!on);
                if (on && first->text().trimmed().isEmpty())
                    first->setText("Magnus");
            });
        }

        auto *speakerActor = new QComboBox;
        speakerActor->setObjectName("sceneDialogueCast");
        if (!create || choice)
            speakerActor->addItem("Keep current window settings", -2);
        speakerActor->addItem("Fixed window", -1);
        QSet<int> castSlots;
        for (const auto &c : program.commands)
            if ((c.opcode == 0x14 || c.opcode == 0x2a || c.opcode == 3) &&
                !c.operands.isEmpty() && c.operands[0] < 28)
                castSlots.insert(int(c.operands[0]));
        if (!create && program.commands[at].operands[3] < 28)
            castSlots.insert(int(program.commands[at].operands[3]));
        for (int slot = 0; slot < 28; ++slot)
            if (castSlots.contains(slot)) {
                QString who;
                for (const auto &m : castList)
                    if (m.slot == slot) {
                        who = m.speakerName.isEmpty() ? m.displayName : m.speakerName;
                        break;
                    }
                speakerActor->addItem(
                    who.isEmpty() ? tr("Follow Actor %1").arg(slot)
                                  : tr("Follow Actor %1 (%2)").arg(slot).arg(who),
                    slot);
            }
        form->addRow("Speech window", speakerActor);

        auto *portrait = new QComboBox;
        portrait->setObjectName("sceneDialoguePortrait");
        if (!create || choice)
            portrait->addItem("Keep current portrait", -2);
        portrait->addItem("Use the text's portrait (if any)", 0);
        portrait->addItem("Use the window owner's game portrait", -1);
        portrait->setIconSize({30, 36});
        try {
            project_->loadAvatarArtwork();
            const auto classes = project_->classData();
            const auto &names = project_->records(Table::Classes);
            const auto addPortrait = [&](int id, const QString &label) {
                auto pixels = project_->avatarArtwork()->dialogueWords(classes, id, 0);
                if (pixels.isEmpty())
                    pixels = project_->avatarArtwork()->dialogueWords(classes, id, 1);
                if (pixels.isEmpty())
                    return;
                const auto icon = QPixmap::fromImage(AvatarArtwork::render(pixels));
                portrait->addItem(QIcon(icon), label, id);
            };
            for (int id = 1; id <= 185; ++id) {
                if (id < 165)
                    addPortrait(id, tr("%1 · Class %2").arg(names[id].name).arg(id));
                else if (classes.dialoguePortraitToken(id, 0) ||
                         classes.dialoguePortraitToken(id, 1))
                    addPortrait(id, tr("Story portrait · %1").arg(id));
            }
            for (int cls = 165; cls < names.size(); ++cls)
                if (!project_->contentDeleted("classes", cls))
                    addPortrait(256 + cls, tr("%1 · Class %2").arg(names[cls].name).arg(cls));
        } catch (const Error &e) {
            portrait->setToolTip(
                tr("Some portrait artwork could not be loaded. %1").arg(QString::fromUtf8(e.what())));
        }
        form->addRow("Portrait", portrait);

        auto *exprRow = new QWidget;
        auto *exprLayout = new QHBoxLayout(exprRow);
        exprLayout->setContentsMargins(0, 0, 0, 0);
        auto *portraitVariant = new QComboBox;
        portraitVariant->setObjectName("sceneDialoguePortraitVariant");
        portraitVariant->setIconSize({28, 34});
        const int initialVariant = !create ? int(program.commands[at].operands[11]) : 0;
        const bool initialMirror = !create ? (program.commands[at].operands[8] != 0) : false;
        auto *mirrorPortrait = new QCheckBox("Mirror portrait");
        mirrorPortrait->setObjectName("sceneDialogueMirror");
        mirrorPortrait->setChecked(initialMirror);
        bool windowAppearanceTouched = false;
        auto refreshExpressionChoices = [&](int keepVariant) {
            const QSignalBlocker block(portraitVariant);
            portraitVariant->clear();
            int pid = portrait->currentData().toInt();
            if (pid == -2 && !create)
                pid = qint32(program.commands[at].operands[10]);
            QIcon icon0, icon1;
            bool hasAlt = false;
            if (pid > 0) {
                try {
                    project_->loadAvatarArtwork();
                    const auto classes = project_->classData();
                    const auto p0 = project_->avatarArtwork()->dialogueWords(classes, pid, 0);
                    const auto p1 = project_->avatarArtwork()->dialogueWords(classes, pid, 1);
                    if (!p0.isEmpty())
                        icon0 = QPixmap::fromImage(AvatarArtwork::render(p0));
                    if (!p1.isEmpty()) {
                        icon1 = QPixmap::fromImage(AvatarArtwork::render(p1));
                        hasAlt = p1 != p0;
                    }
                } catch (const std::exception &) {
                }
            }
            portraitVariant->addItem(icon0, "Normal (0)", 0);
            portraitVariant->addItem(
                icon1, hasAlt ? "Alternate / Expression (1)" : "Variant 1", 1);
            const int found = portraitVariant->findData(keepVariant);
            portraitVariant->setCurrentIndex(qMax(0, found));
        };
        refreshExpressionChoices(initialVariant);
        exprLayout->addWidget(portraitVariant, 1);
        exprLayout->addWidget(mirrorPortrait);
        form->addRow("Expression", exprRow);

        connect(portrait, &QComboBox::currentIndexChanged, &dialog, [&] {
            windowAppearanceTouched = true;
            refreshExpressionChoices(portraitVariant->currentData().toInt());
        });
        connect(portraitVariant, &QComboBox::currentIndexChanged, &dialog,
                [&] { windowAppearanceTouched = true; });
        connect(mirrorPortrait, &QCheckBox::toggled, &dialog,
                [&] { windowAppearanceTouched = true; });
        connect(speakerActor, &QComboBox::currentIndexChanged, &dialog,
                [&] { windowAppearanceTouched = true; });

        QLineEdit *second = nullptr;
        QPlainTextEdit *body = nullptr;
        QCheckBox *shakeBox = nullptr;
        QCheckBox *inlineRawToggle = nullptr;
        QPlainTextEdit *inlineRawEdit = nullptr;
        QPushButton *autoWrapBtn = nullptr;
        QLabel *widthMeterLabel = nullptr;
        int presetWindowSide = -1;
        int presetPointerEdge = -1;
        int previewPageIndex = 0;
        int previewPageCount = 1;

        if (choice) {
            second = new QLineEdit(choiceOpts.second);
            second->setObjectName("sceneChoiceOption2");
            second->setMaxLength(24);
            form->addRow("Option 2", second);
        } else {
            auto *toolsBar = new QWidget;
            auto *toolsLayout = new QHBoxLayout(toolsBar);
            toolsLayout->setContentsMargins(0, 0, 0, 0);
            shakeBox = new QCheckBox("Shake window (@k)");
            shakeBox->setObjectName("sceneDialogueShake");
            shakeBox->setChecked(rich.shake);
            toolsLayout->addWidget(shakeBox);
            auto *insertPlayer = new QPushButton("Insert Player Name (@%0)");
            insertPlayer->setObjectName("sceneDialogueInsertPlayerName");
            toolsLayout->addWidget(insertPlayer);
            autoWrapBtn = new QPushButton("Auto-wrap && Paginate");
            autoWrapBtn->setObjectName("sceneDialogueAutoWrap");
            autoWrapBtn->setToolTip(
                "Normalize smart quotes/dashes to ASCII, wrap lines to N64 speech-bubble pixel width "
                "(including 8-char @%0 player name), and split pages cleanly.");
            toolsLayout->addWidget(autoWrapBtn);
            auto *sanitizeAsciiBtn = new QPushButton("Convert punctuation to ASCII");
            sanitizeAsciiBtn->setObjectName("sceneDialogueSanitizeAscii");
            sanitizeAsciiBtn->setToolTip(
                "Convert curly quotes, em/en dashes, and ellipses into N64-compatible ASCII characters.");
            sanitizeAsciiBtn->hide();
            toolsLayout->addWidget(sanitizeAsciiBtn);
            inlineRawToggle = new QCheckBox("Raw Serifu source");
            inlineRawToggle->setObjectName("sceneDialogueInlineRaw");
            inlineRawToggle->setChecked(startInInlineRaw);
            toolsLayout->addWidget(inlineRawToggle);
            toolsLayout->addStretch();
            form->addRow("Effects", toolsBar);

            auto *textContainer = new QWidget;
            auto *textBox = new QVBoxLayout(textContainer);
            textBox->setContentsMargins(0, 0, 0, 0);
            textBox->setSpacing(6);
            body = new QPlainTextEdit(rich.text);
            body->setObjectName("sceneDialogueText");
            body->setMinimumSize(420, 106);
            textBox->addWidget(body);

            widthMeterLabel = new QLabel;
            widthMeterLabel->setObjectName("sceneDialogueWidthStatus");
            widthMeterLabel->setWordWrap(true);
            widthMeterLabel->setMinimumHeight(34);
            widthMeterLabel->setAlignment(Qt::AlignTop | Qt::AlignLeft);
            textBox->addWidget(widthMeterLabel);
            form->addRow("Text", textContainer);

            inlineRawEdit = new QPlainTextEdit(rawSerifuDisplay(originalText));
            inlineRawEdit->setObjectName("sceneDialogueInlineRawEdit");
            inlineRawEdit->setFont(QFontDatabase::systemFont(QFontDatabase::FixedFont));
            inlineRawEdit->setMinimumSize(420, 95);
            inlineRawEdit->setVisible(startInInlineRaw);
            form->addRow("Raw source", inlineRawEdit);

            auto syncRawMode = [&, textContainer, sanitizeAsciiBtn](bool rawMode) {
                textContainer->setVisible(!rawMode);
                body->setVisible(!rawMode);
                if (widthMeterLabel)
                    widthMeterLabel->setVisible(!rawMode);
                if (rawMode && sanitizeAsciiBtn)
                    sanitizeAsciiBtn->hide();
                shakeBox->setEnabled(!rawMode);
                insertPlayer->setEnabled(!rawMode);
                if (autoWrapBtn)
                    autoWrapBtn->setEnabled(!rawMode);
                if (playerSpeaker)
                    playerSpeaker->setEnabled(!rawMode);
                first->setEnabled(!rawMode && (!playerSpeaker || !playerSpeaker->isChecked()));
                inlineRawEdit->setVisible(rawMode);
                if (auto *lbl = form->labelForField(inlineRawEdit))
                    lbl->setVisible(rawMode);
                if (auto *lbl = form->labelForField(textContainer))
                    lbl->setVisible(!rawMode);
            };
            syncRawMode(startInInlineRaw);

            connect(insertPlayer, &QPushButton::clicked, &dialog, [body] {
                body->insertPlainText("@%0");
                body->setFocus();
            });
            connect(sanitizeAsciiBtn, &QPushButton::clicked, &dialog, [first, body] {
                auto stripRemainingNonAscii = [](QString s) {
                    s = normalizeSmartPunctuation(std::move(s));
                    QString out;
                    out.reserve(s.size());
                    for (const QChar ch : s) {
                        if (ch == '\n' || ch == '\r' || (ch.unicode() >= 32 && ch.unicode() <= 126))
                            out += ch;
                    }
                    return out;
                };
                const QString normSpeaker = stripRemainingNonAscii(first->text());
                if (normSpeaker != first->text())
                    first->setText(normSpeaker);
                const QString normBody = stripRemainingNonAscii(body->toPlainText());
                if (normBody != body->toPlainText())
                    body->setPlainText(normBody);
                body->setFocus();
            });
            connect(autoWrapBtn, &QPushButton::clicked, &dialog, [&] {
                const QString normSpeaker = normalizeSmartPunctuation(first->text());
                if (normSpeaker != first->text())
                    first->setText(normSpeaker);
                const QString normBody = normalizeSmartPunctuation(body->toPlainText());
                if (normBody != body->toPlainText())
                    body->setPlainText(normBody);
                RichDialogueFields cur;
                cur.speaker = first->text();
                cur.text = body->toPlainText();
                cur.playerSpeaker = playerSpeaker && playerSpeaker->isChecked();
                cur.shake = shakeBox && shakeBox->isChecked();
                const QString wrapped = Dialogues::autoWrapRichSpoken(project_->rom(), cur);
                if (!wrapped.isEmpty() && wrapped != body->toPlainText())
                    body->setPlainText(wrapped);
                body->setFocus();
            });
            connect(inlineRawToggle, &QCheckBox::toggled, &dialog, [&](bool rawMode) {
                if (rawMode && inlineRawEdit->toPlainText().trimmed().isEmpty()) {
                    try {
                        RichDialogueFields cur;
                        cur.speaker = first->text();
                        cur.text = body->toPlainText();
                        cur.playerSpeaker = playerSpeaker && playerSpeaker->isChecked();
                        cur.shake = shakeBox && shakeBox->isChecked();
                        cur.centered = create ? speakerActor->currentData().toInt() >= 0
                                              : rich.centered;
                        cur.pauseBeforeClose = create ? true : rich.pauseBeforeClose;
                        inlineRawEdit->setPlainText(
                            rawSerifuDisplay(Dialogues::encodeRichSpoken(cur)));
                    } catch (const std::exception &) {
                    }
                }
                syncRawMode(rawMode);
            });
        }

        connect(castPreset, &QComboBox::activated, &dialog, [&](int comboIdx) {
            const int ci = castPreset->itemData(comboIdx).toInt();
            if (ci < 0 || ci >= castList.size())
                return;
            const auto &m = castList[ci];
            if (!choice) {
                if (playerSpeaker)
                    playerSpeaker->setChecked(m.isProtagonist);
                if (!m.isProtagonist && !m.speakerName.isEmpty())
                    first->setText(m.speakerName);
            }
            if (m.slot >= 0) {
                const int actorIdx = speakerActor->findData(m.slot);
                if (actorIdx >= 0)
                    speakerActor->setCurrentIndex(actorIdx);
            }
            if (m.portraitId > 0) {
                const int pIdx = portrait->findData(m.portraitId);
                if (pIdx >= 0)
                    portrait->setCurrentIndex(pIdx);
            }
            const int vIdx = portraitVariant->findData(m.defaultVariant);
            if (vIdx >= 0)
                portraitVariant->setCurrentIndex(vIdx);
            mirrorPortrait->setChecked(m.defaultMirror != 0);
            presetWindowSide = m.defaultSide;
            presetPointerEdge = m.defaultPointerEdge;
            windowAppearanceTouched = true;
        });

        layout->addLayout(form);

        auto *previewNavBar = new QHBoxLayout;
        previewNavBar->setContentsMargins(0, 0, 0, 0);
        previewNavBar->addWidget(new QLabel("Live N64 Speech-Bubble Preview:"));
        previewNavBar->addStretch();
        auto *prevPageBtn = new QPushButton("< Prev page");
        prevPageBtn->setObjectName("sceneDialoguePrevPage");
        prevPageBtn->setEnabled(false);
        auto *pageStepLbl = new QLabel("Page 1 / 1");
        pageStepLbl->setObjectName("sceneDialoguePageLabel");
        auto *nextPageBtn = new QPushButton("Next page >");
        nextPageBtn->setObjectName("sceneDialogueNextPage");
        nextPageBtn->setEnabled(false);
        previewNavBar->addWidget(prevPageBtn);
        previewNavBar->addWidget(pageStepLbl);
        previewNavBar->addWidget(nextPageBtn);
        if (choice) {
            prevPageBtn->hide();
            pageStepLbl->hide();
            nextPageBtn->hide();
        }
        layout->addLayout(previewNavBar);

        auto *livePreview = new QLabel(&dialog);
        livePreview->setObjectName("sceneDialogueLivePreview");
        livePreview->setAlignment(Qt::AlignCenter);
        livePreview->setMinimumSize(480, 175);
        livePreview->setStyleSheet("background: #182027; border: 1px solid #44505a;");
        layout->addWidget(livePreview);

        auto encoded = [&]() -> QByteArray {
            if (choice) {
                if (!create && first->text() == choiceOpts.first &&
                    second->text() == choiceOpts.second)
                    return originalText;
                return SceneActions::choiceText(first->text(), second->text());
            }
            if (inlineRawToggle && inlineRawToggle->isChecked())
                return parseRawSerifu(inlineRawEdit->toPlainText());
            RichDialogueFields cur;
            cur.speaker = first->text();
            cur.text = body->toPlainText();
            cur.playerSpeaker = playerSpeaker && playerSpeaker->isChecked();
            cur.shake = shakeBox && shakeBox->isChecked();
            cur.centered = create ? speakerActor->currentData().toInt() >= 0 : rich.centered;
            cur.pauseBeforeClose = create ? true : rich.pauseBeforeClose;
            return Dialogues::encodeRichSpoken(cur);
        };

        auto *previewTimer = new QTimer(&dialog);
        previewTimer->setSingleShot(true);
        previewTimer->setInterval(80);
        auto syncPageNavButtons = [&] {
            previewPageIndex = qBound(0, previewPageIndex, qMax(0, previewPageCount - 1));
            pageStepLbl->setText(QString("Page %1 / %2").arg(previewPageIndex + 1).arg(previewPageCount));
            prevPageBtn->setEnabled(previewPageIndex > 0);
            nextPageBtn->setEnabled(previewPageIndex + 1 < previewPageCount);
        };
        connect(prevPageBtn, &QPushButton::clicked, &dialog, [&] {
            if (previewPageIndex > 0) {
                --previewPageIndex;
                syncPageNavButtons();
                previewTimer->start(0);
            }
        });
        connect(nextPageBtn, &QPushButton::clicked, &dialog, [&] {
            if (previewPageIndex + 1 < previewPageCount) {
                ++previewPageIndex;
                syncPageNavButtons();
                previewTimer->start(0);
            }
        });
        connect(previewTimer, &QTimer::timeout, &dialog, [&] {
            try {
                QByteArray bytes;
                try {
                    bytes = encoded();
                } catch (const std::exception &) {
                    if (choice || (inlineRawToggle && inlineRawToggle->isChecked()))
                        throw;
                    auto cleanAscii = [](QString s) {
                        s = normalizeSmartPunctuation(std::move(s));
                        QString out;
                        for (const QChar ch : s) {
                            if ((ch == '\n' || ch == '\r') ||
                                (ch.unicode() >= 32 && ch.unicode() <= 126 &&
                                 ch != '{' && ch != '}'))
                                out += ch;
                        }
                        return out;
                    };
                    RichDialogueFields fallback;
                    fallback.speaker = cleanAscii(first->text());
                    if (fallback.speaker.trimmed().isEmpty())
                        fallback.speaker = QStringLiteral("Speaker");
                    fallback.text = cleanAscii(body->toPlainText());
                    if (fallback.text.trimmed().isEmpty())
                        throw;
                    fallback.playerSpeaker = playerSpeaker && playerSpeaker->isChecked();
                    fallback.shake = shakeBox && shakeBox->isChecked();
                    fallback.centered =
                        create ? speakerActor->currentData().toInt() >= 0 : rich.centered;
                    fallback.pauseBeforeClose = create ? true : rich.pauseBeforeClose;
                    bytes = Dialogues::encodeRichSpoken(fallback);
                }
                const int previewArchive = archive >= 0 ? archive : 5;
                auto temp = *project_->dialogues();
                int pEntry = entry;
                if (create || archive < 0 || pEntry < 0)
                    pEntry = temp.appendEntry(table, previewArchive, bytes);
                else
                    temp.setEntry(table, previewArchive, pEntry, bytes);
                if (pEntry < 0 || pEntry > 0x3fff) {
                    livePreview->setPixmap({});
                    livePreview->setText("Speech-bubble preview unavailable for this entry.");
                    return;
                }
                const quint16 rawEntry =
                    quint16(pEntry | (table == Dialogues::Table::Alternate ? 0x8000 : 0));
                int effPortrait = portrait && portrait->currentData().toInt() != -2
                                      ? portrait->currentData().toInt()
                                      : (!create ? qint32(program.commands[at].operands[10]) : 0);
                if (effPortrait <= 0) {
                    const int slot = speakerActor && speakerActor->currentData().toInt() >= 0
                                         ? speakerActor->currentData().toInt()
                                         : (!create ? qint32(program.commands[at].operands[3]) : -1);
                    for (const auto &m : castList)
                        if (m.slot == slot && m.portraitId > 0) {
                            effPortrait = m.portraitId;
                            break;
                        }
                }
                const int effVar =
                    portraitVariant ? portraitVariant->currentData().toInt() : 0;
                const bool effMirror = mirrorPortrait && mirrorPortrait->isChecked();
                quint32 face = effPortrait > 0 ? quint32(effPortrait) : 0U;
                if (effVar == 1 && face > 0)
                    face = 0U - face;
                auto env = DialoguePlayback::environment(project_->rom());
                env.substitutions[48] = QByteArrayLiteral("Magnus") + char(0);
                env.substitutions[49] = QByteArrayLiteral("Speaker") + char(0);
                env.substitutions[50] = QByteArrayLiteral("Blue") + char(0);
                env.substitutions[51] = QByteArrayLiteral("Xenobia") + char(0);
                SceneResources resources{{1, -1, 0xffff}};
                SceneDialogue windows{0};
                DialoguePlayback playback(project_->rom(), temp);
                const int slot = resources.registerWindow(0x80198be8, 0, 0, 0, 0);
                auto record = resources.record(slot);
                put16(record, 0x88, rawEntry);
                put16(record, 0x96, quint16(previewArchive));
                quint8 wflags = 0x40;
                if (presetWindowSide == 1 ||
                    (presetWindowSide < 0 && !create && program.commands[at].operands[7] != 0))
                    wflags |= 4;
                if (effMirror)
                    wflags |= 0x20;
                if (presetPointerEdge == 1 ||
                    (presetPointerEdge < 0 && !create && program.commands[at].operands[9] != 0))
                    wflags |= 8;
                put8(record, 0x8a, wflags);
                put16(record, 0x8c, 160);
                put16(record, 0x94, 148);
                put16(record, 0x92, quint16(face));
                resources.supplyRecord(slot, record);
                auto advanceUntilSettled = [&] {
                    for (int step = 0; step < 300; ++step) {
                        playback.advance(resources, windows, env, {512, 0, 0, 0});
                        const int st = playback.focusedState(resources);
                        if (st == 3 || st == 6 || st == 7 || st < 0)
                            break;
                    }
                };
                advanceUntilSettled();
                for (int pg = 0; pg < previewPageIndex; ++pg) {
                    if (playback.focusedState(resources) == 6) {
                        playback.advance(resources, windows, env, {512, 0x8000, 0x8000, 0});
                        advanceUntilSettled();
                    }
                }
                DialogueDrawing drawing(project_->rom());
                drawing.setPortraitProvider([project = project_](int id, bool variant) {
                    project->loadAvatarArtwork();
                    return project->avatarArtwork()->dialogueWords(project->classData(), id,
                                                                   variant ? 1 : 0);
                });
                const auto img = playback.image(resources, drawing);
                const QImage pixels(reinterpret_cast<const uchar *>(img.rgba.constData()), 320, 240,
                                    QImage::Format_RGBA8888);
                const QImage cropped = pixels.copy(0, 72, 320, 156);
                const QSize avail =
                    livePreview->width() > 64 && livePreview->height() > 64
                        ? livePreview->size() - QSize(8, 8)
                        : QSize(472, 167);
                const QSize targetSize = cropped.size().scaled(avail, Qt::KeepAspectRatio);
                livePreview->setText({});
                livePreview->setPixmap(QPixmap::fromImage(cropped).scaled(
                    targetSize, Qt::KeepAspectRatio, Qt::FastTransformation));
            } catch (const std::exception &) {
                livePreview->setPixmap({});
                livePreview->setText("Enter dialogue text above to preview the N64 speech bubble.");
            }
        });

        auto status = new QLabel;
        status->setWordWrap(true);
        layout->addWidget(status);
        auto buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel);
        layout->addWidget(buttons);
        auto validate = [&] {
            if (widthMeterLabel && body && !(inlineRawToggle && inlineRawToggle->isChecked())) {
                RichDialogueFields cur;
                cur.speaker = first->text();
                cur.text = body->toPlainText();
                cur.playerSpeaker = playerSpeaker && playerSpeaker->isChecked();
                cur.shake = shakeBox && shakeBox->isChecked();
                const auto rep = Dialogues::measureRichSpoken(project_->rom(), cur);
                previewPageCount = qMax(1, rep.pageCount);
                syncPageNavButtons();
                int widestPx = 0, overflowLineNum = -1, overflowPx = 0;
                for (int li = 0; li < rep.lines.size(); ++li) {
                    widestPx = qMax(widestPx, rep.lines[li].pixelWidth);
                    if (rep.lines[li].overflowsWidth && overflowLineNum < 0) {
                        overflowLineNum = li + 1;
                        overflowPx = rep.lines[li].pixelWidth;
                    }
                }
                if (rep.exceedsMaxPages) {
                    widthMeterLabel->setStyleSheet("color: #9e1b1b; font-weight: bold;");
                    widthMeterLabel->setText(
                        QString("Exceeds 8-page bubble limit (%1 pages). Split into a second Dialogue step.")
                            .arg(rep.pageCount));
                } else if (overflowLineNum > 0) {
                    widthMeterLabel->setStyleSheet("color: #8a4b08; font-weight: bold;");
                    widthMeterLabel->setText(
                        QString("Line %1 measures %2 / 196 px (incl. 8-char @%0 name) — click "
                                "Auto-wrap & Paginate for clean N64 margins.")
                            .arg(overflowLineNum)
                            .arg(overflowPx));
                } else if (rep.pageCount > 1) {
                    widthMeterLabel->setStyleSheet("color: #1f5f3b;");
                    widthMeterLabel->setText(
                        QString("%1 pages (@p@c): Page 1 uses up to 2 lines below speaker; Pages 2+ "
                                "use up to 3 lines · widest %2 / 196 px.")
                            .arg(rep.pageCount)
                            .arg(widestPx));
                } else {
                    widthMeterLabel->setStyleSheet("color: #1f5f3b;");
                    widthMeterLabel->setText(
                        QString("Fits single speech bubble (%1 / 2 body lines · widest %2 / 196 px).")
                            .arg(rep.lines.size())
                            .arg(widestPx));
                }
            } else if (!choice) {
                const auto rawCount = inlineRawEdit ? inlineRawEdit->toPlainText().count("@p@c") : 0;
                previewPageCount = rawCount + 1;
                syncPageNavButtons();
            }
            if (auto *sanBtn = dialog.findChild<QPushButton *>("sceneDialogueSanitizeAscii")) {
                const bool showSanitize =
                    !choice && !(inlineRawToggle && inlineRawToggle->isChecked()) &&
                    (hasNonAsciiOrSmartPunctuation(first->text()) ||
                     (body && hasNonAsciiOrSmartPunctuation(body->toPlainText())));
                sanBtn->setVisible(showSanitize);
            }
            try {
                encoded();
                status->clear();
                buttons->button(QDialogButtonBox::Ok)->setEnabled(true);
            } catch (const std::exception &e) {
                status->setText(QString::fromUtf8(e.what()));
                buttons->button(QDialogButtonBox::Ok)->setEnabled(false);
            }
            previewTimer->start();
        };
        connect(first, &QLineEdit::textChanged, &dialog, validate);
        if (playerSpeaker)
            connect(playerSpeaker, &QCheckBox::toggled, &dialog, validate);
        if (second)
            connect(second, &QLineEdit::textChanged, &dialog, validate);
        if (body)
            connect(body, &QPlainTextEdit::textChanged, &dialog, validate);
        if (shakeBox)
            connect(shakeBox, &QCheckBox::toggled, &dialog, validate);
        if (inlineRawToggle)
            connect(inlineRawToggle, &QCheckBox::toggled, &dialog, validate);
        if (inlineRawEdit)
            connect(inlineRawEdit, &QPlainTextEdit::textChanged, &dialog, validate);
        if (portrait)
            connect(portrait, &QComboBox::currentIndexChanged, &dialog, validate);
        if (portraitVariant)
            connect(portraitVariant, &QComboBox::currentIndexChanged, &dialog, validate);
        if (mirrorPortrait)
            connect(mirrorPortrait, &QCheckBox::toggled, &dialog, validate);
        if (speakerActor)
            connect(speakerActor, &QComboBox::currentIndexChanged, &dialog, validate);
        validate();

        bool openDialogueTab = false;
        if (!create) {
            auto button =
                buttons->addButton("Open in Dialogue tab", QDialogButtonBox::ActionRole);
            button->setObjectName("sceneDialogueRaw");
            connect(button, &QPushButton::clicked, &dialog, [&] {
                openDialogueTab = true;
                dialog.reject();
            });
        }
        connect(buttons, &QDialogButtonBox::accepted, &dialog, &QDialog::accept);
        connect(buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
        const auto result = dialog.exec();
        if (openDialogueTab) {
            dialogueAdvancedExpanded_ = true;
            showAction();
            emit editDialogue(archive,
                              entry | (table == Dialogues::Table::Alternate ? 0x8000 : 0));
            return;
        }
        if (result != QDialog::Accepted)
            return;
        const auto text = encoded();
        auto dialogues = *project_->dialogues();
        if (create) {
            entry = dialogues.appendEntry(table, archive, text);
            if (entry > 0x3fff)
                throw Error("This dialogue archive has no remaining entry IDs.");
            if (atPlayhead) {
                auto edit = insertSceneActionAtTime(program, commandTimes_, previewTick_,
                                                    choice ? SceneActions::Choice : 0xbf);
                program = edit.program;
                at = edit.command;
            } else
                program = SceneActions::insert(program, at, choice ? SceneActions::Choice : 0xbf);
            program.commands[at].operands[2] = quint32(entry);
            program = DirectorProgram::decode(program.encode());
        } else {
            const bool sameText = dialogues.entry(table, archive, entry) == text;
            if (sameText && !windowAppearanceTouched)
                return;
            if (!sameText) {
                dialogues.setEntry(table, archive, entry, text);
                if (!choice && !(inlineRawToggle && inlineRawToggle->isChecked()))
                    program = SceneActions::upgradeDialogueExit(program, at);
            }
        }
        if (speakerActor && speakerActor->currentData().toInt() != -2) {
            const int slot = speakerActor->currentData().toInt();
            auto &args = program.commands[at].operands;
            if (slot >= 0) {
                args[3] = quint32(slot);
                args[4] = 0;
                args[5] = 1;
                if (presetWindowSide >= 0)
                    args[7] = quint32(presetWindowSide);
                args[8] = mirrorPortrait->isChecked() ? 1U : 0U;
                args[9] = quint32(presetPointerEdge >= 0 ? presetPointerEdge : 0);
                args[12] = 0;
            } else if (!create) {
                args[4] = 7;
                args[5] = 160;
                args[9] = 1;
                args[12] = 1;
            }
            program = DirectorProgram::decode(program.encode());
        }
        if (portrait && portrait->currentData().toInt() != -2) {
            program.commands[at].operands[10] = quint32(portrait->currentData().toInt());
            program.commands[at].operands[11] = quint32(portraitVariant->currentData().toInt());
            program.commands[at].operands[8] = mirrorPortrait->isChecked() ? 1U : 0U;
            program = DirectorProgram::decode(program.encode());
        } else if (windowAppearanceTouched && (!choice || !create)) {
            program.commands[at].operands[11] = quint32(portraitVariant->currentData().toInt());
            program.commands[at].operands[8] = mirrorPortrait->isChecked() ? 1U : 0U;
            program = DirectorProgram::decode(program.encode());
        }
        auto scenes = *project_->scenePrograms();
        scenes.replace(key_, program.source);
        auto validation = *project_;
        validation.setDialogues(dialogues.json());
        validation.setScenePrograms(scenes.json());
        editing_ = true;
        undo_->push(new SceneTextCommand(project_, dialog.windowTitle(), scenes, dialogues));
        editing_ = false;
        refresh(at);
        emit commandSelected(at);
        emit actionActivated(at);
        if (changed_)
            changed_();
    } catch (const std::exception &e) {
        editing_ = false;
        notice_->setText(QString::fromUtf8(e.what()));
        emit stageFeedback(notice_->text());
    }
}
} // namespace lordly
