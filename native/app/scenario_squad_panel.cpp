#include "app/scenario_squad_panel.h"
#include "app/bugfix_note.h"
#include "app/notice_banner.h"
#include <QStandardItemModel>
#include "app/formation_board.h"
#include "app/squad_members_editor.h"
#include "engine/name_tables.h"
#include "engine/squad_members.h"
#include "engine/squad_route.h"
#include <QComboBox>
#include <QCompleter>
#include <QDialog>
#include <QDialogButtonBox>
#include <QFormLayout>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QScrollArea>
#include <QSpinBox>
#include <QSplitter>
#include <QTableWidget>
#include <QVBoxLayout>

namespace lordly {
namespace {
QString facingDirectionLabel(int phase) {
    static const QStringList compass{
        {},
        "1 · South (Front)",
        "2 · South-East",
        "3 · East",
        "4 · North-East",
        "5 · North (Back)",
        "6 · North-West",
        "7 · West",
        "8 · South-West"};
    return (phase >= 1 && phase <= 8) ? compass[phase] : QString("Direction %1").arg(phase);
}
} // namespace

ScenarioSquadPanel::ScenarioSquadPanel(
    Project *project, std::function<void(const Scenarios &, const QString &)> commit,
    const QString &prefix, QWidget *parent)
    : QWidget(parent), project_(project), commit_(std::move(commit)), prefix_(prefix) {
    const bool inlineWorkstation = (prefix_ == "scenario");
    auto rootLayout = new QVBoxLayout(this);
    rootLayout->setContentsMargins(0, 0, 0, 0);
    rootLayout->setSpacing(8);
    rootLayout->setAlignment(Qt::AlignTop);

    auto scope = new QLabel("This mission · Changes apply automatically and support Undo.");
    scope->setWordWrap(true);
    rootLayout->addWidget(scope);

    QSplitter *innerSplit = nullptr;
    QWidget *leftPane = nullptr;
    QVBoxLayout *leftCol = nullptr;
    if (inlineWorkstation) {
        innerSplit = new QSplitter(Qt::Horizontal);
        innerSplit->setObjectName("scenarioSquadInnerSplit");
        innerSplit->setChildrenCollapsible(false);
        leftPane = new QWidget;
        leftPane->setMinimumWidth(285);
        leftCol = new QVBoxLayout(leftPane);
        leftCol->setContentsMargins(0, 0, 8, 0);
        leftCol->setSpacing(6);
        leftCol->setAlignment(Qt::AlignTop);
        innerSplit->addWidget(leftPane);
        rootLayout->addWidget(innerSplit, 1);
    } else {
        auto columns = new QHBoxLayout;
        columns->setContentsMargins(0, 0, 0, 0);
        columns->setSpacing(14);
        rootLayout->addLayout(columns);
        leftCol = new QVBoxLayout;
        leftCol->setContentsMargins(0, 0, 0, 0);
        leftCol->setSpacing(6);
        leftCol->setAlignment(Qt::AlignTop);
        columns->addLayout(leftCol, 1);
    }

    board_ = new FormationBoard(project, prefix + "Cell_");
    board_->setPixelScale(2);
    leftCol->addWidget(board_, 0, Qt::AlignHCenter);

    summary_ = new QLabel;
    summary_->setObjectName(prefix + "RosterSummary");
    summary_->setWordWrap(true);
    leftCol->addWidget(summary_);

    edit_ = new QPushButton(inlineWorkstation ? "Edit in separate window…"
                                              : "Edit members and equipment…");
    edit_->setObjectName(prefix + "EditMembers");
    leftCol->addWidget(edit_);
    connect(edit_, &QPushButton::clicked, this, [this] { editMembers(); });
    connect(board_, &FormationBoard::cellMoved, this, &ScenarioSquadPanel::moveMember);

    auto form = new QFormLayout;
    form->setRowWrapPolicy(QFormLayout::WrapLongRows);
    form->setVerticalSpacing(5);
    auto choice = [&](const QString &name, const QString &label, const QStringList &values) {
        auto box = new QComboBox;
        box->setObjectName(prefix + name);
        box->setSizeAdjustPolicy(QComboBox::AdjustToMinimumContentsLengthWithIcon);
        box->setMinimumContentsLength(12);
        for (int i = 0; i < values.size(); ++i)
            box->addItem(values[i], i);
        form->addRow(label, box);
        connect(box, &QComboBox::activated, this, [this] { changeDeployment(); });
        return box;
    };
    side_ = choice("Side", "Side", {"Enemy", "Allied"});
    strategy_ = choice("Strategy", "Battle strategy", {});
    strategyHelp_ = new QLabel;
    strategyHelp_->setObjectName(prefix + "StrategyHelp");
    strategyHelp_->setWordWrap(true);
    form->addRow(strategyHelp_);
    retreatPolicy_ = choice("RetreatPolicy", "Rest && heal AI", {});
    for (int p = 1; p <= 4; ++p) {
        retreatPolicy_->addItem(SquadRoute::retreatPolicyName(p), p);
        retreatPolicy_->setItemData(p - 1, SquadRoute::retreatPolicyDescription(p), Qt::ToolTipRole);
    }
    retreatHelp_ = new QLabel;
    retreatHelp_->setObjectName(prefix + "RetreatHelp");
    retreatHelp_->setWordWrap(true);
    form->addRow(retreatHelp_);
    facing_ = choice("Facing", "Starting facing", {});
    for (int i = 1; i <= 8; ++i)
        facing_->addItem(facingDirectionLabel(i), i);
    unity_ = new QSpinBox;
    unity_->setObjectName(prefix + "Unity");
    unity_->setRange(0, 100);
    unity_->setKeyboardTracking(false);
    unity_->setToolTip("Initial squad unity (0 to 100). Higher unity increases enemy combined-magic activation in combat (disabled under Attack Strongest).");
    form->addRow("Initial unity", unity_);
    connect(unity_, &QSpinBox::valueChanged, this, [this] { changeDeployment(); });
    healing_ = choice("Healing", "Healing supplies",
                      {"None", "Heal Leaf", "2 Heal Leaves", "2 Heal Leaves + Heal Seed",
                       "2 Heal Seeds", "2 Heal Seeds + Heal Pack", "2 Heal Packs"});
    fruit_ = choice("Fruit", "Fruit supplies",
                    {"None", "2 Power Fruits", "Power Fruit + Angel Fruit", "2 Angel Fruits"});
    revival_ = choice("Revival", "Revival supplies", {"None", "1 Revive Stone", "2 Revive Stones"});
    auto suppliesHelp = new QLabel(
        "These are game presets, not fixed item counts. The game fills available supply slots using the selected presets.");
    suppliesHelp->setWordWrap(true);
    suppliesHelp->setObjectName(prefix + "SuppliesHelp");
    form->addRow(suppliesHelp);
    drop_ = choice("Drop", "Defeat drop", {});
    drop_->setEditable(true);
    drop_->setInsertPolicy(QComboBox::NoInsert);
    drop_->completer()->setCompletionMode(QCompleter::PopupCompletion);
    drop_->completer()->setFilterMode(Qt::MatchContains);
    drop_->completer()->setCaseSensitivity(Qt::CaseInsensitive);
    connect(drop_->lineEdit(), &QLineEdit::editingFinished, this, [this] {
        if (!loading_ && drop_->currentText() != drop_->itemText(drop_->currentIndex())) {
            refresh(key_, row_);
            notice_->setText(
                "Choose a listed item to change the defeat drop. The saved value is unchanged.");
        }
    });
    for (const auto table : {Table::Consumables, Table::Items})
        for (const auto &r : project_->records(table))
            drop_->addItem(
                QString("%1 · %2").arg(table == Table::Items ? "Equipment" : "Consumable",
                                       r.name.simplified()),
                r.id | (table == Table::Items ? 0x8000 : 0));
    leftCol->addLayout(form);

    restore_ = new QPushButton("Restore this squad from opened ROM");
    restore_->setObjectName(prefix + "RestoreSquad");
    restore_->setToolTip("Reset this squad's members, supplies, and strategy to the opened ROM (supports Ctrl+Z Undo).");
    leftCol->addWidget(restore_);
    connect(restore_, &QPushButton::clicked, this, [this] {
        try {
            auto next = *project_->scenarios();
            auto d = next.scenario(key_).layout.deployments[row_];
            const auto &base = next.original(key_);
            for (int row = 0; row < base.squads.size(); ++row)
                if ((u8(d, 0) & 127) == (u8(base.layout.deployments[row], 0) & 127)) {
                    const auto identity = d.mid(1, 2), tail = d.right(2);
                    d = base.layout.deployments[row];
                    d.replace(1, 2, identity);
                    d.replace(16, 2, tail);
                    next.editSquad(key_, row_, base.squads[row], d, project_->classData());
                    commit_(next, "Restore scenario squad");
                    notice_->setText("Squad restored from opened ROM (Edit → Undo brings back your edits).");
                    return;
                }
        } catch (const Error &e) {
            notice_->setText(QString::fromUtf8(e.what()));
        }
    });

    if (inlineWorkstation) {
        auto membersBox = new QGroupBox("Squad members, levels && equipment");
        membersBox->setObjectName("scenarioInlineMembersGroup");
        membersBox->setMinimumWidth(360);
        auto boxLayout = new QVBoxLayout(membersBox);
        inlineMembers_ = new SquadMembersEditor(project_, "scenarioInline", 1, 1);
        inlineMembers_->setExternalBoard(board_);
        boxLayout->addWidget(inlineMembers_);
        innerSplit->addWidget(membersBox);
        innerSplit->setStretchFactor(0, 0);
        innerSplit->setStretchFactor(1, 1);
        innerSplit->setSizes({340, 620});
        connect(inlineMembers_, &SquadMembersEditor::edited, this,
                &ScenarioSquadPanel::applyInlineMembers);
        for (int cell = 0; cell < 9; ++cell) {
            connect(board_->cell(cell), &QPushButton::clicked, this, [this, cell] {
                if (inlineMembers_)
                    inlineMembers_->moveSelectedMemberToCell(cell);
            });
        }
    } else {
        for (int cell = 0; cell < 9; ++cell) {
            connect(board_->cell(cell), &QPushButton::clicked, this, [this, cell] {
                if (key_ < 0 || row_ < 0)
                    return;
                const auto members =
                    squadMembers(project_->scenarios()->scenario(key_).squads[row_]);
                int memberIdx = -1;
                for (int i = 0; i < members.size(); ++i)
                    if (members[i].cell == cell) {
                        memberIdx = i;
                        break;
                    }
                editMembers(memberIdx, 0);
            });
        }
    }

    notice_ = new QLabel;
    notice_->setWordWrap(true);
    notice_->setObjectName(prefix + "SquadNotice");
    rootLayout->addWidget(notice_);

    bugfixNote_ = new QLabel;
    bugfixNote_->setWordWrap(true);
    bugfixNote_->setObjectName(prefix + "SquadBugfixNote");
    bugfixNote_->hide();
    rootLayout->addWidget(bugfixNote_);
}

void ScenarioSquadPanel::applyInlineMembers() {
    if (loading_ || !inlineMembers_ || key_ < 0 || row_ < 0)
        return;
    try {
        auto next = *project_->scenarios();
        const auto &current = next.scenario(key_);
        next.editSquad(key_, row_, editSquadMembers(current.squads[row_], inlineMembers_->members()),
                       current.layout.deployments[row_], project_->classData());
        clearNotice(notice_);
        commit_(next, "Edit scenario squad members");
    } catch (const Error &e) {
        setNotice(notice_, NoticeSeverity::Error, QString::fromUtf8(e.what()));
    }
}

void ScenarioSquadPanel::refresh(int key, int row) {
    loading_ = true;
    key_ = key;
    const int squadCount = key >= 0 ? int(project_->scenarios()->scenario(key).squads.size()) : 0;
    const int depCount = key >= 0 ? int(project_->scenarios()->scenario(key).layout.deployments.size()) : 0;
    if (row >= std::min(squadCount, depCount))
        row = -1;
    row_ = row;
    setEnabled(key >= 0 && row >= 0);
    board_->clearUnits();
    summary_->clear();
    clearNotice(notice_);
    if (key >= 0 && row >= 0) {
        const auto &s = project_->scenarios()->scenario(key);
        const auto &d = s.layout.deployments[row];
        QVector<QPair<int, QString>> choices;
        choices.reserve(350);
        for (const auto table : {Table::Consumables, Table::Items})
            for (const auto &r : project_->records(table))
                choices.append({r.id | (table == Table::Items ? 0x8000 : 0),
                                QString("%1 · %2").arg(table == Table::Items ? "Equipment" : "Consumable",
                                                       r.name.simplified())});
        if (choices != dropChoices_) {
            dropChoices_ = std::move(choices);
            const QSignalBlocker dropBlock(drop_);
            auto *model = new QStandardItemModel(int(dropChoices_.size()), 1, drop_);
            for (int i = 0; i < dropChoices_.size(); ++i) {
                auto *item = new QStandardItem(dropChoices_[i].second);
                item->setData(dropChoices_[i].first, Qt::UserRole);
                model->setItem(i, 0, item);
            }
            drop_->setModel(model);
        }
        const auto members = squadMembers(s.squads[row]);
        QStringList names;
        bool hasNegativeOffset = false;
        for (int i = 0; i < members.size(); ++i) {
            const auto &m = members[i];
            if (m.levelOffset < 0)
                hasNegativeOffset = true;
            const auto name = QString(project_->record(Table::Classes, m.classId).name).replace('\n', ' ');
            QStringList gear;
            for (int eqId : m.equipment) {
                if (eqId > 0 && eqId < project_->records(Table::Items).size())
                    gear << project_->record(Table::Items, eqId).name.simplified();
            }
            const QString gearSuffix = gear.isEmpty() ? QString() : (" · " + gear.join(", "));
            if (!inlineMembers_)
                board_->setUnit(m.cell, m.classId, name);
            names << QString("%1%2 · Level %3%4")
                         .arg(name, i ? "" : " (Leader)")
                         .arg(s.layout.baseLevel() + m.levelOffset)
                         .arg(gearSuffix);
        }
        summary_->setText(names.join('\n'));
        if (bugfixNote_) {
            if (hasNegativeOffset && bugfixAvailable(project_)) {
                const bool fix17 = bugfixOn(project_, "negative_enemy_level_offset_wrap");
                setBugfixNote(
                    bugfixNote_, fix17,
                    QString("%1 active: negative enemy level offsets clamp safely instead of wrapping to Level 255.")
                        .arg(bugfixLink("negative_enemy_level_offset_wrap", "Bugfix 1.7")),
                    QString("Vanilla bug: a negative enemy level offset wraps unsigned to Level 255 (Lv 99 stats). "
                            "Enable Bugfix 1.7 in %1 to fix.")
                        .arg(bugfixLink("negative_enemy_level_offset_wrap")),
                    !fix17);
                bugfixNote_->show();
            } else {
                bugfixNote_->clear();
                bugfixNote_->hide();
            }
        }
        const bool canEditFormation = members.size() <= 5;
        edit_->setEnabled(canEditFormation);
        if (inlineMembers_) {
            inlineMembers_->setEnabled(canEditFormation);
            if (canEditFormation) {
                inlineMembers_->setBaseLevel(s.layout.baseLevel());
                inlineMembers_->setMembers(members);
                if (key == 25 && (u8(d, 0) & 127) == 40)
                    for (int i = 1; i < members.size(); ++i)
                        inlineMembers_->setLevelEditable(i, false);
            } else {
                for (const auto &m : members) {
                    const auto nm =
                        m.classId < project_->records(Table::Classes).size()
                            ? QString(project_->record(Table::Classes, m.classId).name)
                                  .replace('\n', ' ')
                            : QString("Class %1").arg(m.classId);
                    board_->setUnit(m.cell, m.classId, nm);
                }
                board_->finishUpdate();
                notice_->setText(
                    QString("This special scenario squad uses %1 native member slots; member editing is disabled to preserve all native slots.")
                        .arg(members.size()));
            }
        }
        auto choose = [](QComboBox *box, int value) {
            if (box->findData(value) < 0)
                box->addItem(QString("Original value %1").arg(value), value);
            box->setCurrentIndex(box->findData(value));
        };
        strategy_->clear();
        const auto strategies = NameTables::squadTacticNames(project_->rom());
        const QStringList descriptions{
            "In combat, each attack chooses a random eligible target.",
            "In combat, attacks prefer the eligible target with the highest current HP and disable combo magic.",
            "In combat, attacks prefer the enemy leader. If the leader cannot be targeted, an eligible target is chosen at random.",
            "In combat, attacks prefer the eligible target expected to take the most damage (highest simulated damage, not simply lowest HP)."};
        for (int i = 0; i < strategies.size(); ++i) {
            strategy_->addItem(strategies[i], i + 1);
            strategy_->setItemData(i, descriptions[i], Qt::ToolTipRole);
        }
        const int strategy = u8(d, 8);
        if (strategy_->findData(strategy) < 0)
            strategy_->addItem(QString("Keep unknown (%1)").arg(strategy), strategy);
        strategy_->setCurrentIndex(strategy_->findData(strategy));
        strategyHelp_->setText(
            strategy >= 1 && strategy <= 4
                ? descriptions[strategy - 1]
                : "This squad has an unknown strategy. It is preserved until you choose a supported strategy.");
        const int retreat = u8(d, 7);
        retreatPolicy_->clear();
        for (int p = 1; p <= 4; ++p) {
            retreatPolicy_->addItem(SquadRoute::retreatPolicyName(p), p);
            retreatPolicy_->setItemData(p - 1, SquadRoute::retreatPolicyDescription(p),
                                        Qt::ToolTipRole);
        }
        if (retreatPolicy_->findData(retreat) < 0)
            retreatPolicy_->addItem(SquadRoute::retreatPolicyName(retreat), retreat);
        retreatPolicy_->setCurrentIndex(retreatPolicy_->findData(retreat));
        retreatHelp_->setText(SquadRoute::retreatPolicyDescription(retreat));
        choose(side_, bool(u8(d, 0) & 128));
        choose(facing_, u8(d, 5));
        if (unity_)
            unity_->setValue(std::clamp(int(u8(d, 9)), 0, 100));
        choose(healing_, u8(d, 13));
        choose(fruit_, u8(d, 14));
        choose(revival_, u8(d, 15));
        choose(drop_, u16(d, 11) | (u8(d, 10) ? 0x8000 : 0));
        bool original = false;
        for (const auto &r : project_->scenarios()->original(key).layout.deployments)
            original |= (u8(r, 0) & 127) == (u8(d, 0) & 127);
        restore_->setEnabled(original);
    }
    if (!inlineMembers_)
        board_->finishUpdate();
    loading_ = false;
}

void ScenarioSquadPanel::changeDeployment() {
    if (loading_ || key_ < 0 || row_ < 0)
        return;
    try {
        auto next = *project_->scenarios();
        auto d = next.scenario(key_).layout.deployments[row_];
        put8(d, 0, (u8(d, 0) & 127) | (side_->currentData().toInt() ? 128 : 0));
        put8(d, 5, facing_->currentData().toInt());
        put8(d, 7, retreatPolicy_->currentData().toInt());
        put8(d, 8, strategy_->currentData().toInt());
        if (unity_)
            put8(d, 9, quint8(std::clamp(unity_->value(), 0, 100)));
        put8(d, 13, healing_->currentData().toInt());
        put8(d, 14, fruit_->currentData().toInt());
        put8(d, 15, revival_->currentData().toInt());
        const int drop = drop_->currentData().toInt();
        if (drop != (u16(d, 11) | (u8(d, 10) ? 0x8000 : 0))) {
            put8(d, 10, bool(drop & 0x8000));
            put16(d, 11, drop & 0x7fff);
        }
        const bool strategyChanged = d[8] != next.scenario(key_).layout.deployments[row_][8];
        next.setDeployment(key_, row_, d, project_->classData());
        commit_(next, strategyChanged ? "Change squad battle strategy"
                                      : "Change squad deployment and supplies");
    } catch (const Error &e) {
        const auto message = QString::fromUtf8(e.what());
        refresh(key_, row_);
        notice_->setText(message);
    }
}

void ScenarioSquadPanel::moveMember(int from, int to) {
    if (loading_ || key_ < 0 || row_ < 0)
        return;
    try {
        auto next = *project_->scenarios();
        const auto &s = next.scenario(key_);
        auto members = squadMembers(s.squads[row_]);
        int moving = -1;
        for (int i = 0; i < members.size(); ++i)
            if (members[i].cell == from)
                moving = i;
        if (moving < 0)
            return;
        for (int i = 0; i < members.size(); ++i)
            if (i != moving && members[i].cell == to)
                members[i].cell = from;
        members[moving].cell = to;
        validateSquadFormation(members, project_->classData());
        next.editSquad(key_, row_, editSquadMembers(s.squads[row_], members),
                       s.layout.deployments[row_], project_->classData());
        commit_(next, "Move scenario squad member");
    } catch (const Error &e) {
        notice_->setText(QString::fromUtf8(e.what()));
        board_->update();
    }
}

void ScenarioSquadPanel::editMembers(int member, int equipment) {
    if (key_ < 0 || row_ < 0)
        return;
    const int key = key_, row = row_;
    const auto &s = project_->scenarios()->scenario(key);
    const int srcId = u8(s.layout.deployments[row], 0) & 127;
    const int leaderCls = u8(s.squads[row], 0);
    const QString clsName = leaderCls < project_->records(Table::Classes).size()
                                ? project_->record(Table::Classes, leaderCls).name.simplified()
                                : QString("Squad");
    QDialog dialog(this);
    dialog.setObjectName(prefix_ + "MemberDialog");
    dialog.setWindowTitle(
        QString("Squad %1 · %2: members and equipment").arg(srcId).arg(clsName));
    dialog.resize(980, 520);
    auto layout = new QVBoxLayout(&dialog);
    auto help = new QLabel(
        QString("Mission base level: %1. Member level = base level + offset. Save applies the complete formation as one Undo step.")
            .arg(s.layout.baseLevel()));
    help->setWordWrap(true);
    layout->addWidget(help);
    auto scroll = new QScrollArea;
    scroll->setWidgetResizable(true);
    auto members = new SquadMembersEditor(project_, prefix_, 1, 1);
    members->setBaseLevel(s.layout.baseLevel());
    scroll->setWidget(members);
    layout->addWidget(scroll, 1);
    members->setMembers(squadMembers(s.squads[row]));
    if (key == 25 && srcId == 40)
        for (int i = 1; i < squadMembers(s.squads[row]).size(); ++i)
            members->setLevelEditable(i, false);
    auto error = new QLabel;
    error->setWordWrap(true);
    error->setObjectName(prefix_ + "MemberError");
    layout->addWidget(error);
    connect(members, &SquadMembersEditor::validationError, &dialog, [error](const QString &msg) {
        error->setText(msg);
    });
    auto buttons = new QDialogButtonBox(QDialogButtonBox::Save | QDialogButtonBox::Cancel);
    layout->addWidget(buttons);
    connect(buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
    connect(buttons, &QDialogButtonBox::accepted, &dialog, [&, this] {
        try {
            auto next = *project_->scenarios();
            const auto &current = next.scenario(key);
            next.editSquad(key, row, editSquadMembers(current.squads[row], members->members()),
                           current.layout.deployments[row], project_->classData());
            commit_(next, "Edit scenario squad members");
            dialog.accept();
        } catch (const Error &e) {
            error->setText(QString::fromUtf8(e.what()));
        }
    });
    if (member >= 0 && member < squadMembers(s.squads[row]).size()) {
        const int col = (equipment >= 0 && equipment < 2) ? equipment + 2 : 0;
        members->findChild<QTableWidget *>(prefix_ + "Members")->setCurrentCell(member, col);
        if (equipment >= 0 && equipment < 2) {
            auto box = members->findChild<QComboBox *>(
                prefix_ + QString("Equipment_%1_%2").arg(member).arg(equipment));
            if (box) {
                box->setFocus();
                scroll->ensureWidgetVisible(box);
            }
        }
    }
    dialog.exec();
}
} // namespace lordly
