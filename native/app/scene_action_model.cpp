#include "app/scene_action_model.h"
#include "app/filtered_list.h"
#include "app/scene_dialogue_codec.h"
#include "engine/project.h"
#include <QComboBox>
#include <QListWidget>
#include <QPainter>
#include <QSignalBlocker>

namespace lordly {
using namespace SceneDialogueCodec;
void markSceneItem(QListWidgetItem *item, const QColor &color, const QString &symbol) {
    item->setForeground(QColor("#30251e"));
    QPixmap badge(32, 32);
    badge.fill(Qt::transparent);
    QPainter p(&badge);
    p.setRenderHint(QPainter::Antialiasing);
    p.setBrush(color);
    p.setPen(Qt::NoPen);
    p.drawRoundedRect(badge.rect(), 7, 7);
    QFont font = item->font();
    font.setBold(true);
    font.setPixelSize(23);
    p.setFont(font);
    p.setPen(Qt::white);
    p.drawText(badge.rect(), Qt::AlignCenter, symbol);
    p.end();
    item->setIcon(QIcon(badge));
}

static QString setupLabel(int actors, int steps, bool collapsed) {
    const auto verb = collapsed ? QObject::tr("expand") : QObject::tr("collapse");
    return actors > 0
               ? QObject::tr("Stage & Cast Setup (%1 actor%2, %3 steps · click to %4)")
                     .arg(actors)
                     .arg(actors == 1 ? "" : "s")
                     .arg(steps)
                     .arg(verb)
               : QObject::tr("Stage & Cast Setup (%1 steps · click to %2)").arg(steps).arg(verb);
}

void SceneActionModel::toggleSetupCollapsed() {
    setupCollapsed_ = !setupCollapsed_;
    for (int r = 0; r < list_->count(); ++r) {
        auto *it = list_->item(r);
        if (it->data(kSetupHeaderRole).toBool()) {
            const int actors = it->data(Qt::UserRole + 7).toInt();
            const int steps = it->data(Qt::UserRole + 8).toInt();
            const auto text = setupLabel(actors, steps, setupCollapsed_);
            it->setText(text);
            it->setData(Qt::UserRole + 2, text);
        } else if (it->data(kIsSetupItemRole).toBool()) {
            it->setHidden(setupCollapsed_);
        }
    }
}

QVector<SceneCastMember> SceneActionModel::effectiveCast(const DirectorProgram &program) const {
    auto cast = SceneActions::discoverCast(
        project_->rom(), program, project_->dialogues() ? &*project_->dialogues() : nullptr);
    if (!key_)
        return cast;
    const QString sceneKey = key_.label();
    for (auto &m : cast) {
        const auto presetIt = slotCharacterPresets_.constFind({sceneKey, m.slot});
        if (presetIt != slotCharacterPresets_.cend()) {
            const auto &p = *presetIt;
            if (!m.classBody && m.bank == p.bank && m.variant == p.appearance &&
                !m.hasWindowPreset) {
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

int SceneActionModel::selectedActionIndex() const {
    const auto *item = visibleSelectedItem(list_);
    if (!item || !item->data(kActionIndexRole).isValid())
        return -1;
    return item->data(kActionIndexRole).toInt();
}

int SceneActionModel::rowForActionIndex(int actionIndex) const {
    if (actionIndex < 0 || actionIndex >= actions_.size())
        return -1;
    for (int r = 0; r < list_->count(); ++r) {
        const auto v = list_->item(r)->data(kActionIndexRole);
        if (v.isValid() && v.toInt() == actionIndex)
            return r;
    }
    return -1;
}

void SceneActionModel::refresh(SceneId id, int command, bool storyMode_,
                               bool technicalControlsVisible_) {
    if (id != key_ || command != moveBoundary_)
        moveBoundary_ = -1;
    key_ = id;
    branchEnds_.clear();
    boundaryWords_.clear();
    QMap<int, QString> shortCastNames;
    dialogueLabels.clear();
    branchAnswers.clear();
    branchLabels.clear();
    commandTimes_.clear();
    activeWord_ = -2;
    const QSignalBlocker block(list_);
    list_->clear();
    actions_.clear();
    const QSignalBlocker positionBlock(position_);
    position_->clear();
    if (key_) {
        project_->loadDialogues();
        project_->loadSceneEvents();
        const auto program = project_->scenePrograms()->program(key_);
        actions_ = SceneActions::inspect(program);
        for (const auto &point : SceneActions::positions(program)) {
            boundaryWords_.insert(point.command, program.commands[point.command].word);
            position_->addItem(point.label, point.command);
        }
        const int insertion = position_->findData(command);
        position_->setCurrentIndex(insertion < 0 ? position_->count() - 1 : insertion);

        const auto cast = effectiveCast(program);
        const QString curSceneKey = key_ ? key_.label() : QString{};
        QMap<int, QString> displayNames;
        for (const auto &m : cast) {
            if (m.slot >= 0 && !m.displayName.isEmpty())
                displayNames.insert(m.slot, m.displayName);
            const bool confirmedIdentity =
                m.hasWindowPreset ||
                (!curSceneKey.isEmpty() && slotCharacterPresets_.contains({curSceneKey, m.slot}));
            if (m.slot >= 0 && !m.speakerName.isEmpty() && confirmedIdentity)
                shortCastNames.insert(m.slot, m.speakerName);
        }

        const int setupEnd = storyMode_ ? SceneActions::leadingSetupEndCommand(program) : 0;
        setupEnd_ = setupEnd;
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
            const auto hdrText = setupLabel(actors, setupSteps, setupCollapsed_);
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
                tr("Option %1: “%2”  (click to add steps here)").arg(option).arg(answer);
            auto *hdr = new QListWidgetItem(headerText, list_);
            hdr->setData(Qt::UserRole, -1);
            hdr->setData(Qt::UserRole + 2, headerText);
            hdr->setData(kActionIndexRole, -1);
            hdr->setData(kBranchInsertRole, option == 1 ? choice.firstEnd : choice.secondEnd);
            auto f = hdr->font();
            f.setBold(true);
            hdr->setFont(f);
            branchLabels.insert(option == 1 ? choice.firstEnd : choice.secondEnd, answer);
            markSceneItem(hdr, QColor(option == 1 ? "#23527c" : "#864111"),
                          QString::number(option));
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
                branchEnds_.insert(action.command,
                                   option == 1 ? choice.firstEnd : choice.secondEnd);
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
                    if (action.kind == SceneActionKind::Choice) {
                        const auto opts = authoredWords(*project_, step, true)
                                              .value_or(qMakePair(sum.option1, sum.option2));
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
                    const auto who = displayNames.value(slot);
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
                const auto st = step.operands[1] == 1   ? "ON"
                                : step.operands[1] == 0 ? "OFF"
                                                        : "Toggle";
                title += tr(" · %1 = %2").arg(project_->sceneEvents()->flagName(fid), st);
            } else if (step.opcode == 0x8f && step.operands.size() == 3 &&
                       (step.operands[2] & 0xffff0000U) == SceneActions::storyFlagTag) {
                const int fid = int(step.operands[2] & 0xffffU);
                title += tr(" · %1 = %2")
                             .arg(project_->sceneEvents()->flagName(fid),
                                  step.operands[1] == 1 ? "ON" : "OFF");
            } else if (action.kind == SceneActionKind::Wait && !action.fields.isEmpty()) {
                const auto &wf = action.fields.first();
                const int cmdIdx = action.command + wf.commandOffset;
                if (cmdIdx >= 0 && cmdIdx < program.commands.size() && wf.operand >= 0 &&
                    wf.operand < program.commands[cmdIdx].operands.size()) {
                    const quint32 raw = program.commands[cmdIdx].operands[wf.operand];
                    const qint64 upd = qint64(wf.lowHalf ? quint16(raw) : qint32(raw)) - wf.bias;
                    if (upd > 0)
                        title +=
                            tr(" · %1 updates (%2 s)").arg(upd).arg(double(upd) / 60.0, 0, 'f', 2);
                }
            }
            const bool isFoldedSetup = foldSetup && action.command < setupEnd;
            const QString indent = isFoldedSetup ? QStringLiteral("   ") : QString();
            const QString wordSuffix = (!storyMode_ || technicalControlsVisible_)
                                           ? tr(" · word %1").arg(step.word)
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

        bool matchedCommand = branchLabels.contains(command);
        if (matchedCommand)
            selectCommand(command);
        for (int idx = int(actions_.size()) - 1; !matchedCommand && idx >= 0; --idx)
            if (command >= actions_[idx].command &&
                command < actions_[idx].command + actions_[idx].commandCount) {
                const int listRow = rowForActionIndex(idx);
                if (listRow >= 0) {
                    if (list_->item(listRow)->isHidden()) {
                        // When refresh(command) follows editing/adding a setup actor, keep
                        // selection visible; on initial scene load (command == 0), start at the
                        // first story beat!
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
    castNames = shortCastNames;
}

void SceneActionModel::updateTimeline(SceneId id, const QMap<int, int> &times, int word, int tick) {
    if (key_ != id)
        return;
    Q_UNUSED(tick);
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
            label +=
                QString(" · update %1 (%2 s)").arg(times[start]).arg(times[start] / 60., 0, 'f', 2);
        const bool active = word >= start && word < end;
        auto font = item->font();
        font.setBold(active);
        item->setFont(font);
        if (active)
            label.prepend("At playhead · ");
        item->setText(label);
    }
}

QVector<QPair<QString, int>> SceneActionModel::storyDestinations() const {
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

int SceneActionModel::branchDestination() const {
    const auto *item = visibleSelectedItem(list_);
    if (!item || !item->data(kBranchInsertRole).isValid())
        return -1;
    return item->data(kBranchInsertRole).toInt();
}

int SceneActionModel::selectedBranch() const {
    const int idx = selectedActionIndex();
    return idx < 0 ? branchDestination() : branchEnds_.value(actions_[idx].command, -1);
}

void SceneActionModel::followSelection(bool after, quint32 kind) {
    const QSignalBlocker block(position_);
    const int idx = selectedActionIndex();
    const auto item = visibleSelectedItem(list_);
    int at = branchDestination();
    if (after && (!item || item->data(kSetupHeaderRole).toBool()) &&
        position_->findData(setupEnd_) >= 0)
        at = setupEnd_;
    else if (idx >= 0) {
        const auto &action = actions_[idx];
        at = action.command;
        // Keep an explicitly moved step at its chosen boundary through undo and redo.
        if (after && at != moveBoundary_)
            at = SceneInsertionPlanner::plan(project_->scenePrograms()->program(key_), kind,
                                             {SceneDestination::After, at})
                     .resolvedDestination;
    }
    if (at >= 0 || idx >= 0)
        position_->setCurrentIndex(position_->findData(at));
}

QString SceneActionModel::destinationSummary(const SceneInsertionPlan &plan) const {
    if (plan.resolvedDestination < 0 || !key_)
        return plan.explanation;
    const auto at = plan.resolvedDestination;
    QString summary;
    if (plan.timed)
        summary = tr("Insert at playhead");
    for (int i = 0; i < actions_.size(); ++i) {
        const auto &action = actions_[i];
        if (plan.timed || action.command + action.commandCount != at)
            continue;
        const auto label = dialogueLabels.value(action.command, action.name);
        summary = tr("Insert after %1").arg(label.left(72).simplified());
    }
    if (summary.isEmpty()) {
        const int index = position_->findData(at);
        summary = index < 0 ? plan.explanation : tr("Insert · %1").arg(position_->itemText(index));
    }
    if (!plan.branchLabel.isEmpty())
        summary += tr(" · Branch “%1”").arg(plan.branchLabel);
    const int tick =
        plan.timed ? plan.updateTick : commandTimes_.value(boundaryWords_.value(at, -1), -1);
    if (tick >= 0)
        summary += tr(" · Update %1").arg(tick);
    return summary;
}
int SceneActionModel::findSprite(int slot) const {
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
    return selected;
}
int SceneActionModel::findActor(int slot) const {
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
    return selected;
}
bool SceneActionModel::selectCommand(int command) {
    const QSignalBlocker block(list_);
    const int prior = list_->currentRow();
    int row = -1;
    if (branchLabels.contains(command)) {
        for (int i = 0; i < list_->count(); ++i) {
            const auto target = list_->item(i)->data(kBranchInsertRole);
            if (target.isValid() && target.toInt() == command) {
                row = i;
                break;
            }
        }
    }
    for (int i = int(actions_.size()) - 1; row < 0 && i >= 0; --i) {
        const auto &action = actions_[i];
        if (command >= action.command && command < action.command + action.commandCount) {
            row = rowForActionIndex(i);
            break;
        }
    }
    if (prior != row)
        moveBoundary_ = -1;
    if (row >= 0 && list_->item(row)->isHidden() && setupCollapsed_)
        toggleSetupCollapsed();
    list_->setCurrentRow(row);
    return row != prior;
}
} // namespace lordly
