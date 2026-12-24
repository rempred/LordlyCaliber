#include "app/encounter_editor.h"
#include "app/notice_banner.h"
#include "app/view_position.h"
#include "engine/mission_tables.h"
#include <QCheckBox>
#include <QComboBox>
#include <QDoubleSpinBox>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QPushButton>
#include <QSignalBlocker>
#include <QSplitter>
#include <QTableWidget>
#include <QVBoxLayout>
#include <cmath>
namespace lordly {
namespace {
QString formatScenarioPassOdds(quint32 divisor, quint32 pass) {
    if (pass == 0)
        return QStringLiteral("Disabled (0%)");
    if (pass >= divisor)
        return QStringLiteral("Always (100%)");
    const double frac = EncounterRate::passingFraction(divisor, pass);
    const double oneIn = frac > 0.0 ? (1.0 / frac) : 0.0;
    const QString pct = (frac * 100.0 >= 1.0) ? QString::number(frac * 100.0, 'f', 2)
                        : (frac * 100.0 >= 0.01) ? QString::number(frac * 100.0, 'f', 3)
                                                 : QString::number(frac * 100.0, 'f', 4);
    if (oneIn >= 100.0)
        return QString("1 in %L1 (%2%)").arg(qint64(std::llround(oneIn))).arg(pct);
    return QString("1 in %1 (%2%)").arg(oneIn, 0, 'f', 1).arg(pct);
}
} // namespace

QWidget *EncounterEditor::createScenarioPage() {
    auto page = new QWidget;
    page->setObjectName("scenarioRatesPage");
    auto layout = new QVBoxLayout(page);
    layout->setContentsMargins(0, 4, 0, 0);
    auto intro = new QLabel(
        "Override the first encounter roll for a specific scenario, even when it shares a creature "
        "pool with another mission. Inherit follows future global-rate edits. Terrain and unit "
        "checks still apply after this roll passes.");
    intro->setWordWrap(true);
    layout->addWidget(intro);

    auto filterRow = new QHBoxLayout;
    scenarioSearch_ = new QLineEdit;
    scenarioSearch_->setObjectName("scenarioRateSearch");
    scenarioSearch_->setPlaceholderText("Find a scenario by name or key...");
    scenarioSearch_->setClearButtonEnabled(true);
    scenarioShowUnused_ = new QCheckBox("Show unused keys (67-255)");
    scenarioShowUnused_->setObjectName("scenarioShowUnused");
    filterRow->addWidget(scenarioSearch_, 1);
    filterRow->addWidget(scenarioShowUnused_);
    layout->addLayout(filterRow);

    auto split = new QSplitter;
    layout->addWidget(split, 1);
    scenarios_ = new QListWidget;
    scenarios_->setObjectName("scenarioRateKeys");
    split->addWidget(scenarios_);

    scenarioDetails_ = new QWidget;
    auto detail = new QVBoxLayout(scenarioDetails_);

    scenarioNoEncWarning_ = new QLabel;
    scenarioNoEncWarning_->setObjectName("scenarioNoEncWarning");
    scenarioNoEncWarning_->setWordWrap(true);
    scenarioNoEncWarning_->setContentsMargins(8, 6, 8, 6);
    scenarioNoEncWarning_->setStyleSheet(
        "QLabel { background: #fbf0d9; color: #6e4500; border: 1px solid #d4b06a; border-radius: 4px; }");
    scenarioNoEncWarning_->hide();
    detail->addWidget(scenarioNoEncWarning_);

    auto table = new QTableWidget(2, 4);
    table->setHorizontalHeaderLabels(
        {"Mode", "Possible outcomes", "Successful outcomes", "Passing share"});
    table->setVerticalHeaderLabels({"During mission", "Area investigation"});
    table->horizontalHeader()->setSectionResizeMode(QHeaderView::Stretch);
    table->setEditTriggers(QAbstractItemView::NoEditTriggers);
    table->setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    table->setFixedHeight(114);
    detail->addWidget(table);
    for (int normal = 0; normal < 2; ++normal) {
        table->setRowHeight(normal, 38);
        auto mode = new QComboBox;
        mode->setObjectName(QString("scenarioMode_%1").arg(normal));
        mode->addItems({"Inherit global", "Override", "Disabled"});
        table->setCellWidget(normal, 0, mode);
        scenarioModes_ << mode;
        for (int which = 0; which < 2; ++which) {
            auto input = new QDoubleSpinBox;
            input->setDecimals(0);
            input->setRange(which ? 0 : 1, 4294967295.0);
            input->setGroupSeparatorShown(true);
            input->setObjectName(
                QString(which ? "scenarioPass_%1" : "scenarioDivisor_%1").arg(normal));
            table->setCellWidget(normal, which + 1, input);
            (which ? scenarioPasses_ : scenarioDivisors_) << input;
            connect(input, &QDoubleSpinBox::valueChanged, this, [this] { showScenarioOdds(); });
        }
        auto odds = new QLabel;
        odds->setMargin(6);
        table->setCellWidget(normal, 3, odds);
        scenarioOdds_ << odds;
        connect(mode, &QComboBox::currentIndexChanged, this, [this] { showScenarioOdds(); });
    }
    auto actions = new QHBoxLayout;
    auto apply = new QPushButton("Apply scenario rates");
    apply->setObjectName("scenarioApply");
    auto restore = new QPushButton("Restore loaded rates");
    restore->setObjectName("scenarioRestore");
    auto inherit = new QPushButton("Inherit both global rates");
    inherit->setObjectName("scenarioInherit");
    actions->addWidget(apply);
    actions->addWidget(restore);
    actions->addWidget(inherit);
    detail->addLayout(actions);
    scenarioNotice_ = new QLabel;
    scenarioNotice_->setObjectName("scenarioNotice");
    scenarioNotice_->setWordWrap(true);
    detail->addWidget(scenarioNotice_);
    auto note = new QLabel(
        "Passing share accounts for the game's 30-bit random range. Zero successful outcomes "
        "disables that roll; matching the possible-outcome count passes every check.");
    note->setWordWrap(true);
    detail->addWidget(note);
    detail->addStretch();
    split->addWidget(scenarioDetails_);
    split->setSizes({320, 920});

    connect(scenarioSearch_, &QLineEdit::textChanged, this, [this] { filterScenarios(); });
    connect(scenarioShowUnused_, &QCheckBox::toggled, this, [this] { filterScenarios(); });
    connect(scenarios_, &QListWidget::currentRowChanged, this, [this] { showScenario(); });
    connect(apply, &QPushButton::clicked, this, [this] { applyScenario(false); });
    connect(restore, &QPushButton::clicked, this, [this] { applyScenario(true); });
    connect(inherit, &QPushButton::clicked, this, [this] {
        if (!scenarios_->currentItem())
            return;
        auto next = *project_->encounters();
        const int key = scenarios_->currentItem()->data(Qt::UserRole).toInt();
        next.setScenarioBranch(key, false, std::nullopt);
        next.setScenarioBranch(key, true, std::nullopt);
        commit(next, "Inherit global encounter rates");
        showScenario();
    });
    return page;
}
void EncounterEditor::refreshScenarios() {
    const ViewPosition keepView(this);
    if (!scenarios_)
        return;
    const int selectedKey =
        scenarios_->currentItem() ? scenarios_->currentItem()->data(Qt::UserRole).toInt() : 1;
    QSignalBlocker block(scenarios_);
    scenarios_->clear();
    const auto &model = *project_->encounters();
    int selectedRow = -1;
    for (int key = 0; key < ScenarioRates::count; ++key) {
        const bool playable =
            (key >= 1 && key <= 66) || MissionTables::hasScenario(project_->rom(), key);
        const bool hasOverride = model.scenarioRates().branch(key, false).has_value() ||
                                 model.scenarioRates().branch(key, true).has_value();
        const bool noEncounters = playable && model.encounterIndex(key) < 3;
        QStringList tags;
        if (hasOverride)
            tags << "override";
        if (noEncounters)
            tags << "no encounters";
        const QString label = QString("%1 · %2%3")
                                  .arg(key)
                                  .arg(model.scenarioLabel(key))
                                  .arg(tags.isEmpty() ? QString() : " [" + tags.join(", ") + "]");
        auto item = new QListWidgetItem(label, scenarios_);
        item->setData(Qt::UserRole, key);
        item->setData(Qt::UserRole + 1, playable || hasOverride);
        if (key == selectedKey)
            selectedRow = scenarios_->count() - 1;
    }
    scenarios_->setCurrentRow(selectedRow >= 0 ? selectedRow : 1);
    filterScenarios();
    showScenario();
}
void EncounterEditor::filterScenarios() {
    const auto query = scenarioSearch_->text().trimmed();
    const bool showUnused = scenarioShowUnused_ && scenarioShowUnused_->isChecked();
    for (int i = 0; i < scenarios_->count(); ++i) {
        auto *item = scenarios_->item(i);
        const bool visibleByDefault = item->data(Qt::UserRole + 1).toBool();
        const bool hide = (!showUnused && !visibleByDefault && query.isEmpty()) ||
                          (!query.isEmpty() && !item->text().contains(query, Qt::CaseInsensitive));
        item->setHidden(hide);
    }
    if (!scenarios_->currentItem() || scenarios_->currentItem()->isHidden()) {
        int first = -1;
        for (int i = 0; i < scenarios_->count(); ++i)
            if (!scenarios_->item(i)->isHidden()) {
                first = i;
                break;
            }
        scenarios_->setCurrentRow(first);
    }
}
void EncounterEditor::showScenario() {
    scenarioDetails_->setEnabled(scenarios_->currentItem() != nullptr);
    if (scenarioNoEncWarning_)
        scenarioNoEncWarning_->hide();
    if (!scenarios_->currentItem())
        return;
    const auto &model = *project_->encounters();
    const int key = scenarios_->currentItem()->data(Qt::UserRole).toInt();
    if (scenarioNoEncWarning_ && model.encounterIndex(key) < 3) {
        scenarioNoEncWarning_->setText(
            QString("No neutral encounters on this map: %1 has no encounter pool assigned "
                    "(encounter index %2 < 3), so neutral rolls never run here.")
                .arg(model.scenarioLabel(key))
                .arg(model.encounterIndex(key)));
        scenarioNoEncWarning_->show();
    }
    for (int normal = 0; normal < 2; ++normal) {
        const auto &value = model.scenarioRates().branch(key, normal != 0);
        const auto effective = value.value_or(ScenarioRoll{
            model.globalRate().divisor(), normal ? model.globalRate().normalPassCount()
                                                 : model.globalRate().alternatePassCount()});
        QSignalBlocker modeBlock(scenarioModes_[normal]), divBlock(scenarioDivisors_[normal]),
            passBlock(scenarioPasses_[normal]);
        scenarioModes_[normal]->setCurrentIndex(!value ? 0
                                                : value->divisor == 1 && value->passCount == 0 ? 2
                                                                                               : 1);
        scenarioDivisors_[normal]->setValue(effective.divisor);
        scenarioPasses_[normal]->setValue(effective.passCount);
    }
    clearNotice(scenarioNotice_);
    showScenarioOdds();
}
void EncounterEditor::showScenarioOdds() {
    if (scenarioOdds_.size() != 2)
        return;
    const auto &global = project_->encounters()->globalRate();
    for (int normal = 0; normal < 2; ++normal) {
        const auto mode = scenarioModes_[normal]->currentIndex();
        scenarioDivisors_[normal]->setEnabled(mode == 1);
        scenarioPasses_[normal]->setEnabled(mode == 1);
        const auto divisor = mode == 0   ? global.divisor()
                             : mode == 2 ? 1U
                                         : quint32(scenarioDivisors_[normal]->value());
        const auto pass = mode == 0
                              ? (normal ? global.normalPassCount() : global.alternatePassCount())
                          : mode == 2 ? 0U
                                      : quint32(scenarioPasses_[normal]->value());
        scenarioOdds_[normal]->setText(
            pass > divisor ? "Invalid count" : formatScenarioPassOdds(divisor, pass));
    }
}
void EncounterEditor::applyScenario(bool restore) {
    if (!scenarios_->currentItem())
        return;
    try {
        const auto key = scenarios_->currentItem()->data(Qt::UserRole).toInt();
        auto next = *project_->encounters();
        const auto original = restore ? ScenarioRates::load(project_->rom()) : ScenarioRates{};
        for (int normal = 0; normal < 2; ++normal) {
            const auto mode = scenarioModes_[normal]->currentIndex();
            const auto value =
                restore ? original.branch(key, normal != 0)
                : mode == 0
                    ? std::optional<ScenarioRoll>{}
                    : std::optional<ScenarioRoll>{
                          mode == 2 ? ScenarioRoll{1, 0}
                                    : ScenarioRoll{quint32(scenarioDivisors_[normal]->value()),
                                                   quint32(scenarioPasses_[normal]->value())}};
            next.setScenarioBranch(key, normal != 0, value);
        }
        commit(next,
               restore ? "Restore scenario encounter rates" : "Edit scenario encounter rates");
        showScenario();
        setNotice(scenarioNotice_, NoticeSeverity::Success,
                  restore ? "Loaded scenario rates restored." : "Scenario rates applied.");
    } catch (const std::exception &e) {
        setNotice(scenarioNotice_, NoticeSeverity::Error, QString::fromUtf8(e.what()));
    }
}
} // namespace lordly
