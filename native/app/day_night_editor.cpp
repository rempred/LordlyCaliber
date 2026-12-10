#include "app/day_night_editor.h"
#include <QCheckBox>
#include <QComboBox>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QSet>
#include <QShowEvent>
#include <QUndoCommand>
#include <QVBoxLayout>

namespace lordly {
namespace {

class DayNightCommand final : public QUndoCommand {
  public:
    DayNightCommand(Project *project, QVector<DayNightRule> before, QVector<DayNightRule> after,
                    const QString &label, std::function<void()> onApplied)
        : QUndoCommand(label), project_(project), before_(std::move(before)),
          after_(std::move(after)), onApplied_(std::move(onApplied)) {}

    void undo() override { apply(before_); }
    void redo() override { apply(after_); }

  private:
    void apply(const QVector<DayNightRule> &rules) {
        DayNightTransforms next;
        next.setRules(rules, int(project_->records(Table::Classes).size()));
        project_->setDayNightTransforms(next);
        if (onApplied_)
            onApplied_();
    }

    Project *project_ = nullptr;
    QVector<DayNightRule> before_, after_;
    std::function<void()> onApplied_;
};

QWidget *centeredCheckBox(QCheckBox *box) {
    auto *container = new QWidget;
    auto *layout = new QHBoxLayout(container);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setAlignment(Qt::AlignCenter);
    layout->addWidget(box);
    return container;
}

} // namespace

DayNightEditor::DayNightEditor(Project *project, QUndoStack *undo, std::function<void()> changed,
                               QWidget *parent)
    : QWidget(parent), project_(project), undo_(undo), changed_(std::move(changed)) {
    setObjectName("dayNightEditor");
    auto *layout = new QVBoxLayout(this);

    auto *intro = new QLabel(
        "Day / night transformations run at 6:00 AM (day form) and 6:00 PM (night form) on stage "
        "maps, and revert to the selected World Map form when leaving a stage or returning to the "
        "World Map. Retail generic Lycanthrope (ID 3) is unpromotable with fixed gear by default; "
        "adjust its promotion gates and equipment in Class Roster if needed.");
    intro->setWordWrap(true);
    layout->addWidget(intro);

    auto *bar = new QHBoxLayout;
    addButton_ = new QPushButton("Add pair");
    addButton_->setObjectName("dayNightAddButton");
    lycanthropeButton_ = new QPushButton("Add Generic Lycanthrope (3 <-> 42)");
    lycanthropeButton_->setObjectName("dayNightLycanthropeButton");
    removeButton_ = new QPushButton("Remove selected");
    removeButton_->setObjectName("dayNightRemoveButton");
    restoreButton_ = new QPushButton("Restore retail");
    restoreButton_->setObjectName("dayNightRestoreButton");
    bar->addWidget(addButton_);
    bar->addWidget(lycanthropeButton_);
    bar->addWidget(removeButton_);
    bar->addStretch();
    bar->addWidget(restoreButton_);
    layout->addLayout(bar);

    statusLabel_ = new QLabel;
    statusLabel_->setObjectName("dayNightStatusLabel");
    statusLabel_->setWordWrap(true);
    statusLabel_->setStyleSheet("color: #b42318;");
    statusLabel_->hide();
    layout->addWidget(statusLabel_);

    table_ = new QTableWidget(0, 5);
    table_->setObjectName("dayNightTable");
    table_->setHorizontalHeaderLabels({"Day Class (06:00 - 17:59)", "Night Class (18:00 - 05:59)",
                                       "World Map Form", "Daytime Sleep (Vampire)",
                                       "Swap Generic Portrait"});
    table_->setSelectionBehavior(QAbstractItemView::SelectRows);
    table_->setSelectionMode(QAbstractItemView::SingleSelection);
    table_->verticalHeader()->setVisible(false);
    table_->horizontalHeader()->setSectionResizeMode(0, QHeaderView::Stretch);
    table_->horizontalHeader()->setSectionResizeMode(1, QHeaderView::Stretch);
    table_->horizontalHeader()->setSectionResizeMode(2, QHeaderView::ResizeToContents);
    table_->horizontalHeader()->setSectionResizeMode(3, QHeaderView::ResizeToContents);
    table_->horizontalHeader()->setSectionResizeMode(4, QHeaderView::ResizeToContents);
    layout->addWidget(table_, 1);

    connect(addButton_, &QPushButton::clicked, this, [this] { addRule(); });
    connect(lycanthropeButton_, &QPushButton::clicked, this, [this] { addGenericLycanthrope(); });
    connect(removeButton_, &QPushButton::clicked, this, [this] { removeSelected(); });
    connect(restoreButton_, &QPushButton::clicked, this, [this] { restoreRetail(); });
    connect(table_, &QTableWidget::itemSelectionChanged, this, [this] {
        removeButton_->setEnabled(table_->currentRow() >= 0);
    });

    refresh();
}

void DayNightEditor::showEvent(QShowEvent *event) {
    QWidget::showEvent(event);
    refresh();
}

void DayNightEditor::applyRules(const QVector<DayNightRule> &next, const QString &commandLabel) {
    statusLabel_->hide();
    try {
        DayNightTransforms check;
        check.setRules(next, int(project_->records(Table::Classes).size()));
        const auto before = project_->dayNightTransforms().rules();
        if (before == next)
            return;
        undo_->push(new DayNightCommand(project_, before, next, commandLabel, [this] {
            refresh();
            if (changed_)
                changed_();
        }));
    } catch (const Error &e) {
        statusLabel_->setText(QString::fromUtf8(e.what()));
        statusLabel_->show();
        refresh();
    }
}

void DayNightEditor::addRule() {
    auto rules = project_->dayNightTransforms().rules();
    if (rules.size() >= DayNightTransforms::maxRules) {
        statusLabel_->setText(
            QString("Day/night transforms support at most %1 rules.").arg(DayNightTransforms::maxRules));
        statusLabel_->show();
        return;
    }
    QSet<int> used;
    for (const auto &r : rules) {
        used.insert(r.dayClass);
        used.insert(r.nightClass);
    }
    int first = -1, second = -1;
    const int limit = qMin(int(project_->records(Table::Classes).size()), 255);
    for (int id = 1; id < limit; ++id) {
        if (project_->contentDeleted("classes", id) || used.contains(id))
            continue;
        if (first < 0)
            first = id;
        else {
            second = id;
            break;
        }
    }
    if (first < 0 || second < 0) {
        statusLabel_->setText("No two unused classes are available for a new day/night pair.");
        statusLabel_->show();
        return;
    }
    rules.append({first, second, false, true, false});
    applyRules(rules, "Add day/night transformation");
}

void DayNightEditor::addGenericLycanthrope() {
    auto rules = project_->dayNightTransforms().rules();
    const auto preset = DayNightTransforms::genericLycanthropePreset();
    if (project_->dayNightTransforms().hasRulePair(preset.dayClass, preset.nightClass))
        return;
    rules.append(preset);
    applyRules(rules, "Add Generic Lycanthrope day/night transformation");
}

void DayNightEditor::removeSelected() {
    const int row = table_->currentRow();
    auto rules = project_->dayNightTransforms().rules();
    if (row < 0 || row >= rules.size())
        return;
    rules.removeAt(row);
    applyRules(rules, "Remove day/night transformation");
}

void DayNightEditor::restoreRetail() {
    applyRules(DayNightTransforms::retailDefaults(), "Restore retail day/night transformations");
}

void DayNightEditor::refresh() {
    updating_ = true;
    const auto &model = project_->dayNightTransforms();
    const auto &rules = model.rules();
    const int selectedRow = table_->currentRow();

    struct ClassChoice {
        int id = 0;
        QString label;
    };
    QVector<ClassChoice> choices;
    const int limit = qMin(int(project_->records(Table::Classes).size()), 255);
    for (int id = 1; id < limit; ++id) {
        if (project_->contentDeleted("classes", id))
            continue;
        const auto name = project_->record(Table::Classes, id).name.simplified();
        choices.append({id, QString("%1: %2").arg(id).arg(name)});
    }

    auto makeClassCombo = [&](int currentId, int row, bool isNight) {
        auto *combo = new QComboBox;
        int selectedIdx = -1;
        for (int i = 0; i < choices.size(); ++i) {
            combo->addItem(choices[i].label, choices[i].id);
            if (choices[i].id == currentId)
                selectedIdx = i;
        }
        if (selectedIdx < 0 && currentId > 0) {
            combo->addItem(QString("%1: (deleted/unavailable)").arg(currentId), currentId);
            selectedIdx = combo->count() - 1;
        }
        if (selectedIdx >= 0)
            combo->setCurrentIndex(selectedIdx);
        connect(combo, &QComboBox::currentIndexChanged, this, [this, combo, row, isNight] {
            if (updating_)
                return;
            auto next = project_->dayNightTransforms().rules();
            if (row < 0 || row >= next.size())
                return;
            const int id = combo->currentData().toInt();
            if (isNight)
                next[row].nightClass = id;
            else
                next[row].dayClass = id;
            applyRules(next, "Edit day/night transformation class");
        });
        return combo;
    };

    table_->setRowCount(rules.size());
    for (int row = 0; row < rules.size(); ++row) {
        const auto &r = rules[row];
        table_->setCellWidget(row, 0, makeClassCombo(r.dayClass, row, false));
        table_->setCellWidget(row, 1, makeClassCombo(r.nightClass, row, true));

        auto *worldForm = new QComboBox;
        worldForm->addItem("Day form", false);
        worldForm->addItem("Night form", true);
        worldForm->setCurrentIndex(r.worldMapNightForm ? 1 : 0);
        connect(worldForm, &QComboBox::currentIndexChanged, this, [this, worldForm, row] {
            if (updating_)
                return;
            auto next = project_->dayNightTransforms().rules();
            if (row < 0 || row >= next.size())
                return;
            next[row].worldMapNightForm = worldForm->currentData().toBool();
            applyRules(next, "Edit day/night World Map form");
        });
        table_->setCellWidget(row, 2, worldForm);

        auto *sleepBox = new QCheckBox;
        sleepBox->setChecked(r.daytimeSleep);
        sleepBox->setToolTip(
            "Vampire/Coffin behavior: stops squad and legion movement at dawn (6:00 AM) and wakes "
            "at dusk (6:00 PM).");
        connect(sleepBox, &QCheckBox::toggled, this, [this, row](bool checked) {
            if (updating_)
                return;
            auto next = project_->dayNightTransforms().rules();
            if (row < 0 || row >= next.size())
                return;
            next[row].daytimeSleep = checked;
            applyRules(next, "Toggle daytime sleep behavior");
        });
        table_->setCellWidget(row, 3, centeredCheckBox(sleepBox));

        auto *portraitBox = new QCheckBox;
        portraitBox->setChecked(r.swapPortrait);
        portraitBox->setToolTip(
            "Updates primary_class_id when it matches the old class, so generic units swap "
            "portraits while unique/named characters keep their portraits.");
        connect(portraitBox, &QCheckBox::toggled, this, [this, row](bool checked) {
            if (updating_)
                return;
            auto next = project_->dayNightTransforms().rules();
            if (row < 0 || row >= next.size())
                return;
            next[row].swapPortrait = checked;
            applyRules(next, "Toggle generic portrait swap");
        });
        table_->setCellWidget(row, 4, centeredCheckBox(portraitBox));
    }

    if (selectedRow >= 0 && selectedRow < rules.size())
        table_->selectRow(selectedRow);
    const auto preset = DayNightTransforms::genericLycanthropePreset();
    const bool hasPreset = model.hasRulePair(preset.dayClass, preset.nightClass);
    addButton_->setEnabled(rules.size() < DayNightTransforms::maxRules);
    lycanthropeButton_->setEnabled(!hasPreset && rules.size() < DayNightTransforms::maxRules);
    removeButton_->setEnabled(table_->currentRow() >= 0);
    restoreButton_->setEnabled(model.modified());
    updating_ = false;
}

} // namespace lordly
