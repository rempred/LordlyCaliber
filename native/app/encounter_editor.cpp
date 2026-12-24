#include "app/encounter_editor.h"
#include "app/bugfix_note.h"
#include "app/content_refresh.h"
#include "app/custom_content.h"
#include "app/custom_squad_editor.h"
#include "app/encounter_labels.h"
#include "app/notice_banner.h"
#include "app/persuasion_editor.h"
#include "app/shared_impact.h"
#include "app/terrain_assignments.h"
#include "app/view_position.h"
#include <QButtonGroup>
#include <QCheckBox>
#include <QComboBox>
#include <QCompleter>
#include <QDialog>
#include <QDialogButtonBox>
#include <QDoubleSpinBox>
#include <QFormLayout>
#include <QGroupBox>
#include <QHeaderView>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QPushButton>
#include <QSignalBlocker>
#include <QSpinBox>
#include <QSplitter>
#include <QStackedWidget>
#include <QTabWidget>
#include <QTableWidget>
#include <QVBoxLayout>
#include <algorithm>
#include <cmath>
namespace lordly {
namespace {
QString terrainCategory(int terrain) {
    if (terrain >= 16 && terrain <= 23)
        return QStringLiteral("Snow");
    if (terrain >= 24 || terrain == 0 || terrain == 8 || terrain == 9 || terrain == 10 ||
        terrain == 11 || terrain == 14 || terrain == 15)
        return QStringLiteral("Castle / Special");
    return QStringLiteral("Outdoor");
}
QString formatRollOdds(quint32 divisor, quint32 pass) {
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
QPushButton *makeSubViewPill(const QString &label, const QString &name, QButtonGroup *group, int id) {
    auto *btn = new QPushButton(label);
    btn->setObjectName(name);
    btn->setCheckable(true);
    btn->setProperty("segmentedTab", true);
    group->addButton(btn, id);
    return btn;
}
} // namespace

class ValidatingDialog final : public QDialog {
  public:
    explicit ValidatingDialog(QWidget *parent = nullptr) : QDialog(parent) {}
    std::function<bool()> validateAndCommit;
    void accept() override {
        if (!validateAndCommit || validateAndCommit())
            QDialog::accept();
    }
};
class EncounterCommand final : public DomainUndoCommand {
  public:
    EncounterCommand(Project *project, QString label, QJsonObject before, QJsonObject after)
        : DomainUndoCommand(label, Domain::Encounters), project_(project),
          before_(std::move(before)), after_(std::move(after)) {}
    void undo() override { project_->setEncounters(before_); }
    void redo() override { project_->setEncounters(after_); }

  private:
    Project *project_;
    QJsonObject before_, after_;
};

EncounterEditor::EncounterEditor(Project *project, QUndoStack *undo, std::function<void()> changed,
                                 QWidget *parent)
    : QWidget(parent), project_(project), undo_(undo), changed_(std::move(changed)) {
    setObjectName("encounterEditor");
    project_->loadEncounters();
    auto layout = new QVBoxLayout(this);
    layout->setContentsMargins(0, 0, 0, 0);
    tabs_ = new QTabWidget;
    tabs_->setObjectName("encounterTabs");
    layout->addWidget(tabs_);

    // =========================================================================
    // TAB 0: Map Encounters (Per-Map Scope)
    // =========================================================================
    auto poolPage = new QWidget;
    poolPage->setObjectName("mapEncountersPage");
    auto poolLayout = new QVBoxLayout(poolPage);
    viewScopeNotice_ = new QLabel;
    viewScopeNotice_->setObjectName("encounterScopeNotice");
    viewScopeNotice_->setWordWrap(true);
    poolLayout->addWidget(viewScopeNotice_);
    search_ = new QLineEdit;
    search_->setObjectName("encounterSearch");
    search_->setPlaceholderText("Find a map by name, mission, key, or creature...");
    search_->setClearButtonEnabled(true);
    poolLayout->addWidget(search_);
    auto split = new QSplitter;
    poolLayout->addWidget(split, 1);
    pools_ = new QListWidget;
    pools_->setObjectName("encounterPools");
    pools_->setMinimumWidth(230);
    pools_->setWordWrap(true);
    pools_->setTextElideMode(Qt::ElideNone);
    pools_->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    split->addWidget(pools_);
    auto details = new QWidget;
    mapDetails_ = details;
    auto detail = new QVBoxLayout(details);
    heading_ = new QLabel;
    auto headingFont = heading_->font();
    headingFont.setBold(true);
    heading_->setFont(headingFont);
    heading_->setWordWrap(true);
    detail->addWidget(heading_);
    auto explanation = new QLabel(
        "Choose a map and terrain, then double-click or click a button below to assign creatures "
        "or a custom squad. Creature choices belong to this map group; terrain chances and pool "
        "assignments are edited in Rates & Terrains.");
    explanation->setObjectName("encounterMapHelp");
    explanation->setWordWrap(true);
    detail->addWidget(explanation);
    mapKey_ = new QComboBox;
    mapKey_->setObjectName("encounterMapKey");
    auto context = new QHBoxLayout;
    auto mapVersionLabel = new QLabel("Map version");
    mapVersionLabel->setObjectName("encounterMapVersionLabel");
    context->addWidget(mapVersionLabel);
    context->addWidget(mapKey_, 1);
    auto advanced = new QPushButton("Edit terrain rules && rates...");
    advanced->setObjectName("encounterAdvancedTerrain");
    context->addWidget(advanced);
    auto overview = new QPushButton("All encounters...");
    overview->setObjectName("encounterOverview");
    context->addWidget(overview);
    overview->hide();
    connect(overview, &QPushButton::clicked, this, &EncounterEditor::showAllEncounters);
    detail->addLayout(context);
    auto showUnassigned = new QCheckBox("Show unassigned terrains");
    showUnassigned->setObjectName("encounterShowUnassigned");
    detail->addWidget(showUnassigned);
    pairTable_ = new QTableWidget(Encounters::terrainCount, 3);
    pairTable_->setObjectName("encounterPairs");
    pairTable_->setHorizontalHeaderLabels({"Terrain", "Chance (all maps)", "Encounter on this map"});
    pairTable_->verticalHeader()->hide();
    pairTable_->horizontalHeader()->setSectionResizeMode(QHeaderView::Stretch);
    pairTable_->horizontalHeader()->setSectionResizeMode(1, QHeaderView::ResizeToContents);
    pairTable_->setSelectionBehavior(QAbstractItemView::SelectRows);
    pairTable_->setSelectionMode(QAbstractItemView::SingleSelection);
    pairTable_->setEditTriggers(QAbstractItemView::NoEditTriggers);
    pairTable_->setIconSize(QSize(58, 28));
    pairTable_->setWordWrap(true);
    for (int t = 0; t < Encounters::terrainCount; ++t)
        for (int col = 0; col < 3; ++col)
            pairTable_->setItem(t, col, new QTableWidgetItem);
    detail->addWidget(pairTable_, 1);

    // Compact Per-Map Rate Override Bar
    auto mapRateBar = new QWidget;
    mapRateBar->setObjectName("encounterMapRateBar");
    auto mapRateRow = new QHBoxLayout(mapRateBar);
    mapRateRow->setContentsMargins(0, 2, 0, 2);
    mapRateSummary_ = new QLabel;
    mapRateSummary_->setObjectName("encounterMapRateSummary");
    mapRateSummary_->setWordWrap(true);
    mapRateEdit_ = new QPushButton("Edit rate override...");
    mapRateEdit_->setObjectName("encounterEditMapRate");
    mapRateRow->addWidget(mapRateSummary_, 1);
    mapRateRow->addWidget(mapRateEdit_);
    detail->addWidget(mapRateBar);

    selection_ = new QLabel;
    selection_->setObjectName("encounterSelection");
    selection_->setWordWrap(true);
    detail->addWidget(selection_);
    bugfixNote_ = new QLabel;
    bugfixNote_->setObjectName("encounterBugfixNote");
    bugfixNote_->setWordWrap(true);
    detail->addWidget(bugfixNote_);
    scope_ = new QLabel;
    scope_->setWordWrap(true);
    detail->addWidget(scope_);
    auto encounterActions = new QHBoxLayout;
    for (const auto &entry : {qMakePair("Choose creatures...", "encounterChooseCreatures"),
                              qMakePair("Assign squad...", "encounterAssignSquad"),
                              qMakePair("Edit assigned squad...", "encounterEditSquad")}) {
        auto button = new QPushButton(entry.first);
        button->setObjectName(entry.second);
        encounterActions->addWidget(button);
    }
    detail->addLayout(encounterActions);
    auto actions = new QHBoxLayout;
    auto copy = new QPushButton("Copy from map...");
    copy->setObjectName("encounterCopy");
    auto restore = new QPushButton("Restore loaded creatures");
    restore->setObjectName("encounterRestore");
    restore->setToolTip("Restore creature choices for this map group. Assigned squads are kept.");
    actions->addWidget(copy);
    actions->addStretch();
    actions->addWidget(restore);
    detail->addLayout(actions);
    notice_ = new QLabel;
    notice_->setObjectName("encounterNotice");
    notice_->setWordWrap(true);
    detail->addWidget(notice_);
    split->addWidget(details);
    split->setSizes({300, 900});
    tabs_->addTab(poolPage, "Map Encounters");

    connect(advanced, &QPushButton::clicked, this, [this] { editTerrainRules(selectedSlot()); });
    connect(mapRateEdit_, &QPushButton::clicked, this, [this] { editScenarioRate(selectedKey()); });
    connect(pairTable_, &QTableWidget::currentCellChanged, this, [this] { showTerrain(); });
    connect(pairTable_, &QTableWidget::cellDoubleClicked, this, [this](int row, int) {
        if (row < 0)
            return;
        const int slot = project_->encounters()->lookup(row) - 1;
        if (slot < 0) {
            editTerrainRules(0);
            return;
        }
        const int key = selectedKey();
        const auto &profiles = project_->encounters()->customSquads().profiles();
        if (key >= 0) {
            const auto it = profiles.constFind(CustomSquads::key(key, slot));
            if (it != profiles.cend() && it->enabled) {
                editSquad();
                return;
            }
        }
        chooseCreatures();
    });
    connect(mapKey_, &QComboBox::currentIndexChanged, this, [this] {
        refreshPoolRows();
        refreshMapRateBar();
    });
    connect(showUnassigned, &QCheckBox::toggled, this, [this] { refreshPoolRows(); });
    connect(findChild<QPushButton *>("encounterChooseCreatures"), &QPushButton::clicked, this,
            &EncounterEditor::chooseCreatures);
    connect(findChild<QPushButton *>("encounterAssignSquad"), &QPushButton::clicked, this,
            &EncounterEditor::assignSquad);
    connect(findChild<QPushButton *>("encounterEditSquad"), &QPushButton::clicked, this,
            &EncounterEditor::editSquad);

    // =========================================================================
    // TAB 1: Custom Squads (Per-Scenario Multi-Unit Encounters)
    // =========================================================================
    custom_ = new CustomSquadEditor(
        project_, undo_, [this](const Encounters &next, const QString &label) { commit(next, label); });
    tabs_->addTab(custom_, "Custom Squads");

    // =========================================================================
    // TAB 2: Rates & Terrains (Global + Terrain Rules 0..29 + Scenario Overrides)
    // =========================================================================
    ratesPage_ = new QWidget;
    ratesPage_->setObjectName("ratesTerrainsPage");
    auto ratesOuter = new QVBoxLayout(ratesPage_);
    ratesOuter->setSpacing(8);

    // Top compact Global Frequency summary + Quick Presets + Collapsible Exact Ratio
    auto globalCard = new QGroupBox("Global first encounter roll (all maps without an override)");
    globalCard->setObjectName("encounterRateSummary");
    auto globalCardLayout = new QVBoxLayout(globalCard);
    globalCardLayout->setSpacing(6);

    auto summaryRow = new QHBoxLayout;
    auto addRateReadout = [summaryRow](const QString &title, const QString &name) {
        auto col = new QVBoxLayout;
        auto heading = new QLabel(title);
        auto hf = heading->font();
        hf.setBold(true);
        heading->setFont(hf);
        col->addWidget(heading);
        auto value = new QLabel;
        value->setObjectName(name);
        value->setAccessibleName(title + " chance per check");
        value->setTextInteractionFlags(Qt::TextSelectableByMouse);
        auto vf = value->font();
        vf.setPointSizeF(std::max(13.0, vf.pointSizeF() * 1.35));
        vf.setBold(true);
        value->setFont(vf);
        col->addWidget(value);
        summaryRow->addLayout(col, 1);
        return value;
    };
    areaChance_ = addRateReadout("Area Investigation", "encounterAreaChance");
    missionChance_ = addRateReadout("In Mission", "encounterMissionChance");
    globalCardLayout->addLayout(summaryRow);

    auto presetBar = new QWidget;
    presetBar->setObjectName("encounterPresetBar");
    auto presetRow = new QHBoxLayout(presetBar);
    presetRow->setContentsMargins(0, 0, 0, 0);
    presetRow->addWidget(new QLabel("Quick frequency:"));
    struct RatePreset {
        const char *label;
        const char *name;
        double divisor;
        double areaPass;
        double missionPass;
    };
    const RatePreset presets[] = {
        {"Off (0x)", "encounterPresetOff", 72000.0, 0.0, 0.0},
        {"Half (0.5x)", "encounterPresetHalf", 72000.0, 26.0, 6.0},
        {"Retail (1x)", "encounterPresetRetail", 72000.0, 51.0, 11.0},
        {"Double (2x)", "encounterPresetDouble", 72000.0, 102.0, 22.0},
        {"Frequent (5x)", "encounterPresetFrequent", 72000.0, 255.0, 55.0},
    };
    for (const auto &p : presets) {
        auto btn = new QPushButton(QString::fromUtf8(p.label));
        btn->setObjectName(QString::fromUtf8(p.name));
        presetRow->addWidget(btn);
        connect(btn, &QPushButton::clicked, this, [this, p] {
            const QSignalBlocker b1(divisor_), b2(normalPass_), b3(alternatePass_), b4(linkedRates_);
            if (p.areaPass != p.missionPass)
                linkedRates_->setChecked(false);
            alternatePass_->setEnabled(!linkedRates_->isChecked());
            divisor_->setValue(p.divisor);
            normalPass_->setValue(p.areaPass);
            alternatePass_->setValue(p.missionPass);
            showGlobalRatio();
            applyGlobalRate(false);
        });
    }
    presetRow->addStretch();
    auto exactToggle = new QCheckBox("Exact roll ratio (M / N)");
    exactToggle->setObjectName("encounterExactRatioToggle");
    presetRow->addWidget(exactToggle);
    globalCardLayout->addWidget(presetBar);

    // Collapsible exact M / N ratio controls
    exactRatioBox_ = new QWidget;
    exactRatioBox_->setObjectName("encounterExactRatioBox");
    auto exactLayout = new QVBoxLayout(exactRatioBox_);
    exactLayout->setContentsMargins(0, 4, 0, 0);
    exactLayout->setSpacing(4);
    auto exactRow = new QHBoxLayout;
    divisor_ = new QDoubleSpinBox;
    normalPass_ = new QDoubleSpinBox;
    alternatePass_ = new QDoubleSpinBox;
    divisor_->setObjectName("encounterDivisor");
    normalPass_->setObjectName("encounterNormalPass");
    alternatePass_->setObjectName("encounterAlternatePass");
    for (auto spin : {divisor_, normalPass_, alternatePass_}) {
        spin->setDecimals(0);
        spin->setRange(0, 4294967295.0);
        spin->setSingleStep(1);
        spin->setGroupSeparatorShown(true);
        connect(spin, &QDoubleSpinBox::valueChanged, this, [this] { showGlobalRatio(); });
    }
    divisor_->setMinimum(1);
    exactRow->addWidget(new QLabel("Possible outcomes (N):"));
    exactRow->addWidget(divisor_);
    exactRow->addWidget(new QLabel("In Mission pass:"));
    exactRow->addWidget(alternatePass_);
    exactRow->addWidget(new QLabel("Area Investigation pass:"));
    exactRow->addWidget(normalPass_);
    exactRow->addStretch();
    exactLayout->addLayout(exactRow);

    auto exactActionRow = new QHBoxLayout;
    linkedRates_ = new QCheckBox("Use Area Investigation count for both contexts");
    linkedRates_->setObjectName("encounterLinkRates");
    auto applyGlobal = new QPushButton("Apply global rates");
    applyGlobal->setObjectName("encounterApplyGlobal");
    auto restoreGlobal = new QPushButton("Restore loaded global rates");
    restoreGlobal->setObjectName("encounterRestoreGlobal");
    exactActionRow->addWidget(linkedRates_);
    exactActionRow->addStretch();
    exactActionRow->addWidget(applyGlobal);
    exactActionRow->addWidget(restoreGlobal);
    exactLayout->addLayout(exactActionRow);

    globalRatio_ = new QLabel;
    globalRatio_->setWordWrap(true);
    globalRatio_->setObjectName("encounterGlobalRatio");
    exactLayout->addWidget(globalRatio_);
    exactRatioBox_->setVisible(false);
    connect(exactToggle, &QCheckBox::toggled, exactRatioBox_, &QWidget::setVisible);
    globalCardLayout->addWidget(exactRatioBox_);

    globalNotice_ = new QLabel;
    globalNotice_->setObjectName("encounterGlobalNotice");
    globalNotice_->setWordWrap(true);
    globalCardLayout->addWidget(globalNotice_);
    ratesOuter->addWidget(globalCard);

    // Sub-view switcher pills for Tab 2
    ratesSubButtons_ = new QButtonGroup(this);
    ratesSubButtons_->setExclusive(true);
    auto ratesSubBar = new QHBoxLayout;
    auto *terrainsPill = makeSubViewPill("Terrain Chances && Pools (0-29)", "ratesSubTerrains",
                                         ratesSubButtons_, 0);
    auto *scenariosPill =
        makeSubViewPill("Per-Scenario Rate Overrides", "ratesSubScenarios", ratesSubButtons_, 1);
    auto *waitsPill =
        makeSubViewPill("Wait Time Estimates", "ratesSubWaits", ratesSubButtons_, 2);
    terrainsPill->setChecked(true);
    ratesSubBar->addWidget(terrainsPill);
    ratesSubBar->addWidget(scenariosPill);
    ratesSubBar->addWidget(waitsPill);
    ratesSubBar->addStretch();
    ratesOuter->addLayout(ratesSubBar);

    ratesSubStack_ = new QStackedWidget;
    ratesSubStack_->setObjectName("ratesSubStack");
    ratesOuter->addWidget(ratesSubStack_, 1);

    // Sub-view 0: Terrain Chances & Pool Assignments (0..29), embedded directly with no modal.
    auto terrainPage = new QWidget;
    terrainPage->setObjectName("terrainRulesPage");
    auto rateLayout = new QVBoxLayout(terrainPage);
    rateLayout->setContentsMargins(0, 4, 0, 0);
    auto rateExplanation = new QLabel(
        "Terrain chances and pool assignments affect ALL maps (30 valid terrains, 0-29). "
        "Pick a pool from the dropdown or drag a pool tile onto any terrain row.");
    rateExplanation->setWordWrap(true);
    rateLayout->addWidget(rateExplanation);
    terrainContext_ = new QLabel;
    terrainContext_->setObjectName("terrainMapContext");
    terrainContext_->setWordWrap(true);
    rateLayout->addWidget(terrainContext_);

    auto rateSplit = new QSplitter;
    auto rateTable = new TerrainAssignments;
    terrainTable_ = rateTable;
    rateTable->setObjectName("terrainAssignments");
    rateTable->setHorizontalHeaderLabels(
        {"Terrain (0-29)", "Chance %", "Assigned pool (preview)", "Select pool"});
    rateTable->horizontalHeader()->setSectionResizeMode(0, QHeaderView::ResizeToContents);
    rateTable->horizontalHeader()->setSectionResizeMode(1, QHeaderView::ResizeToContents);
    rateTable->horizontalHeader()->setSectionResizeMode(2, QHeaderView::Stretch);
    rateTable->horizontalHeader()->setSectionResizeMode(3, QHeaderView::ResizeToContents);
    rateTable->verticalHeader()->hide();
    for (int terrain = 0; terrain < Encounters::terrainCount; ++terrain) {
        auto *tItem = new QTableWidgetItem(
            QString("%1 · %2 (%3)")
                .arg(terrain)
                .arg(Encounters::mapTerrainName(terrain), terrainCategory(terrain)));
        tItem->setFlags(Qt::ItemIsEnabled | Qt::ItemIsSelectable);
        rateTable->setItem(terrain, 0, tItem);

        auto rate = new QSpinBox;
        rate->setObjectName(QString("encounterRate_%1").arg(terrain));
        rate->setRange(0, 100);
        rate->setSuffix("%");
        rateTable->setCellWidget(terrain, 1, rate);
        rates_ << rate;
        connect(rate, &QSpinBox::valueChanged, this, [this, terrain] { changeTerrain(terrain); });

        rateTable->setItem(terrain, 2, new QTableWidgetItem);

        auto *poolCombo = new QComboBox;
        poolCombo->setObjectName(QString("encounterTerrainPool_%1").arg(terrain));
        poolCombo->setMinimumWidth(120);
        rateTable->setCellWidget(terrain, 3, poolCombo);
        terrainPoolCombos_ << poolCombo;
        connect(poolCombo, &QComboBox::currentIndexChanged, this, [this, terrain, poolCombo] {
            changeTerrainPool(terrain, poolCombo->currentData().toInt());
        });

        rateTable->setRowHeight(terrain, fontMetrics().lineSpacing() * 2 + 16);
    }
    rateTable->assign = [this](int from, int to, int pool) {
        try {
            auto next = *project_->encounters();
            if (to < 0 || to >= Encounters::terrainCount || from >= Encounters::terrainCount ||
                pool < 1 || pool > next.slotsPerPool())
                return;
            if (from == to)
                return;
            if (from >= 0) {
                if (next.lookup(from) != pool)
                    return;
                const int other = next.lookup(to);
                next.setTerrain(from, other ? next.rate(from) : 0, other);
            }
            next.setTerrain(to, next.rate(to), pool);
            commit(next, "Move encounter pool assignment");
            terrainTable_->setCurrentCell(to, 2);
            clearNotice(terrainNotice_);
        } catch (const Error &e) {
            setNotice(terrainNotice_, NoticeSeverity::Error, QString::fromUtf8(e.what()));
        }
    };
    rateSplit->addWidget(rateTable);

    auto paletteWidget = new QWidget;
    auto paletteLayout = new QVBoxLayout(paletteWidget);
    paletteLayout->setContentsMargins(6, 0, 0, 0);
    paletteLayout->addWidget(new QLabel("Available pools (drag to assign)"));
    poolTiles_ = new PoolTiles;
    poolTiles_->setObjectName("encounterPoolTiles");
    poolTiles_->setWordWrap(true);
    poolTiles_->setSpacing(4);
    paletteLayout->addWidget(poolTiles_, 1);
    auto addPool = new QPushButton("Add pool");
    addPool->setObjectName("encounterAddPool");
    paletteLayout->addWidget(addPool);
    auto deletePool = new QPushButton("Delete pool...");
    deletePool->setObjectName("deleteEncounterPool");
    paletteLayout->addWidget(deletePool);
    connect(deletePool, &QPushButton::clicked, this,
            [this] { showCustomContent(this, project_, undo_, "pools"); });
    auto clearPool = new QPushButton("Clear selected terrain assignment");
    clearPool->setObjectName("encounterClearPool");
    paletteLayout->addWidget(clearPool);
    connect(addPool, &QPushButton::clicked, this, [this] {
        auto nextProject = *project_;
        const int slot = nextProject.createEncounterPool();
        auto next = *nextProject.encounters();
        const int row = terrainTable_->currentRow();
        if (row >= 0 && row < Encounters::terrainCount && !next.lookup(row))
            next.setTerrain(row, 0, slot + 1);
        nextProject.setEncounters(next.json());
        pushContentProject(project_, undo_, std::move(nextProject), "Add encounter pool");
        poolTiles_->setCurrentRow(slot);
    });
    connect(clearPool, &QPushButton::clicked, this, [this] {
        const int row = terrainTable_->currentRow();
        if (row < 0 || row >= Encounters::terrainCount)
            return;
        auto next = *project_->encounters();
        next.setTerrain(row, 0, 0);
        commit(next, "Clear encounter pool assignment");
    });
    rateSplit->addWidget(paletteWidget);
    rateSplit->setSizes({880, 310});
    rateLayout->addWidget(rateSplit, 1);
    terrainNotice_ = new QLabel;
    terrainNotice_->setObjectName("encounterTerrainNotice");
    terrainNotice_->setWordWrap(true);
    rateLayout->addWidget(terrainNotice_);
    ratesSubStack_->addWidget(terrainPage);

    // Sub-view 1: Per-Scenario Rate Overrides
    ratesSubStack_->addWidget(createScenarioPage());

    // Sub-view 2: Wait Time Estimates (0..29)
    auto waitsPage = new QWidget;
    waitsPage->setObjectName("encounterWaitsPage");
    auto waitsLayout = new QVBoxLayout(waitsPage);
    waitsLayout->setContentsMargins(0, 4, 0, 0);
    auto assumptions = new QHBoxLayout;
    deployed_ = new QSpinBox;
    deployed_->setObjectName("encounterDeployed");
    deployed_->setRange(0, 20);
    deployed_->setValue(1);
    decoyCap_ = new QCheckBox("Decoy Cap equipped (2x terrain chance)");
    decoyCap_->setObjectName("encounterDecoyCap");
    checks_ = new QDoubleSpinBox;
    checks_->setObjectName("encounterChecksPerSecond");
    checks_->setRange(0.1, 240);
    checks_->setValue(30);
    assumptions->addWidget(new QLabel("Moving eligible squads"));
    assumptions->addWidget(deployed_);
    assumptions->addSpacing(12);
    assumptions->addWidget(decoyCap_);
    assumptions->addSpacing(12);
    assumptions->addWidget(new QLabel("Checks / sec"));
    assumptions->addWidget(checks_);
    assumptions->addStretch();
    waitsLayout->addLayout(assumptions);
    auto timingHelp = new QLabel(
        "Estimated mean wait for both the global roll and terrain roll to pass with all selected "
        "squads moving on the same terrain. Decoy Cap doubles the terrain roll chance (capped at 100%).");
    timingHelp->setWordWrap(true);
    waitsLayout->addWidget(timingHelp);
    estimates_ = new QTableWidget(Encounters::terrainCount, 3);
    estimates_->setObjectName("encounterWaitEstimates");
    estimates_->setHorizontalHeaderLabels(
        {"Map terrain (0-29)", "In Mission mean wait", "Area Investigation mean wait"});
    estimates_->horizontalHeader()->setSectionResizeMode(QHeaderView::Stretch);
    estimates_->verticalHeader()->hide();
    estimates_->setEditTriggers(QAbstractItemView::NoEditTriggers);
    for (int row = 0; row < Encounters::terrainCount; ++row)
        for (int col = 0; col < 3; ++col)
            estimates_->setItem(row, col, new QTableWidgetItem);
    waitsLayout->addWidget(estimates_, 1);
    ratesSubStack_->addWidget(waitsPage);

    connect(ratesSubButtons_, &QButtonGroup::idClicked, ratesSubStack_,
            &QStackedWidget::setCurrentIndex);
    connect(deployed_, &QSpinBox::valueChanged, this, [this] { showGlobalRatio(); });
    connect(decoyCap_, &QCheckBox::toggled, this, [this] { showGlobalRatio(); });
    connect(checks_, &QDoubleSpinBox::valueChanged, this, [this] { showGlobalRatio(); });
    connect(linkedRates_, &QCheckBox::toggled, this, [this](bool linked) {
        alternatePass_->setEnabled(!linked);
        if (linked)
            alternatePass_->setValue(normalPass_->value());
        showGlobalRatio();
    });
    connect(normalPass_, &QDoubleSpinBox::valueChanged, this, [this](double value) {
        if (linkedRates_->isChecked())
            alternatePass_->setValue(value);
    });
    connect(applyGlobal, &QPushButton::clicked, this, [this] { applyGlobalRate(false); });
    connect(restoreGlobal, &QPushButton::clicked, this, [this] { applyGlobalRate(true); });
    tabs_->addTab(ratesPage_, "Rates && Terrains");

    // =========================================================================
    // TAB 3: Persuasion & Rewards (Per-Class Behavior Scope)
    // =========================================================================
    persuasionRewardsPage_ = new QWidget;
    persuasionRewardsPage_->setObjectName("persuasionRewardsPage");
    auto prLayout = new QVBoxLayout(persuasionRewardsPage_);
    prLayout->setSpacing(6);
    persuasionSubButtons_ = new QButtonGroup(this);
    persuasionSubButtons_->setExclusive(true);
    auto prSubBar = new QHBoxLayout;
    auto *persPill = makeSubViewPill("Persuasion && Flee Behavior", "persuasionSubMatrix",
                                     persuasionSubButtons_, 0);
    auto *rewPill = makeSubViewPill("Class && Squad Victory Drops", "persuasionSubRewards",
                                    persuasionSubButtons_, 1);
    persPill->setChecked(true);
    prSubBar->addWidget(persPill);
    prSubBar->addWidget(rewPill);
    prSubBar->addStretch();
    prLayout->addLayout(prSubBar);

    persuasionSubStack_ = new QStackedWidget;
    persuasionSubStack_->setObjectName("persuasionSubStack");
    persuasion_ = new PersuasionEditor(
        project_, undo_, [this](const Encounters &next, const QString &label) { commit(next, label); });
    persuasionSubStack_->addWidget(persuasion_);
    persuasionSubStack_->addWidget(createRewardsPage());
    prLayout->addWidget(persuasionSubStack_, 1);
    connect(persuasionSubButtons_, &QButtonGroup::idClicked, persuasionSubStack_,
            &QStackedWidget::setCurrentIndex);
    tabs_->addTab(persuasionRewardsPage_, "Persuasion && Rewards");

    for (int id = 1; id <= Encounters::poolCount; ++id) {
        auto item = new QListWidgetItem(project_->encounters()->cleanLabel(id), pools_);
        item->setData(Qt::UserRole, id);
    }
    connect(search_, &QLineEdit::textChanged, this, [this] { filter(); });
    connect(pools_, &QListWidget::currentRowChanged, this, [this] { refresh(); });
    connect(copy, &QPushButton::clicked, this, &EncounterEditor::copyEncounters);
    connect(restore, &QPushButton::clicked, this, [this] {
        if (selected() < 1)
            return;
        auto next = *project_->encounters();
        const auto original =
            Encounters::load(project_->rom(), int(project_->records(Table::Classes).size()));
        for (int slot = 0; slot < project_->encounters()->slotsPerPool(); ++slot)
            next.setPair(selected(), slot,
                         (slot < original.slotsPerPool() ? original.classAt(selected(), slot, 0) : 0),
                         (slot < original.slotsPerPool() ? original.classAt(selected(), slot, 1) : 0),
                         int(project_->records(Table::Classes).size()));
        commit(next, "Restore encounter pool");
    });
    watchProjectChanges(
        undo_, this,
        Domain::Encounters | Domain::Classes | Domain::Items | Domain::Consumables | Domain::Names |
            Domain::GameRules | Domain::Scenarios,
        [this](const ProjectChangeSet &) {
            refresh();
            filter();
            changed_();
        });
    {
        const QSignalBlocker pairBlock(pairTable_), poolBlock(pools_);
        pairTable_->setCurrentCell(1, 0);
        pools_->setCurrentRow(0);
    }
    refresh();
}
int EncounterEditor::selected() const {
    return pools_->currentItem() ? pools_->currentItem()->data(Qt::UserRole).toInt() : -1;
}
QWidget *EncounterEditor::selectPool(int pool, int key) {
    tabs_->setCurrentIndex(0);
    search_->clear();
    if (scenario_ >= 0 && key >= 0) {
        scenario_ = key;
        applyScope();
    }
    int matchedRow = -1;
    if (pool >= 1) {
        for (int row = 0; row < pools_->count(); ++row)
            if (pools_->item(row)->data(Qt::UserRole).toInt() == pool) {
                matchedRow = row;
                break;
            }
    }
    if (matchedRow < 0 && key >= 0) {
        for (int row = 0; row < pools_->count(); ++row)
            if (project_->encounters()
                    ->scenarioKeys(pools_->item(row)->data(Qt::UserRole).toInt())
                    .contains(key)) {
                matchedRow = row;
                break;
            }
    }
    if (matchedRow >= 0) {
        pools_->setCurrentRow(matchedRow);
        refresh();
    }
    if (key >= 0) {
        const int idx = mapKey_->findData(key);
        if (idx >= 0)
            mapKey_->setCurrentIndex(idx);
    }
    return mapKey_->count() > 0 ? static_cast<QWidget *>(mapKey_) : static_cast<QWidget *>(pairTable_);
}
QWidget *EncounterEditor::selectMap(int key) { return selectPool(-1, key); }
QWidget *EncounterEditor::selectReward(int id) {
    tabs_->setCurrentWidget(persuasionRewardsPage_);
    if (auto *btn = persuasionSubButtons_->button(1))
        btn->setChecked(true);
    persuasionSubStack_->setCurrentIndex(1);
    if (rewardUsedOnly_ && rewardUsedOnly_->isChecked())
        rewardUsedOnly_->setChecked(false);
    rewardSearch_->clear();
    for (int row = 0; row < rewardClasses_->count(); ++row)
        if (rewardClasses_->item(row)->data(Qt::UserRole).toInt() == id) {
            rewardClasses_->setCurrentRow(row);
            return rewardClasses_;
        }
    return nullptr;
}
void EncounterEditor::setScenario(int key) {
    scenario_ = key;
    findChild<QPushButton *>("encounterOverview")->show();
    findChild<QLabel *>("encounterMapHelp")->hide();
    applyScope();
}
void EncounterEditor::clearScenario() {
    scenario_ = -1;
    if (auto *btn = findChild<QPushButton *>("encounterOverview"))
        btn->hide();
    if (auto *help = findChild<QLabel *>("encounterMapHelp"))
        help->show();
    search_->clear();
    applyScope();
    refresh();
}
void EncounterEditor::showAllEncounters() {
    QDialog dialog(this);
    dialog.setObjectName("allEncountersDialog");
    dialog.setWindowTitle("All neutral encounters");
    dialog.resize(1200, 800);
    auto layout = new QVBoxLayout(&dialog);
    layout->addWidget(new EncounterEditor(project_, undo_, changed_, &dialog));
    dialog.exec();
}
void EncounterEditor::applyScope() {
    const bool current = scenario_ >= 0;
    pools_->setVisible(!current);
    search_->setVisible(!current);
    mapKey_->setVisible(!current);
    findChild<QLabel *>("encounterMapVersionLabel")->setVisible(!current);
    if (auto split = qobject_cast<QSplitter *>(pools_->parentWidget())) {
        if (current)
            split->setSizes({0, 1000});
        else if (split->sizes().first() == 0)
            split->setSizes({300, 900});
    }
    bool found = false;
    if (current) {
        for (int row = 0; row < pools_->count(); ++row)
            if (project_->encounters()
                    ->scenarioKeys(pools_->item(row)->data(Qt::UserRole).toInt())
                    .contains(scenario_)) {
                pools_->setCurrentRow(row);
                mapKey_->setCurrentIndex(mapKey_->findData(scenario_));
                found = true;
                break;
            }
    }
    mapDetails_->setEnabled(!current || found);
    viewScopeNotice_->setVisible(current && !found);
    viewScopeNotice_->setText(
        current && !found
            ? "No neutral encounters are assigned to this scenario."
            : current
                  ? "Encounters for the selected scenario. Creature choices may be shared with "
                    "other versions of this map; terrain rules affect all maps."
                  : "All neutral encounters. Global rates, terrain rules, rewards and persuasion "
                    "remain shared.");
}
void EncounterEditor::refresh() {
    const ViewPosition keepView(this);
    const auto &encounters = *project_->encounters();

    // Update deployment limit ceiling dynamically for wait estimates.
    const int deployMax =
        std::max(20, project_->tools() ? project_->tools()->gameRules().value("deploymentLimit")
                                       : GameRules::load(project_->rom()).value("deploymentLimit"));
    if (deployed_ && deployed_->maximum() != deployMax)
        deployed_->setMaximum(deployMax);

    // Refresh pool list clean labels + badges (custom squad / custom rate).
    {
        const QSignalBlocker poolBlock(pools_);
        const auto &profiles = encounters.customSquads().profiles();
        for (int row = 0; row < pools_->count(); ++row) {
            auto *item = pools_->item(row);
            const int id = item->data(Qt::UserRole).toInt();
            const auto keys = encounters.scenarioKeys(id);
            bool hasSquad = false, hasRate = false;
            QStringList keyText;
            for (int k : keys) {
                keyText << QString::number(k);
                if (encounters.scenarioRates().branch(k, false) ||
                    encounters.scenarioRates().branch(k, true))
                    hasRate = true;
                for (int s = 0; s < encounters.slotsPerPool(); ++s) {
                    const auto it = profiles.constFind(CustomSquads::key(k, s));
                    if (it != profiles.cend() && it->enabled)
                        hasSquad = true;
                }
            }
            QString text = encounters.cleanLabel(id);
            QStringList badges;
            if (hasSquad)
                badges << "Squad";
            if (hasRate)
                badges << "Rate";
            if (!badges.isEmpty())
                text += " [" + badges.join(", ") + "]";
            item->setText(text);
            item->setToolTip(QString("Map key(s): %1 · Pool %2\n%3")
                                 .arg(keyText.join(", "))
                                 .arg(id)
                                 .arg(encounters.cleanLabel(id)));
        }
    }

    const int pool = selected();
    const int previousKey = selectedKey();
    {
        QSignalBlocker block(mapKey_);
        mapKey_->clear();
        if (pool >= 1)
            for (int key : encounters.scenarioKeys(pool))
                mapKey_->addItem(QString("%1 (Key %2)").arg(encounters.scenarioLabel(key)).arg(key),
                                 key);
        mapKey_->setCurrentIndex(qMax(0, mapKey_->findData(scenario_ >= 0 ? scenario_ : previousKey)));
        mapKey_->setEnabled(mapKey_->count() > 1);
    }
    heading_->setText(pool >= 1 ? encounters.cleanLabel(pool) : "Choose a map");
    refreshPoolRows();
    refreshMapRateBar();

    const int slotCount = encounters.slotsPerPool();
    const QColor assignedBg("#efe2c4");
    const QColor assignedFg("#3b2d18");
    const QColor emptyFg("#7a6e5b");
    for (int t = 0; t < Encounters::terrainCount; ++t) {
        QSignalBlocker rateBlock(rates_[t]);
        rates_[t]->setValue(encounters.rate(t));
        rates_[t]->setEnabled(encounters.lookup(t) != 0);

        auto *combo = terrainPoolCombos_[t];
        {
            const QSignalBlocker cbBlock(combo);
            combo->clear();
            combo->addItem("None (disabled)", 0);
            for (int s = 0; s < slotCount; ++s)
                if (!project_->contentDeleted("pools", s))
                    combo->addItem(QString("Pool %1").arg(s + 1), s + 1);
            const int idx = combo->findData(encounters.lookup(t));
            combo->setCurrentIndex(idx >= 0 ? idx : 0);
        }

        auto tile = terrainTable_->item(t, 2);
        const int assigned = encounters.lookup(t);
        tile->setText(assigned ? QString("Pool %1 · %2").arg(assigned).arg(poolContents(assigned - 1))
                               : "Unassigned (drag a pool or pick on right)");
        tile->setToolTip(tile->text());
        tile->setData(Qt::UserRole, assigned);
        tile->setBackground(assigned ? QBrush(assignedBg) : QBrush(Qt::transparent));
        tile->setForeground(assigned ? QBrush(assignedFg) : QBrush(emptyFg));
        terrainTable_->setRowHeight(
            t, std::max(2, int(tile->text().count('\n')) + 1) * fontMetrics().lineSpacing() + 14);
    }
    terrainContext_->setText(pool >= 1 ? "Creature preview follows selected map: " +
                                             encounters.cleanLabel(pool)
                                       : "Select a map in Map Encounters to preview creatures.");
    clearNotice(notice_);
    clearNotice(terrainNotice_);
    if (bugfixNote_) {
        const bool avail = bugfixAvailable(project_);
        bugfixNote_->setVisible(avail);
        if (avail) {
            const bool fix16 = bugfixOn(project_, "wild_monster_full_roster_slot0_overwrite");
            const bool fix211 = bugfixOn(project_, "wild_monster_talk_table_and_target_fixes");
            const bool fix59 = bugfixOn(project_, "pool_exhaustion_guards");
            QStringList lines;
            lines << (fix16
                          ? QString("%1 active: recruiting wild monsters at 99/99 roster no longer overwrites Soldier slot 0.")
                                .arg(bugfixLink("wild_monster_full_roster_slot0_overwrite", "Bugfix 1.6"))
                          : QString("Vanilla bug: recruiting a wild monster at 99/99 roster corrupts Soldier slot 0 unless %1 is enabled.")
                                .arg(bugfixLink("wild_monster_full_roster_slot0_overwrite", "Bugfix 1.6")));
            lines << (fix211
                          ? QString("%1 active: Ogre Talk row, 0xFF affinity, and conscious-target checks are fixed.")
                                .arg(bugfixLink("wild_monster_talk_table_and_target_fixes", "Bugfix 2.11"))
                          : QString("Persuasion note: wild monster Talk misses the Ogre row and 0xFF affinity guards unless %1 is enabled (or customized in Persuasion Table 2).")
                                .arg(bugfixLink("wild_monster_talk_table_and_target_fixes", "Bugfix 2.11")));
            if (!fix59) {
                lines << QString("Expanded pool safeguard: enable %1 to guard encounter squad/pool exhaustion.")
                             .arg(bugfixLink("pool_exhaustion_guards", "Bugfix 5.9"));
            }
            setBugfixNote(bugfixNote_, fix16 && fix211 && fix59, lines.join("<br>"), lines.join("<br>"));
        }
    }
    const auto &global = encounters.globalRate();
    QSignalBlocker divisorBlock(divisor_), normalBlock(normalPass_), alternateBlock(alternatePass_),
        linkedBlock(linkedRates_);
    divisor_->setValue(global.divisor());
    normalPass_->setValue(global.normalPassCount());
    alternatePass_->setValue(global.alternatePassCount());
    if (global.normalPassCount() != global.alternatePassCount())
        linkedRates_->setChecked(false);
    alternatePass_->setEnabled(!linkedRates_->isChecked());
    showGlobalRatio();
    clearNotice(globalNotice_);
    refreshRewardClasses();
    refreshScenarios();
}
void EncounterEditor::refreshMapRateBar() {
    if (!mapRateSummary_ || !mapRateEdit_)
        return;
    const int key = selectedKey();
    const auto &enc = *project_->encounters();
    if (key < 0) {
        mapRateSummary_->setText("Encounter rate: select a map version.");
        mapRateEdit_->setEnabled(false);
        return;
    }
    mapRateEdit_->setEnabled(true);
    const auto &global = enc.globalRate();
    const auto missionOv = enc.scenarioRates().branch(key, false);
    const auto areaOv = enc.scenarioRates().branch(key, true);
    auto desc = [&](const std::optional<ScenarioRoll> &ov, quint32 globalPass) {
        if (!ov)
            return QString("Global (%1)").arg(formatRollOdds(global.divisor(), globalPass));
        if (ov->divisor == 1 && ov->passCount == 0)
            return QStringLiteral("Disabled");
        return QString("Override (%1)").arg(formatRollOdds(ov->divisor, ov->passCount));
    };
    const QString missionText = desc(missionOv, global.alternatePassCount());
    const QString areaText = desc(areaOv, global.normalPassCount());
    if (!missionOv && !areaOv) {
        mapRateSummary_->setText(
            QString("Roll rate for this map: Global default (In Mission: %1 · Area Inv.: %2)")
                .arg(formatRollOdds(global.divisor(), global.alternatePassCount()),
                     formatRollOdds(global.divisor(), global.normalPassCount())));
    } else {
        mapRateSummary_->setText(
            QString("Roll rate for this map: In Mission %1 · Area Inv. %2").arg(missionText, areaText));
    }
}
void EncounterEditor::refreshPoolRows() {
    const auto &encounters = *project_->encounters();
    const int count = encounters.slotsPerPool();
    const bool bugfix211 = bugfixOn(project_, "wild_monster_talk_table_and_target_fixes");
    const bool expandedArmies = project_->expandedArmies();
    const QColor warnFg("#8a4b00");
    const QColor normalFg = palette().color(QPalette::Text);

    for (int t = 0; t < Encounters::terrainCount; ++t) {
        const int slot = encounters.lookup(t) - 1;
        pairTable_->setRowHidden(
            t, slot < 0 && !findChild<QCheckBox *>("encounterShowUnassigned")->isChecked());
        pairTable_->item(t, 0)->setText(Encounters::mapTerrainName(t));
        pairTable_->item(t, 1)->setText(slot < 0 ? "Disabled" : QString("%1%").arg(encounters.rate(t)));
        QString summary = "Disabled (no encounter pool assigned)";
        QStringList warnings;
        QIcon rowIcon;
        if (slot >= 0 && selected() >= 1) {
            const auto &profiles = encounters.customSquads().profiles();
            const int key = selectedKey() < 0 ? -1 : CustomSquads::key(selectedKey(), slot);
            auto it = profiles.constFind(key);
            if (it != profiles.cend() && it->enabled) {
                summary = QString("Squad: %1 · %2 members")
                              .arg(encounterSquadName(*project_, key))
                              .arg(it->members.size());
                if (!it->members.isEmpty())
                    rowIcon = QIcon(encounterClassPixmap(project_, it->members.first().classId, 28));
            } else {
                const int first = encounters.classAt(selected(), slot, 0),
                          second = encounters.classAt(selected(), slot, 1);
                auto name = [this](int id) {
                    return id ? project_->record(Table::Classes, id).name.simplified()
                              : QString("None");
                };
                summary = !first && !second ? "No encounter assigned"
                          : first == second ? "Creature: " + name(first)
                                            : QString("Creatures: %1 / %2 (50/50)")
                                                  .arg(name(first), name(second));
                rowIcon = encounterPairIcon(project_, first, second, 28);
                if (it != profiles.cend())
                    summary += "\nSaved squad is disabled";
                for (int id : {first, second}) {
                    if (id == 1 && !expandedArmies) {
                        const QString w =
                            "Warning: Soldier (Class 1) corrupts squad memory on vanilla exit";
                        if (!warnings.contains(w))
                            warnings << w;
                    }
                    if (id > 1 && !bugfix211 && !encounters.persuasion().hasClassBehavior(id)) {
                        const QString w =
                            QString("Note: %1 has no Persuasion Table 2 row").arg(name(id));
                        if (!warnings.contains(w))
                            warnings << w;
                    }
                }
            }
            if (!encounters.rate(t))
                summary += "\nDisabled (terrain chance is 0%)";
            if (!warnings.isEmpty())
                summary += "\n" + warnings.join(" · ");
        }
        auto *cell = pairTable_->item(t, 2);
        cell->setIcon(rowIcon);
        cell->setText(summary);
        cell->setToolTip(summary);
        cell->setForeground(warnings.isEmpty() ? normalFg : warnFg);
    }
    pairTable_->resizeRowsToContents();
    for (int t = 0; t < Encounters::terrainCount; ++t)
        pairTable_->setRowHeight(t, qMax(42, pairTable_->rowHeight(t)));
    if (pairTable_->currentRow() < 0 || pairTable_->isRowHidden(pairTable_->currentRow()))
        for (int t = 0; t < Encounters::terrainCount; ++t)
            if (!pairTable_->isRowHidden(t)) {
                pairTable_->setCurrentCell(t, 0);
                break;
            }
    showTerrain();

    const int selectedTile = poolTiles_->currentRow();
    poolTiles_->clear();
    const QColor tileBg("#efe2c4");
    const QColor tileFg("#3b2d18");
    for (int slot = 0; slot < count; ++slot) {
        auto tile = new QListWidgetItem(
            QString("Pool %1\n%2").arg(slot + 1).arg(poolContents(slot)), poolTiles_);
        tile->setHidden(project_->contentDeleted("pools", slot));
        tile->setData(Qt::UserRole, slot + 1);
        tile->setToolTip(tile->text() + "\n" + encounters.poolSlotLabel(slot));
        tile->setSizeHint(
            QSize(260, fontMetrics().lineSpacing() * std::max(3, int(tile->text().count('\n')) + 2) +
                           12));
        tile->setBackground(tileBg);
        tile->setForeground(tileFg);
    }
    poolTiles_->setCurrentRow(qBound(0, selectedTile, count - 1));
    findChild<QPushButton *>("encounterAddPool")
        ->setEnabled(project_->nextContentId("pools", count) < Encounters::maxPoolSlots);
}
QString EncounterEditor::poolContents(int slot) const {
    if (selected() < 1)
        return "Select a map to preview creatures";
    const auto &encounters = *project_->encounters();
    const int first = encounters.classAt(selected(), slot, 0),
              second = encounters.classAt(selected(), slot, 1);
    auto name = [this](int id) {
        return id ? QString(project_->record(Table::Classes, id).name).replace('\n', ' ')
                  : QString("None");
    };
    QString result = !first && !second ? "No creatures assigned"
                     : first == second ? name(first)
                                       : name(first) + " / " + name(second);
    const auto squads = squadSummaries(slot);
    if (!squads.isEmpty()) {
        if (squads.size() == encounters.scenarioKeys(selected()).size())
            return squads.join('\n');
        return squads.join('\n') + "\nOther map keys: " + result;
    }
    return result;
}
QStringList EncounterEditor::squadSummaries(int slot) const {
    QStringList result;
    if (selected() < 1)
        return result;
    const auto &encounters = *project_->encounters();
    const auto keys = encounters.scenarioKeys(selected());
    for (int key : keys) {
        const auto profile =
            encounters.customSquads().profiles().constFind(CustomSquads::key(key, slot));
        if (profile != encounters.customSquads().profiles().cend() && profile->enabled) {
            auto summary = QString("Assigned squad: %1 · %2 members")
                               .arg(encounterSquadName(*project_, profile.key()))
                               .arg(profile->members.size());
            if (keys.size() > 1)
                summary += QString(" (key %1)").arg(key);
            result << summary;
        }
    }
    return result;
}
void EncounterEditor::editTerrainRules(int slot) {
    tabs_->setCurrentWidget(ratesPage_);
    if (auto *btn = ratesSubButtons_->button(0))
        btn->setChecked(true);
    ratesSubStack_->setCurrentIndex(0);
    poolTiles_->setCurrentRow(qMax(0, slot));
    poolTiles_->scrollToItem(poolTiles_->currentItem());
    for (int t = 0; t < Encounters::terrainCount; ++t)
        if (project_->encounters()->lookup(t) == slot + 1) {
            terrainTable_->setCurrentCell(t, 2);
            terrainTable_->scrollToItem(terrainTable_->item(t, 2));
            break;
        }
}
void EncounterEditor::editScenarioRate(int key) {
    tabs_->setCurrentWidget(ratesPage_);
    if (auto *btn = ratesSubButtons_->button(1))
        btn->setChecked(true);
    ratesSubStack_->setCurrentIndex(1);
    if (scenarioSearch_)
        scenarioSearch_->clear();
    if (key >= 0 && scenarios_) {
        for (int row = 0; row < scenarios_->count(); ++row) {
            if (scenarios_->item(row)->data(Qt::UserRole).toInt() == key) {
                if (scenarios_->item(row)->isHidden() && scenarioShowUnused_)
                    scenarioShowUnused_->setChecked(true);
                scenarios_->setCurrentRow(row);
                scenarios_->scrollToItem(scenarios_->item(row));
                break;
            }
        }
    }
}
int EncounterEditor::selectedKey() const {
    return mapKey_->currentIndex() >= 0 ? mapKey_->currentData().toInt() : -1;
}
int EncounterEditor::selectedSlot() const {
    const int terrain = pairTable_->currentRow();
    return terrain >= 0 && terrain < Encounters::terrainCount
               ? project_->encounters()->lookup(terrain) - 1
               : -1;
}
void EncounterEditor::showTerrain() {
    const int slot = selectedSlot(), terrain = pairTable_->currentRow();
    const bool valid = selected() >= 1 && slot >= 0;
    findChild<QPushButton *>("encounterChooseCreatures")->setEnabled(valid);
    findChild<QPushButton *>("encounterAssignSquad")->setEnabled(valid && selectedKey() >= 0);
    const bool hasSquad =
        valid && selectedKey() >= 0 &&
        project_->encounters()->customSquads().profiles().contains(
            CustomSquads::key(selectedKey(), slot));
    findChild<QPushButton *>("encounterEditSquad")->setEnabled(hasSquad);
    selection_->setText(
        terrain < 0 ? "Select a terrain"
                    : Encounters::mapTerrainName(terrain) + ": " + pairTable_->item(terrain, 2)->text());
    if (!valid) {
        scope_->setText("Enable this terrain in Rates & Terrains. Terrain assignments affect all maps.");
        return;
    }
    QStringList terrains;
    for (int t = 0; t < Encounters::terrainCount; ++t)
        if (project_->encounters()->lookup(t) == slot + 1)
            terrains << Encounters::mapTerrainName(t);
    scope_->setObjectName("encounterEditImpact");
    showEditImpact(
        scope_, "Creature choices affect these map versions",
        findProjectUses(*project_, "encounterPool", selected()),
        "Terrain: " + terrains.join(", ") +
            ". Custom squads apply only to the selected map version. Terrain chances and pool "
            "assignments affect all maps.");
}
void EncounterEditor::chooseCreatures() {
    const int slot = selectedSlot(), group = selected(), map = selectedKey();
    if (slot < 0 || group < 1)
        return;
    ValidatingDialog dialog(this);
    dialog.setObjectName("encounterCreatureDialog");
    dialog.setWindowTitle("Choose creatures");
    dialog.resize(560, 240);
    auto layout = new QVBoxLayout(&dialog);
    auto help = new QLabel(
        scope_->text() +
        "\nEach choice has a 50/50 chance after the encounter checks. Choose the same creature "
        "twice for one guaranteed choice; None means no encounter.");
    help->setWordWrap(true);
    layout->addWidget(help);
    QComboBox *choices[2];
    auto form = new QFormLayout;
    const bool allowSoldier = project_->expandedArmies();
    const int cur0 = project_->encounters()->classAt(group, slot, 0);
    const int cur1 = project_->encounters()->classAt(group, slot, 1);
    for (int side = 0; side < 2; ++side) {
        auto choice = choices[side] = new QComboBox;
        choice->setObjectName(QString("encounterCreature_%1").arg(side));
        choice->setEditable(true);
        choice->setInsertPolicy(QComboBox::NoInsert);
        choice->completer()->setCompletionMode(QCompleter::PopupCompletion);
        choice->completer()->setFilterMode(Qt::MatchContains);
        choice->completer()->setCaseSensitivity(Qt::CaseInsensitive);
        const int existing = side ? cur1 : cur0;
        for (int id = 0; id < project_->records(Table::Classes).size(); ++id) {
            if (project_->contentDeleted("classes", id))
                continue;
            // Guard Class 1 (Soldier) on vanilla exports: single-creature Soldier exit corrupts
            // legion records unless Expanded Army Capacity's neutral cleanup is active.
            if (id == 1 && !allowSoldier && existing != 1)
                continue;
            choice->addItem(
                QString("%1 · %2").arg(id).arg(
                    id ? project_->record(Table::Classes, id).name.simplified() : "None"),
                id);
        }
        choice->setCurrentIndex(choice->findData(existing));
        form->addRow(side ? "Second choice" : "First choice", choice);
    }
    layout->addLayout(form);
    auto useCreatures =
        new QCheckBox("Use these creatures instead of the assigned squad on this map version");
    useCreatures->setObjectName("encounterUseCreatures");
    const bool hasSquad = map >= 0 && project_->encounters()->customSquads().profiles().contains(
                                          CustomSquads::key(map, slot));
    useCreatures->setVisible(hasSquad);
    useCreatures->setChecked(hasSquad);
    layout->addWidget(useCreatures);
    auto dialogNotice = new QLabel;
    dialogNotice->setObjectName("encounterCreatureNotice");
    dialogNotice->setWordWrap(true);
    layout->addWidget(dialogNotice);
    auto buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel);
    layout->addWidget(buttons);
    dialog.validateAndCommit = [&]() -> bool {
        try {
            auto next = *project_->encounters();
            for (int side = 0; side < 2; ++side) {
                const int idx = choices[side]->currentIndex();
                if (idx < 0 || choices[side]->currentText() != choices[side]->itemText(idx)) {
                    setNotice(dialogNotice, NoticeSeverity::Error,
                              "Choose a matching creature from the list.", choices[side]);
                    return false;
                }
            }
            const int c0 = choices[0]->currentData().toInt();
            const int c1 = choices[1]->currentData().toInt();
            if (!allowSoldier && (c0 == 1 || c1 == 1)) {
                setNotice(dialogNotice, NoticeSeverity::Error,
                          "Class 1 (Soldier) cannot safely spawn as a single wild encounter without "
                          "Expanded Army Capacity (it corrupts squad records on battle exit).");
                return false;
            }
            next.setPair(group, slot, c0, c1, int(project_->records(Table::Classes).size()));
            if (hasSquad && useCreatures->isChecked()) {
                auto squad = next.customSquads().profiles().value(CustomSquads::key(map, slot));
                squad.enabled = false;
                next.setCustomSquad(squad, int(project_->records(Table::Classes).size()));
            }
            commit(next, "Choose map encounter creatures");
            return true;
        } catch (const std::exception &e) {
            setNotice(dialogNotice, NoticeSeverity::Error, QString::fromUtf8(e.what()));
            return false;
        }
    };
    connect(buttons, &QDialogButtonBox::accepted, &dialog, &QDialog::accept);
    connect(buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
    dialog.exec();
}
void EncounterEditor::editSquad() {
    if (selectedSlot() < 0 || selectedKey() < 0)
        return;
    tabs_->setCurrentWidget(custom_);
    custom_->editAssignment(selectedKey(), selectedSlot());
}
void EncounterEditor::assignSquad() {
    const int slot = selectedSlot(), map = selectedKey();
    if (slot < 0 || map < 0)
        return;
    ValidatingDialog dialog(this);
    dialog.setObjectName("encounterSquadDialog");
    dialog.setWindowTitle("Assign a squad to this map");
    dialog.resize(600, 220);
    auto layout = new QVBoxLayout(&dialog);
    auto help = new QLabel(
        scope_->text() +
        "\nAn assigned squad replaces the two creature choices. Copying a squad creates an "
        "independent assignment here, including its formation, equipment and rewards.");
    help->setWordWrap(true);
    layout->addWidget(help);
    auto choice = new QComboBox;
    choice->setObjectName("encounterSquadChoice");
    choice->addItem("Create / edit squad for this map...", -1);
    const auto &profiles = project_->encounters()->customSquads().profiles();
    for (auto it = profiles.cbegin(); it != profiles.cend(); ++it)
        choice->addItem(
            QString("%1 · %2 members · map %3 · %4%5")
                .arg(encounterSquadName(*project_, it.key()))
                .arg(it->members.size())
                .arg(it->scenarioKey)
                .arg(project_->encounters()->poolSlotLabel(it->terrainSlot),
                     it->enabled ? "" : " · disabled at source"),
            it.key());
    layout->addWidget(choice);
    auto dialogNotice = new QLabel;
    dialogNotice->setObjectName("encounterSquadNotice");
    dialogNotice->setWordWrap(true);
    layout->addWidget(dialogNotice);
    auto buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel);
    layout->addWidget(buttons);
    bool openEditor = false;
    dialog.validateAndCommit = [&]() -> bool {
        if (choice->currentData().toInt() < 0) {
            openEditor = true;
            return true;
        }
        try {
            auto next = *project_->encounters();
            auto squad = next.customSquads().profiles().value(choice->currentData().toInt());
            squad.scenarioKey = map;
            squad.terrainSlot = slot;
            squad.enabled = true;
            next.setCustomSquad(squad, int(project_->records(Table::Classes).size()));
            next.customSquads().validateFormations(project_->classData());
            commit(next, "Assign encounter squad to map");
            return true;
        } catch (const std::exception &e) {
            setNotice(dialogNotice, NoticeSeverity::Error, QString::fromUtf8(e.what()));
            return false;
        }
    };
    connect(buttons, &QDialogButtonBox::accepted, &dialog, &QDialog::accept);
    connect(buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
    if (dialog.exec() == QDialog::Accepted && openEditor)
        editSquad();
}
void EncounterEditor::copyEncounters() {
    const int destination = selected(), targetKey = selectedKey();
    if (destination < 1)
        return;
    ValidatingDialog dialog(this);
    dialog.setObjectName("encounterCopyDialog");
    dialog.setWindowTitle("Copy encounters from map");
    dialog.resize(600, 230);
    auto layout = new QVBoxLayout(&dialog);
    auto source = new QComboBox;
    source->setObjectName("encounterCopySource");
    for (int id = 1; id <= Encounters::poolCount; ++id)
        source->addItem(project_->encounters()->cleanLabel(id), id);
    layout->addWidget(new QLabel("Copy creature choices from:"));
    layout->addWidget(source);
    auto include =
        new QCheckBox("Include squads (replace this map version's squad assignments too)");
    include->setObjectName("encounterCopySquads");
    include->setEnabled(targetKey >= 0);
    layout->addWidget(include);
    auto sourceKey = new QComboBox;
    sourceKey->setObjectName("encounterCopyMapKey");
    sourceKey->setEnabled(false);
    auto populate = [this, source, sourceKey] {
        sourceKey->clear();
        for (int key : project_->encounters()->scenarioKeys(source->currentData().toInt()))
            sourceKey->addItem(
                QString("%1 (Key %2)").arg(project_->encounters()->scenarioLabel(key)).arg(key), key);
    };
    connect(source, &QComboBox::currentIndexChanged, &dialog, populate);
    populate();
    connect(include, &QCheckBox::toggled, sourceKey, &QComboBox::setEnabled);
    layout->addWidget(sourceKey);
    auto help = new QLabel(
        "Unchecked: copy creatures and keep existing squads.\n"
        "Checked: copy squads from the selected source version; terrains without a source squad "
        "lose their destination squad. Formation, equipment, enabled state and rewards are copied.\n"
        "Creature choices update every map version in the destination group. Global terrain rules "
        "and rates stay unchanged.");
    help->setWordWrap(true);
    layout->addWidget(help);
    auto dialogNotice = new QLabel;
    dialogNotice->setObjectName("encounterCopyNotice");
    dialogNotice->setWordWrap(true);
    layout->addWidget(dialogNotice);
    auto buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel);
    layout->addWidget(buttons);
    auto valid = [=] {
        buttons->button(QDialogButtonBox::Ok)
            ->setEnabled(!include->isChecked() || sourceKey->currentIndex() >= 0);
    };
    connect(sourceKey, &QComboBox::currentIndexChanged, &dialog, valid);
    connect(include, &QCheckBox::toggled, &dialog, valid);
    dialog.validateAndCommit = [&]() -> bool {
        try {
            const auto before = *project_->encounters();
            auto next = before;
            for (int slot = 0; slot < next.slotsPerPool(); ++slot) {
                next.setPair(destination, slot, before.classAt(source->currentData().toInt(), slot, 0),
                             before.classAt(source->currentData().toInt(), slot, 1),
                             int(project_->records(Table::Classes).size()));
                if (include->isChecked()) {
                    const auto it = before.customSquads().profiles().constFind(
                        CustomSquads::key(sourceKey->currentData().toInt(), slot));
                    next.removeCustomSquad(targetKey, slot);
                    if (it != before.customSquads().profiles().cend()) {
                        auto squad = it.value();
                        squad.scenarioKey = targetKey;
                        next.setCustomSquad(squad, int(project_->records(Table::Classes).size()));
                    }
                }
            }
            commit(next,
                   include->isChecked() ? "Copy map creatures and squads" : "Copy map creatures");
            return true;
        } catch (const std::exception &e) {
            setNotice(dialogNotice, NoticeSeverity::Error, QString::fromUtf8(e.what()));
            return false;
        }
    };
    connect(buttons, &QDialogButtonBox::accepted, &dialog, &QDialog::accept);
    connect(buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
    dialog.exec();
}
void EncounterEditor::showGlobalRatio() {
    if (!globalRatio_)
        return;
    const auto divisor = quint32(divisor_->value()), normal = quint32(normalPass_->value()),
               alternate = quint32(alternatePass_->value());
    if (normal > divisor || alternate > divisor) {
        areaChance_->setText("Invalid rate");
        missionChance_->setText("Invalid rate");
        globalRatio_->setText("Successful outcomes cannot exceed the possible-outcome count.");
        if (estimates_)
            for (int row = 0; row < Encounters::terrainCount; ++row)
                for (int col = 1; col < 3; ++col)
                    estimates_->item(row, col)->setText("Invalid rate");
        return;
    }
    areaChance_->setText(formatRollOdds(divisor, normal));
    missionChance_->setText(formatRollOdds(divisor, alternate));
    globalRatio_->setText(
        "Zero successful outcomes disables that roll; matching the possible-outcome count passes "
        "every check. Percentages account for the game's 30-bit random range.");
    if (!estimates_)
        return;
    const auto &encounters = *project_->encounters();
    const bool decoy = decoyCap_ && decoyCap_->isChecked();
    for (int terrain = 0; terrain < Encounters::terrainCount; ++terrain) {
        estimates_->item(terrain, 0)
            ->setText(QString("%1 · %2").arg(terrain).arg(Encounters::mapTerrainName(terrain)));
        const int effRate = std::min(100, encounters.rate(terrain) * (decoy ? 2 : 1));
        const double local =
            encounters.lookup(terrain) ? EncounterRate::passingFraction(100, effRate) : 0.0;
        const double anySquad = 1.0 - std::pow(1.0 - local, deployed_->value());
        for (int context = 0; context < 2; ++context) {
            const double probability =
                EncounterRate::passingFraction(divisor, context ? normal : alternate) * anySquad;
            const double seconds = probability > 0 ? 1.0 / (checks_->value() * probability) : 0.0;
            const QString wait = !seconds          ? "Never"
                                 : seconds < 60    ? QString("%1 s").arg(seconds, 0, 'f', 1)
                                 : seconds < 3600  ? QString("%1 min").arg(seconds / 60.0, 0, 'f', 1)
                                                   : QString("%1 h").arg(seconds / 3600.0, 0, 'f', 1);
            estimates_->item(terrain, context + 1)->setText(wait);
            estimates_->item(terrain, context + 1)->setData(Qt::UserRole, seconds);
        }
    }
}
void EncounterEditor::applyGlobalRate(bool restore) {
    try {
        auto next = *project_->encounters();
        next.setGlobalRate(restore ? EncounterRate::load(project_->rom()).json()
                                   : QJsonObject{{"divisor", divisor_->value()},
                                                 {"normalPassCount", normalPass_->value()},
                                                 {"alternatePassCount", alternatePass_->value()}});
        commit(next, restore ? "Restore global encounter rates" : "Edit global encounter rates");
        if (!isVisible())
            flushPendingProjectRefresh(this);
        setNotice(globalNotice_, NoticeSeverity::Success,
                  restore ? "Global encounter rates restored." : "Global encounter rates applied.");
    } catch (const std::exception &e) {
        setNotice(globalNotice_, NoticeSeverity::Error, QString::fromUtf8(e.what()));
    }
}
void EncounterEditor::filter() {
    const auto query = search_->text();
    for (int row = 0; row < pools_->count(); ++row) {
        auto item = pools_->item(row);
        const int pool = item->data(Qt::UserRole).toInt();
        QString searchable = item->text() + " " + item->toolTip();
        for (const int key : project_->encounters()->scenarioKeys(pool))
            searchable += " " + QString::number(key);
        for (int slot = 0; slot < project_->encounters()->slotsPerPool(); ++slot)
            for (int side = 0; side < 2; ++side)
                searchable += " " + project_
                                        ->record(Table::Classes,
                                                 project_->encounters()->classAt(pool, slot, side))
                                        .name;
        item->setHidden(!searchable.contains(query, Qt::CaseInsensitive));
    }
}
void EncounterEditor::commit(const Encounters &next, const QString &label) {
    const auto before = project_->encounters()->json(), after = next.json();
    if (before != after) {
        undo_->push(new EncounterCommand(project_, label, before, after));
        if (!isVisible())
            flushPendingProjectRefresh(this);
    }
}
void EncounterEditor::changeTerrain(int terrain) {
    try {
        auto next = *project_->encounters();
        const int slot = next.lookup(terrain);
        next.setTerrain(terrain, slot ? rates_[terrain]->value() : 0, slot);
        commit(next, "Edit encounter terrain rate");
        clearNotice(terrainNotice_);
    } catch (const Error &e) {
        setNotice(terrainNotice_, NoticeSeverity::Error, QString::fromUtf8(e.what()));
    }
}
void EncounterEditor::changeTerrainPool(int terrain, int pool) {
    try {
        auto next = *project_->encounters();
        if (next.lookup(terrain) == pool)
            return;
        next.setTerrain(terrain, pool ? next.rate(terrain) : 0, pool);
        commit(next, pool ? "Assign encounter pool" : "Clear encounter pool assignment");
        clearNotice(terrainNotice_);
    } catch (const Error &e) {
        setNotice(terrainNotice_, NoticeSeverity::Error, QString::fromUtf8(e.what()));
    }
}
} // namespace lordly
