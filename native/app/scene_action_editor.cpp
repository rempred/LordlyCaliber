#include "app/content_refresh.h"
#include "app/scene_action_editor.h"
#include "app/scene_command_editor.h"
#include "engine/actor_art.h"
#include "engine/scene_ribbons.h"
#include "engine/scene_timed_authoring.h"
#include <QCheckBox>
#include <QComboBox>
#include <QDialog>
#include <QDialogButtonBox>
#include <QFormLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QInputDialog>
#include <QListWidget>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QScrollArea>
#include <QSignalBlocker>
#include <QSplitter>
#include <QUndoStack>
#include <QVBoxLayout>
#include <cmath>
namespace lordly {
namespace {
std::optional<QPair<QString, QString>> authoredWords(Project &project,
                                                     const DirectorCommand &command, bool choice) {
    if (command.opcode != 0xbf)
        return {};
    const auto &a = command.operands;
    if (a[1] > 65535 || a[2] > 65535 || (a[2] & 0x4000))
        return {};
    try {
        project.loadDialogues();
        const auto table = a[2] & 0x8000 ? Dialogues::Table::Alternate : Dialogues::Table::Primary;
        const auto text = project.dialogues()->entry(table, int(a[1]), int(a[2] & 0x3fff));
        return choice ? SceneActions::choiceOptions(text) : Dialogues::spokenFields(text);
    } catch (const Error &) {
        return {};
    }
}

class SceneStoryCommand final : public QUndoCommand {
  public:
    SceneStoryCommand(Project *p,const QString &name,const ScenePrograms &scenes,const SceneEvents &events):QUndoCommand(name),p_(p),beforeScenes_(p->scenePrograms()->json()),beforeEvents_(p->sceneEvents()->json()),afterScenes_(scenes.json()),afterEvents_(events.json()){}
    void undo()override{p_->setScenePrograms(beforeScenes_);p_->setSceneEvents(beforeEvents_);}
    void redo()override{p_->setSceneEvents(afterEvents_);p_->setScenePrograms(afterScenes_);}
  private: Project *p_;QJsonObject beforeScenes_,beforeEvents_,afterScenes_,afterEvents_;
};
class SceneTextCommand final : public QUndoCommand {
  public:
    SceneTextCommand(Project *project, const QString &label, const ScenePrograms &scenes,
                     const Dialogues &dialogues)
        : QUndoCommand(label), project_(project), beforeScenes_(project->scenePrograms()->json()),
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
    auto help =
        new QLabel("Steps run in script order. Positions use game units; durations use updates.");
    help->setWordWrap(true);
    layout->addWidget(help);
    auto split = new QSplitter(Qt::Vertical);
    split->setChildrenCollapsible(false);
    list_ = new QListWidget;
    list_->setObjectName("sceneActionList");
    list_->setMinimumHeight(65);
    split->addWidget(list_);
    auto area = new QScrollArea;
    area->setWidgetResizable(true);
    area->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    area->setMinimumHeight(90);
    auto form = new QWidget;
    fields_ = new QFormLayout(form);
    fields_->setContentsMargins(6, 6, 6, 6);
    area->setWidget(form);
    split->addWidget(area);
    split->setSizes({175, 310});
    layout->addWidget(split, 1);
    auto addTargetRow = new QHBoxLayout;
    kind_ = new QComboBox;
    kind_->setObjectName("sceneActionKind");
    kind_->setSizeAdjustPolicy(QComboBox::AdjustToMinimumContentsLengthWithIcon);
    kind_->setMinimumContentsLength(10);
    const auto kinds = SceneActions::kinds();
    for (auto [kind, label] : kinds.asKeyValueRange())
        kind_->addItem(label, kind);
    kind_->setCurrentIndex(kind_->findData(7));
    addTargetRow->addWidget(kind_, 1);
    position_ = new QComboBox;
    position_->setObjectName("sceneActionPosition");
    position_->setSizeAdjustPolicy(QComboBox::AdjustToMinimumContentsLengthWithIcon);
    position_->setMinimumContentsLength(12);
    addTargetRow->addWidget(position_, 1);
    layout->addLayout(addTargetRow);
    auto addButtonsRow = new QHBoxLayout;
    insert_ = new QPushButton("Add");
    insert_->setObjectName("sceneActionInsert");
    insert_->setToolTip("Add action at the chosen position.");
    addButtonsRow->addWidget(insert_);
    insertTimed_ = new QPushButton("At playhead");
    insertTimed_->setObjectName("sceneActionInsertAtPlayhead");
    insertTimed_->setToolTip("Insert at the preview's current update. Timed waits are split while preserving their remaining duration.");
    addButtonsRow->addWidget(insertTimed_);
    move_ = new QPushButton("Move");
    move_->setObjectName("sceneActionMove");
    move_->setToolTip("Move the selected action to the chosen position.");
    addButtonsRow->addWidget(move_);
    remove_ = new QPushButton("Remove");
    remove_->setObjectName("sceneActionRemove");
    remove_->setToolTip("Remove the selected action.");
    addButtonsRow->addWidget(remove_);
    layout->addLayout(addButtonsRow);
    hold_ = new QPushButton("Hold until finished");
    hold_->setObjectName("sceneHoldUntilFinished");
    hold_->hide();
    layout->addWidget(hold_);
    exitWarning_ = new QLabel; exitWarning_->setObjectName("sceneExitWarning"); exitWarning_->setWordWrap(true); layout->addWidget(exitWarning_);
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
        const int row = list_->currentRow();
        if (!key_ || row < 0 || row >= actions_.size() || property("invalidEdits").toBool())
            return;
        const auto program = project_->scenePrograms()->program(key_);
        const auto &c = program.commands[actions_[row].command];
        if (c.opcode == 0xbf)
            changeDialogue(false, actions_[row].name == "Choice");
    });
    positionPick_ = new QPushButton("Choose position in preview");
    positionPick_->setObjectName("sceneActionChoosePosition");
    positionPick_->hide();
    layout->addWidget(positionPick_);
    connect(positionPick_, &QPushButton::clicked, this, [this] {
        const int row = list_->currentRow();
        if (!key_ || row < 0 || row >= actions_.size() || property("invalidEdits").toBool())
            return;
        const int at = actions_[row].command;
        const auto c = project_->scenePrograms()->program(key_).commands[at];
        if ((c.opcode == 3 || c.opcode == 0x14 || c.opcode == 7) && c.operands[0] < 28)
            emit choosePosition(at, int(c.operands[0]));
    });
    discard_ = new QPushButton("Discard incomplete input");
    discard_->setObjectName("sceneActionDiscard");
    discard_->setEnabled(false);
    layout->addWidget(discard_);
    connect(list_, &QListWidget::currentRowChanged, this, [this](int row) {
        if (editing_ || property("invalidEdits").toBool())
            return;
        showAction();
        if (row >= 0 && row < actions_.size()) {
            emit commandSelected(actions_[row].command);
            emit actionActivated(actions_[row].command);
        }
    });
    connect(kind_, &QComboBox::currentIndexChanged, this, [this] { updateStructureControls(); });
    connect(position_, &QComboBox::currentIndexChanged, this,
            [this] { updateStructureControls(); });
    connect(insert_, &QPushButton::clicked, this, [this] { changeStructure(Change::Add); });
    connect(remove_, &QPushButton::clicked, this, [this] { changeStructure(Change::Remove); });
    connect(move_, &QPushButton::clicked, this, [this] { changeStructure(Change::Move); });
    connect(discard_, &QPushButton::clicked, this, [this] {
        editing_ = true;
        validity(true);
        showAction();
        editing_ = false;
        if (changed_)
            changed_();
    });
    watchContentChanges(undo_, this, [this] { refreshClassChoices(); });
}
void SceneActionEditor::validity(bool valid) {
    const bool wasInvalid = property("invalidEdits").toBool();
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
    exitWarning_->clear(); hold_->hide(); exitWord_ = -1;
    refresh(command);
}
bool SceneActionEditor::selectSprite(int slot) {
    if (editing_ || property("invalidEdits").toBool() || !key_ || slot < 0 || slot >= 30)
        return false;
    const auto program = project_->scenePrograms()->program(key_);
    int selected = -1;
    for (int row = 0; row < actions_.size(); ++row) {
        const auto &command = program.commands[actions_[row].command];
        if (command.opcode != 0x46 && command.opcode != 0x63 && command.opcode != 0x64 &&
            command.opcode != 0x66)
            continue;
        const auto value = command.operands[0];
        if ((value & 0xffffff00U) == 0x08880000U)
            continue;
        if ((command.opcode == 0x66 ? qint32(value) : int(quint8(value))) != slot)
            continue;
        if (selected < 0)
            selected = row;
        if (command.opcode == 0x46 ||
            (command.opcode == 0x63 && command.operands[9] == quint32(-1))) {
            selected = row;
            break;
        }
    }
    if (selected < 0)
        return false;
    const QSignalBlocker guard(list_);
    list_->setCurrentRow(selected);
    showAction();
    emit commandSelected(actions_[selected].command);
    return true;
}
bool SceneActionEditor::selectActor(int slot) {
    if (editing_ || property("invalidEdits").toBool() || !key_ || slot < 0 || slot > 27)
        return false;
    const auto program = project_->scenePrograms()->program(key_);
    int selected = -1;
    for (int row = 0; row < actions_.size(); ++row) {
        const auto &action = actions_[row];
        if (action.actorOperand < 0)
            continue;
        const auto &command = program.commands[action.command];
        if (qint32(SceneActions::actorSlotWord(command, action.actorOperand)) != slot)
            continue;
        if (selected < 0)
            selected = row;
        if (command.opcode == 0x14) {
            selected = row;
            break;
        }
    }
    if (selected < 0)
        return false;
    const QSignalBlocker guard(list_);
    list_->setCurrentRow(selected);
    showAction();
    emit commandSelected(actions_[selected].command);
    return true;
}
void SceneActionEditor::selectCommand(int command) {
    if (editing_ || property("invalidEdits").toBool())
        return;
    const QSignalBlocker block(list_);
    for (int row = int(actions_.size()) - 1; row >= 0; --row)
        if (command >= actions_[row].command &&
            command < actions_[row].command + actions_[row].commandCount) {
            if (list_->currentRow() != row) {
                list_->setCurrentRow(row);
                showAction();
            }
            return;
        }
    list_->setCurrentRow(-1);
    showAction();
}
void SceneActionEditor::refresh(int command) {
    QMap<int, QString> dialogueLabels, branchAnswers;
    commandTimes_.clear(); activeWord_ = -2;
    const QSignalBlocker block(list_);
    list_->clear();
    actions_.clear();
    const QSignalBlocker positionBlock(position_);
    const auto priorPosition = position_->currentData().toInt();
    position_->clear();
    if (key_) {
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
        const auto choices = SceneActions::choices(program);
        QMap<int, QPair<QString, QString>> answerPairs;
        for (const auto &choice : choices)
            if (const auto words = authoredWords(*project_, program.commands[choice.command], true))
                answerPairs.insert(choice.command, *words);
        for (const auto &action : actions_) {
            QString branch;
            for (const auto &choice : choices) {
                const int option = choice.option(action.command);
                if (!option) continue;
                branch = tr("Option %1 · ").arg(option);
                if (const auto it = answerPairs.constFind(choice.command); it != answerPairs.cend()) {
                    const auto &answer = option == 1 ? it->first : it->second;
                    branch += tr("“%1” · ").arg(answer);
                    branchAnswers.insert(action.command, answer);
                }
            }
            const auto &step = program.commands[action.command];
            QString title = action.name;
            if (const auto words = authoredWords(*project_, step, action.name == "Choice")) {
                const auto caption =
                    action.name == "Choice"
                        ? tr("%1 / %2").arg(words->first, words->second)
                        : tr("%1: %2").arg(words->first, words->second.simplified());
                title += " · " + caption;
                dialogueLabels.insert(action.command, caption);
            }
            auto item =
                new QListWidgetItem(branch + title + tr(" · word %1").arg(step.word), list_);
            item->setData(Qt::UserRole, action.command);
            item->setData(Qt::UserRole + 2, item->text());
        }
        for (int row = int(actions_.size()) - 1; row >= 0; --row)
            if (command >= actions_[row].command &&
                command < actions_[row].command + actions_[row].commandCount) {
                list_->setCurrentRow(row);
                break;
            }
    }
    emit dialogueLabelsChanged(key_, dialogueLabels, branchAnswers);
    showAction();
}
void SceneActionEditor::updateTimeline(SceneId id, const QMap<int, int> &times, int word, int tick) {
    if (key_ != id) return;
    previewTick_ = tick;
    if (commandTimes_ == times && activeWord_ == word) return;
    commandTimes_ = times; activeWord_ = word;
    if (!key_) return;
    const auto program = project_->scenePrograms()->program(key_);
    const QSignalBlocker block(list_);
    for (int row = 0; row < actions_.size(); ++row) {
        const auto &action = actions_[row];
        const int start = program.commands[action.command].word;
        const int end = action.command + action.commandCount < program.commands.size()
                            ? program.commands[action.command + action.commandCount].word : program.source.size() / 4;
        auto item = list_->item(row);
        QString label = item->data(Qt::UserRole + 2).toString();
        if (times.contains(start)) label += QString(" · update %1 (%2 s)").arg(times[start]).arg(times[start] / 60., 0, 'f', 2);
        const bool active = word >= start && word < end;
        auto font = item->font(); font.setBold(active); item->setFont(font);
        if (active) label.prepend("At playhead · ");
        item->setText(label);
    }
}
void SceneActionEditor::reportExit(SceneId id, int word, const QSet<int> &actors, bool fade, int pan, bool paused) {
    if (id != key_) return;
    exitWord_ = word; unfinishedActors_ = actors; unfinishedFade_ = fade; unfinishedPan_ = pan;
    const bool cutOff = word >= 0 && (!actors.isEmpty() || fade || pan > 0);
    hold_->setVisible(cutOff); hold_->setEnabled(cutOff && !paused && !property("invalidEdits").toBool());
    QStringList pending;
    auto orderedSlots = actors.values(); std::sort(orderedSlots.begin(), orderedSlots.end());
    for (int slot : orderedSlots) pending << QString("Actor %1 movement").arg(slot);
    if (fade) pending << "screen fade";
    if (pan > 0) pending << QString("camera pan (%1 updates remaining)").arg(pan);
    exitWarning_->setText(!cutOff ? QString{} : "This exit cuts short: " + pending.join(", ") +
        (paused ? ". Resume paused movement before adding a completion wait." : ". Hold until finished adds waits before the exit."));
}
void SceneActionEditor::insertAtPlayhead() {
    if (!key_ || property("invalidEdits").toBool()) { emit stageFeedback("Finish the invalid fields in Step details first."); return; }
    try {
        const int tick = previewTick_;
        const auto edit = insertSceneActionAtTime(project_->scenePrograms()->program(key_), commandTimes_, tick, kind_->currentData().toUInt());
        auto next = *project_->scenePrograms(); next.replace(key_, edit.program.source);
        editing_ = true; pushSceneProgramChange(project_, undo_, "Add action at playhead", next); editing_ = false;
        refresh(edit.command); emit commandSelected(edit.command);
        if (changed_) changed_();
        emit previewUpdateRequested(tick);
    } catch (const std::exception &e) { editing_ = false; notice_->setText(QString::fromUtf8(e.what())); emit stageFeedback(notice_->text()); }
}
void SceneActionEditor::placeActorAtPlayhead(int slot, SceneVector position) {
    if (!key_ || property("invalidEdits").toBool()) { emit stageFeedback("Finish the invalid fields in Step details first."); return; }
    try {
        const int tick = previewTick_;
        const auto program = project_->scenePrograms()->program(key_);
        auto edit = placeSceneActorAtTime(program, commandTimes_, tick, slot, position,
                                          moveTool_ ? moveDuration_ : 0);
        if (moveTool_ && waitForMove_)
            edit.program = SceneActions::setCompletion(edit.program, edit.command, true);
        auto next = *project_->scenePrograms(); next.replace(key_, edit.program.source);
        editing_ = true; pushSceneProgramChange(project_, undo_, moveTool_ ? "Move actor" : "Reposition actor", next); editing_ = false;
        refresh(edit.command); emit commandSelected(edit.command);
        if (changed_) changed_();
        emit previewUpdateRequested(qMax(1,tick));
        emit stageFeedback(moveTool_ ? tr("Actor %1 moves over %2 updates. Press Play to watch.").arg(slot).arg(moveDuration_)
                                     : tr("Repositioned Actor %1.").arg(slot));
    } catch (const std::exception &e) { editing_ = false; notice_->setText(QString::fromUtf8(e.what())); emit stageFeedback(notice_->text()); }
}
void SceneActionEditor::setPlacementMode(bool move,int duration,bool wait){moveTool_=move;moveDuration_=duration;waitForMove_=wait;}
void SceneActionEditor::addAtPlayhead(quint32 kind){
    kind_->setCurrentIndex(kind_->findData(kind));
    if(kind==0xbf||kind==SceneActions::Choice){changeDialogue(true,kind==SceneActions::Choice,true);return;}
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
        const int row = list_->currentRow();
        if (!key_ || row < 0 || row >= actions_.size()) {
            emit stageFeedback("Select a timeline step first.");
            return;
        }
        const auto &action = actions_[row];
        at = where == 1 ? action.command : action.command + action.commandCount;
        if (where == 3 || where == 4) {
            const auto choices = SceneActions::choices(project_->scenePrograms()->program(key_));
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
    const int index = position_->findData(at);
    if (index < 0) {
        emit stageFeedback("Select a complete step at an editable boundary.");
        return;
    }
    position_->setCurrentIndex(index);
    kind_->setCurrentIndex(kind_->findData(kind));
    changeStructure(Change::Add);
}
void SceneActionEditor::addAsset(bool sprite,int bank,int animation,int facing,SceneVector position,int variant,int slot){
    if(!key_||property("invalidEdits").toBool()){emit stageFeedback("Finish the invalid fields in Step details first.");return;}
    try{
        const int tick=previewTick_;
        auto edit=insertSceneActionAtTime(project_->scenePrograms()->program(key_),commandTimes_,tick,sprite?0x46:0x14);
        auto &args=edit.program.commands[edit.command].operands;
        if (slot < 0) slot = int(args[0]);
        args[0]=quint32(slot);args[1]=bank;args[2]=animation;args[3]=facing;args[8]=variant;
        args[4]=quint32(qint32(std::round(position.x*(sprite?1:1000))));
        args[5]=quint32(qint32(std::round(position.y*(sprite?1:1000))));
        if(!sprite)args[6]=quint32(qint32(std::round(position.z*1000)));
        const bool sentinel=sprite&&args[4]==quint32(-1)&&args[5]==quint32(-1);
        if(sentinel)args[4]=args[5]=0;
        edit.program=DirectorProgram::decode(edit.program.encode());
        // Native creation treats (-1,-1) as "reuse". Allocate normally first,
        // then place explicitly so that exact screen position remains editable.
        if(sentinel){
            edit.program=SceneActions::insert(edit.program,edit.command+1,SceneActions::PlaceSprite);
            edit.program=SceneActions::edit(edit.program,edit.command+1,0,QString::number(slot));
            edit.program=SceneActions::edit(edit.program,edit.command+1,1,"-1");
            edit.program=SceneActions::edit(edit.program,edit.command+1,2,"-1");}
        auto next=*project_->scenePrograms();next.replace(key_,edit.program.source);
        editing_=true;pushSceneProgramChange(project_,undo_,sprite?"Place sprite":"Place Actor",next);editing_=false;
        refresh(edit.command);emit commandSelected(edit.command);if(changed_)changed_();emit previewUpdateRequested(tick+1);
        emit assetAdded(sprite,slot);
        emit stageFeedback(tr("Placed %1 %2 on stage.").arg(sprite ? "Sprite" : "Actor").arg(slot));
    } catch (const std::exception &e) {
        editing_ = false;
        notice_->setText(QString::fromUtf8(e.what()));
        emit stageFeedback(notice_->text());
    }
}
void SceneActionEditor::placeSpriteAtPlayhead(int slot,SceneVector position){
    if(!key_||property("invalidEdits").toBool()){emit stageFeedback("Finish the invalid fields in Step details first.");return;}
    try{
        const int tick=previewTick_;
        auto edit=insertSceneActionAtTime(project_->scenePrograms()->program(key_),commandTimes_,tick,moveTool_?SceneActions::MoveSprite:SceneActions::PlaceSprite,moveDuration_);
        edit.program=SceneActions::edit(edit.program,edit.command,0,QString::number(slot));
        edit.program=SceneActions::edit(edit.program,edit.command,1,QString::number(qRound(position.x)));
        edit.program=SceneActions::edit(edit.program,edit.command,2,QString::number(qRound(position.y)));
        if(moveTool_&&waitForMove_){edit.program=SceneActions::insert(edit.program,edit.command+3,SceneActions::WaitSprite);edit.program=SceneActions::edit(edit.program,edit.command+3,0,QString::number(slot));}
        auto next=*project_->scenePrograms();next.replace(key_,edit.program.source);
        editing_=true;pushSceneProgramChange(project_,undo_,moveTool_?"Move sprite at playhead":"Place sprite at playhead",next);editing_=false;
        refresh(edit.command);emit commandSelected(edit.command);if(changed_)changed_();emit previewUpdateRequested(tick+1);
        emit stageFeedback(moveTool_ ? tr("Sprite %1 moves over %2 updates. Press Play to watch.").arg(slot).arg(moveDuration_)
                                     : tr("Repositioned Sprite %1.").arg(slot));
    }catch(const std::exception &e){editing_=false;notice_->setText(QString::fromUtf8(e.what())); emit stageFeedback(notice_->text());}
}
void SceneActionEditor::playObjectKey(bool sprite,int slot,int bank,int animation,int facing,const QByteArray &record,int variant){
    if(!key_||property("invalidEdits").toBool()){emit stageFeedback("Finish the invalid fields in Step details first.");return;}
    try{
        if(slot<0||record.isEmpty())throw Error("Select an Actor or sprite in the scene first.");
        const int tick=previewTick_;auto edit=insertSceneActionAtTime(project_->scenePrograms()->program(key_),commandTimes_,tick,sprite?0x46:3);
        if(sprite)edit.program.commands[edit.command].operands={quint32(slot),quint32(bank),quint32(animation),quint32(facing),u32(record,0x24),0U-u32(record,0x28),u8(record,0x4a),u16(record,0x48),variant<0?u8(record,0x4c):quint32(variant)};
        else edit.program.commands[edit.command].operands={quint32(slot),quint32(bank),quint32(animation),quint32(facing),quint32(-1000),quint32(-1000),0,quint32(variant)};
        edit.program=DirectorProgram::decode(edit.program.encode());auto next=*project_->scenePrograms();next.replace(key_,edit.program.source);
        editing_=true;pushSceneProgramChange(project_,undo_,"Play animation key",next);editing_=false;refresh(edit.command);emit commandSelected(edit.command);if(changed_)changed_();emit previewUpdateRequested(tick+1);
        emit stageFeedback(tr("Applied animation to %1 %2.").arg(sprite ? "Sprite" : "Actor").arg(slot));
    }catch(const std::exception &e){editing_=false;notice_->setText(QString::fromUtf8(e.what())); emit stageFeedback(notice_->text());}
}
void SceneActionEditor::holdBeforeExit() {
    if (!key_ || property("invalidEdits").toBool() || exitWord_ < 0) return;
    try {
        auto next = *project_->scenePrograms(); const auto program = next.program(key_);
        int exit = -1;
        for (int i = 0; i < program.commands.size(); ++i) if (program.commands[i].word == exitWord_) { exit = i; break; }
        next.replace(key_, holdSceneBeforeExit(program, exit, unfinishedActors_, unfinishedFade_, unfinishedPan_).source);
        editing_ = true; pushSceneProgramChange(project_, undo_, "Hold scene until actions finish", next); editing_ = false;
        refresh(exit); emit commandSelected(exit);
        if (changed_) changed_();
    } catch (const std::exception &e) { editing_ = false; notice_->setText(QString::fromUtf8(e.what())); }
}
void SceneActionEditor::showAction() {
    positionPick_->hide();
    while (fields_->rowCount())
        fields_->removeRow(0);
    const int row = list_->currentRow();
    if (row >= 0 && row < actions_.size()) {
        const int position = position_->findData(actions_[row].command);
        if (position >= 0)
            position_->setCurrentIndex(position);
    }
    updateStructureControls();
    text_->setVisible(
        key_ && row >= 0 && row < actions_.size() &&
        project_->scenePrograms()->program(key_).commands[actions_[row].command].opcode == 0xbf);
    if (!key_ || row < 0 || row >= actions_.size()) {
        notice_->setText(
            actions_.isEmpty()
                ? "This scene has no supported action fields. Its source commands remain available."
                : "Select a movement, placement, camera, fade, scale, opacity, dialogue or "
                  "recognized wait "
                  "action.");
        return;
    }
    const auto &action = actions_[row];
    text_->setText(action.name == "Choice" ? "Edit choice options" : "Edit dialogue text");
    remove_->setText(action.name == "Choice" ? "Remove choice and its branches" : "Remove action");
    const auto program = project_->scenePrograms()->program(key_);
    const auto &positionCommand = program.commands[action.command];
    positionPick_->setVisible((positionCommand.opcode == 3 || positionCommand.opcode == 0x14 ||
                               positionCommand.opcode == 7) &&
                              positionCommand.operands[0] < 28);
    positionPick_->setText(positionCommand.opcode == 7 ? "Choose destination in preview"
                                                       : "Choose position in preview");
    for (int i = 0; i < action.fields.size(); ++i) {
        const auto &f = action.fields[i];
        const auto word = program.commands[action.command + f.commandOffset].operands[f.operand];
        auto input = new QLineEdit(f.text(word));
        input->setObjectName(QString("sceneActionField%1").arg(i));
        input->setAccessibleName(f.name);
        input->setProperty("actionField", i);
        input->setReadOnly(!f.canonical(word));
        input->setToolTip(
            !f.canonical(word) ? "This value uses a native encoding; edit it in Commands."
            : f.scale == 1000
                ? "Game units with up to three decimal places."
                : QString("Whole numbers from %1 to %2.").arg(f.minimum).arg(f.maximum));
        if((action.name=="Set story flag"||action.name=="Wait for story flag")&&f.name=="Flag"){
            auto field=new QWidget;auto layout=new QHBoxLayout(field);layout->setContentsMargins(0,0,0,0);
            input->setParent(field);input->hide();
            auto combo=new QComboBox;combo->setObjectName("sceneStoryFlag");
            const auto names=project_->sceneEvents()->flagChoices(property("eventRow").isValid()?property("eventRow").toInt():-1);
            for(auto [id,label]:names.asKeyValueRange())combo->addItem(label,id);
            combo->setCurrentIndex(combo->findData(f.text(word).toInt()));layout->addWidget(combo,1);
            auto create=new QPushButton("Create flag…");create->setObjectName("sceneCreateFlag");layout->addWidget(create);fields_->addRow("Flag",field);
            connect(combo,&QComboBox::currentIndexChanged,this,[this,combo,input]{if(combo->currentIndex()<0)return;input->setText(QString::number(combo->currentData().toInt()));publishFields();});
            connect(create,&QPushButton::clicked,this,[this,command=action.command,i]{
                bool ok=false;const auto name=QInputDialog::getText(this,"Create flag","Name",QLineEdit::Normal,{},&ok);if(!ok)return;
                try{auto events=*project_->sceneEvents();const int flag=events.createFlag(name);auto scenes=*project_->scenePrograms();
                    scenes.replace(key_,SceneActions::edit(scenes.program(key_),command,i,QString::number(flag)).source);
                    editing_=true;undo_->push(new SceneStoryCommand(project_,"Create cutscene story flag",scenes,events));editing_=false;refresh(command);if(changed_)changed_();
                }catch(const std::exception &e){editing_=false;notice_->setText(QString::fromUtf8(e.what()));}
            });continue;
        }
        if((action.name=="Set story flag"||action.name=="Wait for story flag")&&f.name=="State"){
            auto field=new QWidget;auto layout=new QHBoxLayout(field);layout->setContentsMargins(0,0,0,0);input->setParent(field);input->hide();
            auto combo=new QComboBox;combo->setObjectName("sceneStoryFlagState");combo->addItem("OFF",0);combo->addItem("ON",1);if(f.maximum==2)combo->addItem("Toggle",2);combo->setCurrentIndex(combo->findData(f.text(word).toInt()));layout->addWidget(combo);fields_->addRow("State",field);
            connect(combo,&QComboBox::currentIndexChanged,this,[this,combo,input]{input->setText(QString::number(combo->currentData().toInt()));publishFields();});continue;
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
                                  "game drawing owner and remains available in Commands.");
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
            fields_->addRow(f.name, classRow);
            connect(choice, &QComboBox::activated, input, [choice, input] {
                if (choice->currentIndex() >= 0)
                    input->setText(QString::number(choice->currentData().toInt()));
            });
        } else
            fields_->addRow(f.name, input);
        connect(input, &QLineEdit::textChanged, this, [this] { publishFields(); });
        if (classField)
            connect(input, &QLineEdit::textChanged, this, [this] { refreshClassChoices(); });
    }
    const auto opcode = program.commands[action.command].opcode;
    if (opcode == 7 || opcode == 0x1b || opcode == 0x2c) {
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
              "runs. "
              "Creation uses facing 0, channel 1 and scale 100%; reuse retains the sprite's other "
              "state."
        : action.name == "Create rotated scene sprite"
            ? "Creates with facing 0, drawing channel 1 and scale 100%. "
              "Complete values enter the project immediately and share Undo with Commands."
        : action.name == "Rotate scene sprite"
            ? "Reuses an existing sprite and changes only its rotation. "
              "Complete values enter the project immediately and share Undo with Commands."
            : "Complete values enter the project immediately and share Undo with Commands.");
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
    const int row = list_->currentRow();
    if (editing_ || !key_ || row < 0 || row >= actions_.size())
        return;
    try {
        const auto action = actions_[row];
        auto program = project_->scenePrograms()->program(key_);
        const auto original = program;
        for (auto input : findChildren<QLineEdit *>()) {
            if (!input->objectName().startsWith("sceneActionField") || input->isReadOnly())
                continue;
            program = SceneActions::edit(program, action.command,
                                         input->property("actionField").toInt(), input->text());
        }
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
                              "Commands.");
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
    if (auto wait = findChild<QCheckBox *>("sceneActionWait"))
        wait->setEnabled(valid && wait->property("allowed").toBool());
    const bool wait =
        kind_->currentData().toUInt() == 0xe || kind_->currentData().toUInt() == 0xb5 ||
        kind_->currentData().toUInt() == 0xbf || kind_->currentData().toUInt() == 0x54 ||
        kind_->currentData().toUInt() == SceneActions::Choice;
    const bool body = kind_->currentData().toUInt() == 0x2a;
    const bool image =
        kind_->currentData().toUInt() == 0x76 || kind_->currentData().toUInt() == 0x50 ||
        kind_->currentData().toUInt() == 0x3a || kind_->currentData().toUInt() == 0x54;
    const int type = valid ? project_->scenePrograms()->program(key_).resourceClass() : -1;
    const bool allowed = (!wait || position_->currentData(Qt::UserRole + 1).toBool()) &&
                         (!body || type == 1 || type == 8) && (!image || type == 4 || type == 5);
    insert_->setEnabled(valid && position_->currentIndex() >= 0 && allowed);
    insert_->setToolTip(allowed ? "Insert here, then edit the action's fields."
                        : body  ? "Create class Actor requires a fresh environment scene."
                        : image ? "This action requires an image scene."
                                : position_->currentData(Qt::ToolTipRole).toString());
    bool canRemove = false;
    QString reason;
    const int row = list_->currentRow();
    if (valid && row >= 0 && row < actions_.size()) {
        try {
            SceneActions::remove(project_->scenePrograms()->program(key_), actions_[row].command);
            canRemove = true;
        } catch (const std::exception &e) {
            reason = QString::fromUtf8(e.what());
        }
    }
    remove_->setEnabled(canRemove);
    remove_->setToolTip(reason);
    bool canMove = false;
    reason.clear();
    if (valid && row >= 0 && row < actions_.size() && position_->currentIndex() >= 0) {
        try {
            const auto source = project_->scenePrograms()->program(key_);
            canMove =
                SceneActions::move(source, actions_[row].command, position_->currentData().toInt())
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
        const int row = list_->currentRow();
        if (operation != Change::Add && (row < 0 || row >= actions_.size()))
            return;
        const int destination = position_->currentData().toInt();
        int command = operation == Change::Add ? destination : actions_[row].command;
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
                destination > command ? destination - actions_[row].commandCount : destination;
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
void SceneActionEditor::changeDialogue(bool create, bool choice, bool atPlayhead) {
    if (!key_ || property("invalidEdits").toBool())
        return;
    try {
        project_->loadDialogues();
        auto program = project_->scenePrograms()->program(key_);
        const int row = list_->currentRow();
        if (!create && (row < 0 || row >= actions_.size()))
            return;
        int at = create ? position_->currentData().toInt() : actions_[row].command;
        int archive = 5, entry = -1;
        QByteArray originalText;
        auto table = Dialogues::Table::Primary;
        QPair<QString, QString> options = choice
                                              ? QPair<QString, QString>{"Yes", "No"}
                                              : QPair<QString, QString>{"Speaker", "New dialogue."};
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
            const auto bytes = project_->dialogues()->entry(table, archive, entry);
            originalText = bytes;
            const auto parsed =
                choice ? SceneActions::choiceOptions(bytes) : Dialogues::spokenFields(bytes);
            if (!parsed) {
                emit editDialogue(archive, quint16(c.operands[2]));
                return;
            }
            options = *parsed;
        }
        QDialog dialog(this);
        dialog.setObjectName(choice ? "sceneChoiceDialog" : "sceneDialogueDialog");
        dialog.setWindowTitle(choice ? (create ? "Add choice" : "Edit choice options")
                                     : (create ? "Add dialogue" : "Edit dialogue"));
        auto layout = new QVBoxLayout(&dialog);
        auto help =
            new QLabel(choice ? "Write two options, up to 24 characters each. Add branch actions "
                                "from Stage with Add step, then choose the answer by name."
                              : "Choose who speaks, where their window appears, and which face the player sees. "
                                "Text wraps automatically. The player advances pages with A.");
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
        auto first = new QLineEdit(options.first);
        first->setObjectName(choice ? "sceneChoiceOption1" : "sceneDialogueSpeaker");
        first->setMaxLength(choice ? 24 : 28);
        form->addRow(choice ? "Option 1" : "Speaker", first);
        QComboBox *speakerActor = nullptr;
        QComboBox *portrait = nullptr;
        if (!choice) {
            speakerActor = new QComboBox;
            speakerActor->setObjectName("sceneDialogueCast");
            if (!create)
                speakerActor->addItem("Keep current window settings", -2);
            speakerActor->addItem("Fixed window", -1);
            QSet<int> cast;
            for (const auto &c : program.commands)
                if ((c.opcode == 0x14 || c.opcode == 0x2a) && c.operands[0] < 28)
                    cast.insert(int(c.operands[0]));
            if (!create && program.commands[at].operands[3] < 28)
                cast.insert(int(program.commands[at].operands[3]));
            for (int slot = 0; slot < 28; ++slot)
                if (cast.contains(slot))
                    speakerActor->addItem(tr("Follow Actor %1").arg(slot), slot);
            speakerActor->setToolTip("Point the speech window at this actor's position on stage.");
            form->addRow("Speech window", speakerActor);
            portrait = new QComboBox;
            portrait->setObjectName("sceneDialoguePortrait");
            if (!create)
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
                    if (pixels.isEmpty()) pixels = project_->avatarArtwork()->dialogueWords(classes, id, 1);
                    if (pixels.isEmpty())
                        return;
                    const auto icon = QPixmap::fromImage(AvatarArtwork::render(pixels));
                    portrait->addItem(QIcon(icon), label, id);
                };
                // Retail has 165 classes followed by 21 scripted NPC faces.
                for (int id = 1; id <= 185; ++id) {
                    if (id < 165) addPortrait(id, tr("%1 · Class %2").arg(names[id].name).arg(id));
                    else if (classes.dialoguePortraitToken(id, 0) || classes.dialoguePortraitToken(id, 1))
                        addPortrait(id, tr("Story portrait · %1").arg(id));
                }
                for (int cls = 165; cls < names.size(); ++cls)
                    if (!project_->contentDeleted("classes", cls))
                        addPortrait(256 + cls, tr("%1 · Class %2").arg(names[cls].name).arg(cls));
            } catch (const Error &e) {
                portrait->setToolTip(tr("Some portrait artwork could not be loaded. %1")
                                         .arg(QString::fromUtf8(e.what())));
            }
            form->addRow("Portrait", portrait);
        }
        QLineEdit *second = nullptr;
        QPlainTextEdit *body = nullptr;
        if (choice) {
            second = new QLineEdit(options.second);
            second->setObjectName("sceneChoiceOption2");
            second->setMaxLength(24);
            form->addRow("Option 2", second);
        } else {
            body = new QPlainTextEdit(options.second);
            body->setObjectName("sceneDialogueText");
            body->setMinimumSize(420, 180);
            form->addRow("Text", body);
        }
        auto encoded = [&] {
            if (choice) {
                if (!create && first->text() == options.first && second->text() == options.second)
                    return originalText;
                return SceneActions::choiceText(first->text(), second->text());
            }
            // Native @x centers the full panel for every portrait and text width.
            // The pointer still tracks the actor. Retain existing text layout on edit.
            const bool centered = create ? speakerActor->currentData().toInt() >= 0 : originalText.startsWith("@x");
            const auto words = Dialogues::spokenText(first->text(), body->toPlainText());
            return centered ? "@x" + words : words;
        };
        layout->addLayout(form);
        auto status = new QLabel;
        status->setWordWrap(true);
        layout->addWidget(status);
        auto buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel);
        layout->addWidget(buttons);
        auto validate = [&] {
            try {
                encoded();
                status->clear();
                buttons->button(QDialogButtonBox::Ok)->setEnabled(true);
            } catch (const std::exception &e) {
                status->setText(QString::fromUtf8(e.what()));
                buttons->button(QDialogButtonBox::Ok)->setEnabled(false);
            }
        };
        connect(first, &QLineEdit::textChanged, &dialog, validate);
        if (second)
            connect(second, &QLineEdit::textChanged, &dialog, validate);
        if (body)
            connect(body, &QPlainTextEdit::textChanged, &dialog, validate);
        bool raw = false;
        if (!create) {
            auto button = buttons->addButton("Edit raw source", QDialogButtonBox::ActionRole);
            button->setObjectName("sceneDialogueRaw");
            connect(button, &QPushButton::clicked, &dialog, [&] {
                raw = true;
                dialog.reject();
            });
        }
        connect(buttons, &QDialogButtonBox::accepted, &dialog, &QDialog::accept);
        connect(buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
        const auto result = dialog.exec();
        if (raw) {
            emit editDialogue(archive, entry | (table == Dialogues::Table::Alternate ? 0x8000 : 0));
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
            if (dialogues.entry(table, archive, entry) == text &&
                (!speakerActor || (speakerActor->currentData().toInt() == -2 &&
                                   portrait->currentData().toInt() == -2)))
                return;
            dialogues.setEntry(table, archive, entry, text);
            if (!choice)
                program = SceneActions::upgradeDialogueExit(program, at);
        }
        if (speakerActor && speakerActor->currentData().toInt() != -2) {
            const int slot = speakerActor->currentData().toInt();
            auto &args = program.commands[at].operands;
            if (slot >= 0) {
                args[3] = quint32(slot);
                args[4] = 0;
                args[5] = 1;
                args[9] = 0;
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
            program.commands[at].operands[11] = 0;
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
        if (changed_)
            changed_();
    } catch (const std::exception &e) {
        editing_ = false;
        notice_->setText(QString::fromUtf8(e.what()));
        emit stageFeedback(notice_->text());
    }
}
} // namespace lordly
