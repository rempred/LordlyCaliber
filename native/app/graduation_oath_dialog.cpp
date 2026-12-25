#include "app/graduation_oath_dialog.h"
#include "app/content_refresh.h"
#include "app/squad_members_editor.h"
#include "engine/scenario_resources.h"
#include "engine/squad_members.h"
#include <QComboBox>
#include <QCompleter>
#include <QDialogButtonBox>
#include <QFormLayout>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QInputDialog>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QMessageBox>
#include <QPushButton>
#include <QScrollArea>
#include <QSignalBlocker>
#include <QSpinBox>
#include <QSplitter>
#include <QTabWidget>
#include <QTableWidget>
#include <QUndoStack>
#include <QVBoxLayout>

namespace lordly {
namespace {
constexpr std::array<int, 4> kArchToScoreIndex = {0, 1, 3, 2};

class GraduationOathCommand final : public DomainUndoCommand {
  public:
    GraduationOathCommand(Project *project, QJsonObject before, QJsonObject after,
                          std::function<void()> changed)
        : DomainUndoCommand("Edit graduation oath & starting squads", Domain::Events),
          project_(project), before_(std::move(before)), after_(std::move(after)),
          changed_(std::move(changed)) {}
    void undo() override { apply(before_); }
    void redo() override { apply(after_); }

  private:
    void apply(const QJsonObject &state) {
        project_->setGraduationOath(state);
        if (changed_) changed_();
    }
    Project *project_;
    QJsonObject before_, after_;
    std::function<void()> changed_;
};

QByteArray makeStarterRecord(int classId = 5) {
    QByteArray rec(35, 0);
    put8(rec, 0, quint8(classId));
    put8(rec, 6, 5); // Center cell (1-based 5)
    return rec;
}
} // namespace

GraduationOathDialog::GraduationOathDialog(Project *project, QWidget *parent,
                                           std::function<void()> openEventRow1)
    : QDialog(parent), project_(project), openEventRow1_(std::move(openEventRow1)) {
    setObjectName("graduationOathDialog");
    setWindowTitle("Graduation Oath, Gifts & Starting Squads");
    resize(1040, 700);
    project_->loadGraduationOath();
    working_ = *project_->graduationOath();
    try {
        baseEnemies_ = ScenarioResources::load(project_->rom()).enemyData();
    } catch (const Error &) {
    }

    auto *outer = new QVBoxLayout(this);

    auto *headerRow = new QHBoxLayout;
    auto *intro = new QLabel(
        "Edits the graduation ceremony quiz (Cutscene 542), gift equipment, archetype stat bonuses, "
        "Magnus's starting squad, all 16 oath starting squads, and reusable custom recruitment templates.");
    intro->setWordWrap(true);
    intro->setStyleSheet("color: #5a4631;");
    headerRow->addWidget(intro, 1);
    if (openEventRow1_) {
        auto *openRow1 = new QPushButton("Open Event Row 1…");
        openRow1->setObjectName("graduationOpenEventRow1");
        openRow1->setToolTip("Jump to Event Row 1 to edit Pedra flags (5..8) and starting spare supplies.");
        connect(openRow1, &QPushButton::clicked, this, [this] {
            if (openEventRow1_) openEventRow1_();
            reject();
        });
        headerRow->addWidget(openRow1);
    }
    auto *restoreBtn = new QPushButton("Restore retail");
    restoreBtn->setObjectName("graduationRestoreRetail");
    connect(restoreBtn, &QPushButton::clicked, this, [this] {
        working_.restoreRetail();
        errorLabel_->clear();
        loadAllTabs();
    });
    headerRow->addWidget(restoreBtn);
    outer->addLayout(headerRow);

    tabs_ = new QTabWidget;
    tabs_->setObjectName("graduationOathTabs");
    outer->addWidget(tabs_, 1);

    // ---- Tab 1: Oath Questions (6 x 6) ----
    {
        auto *tab = new QWidget;
        tab->setObjectName("graduationQuestionsTab");
        auto *lay = new QVBoxLayout(tab);
        auto *top = new QHBoxLayout;
        top->addWidget(new QLabel("Question:"));
        questionCombo_ = new QComboBox;
        questionCombo_->setObjectName("graduationQuestionCombo");
        for (int q = 0; q < GraduationOath::questionCount; ++q)
            questionCombo_->addItem(GraduationOath::questionPrompt(q), q);
        top->addWidget(questionCombo_, 1);
        lay->addLayout(top);

        auto *note = new QLabel(
            "Each answer word (1 to 35 ASCII characters) adds score weights to the 4 archetypes. "
            "After Question 6, the game ranks the 4 archetypes from highest to lowest to choose gift equipment, "
            "stat bonuses (from #1), and your 4 starting squads.");
        note->setWordWrap(true);
        note->setStyleSheet("color: #5a4631; font-size: 11px;");
        lay->addWidget(note);

        optionsTable_ = new QTableWidget(GraduationOath::optionsPerQuestion, 6);
        optionsTable_->setObjectName("graduationOptionsTable");
        optionsTable_->setHorizontalHeaderLabels(
            {"#", "Choice Word", "Arch 1 (Vanguard)", "Arch 2 (Arcane)",
             "Arch 3 (Agile)", "Arch 4 (Guardian)"});
        optionsTable_->verticalHeader()->hide();
        optionsTable_->horizontalHeader()->setSectionResizeMode(0, QHeaderView::ResizeToContents);
        optionsTable_->horizontalHeader()->setSectionResizeMode(1, QHeaderView::Stretch);
        for (int c = 2; c < 6; ++c)
            optionsTable_->horizontalHeader()->setSectionResizeMode(c, QHeaderView::ResizeToContents);
        optionsTable_->setSelectionMode(QAbstractItemView::NoSelection);

        for (int row = 0; row < GraduationOath::optionsPerQuestion; ++row) {
            auto *numItem = new QTableWidgetItem(QString::number(row + 1));
            numItem->setFlags(Qt::ItemIsEnabled);
            numItem->setTextAlignment(Qt::AlignCenter);
            optionsTable_->setItem(row, 0, numItem);

            auto *edit = new QLineEdit;
            edit->setObjectName(QString("graduationOptionText_%1").arg(row));
            edit->setMaxLength(35);
            optionsTable_->setCellWidget(row, 1, edit);
            connect(edit, &QLineEdit::editingFinished, this, [this, row, edit] {
                if (refreshing_) return;
                const int q = questionCombo_->currentData().toInt();
                const int idx = q * GraduationOath::optionsPerQuestion + row;
                auto opt = working_.options()[idx];
                opt.text = edit->text();
                try {
                    working_.setOption(idx, opt);
                    errorLabel_->clear();
                } catch (const Error &e) {
                    errorLabel_->setText(QString::fromUtf8(e.what()));
                }
            });

            for (int a = 0; a < 4; ++a) {
                auto *spin = new QSpinBox;
                spin->setObjectName(QString("graduationOptionScore_%1_%2").arg(row).arg(a));
                spin->setRange(0, 255);
                spin->setKeyboardTracking(false);
                optionsTable_->setCellWidget(row, 2 + a, spin);
                connect(spin, &QSpinBox::valueChanged, this, [this, row, a](int v) {
                    if (refreshing_) return;
                    const int q = questionCombo_->currentData().toInt();
                    const int idx = q * GraduationOath::optionsPerQuestion + row;
                    auto opt = working_.options()[idx];
                    opt.scores[kArchToScoreIndex[a]] = quint8(v);
                    try {
                        working_.setOption(idx, opt);
                        errorLabel_->clear();
                    } catch (const Error &e) {
                        errorLabel_->setText(QString::fromUtf8(e.what()));
                    }
                });
            }
        }
        lay->addWidget(optionsTable_, 1);
        connect(questionCombo_, &QComboBox::currentIndexChanged, this,
                [this](int idx) { loadQuestion(idx); });
        tabs_->addTab(tab, "Oath Questions");
    }

    // ---- Tab 2: Gift Equipment ----
    {
        auto *tab = new QWidget;
        tab->setObjectName("graduationGiftsTab");
        auto *lay = new QVBoxLayout(tab);
        auto *top = new QHBoxLayout;
        top->addWidget(new QLabel("Archetype:"));
        giftArchCombo_ = new QComboBox;
        giftArchCombo_->setObjectName("graduationGiftArchetypeCombo");
        for (int a = 0; a < GraduationOath::archetypeCount; ++a)
            giftArchCombo_->addItem(GraduationOath::archetypeName(a), a);
        top->addWidget(giftArchCombo_, 1);
        lay->addLayout(top);

        auto *note = new QLabel(
            "Odiron awards items from the 1st, 2nd, and 3rd ranked archetypes, plus 2 bonus items for the #1 archetype. "
            "Supports all vanilla and custom equipment (IDs 1 to 510).");
        note->setWordWrap(true);
        note->setStyleSheet("color: #5a4631; font-size: 11px;");
        lay->addWidget(note);

        auto *scroll = new QScrollArea;
        scroll->setWidgetResizable(true);
        scroll->setFrameShape(QFrame::NoFrame);
        auto *body = new QWidget;
        auto *bodyLay = new QVBoxLayout(body);
        static const QStringList tierTitles = {
            "1st Rank Gifts (awarded when this archetype finishes #1)",
            "2nd Rank Gifts (awarded when this archetype finishes #2)",
            "3rd Rank Gifts (awarded when this archetype finishes #3)",
        };
        for (int t = 0; t < GraduationOath::rankTierCount; ++t) {
            auto *box = new QGroupBox(tierTitles[t]);
            auto *grid = new QGridLayout(box);
            for (int s = 0; s < GraduationOath::giftSlotsPerTier; ++s) {
                auto *combo = new QComboBox;
                combo->setObjectName(QString("graduationRankGift_%1_%2").arg(t).arg(s));
                combo->setEditable(true);
                combo->setInsertPolicy(QComboBox::NoInsert);
                combo->completer()->setFilterMode(Qt::MatchContains);
                combo->completer()->setCaseSensitivity(Qt::CaseInsensitive);
                rankGiftCombos_[t][s] = combo;
                grid->addWidget(new QLabel(QString("Gift %1").arg(s + 1)), s / 2, (s % 2) * 2);
                grid->addWidget(combo, s / 2, (s % 2) * 2 + 1);
                connect(combo, &QComboBox::activated, this, [this, t, s, combo](int idx) {
                    if (refreshing_ || idx < 0) return;
                    const int arch = giftArchCombo_->currentData().toInt();
                    working_.setRankGift(arch, t, s, quint16(combo->itemData(idx).toInt()));
                });
            }
            bodyLay->addWidget(box);
        }
        {
            auto *box = new QGroupBox("Bonus Gifts (awarded when this archetype finishes #1)");
            auto *grid = new QGridLayout(box);
            for (int s = 0; s < GraduationOath::bonusSlotsPerArchetype; ++s) {
                auto *combo = new QComboBox;
                combo->setObjectName(QString("graduationBonusGift_%1").arg(s));
                combo->setEditable(true);
                combo->setInsertPolicy(QComboBox::NoInsert);
                combo->completer()->setFilterMode(Qt::MatchContains);
                combo->completer()->setCaseSensitivity(Qt::CaseInsensitive);
                bonusGiftCombos_[s] = combo;
                grid->addWidget(new QLabel(QString("Bonus %1").arg(s + 1)), 0, s * 2);
                grid->addWidget(combo, 0, s * 2 + 1);
                connect(combo, &QComboBox::activated, this, [this, s, combo](int idx) {
                    if (refreshing_ || idx < 0) return;
                    const int arch = giftArchCombo_->currentData().toInt();
                    working_.setBonusGift(arch, s, quint16(combo->itemData(idx).toInt()));
                });
            }
            bodyLay->addWidget(box);
        }
        bodyLay->addStretch();
        scroll->setWidget(body);
        lay->addWidget(scroll, 1);
        connect(giftArchCombo_, &QComboBox::currentIndexChanged, this,
                [this](int idx) { loadGifts(idx); });
        tabs_->addTab(tab, "Gift Equipment");
    }

    // ---- Tab 3: Starting Squads & Custom Templates ----
    {
        auto *tab = new QWidget;
        tab->setObjectName("graduationSquadsTab");
        auto *split = new QSplitter(Qt::Horizontal, tab);
        split->setChildrenCollapsible(false);
        auto *tabLay = new QVBoxLayout(tab);
        tabLay->addWidget(split, 1);

        auto *leftPanel = new QWidget;
        auto *leftLay = new QVBoxLayout(leftPanel);
        leftLay->setContentsMargins(0, 0, 0, 0);
        auto *leftTitle = new QLabel("Starting Squads & Custom Templates");
        leftTitle->setStyleSheet("font-weight: bold;");
        leftLay->addWidget(leftTitle);

        squadList_ = new QListWidget;
        squadList_->setObjectName("graduationSquadList");
        squadList_->setMinimumWidth(285);
        leftLay->addWidget(squadList_, 1);

        auto *tplBtns1 = new QHBoxLayout;
        newTplBtn_ = new QPushButton("New template…");
        newTplBtn_->setObjectName("graduationNewTemplate");
        dupTplBtn_ = new QPushButton("Duplicate…");
        dupTplBtn_->setObjectName("graduationDuplicateTemplate");
        tplBtns1->addWidget(newTplBtn_);
        tplBtns1->addWidget(dupTplBtn_);
        leftLay->addLayout(tplBtns1);

        auto *tplBtns2 = new QHBoxLayout;
        renameTplBtn_ = new QPushButton("Rename…");
        renameTplBtn_->setObjectName("graduationRenameTemplate");
        deleteTplBtn_ = new QPushButton("Delete");
        deleteTplBtn_->setObjectName("graduationDeleteTemplate");
        tplBtns2->addWidget(renameTplBtn_);
        tplBtns2->addWidget(deleteTplBtn_);
        leftLay->addLayout(tplBtns2);
        split->addWidget(leftPanel);

        auto *rightScroll = new QScrollArea;
        rightScroll->setWidgetResizable(true);
        rightScroll->setFrameShape(QFrame::NoFrame);
        auto *rightPanel = new QWidget;
        auto *rightLay = new QVBoxLayout(rightPanel);
        rightLay->setContentsMargins(6, 0, 6, 0);

        squadHeading_ = new QLabel;
        squadHeading_->setObjectName("graduationSquadHeading");
        auto hf = squadHeading_->font();
        hf.setBold(true);
        hf.setPointSize(hf.pointSize() + 1);
        squadHeading_->setFont(hf);
        rightLay->addWidget(squadHeading_);

        auto *sourceRow = new QHBoxLayout;
        sourceRow->addWidget(new QLabel("Template source:"));
        slotSourceCombo_ = new QComboBox;
        slotSourceCombo_->setObjectName("graduationSlotTemplateCombo");
        sourceRow->addWidget(slotSourceCombo_, 1);
        resetSlotBtn_ = new QPushButton("Restore retail");
        resetSlotBtn_->setObjectName("graduationResetSlot");
        sourceRow->addWidget(resetSlotBtn_);
        rightLay->addLayout(sourceRow);

        slotHintLabel_ = new QLabel;
        slotHintLabel_->setObjectName("graduationSlotHint");
        slotHintLabel_->setWordWrap(true);
        slotHintLabel_->setStyleSheet("color: #5a4631; font-size: 11px;");
        rightLay->addWidget(slotHintLabel_);

        membersEditor_ = new SquadMembersEditor(project_, "graduation", 1, 1, this);
        membersEditor_->setBaseLevel(1);
        rightLay->addWidget(membersEditor_, 1);

        squadErrorLabel_ = new QLabel;
        squadErrorLabel_->setObjectName("graduationSquadError");
        squadErrorLabel_->setWordWrap(true);
        squadErrorLabel_->setStyleSheet("color: #9e2a2b;");
        rightLay->addWidget(squadErrorLabel_);

        rightScroll->setWidget(rightPanel);
        split->addWidget(rightScroll);
        split->setStretchFactor(0, 0);
        split->setStretchFactor(1, 1);

        connect(squadList_, &QListWidget::currentRowChanged, this,
                [this](int) { showSelectedSquad(); });
        connect(membersEditor_, &SquadMembersEditor::edited, this,
                &GraduationOathDialog::applySquadEditorChange);
        connect(membersEditor_, &SquadMembersEditor::validationError, this,
                [this](const QString &msg) { squadErrorLabel_->setText(msg); });

        connect(slotSourceCombo_, &QComboBox::activated, this, [this](int idx) {
            if (refreshing_ || idx < 0) return;
            const QString key = currentListKey();
            const QString mode = slotSourceCombo_->itemData(idx).toString();
            auto applyToSlot = [&](StartingSquadSlot &slot, int defaultRetailId) {
                if (mode == "retail") {
                    slot = StartingSquadSlot{};
                    slot.retailTemplateId = defaultRetailId;
                } else if (mode == "inline") {
                    const QByteArray rec = working_.effectiveSlotRecord(slot, baseEnemies_);
                    slot.customTemplateId.clear();
                    slot.retailTemplateId = defaultRetailId;
                    slot.editedRecord = rec;
                } else if (mode.startsWith("custom:")) {
                    slot.customTemplateId = mode.mid(7);
                    slot.editedRecord.clear();
                } else if (mode.startsWith("ref:")) {
                    slot.customTemplateId.clear();
                    slot.retailTemplateId = mode.mid(4).toInt();
                    slot.editedRecord.clear();
                }
            };
            if (key == "magnus") {
                auto s = working_.magnusSlot();
                applyToSlot(s, GraduationOath::retailMagnusTemplate);
                working_.setMagnusSlot(s);
            } else if (key.startsWith("oath:")) {
                const auto parts = key.split(':');
                const int slotIdx = parts[1].toInt();
                const int archIdx = parts[2].toInt();
                auto s = working_.oathSlot(slotIdx, archIdx);
                applyToSlot(s, GraduationOath::retailOathTemplateId(slotIdx, archIdx));
                working_.setOathSlot(slotIdx, archIdx, s);
            }
            rebuildSquadList(key);
        });

        connect(resetSlotBtn_, &QPushButton::clicked, this, [this] {
            const QString key = currentListKey();
            if (key == "magnus") {
                StartingSquadSlot s;
                s.retailTemplateId = GraduationOath::retailMagnusTemplate;
                working_.setMagnusSlot(s);
            } else if (key.startsWith("oath:")) {
                const auto parts = key.split(':');
                const int slotIdx = parts[1].toInt();
                const int archIdx = parts[2].toInt();
                StartingSquadSlot s;
                s.retailTemplateId = GraduationOath::retailOathTemplateId(slotIdx, archIdx);
                working_.setOathSlot(slotIdx, archIdx, s);
            }
            rebuildSquadList(key);
        });

        connect(newTplBtn_, &QPushButton::clicked, this, [this] {
            bool ok = false;
            const QString name = QInputDialog::getText(
                this, "New recruitment template",
                "Template name (reusable in starting squads and Story Event Recruit actions):",
                QLineEdit::Normal,
                QString("Custom Squad %1").arg(working_.customTemplates().size() + 1), &ok);
            if (!ok || name.trimmed().isEmpty()) return;
            try {
                const QString id = working_.addCustomTemplate(name, makeStarterRecord(5));
                rebuildSquadList("custom:" + id);
                errorLabel_->clear();
            } catch (const Error &e) {
                errorLabel_->setText(QString::fromUtf8(e.what()));
            }
        });

        connect(dupTplBtn_, &QPushButton::clicked, this, [this] {
            const QString key = currentListKey();
            QByteArray rec = makeStarterRecord(5);
            QString baseName = "Copied Squad";
            if (key == "magnus") {
                rec = working_.effectiveSlotRecord(working_.magnusSlot(), baseEnemies_);
                baseName = "Magnus Squad Copy";
            } else if (key.startsWith("oath:")) {
                const auto parts = key.split(':');
                const int s = parts[1].toInt(), a = parts[2].toInt();
                rec = working_.effectiveSlotRecord(working_.oathSlot(s, a), baseEnemies_);
                baseName = QString("%1 Copy").arg(GraduationOath::oathSlotName(s));
            } else if (key.startsWith("custom:")) {
                if (const auto *tpl = working_.findCustomTemplate(key.mid(7))) {
                    rec = tpl->record;
                    baseName = tpl->name + " Copy";
                }
            }
            if (rec.isEmpty()) rec = makeStarterRecord(5);
            bool ok = false;
            const QString name = QInputDialog::getText(
                this, "Duplicate recruitment template", "New template name:",
                QLineEdit::Normal, baseName, &ok);
            if (!ok || name.trimmed().isEmpty()) return;
            try {
                const QString id = working_.addCustomTemplate(name, rec);
                rebuildSquadList("custom:" + id);
                errorLabel_->clear();
            } catch (const Error &e) {
                errorLabel_->setText(QString::fromUtf8(e.what()));
            }
        });

        connect(renameTplBtn_, &QPushButton::clicked, this, [this] {
            const QString key = currentListKey();
            if (!key.startsWith("custom:")) return;
            const QString id = key.mid(7);
            const auto *tpl = working_.findCustomTemplate(id);
            if (!tpl) return;
            bool ok = false;
            const QString name = QInputDialog::getText(
                this, "Rename recruitment template", "Template name:",
                QLineEdit::Normal, tpl->name, &ok);
            if (!ok || name.trimmed().isEmpty()) return;
            try {
                working_.renameCustomTemplate(id, name);
                rebuildSquadList(key);
                errorLabel_->clear();
            } catch (const Error &e) {
                errorLabel_->setText(QString::fromUtf8(e.what()));
            }
        });

        connect(deleteTplBtn_, &QPushButton::clicked, this, [this] {
            const QString key = currentListKey();
            if (!key.startsWith("custom:")) return;
            const QString id = key.mid(7);
            try {
                working_.removeCustomTemplate(id);
                rebuildSquadList("magnus");
                errorLabel_->clear();
            } catch (const Error &e) {
                errorLabel_->setText(QString::fromUtf8(e.what()));
            }
        });

        tabs_->addTab(tab, "Starting Squads & Templates");
    }

    // ---- Tab 4: Stat Bonuses (4 x 8) ----
    {
        auto *tab = new QWidget;
        tab->setObjectName("graduationStatsTab");
        auto *lay = new QVBoxLayout(tab);
        auto *note = new QLabel(
            "Signed stat adjustments (-128 to +127) added when recruiting Magnus or oath squads using "
            "the #1 ranked archetype. Starting Pedra flags (Flags 5..8) and spare supplies are configured in Event Row 1.");
        note->setWordWrap(true);
        note->setStyleSheet("color: #5a4631; font-size: 11px;");
        lay->addWidget(note);

        statsTable_ = new QTableWidget(GraduationOath::archetypeCount, GraduationOath::statCount);
        statsTable_->setObjectName("graduationStatsTable");
        QStringList colHeaders;
        for (int s = 0; s < GraduationOath::statCount; ++s)
            colHeaders << GraduationOath::statName(s);
        statsTable_->setHorizontalHeaderLabels(colHeaders);
        QStringList rowHeaders;
        for (int a = 0; a < GraduationOath::archetypeCount; ++a)
            rowHeaders << GraduationOath::archetypeName(a);
        statsTable_->setVerticalHeaderLabels(rowHeaders);
        statsTable_->horizontalHeader()->setSectionResizeMode(QHeaderView::Stretch);
        statsTable_->verticalHeader()->setSectionResizeMode(QHeaderView::ResizeToContents);
        statsTable_->setSelectionMode(QAbstractItemView::NoSelection);

        for (int a = 0; a < GraduationOath::archetypeCount; ++a) {
            for (int s = 0; s < GraduationOath::statCount; ++s) {
                auto *spin = new QSpinBox;
                spin->setObjectName(QString("graduationStat_%1_%2").arg(a).arg(s));
                spin->setRange(-128, 127);
                spin->setKeyboardTracking(false);
                statsTable_->setCellWidget(a, s, spin);
                connect(spin, &QSpinBox::valueChanged, this, [this, a, s](int v) {
                    if (refreshing_) return;
                    working_.setStatOffset(a, s, qint8(v));
                });
            }
        }
        lay->addWidget(statsTable_, 1);
        tabs_->addTab(tab, "Stat Bonuses");
    }

    errorLabel_ = new QLabel;
    errorLabel_->setObjectName("graduationOathError");
    errorLabel_->setWordWrap(true);
    errorLabel_->setStyleSheet("color: #9e2a2b;");
    outer->addWidget(errorLabel_);

    auto *buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel);
    buttons->button(QDialogButtonBox::Ok)->setText("Apply");
    connect(buttons, &QDialogButtonBox::accepted, this, &GraduationOathDialog::acceptIfValid);
    connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);
    outer->addWidget(buttons);

    loadAllTabs();
}

void GraduationOathDialog::populateEquipmentCombo(QComboBox *combo, quint16 selected) const {
    const QSignalBlocker b(combo);
    combo->clear();
    combo->addItem("None (empty)", int(GraduationOath::emptyGift));
    const auto &items = project_->records(Table::Items);
    for (int id = 1; id < items.size(); ++id) {
        if (project_->contentDeleted("items", id)) continue;
        combo->addItem(QString("%1 [%2]").arg(items[id].name.simplified()).arg(id), id);
    }
    int pos = combo->findData(int(selected));
    if (pos < 0 && selected != GraduationOath::emptyGift) {
        combo->addItem(QString("Equipment ID %1").arg(selected), int(selected));
        pos = combo->count() - 1;
    }
    combo->setCurrentIndex(qMax(0, pos));
}

void GraduationOathDialog::loadAllTabs() {
    loadQuestion(qMax(0, questionCombo_->currentIndex()));
    loadGifts(qMax(0, giftArchCombo_->currentIndex()));
    loadStats();
    rebuildSquadList(currentListKey().isEmpty() ? QStringLiteral("magnus") : currentListKey());
}

void GraduationOathDialog::loadQuestion(int qIndex) {
    if (qIndex < 0 || qIndex >= GraduationOath::questionCount) return;
    refreshing_ = true;
    for (int row = 0; row < GraduationOath::optionsPerQuestion; ++row) {
        const auto &opt = working_.options()[qIndex * GraduationOath::optionsPerQuestion + row];
        if (auto *edit = qobject_cast<QLineEdit *>(optionsTable_->cellWidget(row, 1)))
            edit->setText(opt.text);
        for (int a = 0; a < 4; ++a)
            if (auto *spin = qobject_cast<QSpinBox *>(optionsTable_->cellWidget(row, 2 + a)))
                spin->setValue(opt.scores[kArchToScoreIndex[a]]);
    }
    refreshing_ = false;
}

void GraduationOathDialog::loadGifts(int arch) {
    if (arch < 0 || arch >= GraduationOath::archetypeCount) return;
    refreshing_ = true;
    for (int t = 0; t < GraduationOath::rankTierCount; ++t)
        for (int s = 0; s < GraduationOath::giftSlotsPerTier; ++s)
            populateEquipmentCombo(rankGiftCombos_[t][s], working_.rankGift(arch, t, s));
    for (int s = 0; s < GraduationOath::bonusSlotsPerArchetype; ++s)
        populateEquipmentCombo(bonusGiftCombos_[s], working_.bonusGift(arch, s));
    refreshing_ = false;
}

void GraduationOathDialog::loadStats() {
    refreshing_ = true;
    for (int a = 0; a < GraduationOath::archetypeCount; ++a)
        for (int s = 0; s < GraduationOath::statCount; ++s)
            if (auto *spin = qobject_cast<QSpinBox *>(statsTable_->cellWidget(a, s)))
                spin->setValue(int(working_.statOffset(a, s)));
    refreshing_ = false;
}

QString GraduationOathDialog::currentListKey() const {
    if (!squadList_ || !squadList_->currentItem()) return {};
    return squadList_->currentItem()->data(Qt::UserRole).toString();
}

void GraduationOathDialog::rebuildSquadList(const QString &selectKey) {
    refreshing_ = true;
    squadList_->clear();
    auto addItem = [&](const QString &label, const QString &key) {
        auto *it = new QListWidgetItem(label);
        it->setData(Qt::UserRole, key);
        squadList_->addItem(it);
    };
    auto slotBadge = [&](const StartingSquadSlot &s, int defId) -> QString {
        if (!s.customTemplateId.isEmpty()) {
            const auto *tpl = working_.findCustomTemplate(s.customTemplateId);
            return QString(" [%1]").arg(tpl ? tpl->name : s.customTemplateId);
        }
        if (!s.editedRecord.isEmpty()) return " *";
        if (s.retailTemplateId >= 0 && s.retailTemplateId != defId)
            return QString(" [Tpl %1]").arg(s.retailTemplateId);
        return {};
    };
    addItem("Magnus's Starting Squad" +
                slotBadge(working_.magnusSlot(), GraduationOath::retailMagnusTemplate),
            "magnus");
    for (int a = 0; a < GraduationOath::archetypeCount; ++a) {
        for (int s = 0; s < GraduationOath::oathSquadSlots; ++s) {
            const int defId = GraduationOath::retailOathTemplateId(s, a);
            const auto label = QString("Arch %1 · Squad %2 (%3)%4")
                                   .arg(a + 1)
                                   .arg(s + 1)
                                   .arg(s < 2 ? "Graduation" : "Tenne Plains")
                                   .arg(slotBadge(working_.oathSlot(s, a), defId));
            addItem(label, QString("oath:%1:%2").arg(s).arg(a));
        }
    }
    const auto resolved = baseEnemies_.isEmpty() ? ResolvedGraduationTemplates{}
                                                 : working_.resolveTemplates(baseEnemies_);
    for (const auto &tpl : working_.customTemplates()) {
        const int tid = resolved.customTemplateIds.value(tpl.id, -1);
        const QString idTag = tid >= 0 ? QString(" [Template %1]").arg(tid) : QString{};
        addItem(QString("Custom · %1%2").arg(tpl.name, idTag), "custom:" + tpl.id);
    }

    int selectRow = 0;
    for (int i = 0; i < squadList_->count(); ++i) {
        if (squadList_->item(i)->data(Qt::UserRole).toString() == selectKey) {
            selectRow = i;
            break;
        }
    }
    squadList_->setCurrentRow(selectRow);
    refreshing_ = false;
    showSelectedSquad();
}

void GraduationOathDialog::showSelectedSquad() {
    if (refreshing_) return;
    const QString key = currentListKey();
    if (key.isEmpty()) return;
    refreshing_ = true;
    squadErrorLabel_->clear();

    const bool isCustom = key.startsWith("custom:");
    renameTplBtn_->setEnabled(isCustom);
    deleteTplBtn_->setEnabled(isCustom);
    slotSourceCombo_->setVisible(!isCustom);
    resetSlotBtn_->setVisible(!isCustom);

    QByteArray rec;
    if (isCustom) {
        const QString id = key.mid(7);
        const auto *tpl = working_.findCustomTemplate(id);
        if (tpl) {
            rec = tpl->record;
            const auto resolved = baseEnemies_.isEmpty() ? ResolvedGraduationTemplates{}
                                                         : working_.resolveTemplates(baseEnemies_);
            const int tid = resolved.customTemplateIds.value(id, -1);
            squadHeading_->setText(QString("Custom Template: %1").arg(tpl->name));
            slotHintLabel_->setText(
                tid >= 0 ? QString("Exported as Template %1. Assign this template to Magnus, any Oath "
                                   "starting squad, or any Story Event 'Add characters' action.")
                               .arg(tid)
                         : QString("Reusable recruitment template."));
        }
    } else {
        StartingSquadSlot slot;
        int defId = GraduationOath::retailMagnusTemplate;
        if (key == "magnus") {
            slot = working_.magnusSlot();
            squadHeading_->setText("Magnus's Starting Squad (Template 400)");
        } else {
            const auto parts = key.split(':');
            const int s = parts[1].toInt(), a = parts[2].toInt();
            slot = working_.oathSlot(s, a);
            defId = GraduationOath::retailOathTemplateId(s, a);
            squadHeading_->setText(QString("%1 · %2 (Retail Template %3)")
                                       .arg(GraduationOath::archetypeName(a),
                                            GraduationOath::oathSlotName(s))
                                       .arg(defId));
        }
        rec = working_.effectiveSlotRecord(slot, baseEnemies_);

        const QSignalBlocker cb(slotSourceCombo_);
        slotSourceCombo_->clear();
        slotSourceCombo_->addItem(QString("Retail default (Template %1)").arg(defId), "retail");
        slotSourceCombo_->addItem("Custom inline edit for this slot", "inline");
        for (const auto &tpl : working_.customTemplates())
            slotSourceCombo_->addItem("Custom template: " + tpl.name, "custom:" + tpl.id);
        if (!slot.customTemplateId.isEmpty()) {
            const int idx = slotSourceCombo_->findData("custom:" + slot.customTemplateId);
            slotSourceCombo_->setCurrentIndex(qMax(0, idx));
            const auto *tpl = working_.findCustomTemplate(slot.customTemplateId);
            slotHintLabel_->setText(
                QString("Linked to custom template '%1'. Editing members below updates this shared template.")
                    .arg(tpl ? tpl->name : slot.customTemplateId));
        } else if (!slot.editedRecord.isEmpty()) {
            slotSourceCombo_->setCurrentIndex(1);
            slotHintLabel_->setText(
                "Using an inline custom squad for this slot (supports up to 5 independent members).");
        } else {
            slotSourceCombo_->setCurrentIndex(0);
            slotHintLabel_->setText(
                "Using the retail squad template. Edit members below to customize this slot directly.");
        }
    }

    if (!rec.isEmpty()) {
        try {
            membersEditor_->setMembers(squadMembers(rec));
        } catch (const Error &e) {
            squadErrorLabel_->setText(QString::fromUtf8(e.what()));
        }
    }
    refreshing_ = false;
}

void GraduationOathDialog::applySquadEditorChange() {
    if (refreshing_) return;
    const QString key = currentListKey();
    if (key.isEmpty()) return;
    try {
        const auto members = membersEditor_->members();
        validateSquadFormation(members, project_->classData());
        if (key.startsWith("custom:")) {
            const QString id = key.mid(7);
            const auto *tpl = working_.findCustomTemplate(id);
            if (!tpl) return;
            const auto nextRec = editSquadMembers(tpl->record, members);
            working_.updateCustomTemplate(id, nextRec);
        } else if (key == "magnus") {
            auto slot = working_.magnusSlot();
            if (!slot.customTemplateId.isEmpty()) {
                const auto *tpl = working_.findCustomTemplate(slot.customTemplateId);
                if (tpl) working_.updateCustomTemplate(tpl->id, editSquadMembers(tpl->record, members));
            } else {
                const auto base = working_.effectiveSlotRecord(slot, baseEnemies_);
                slot.editedRecord = editSquadMembers(base.isEmpty() ? makeStarterRecord(5) : base, members);
                working_.setMagnusSlot(slot);
            }
        } else if (key.startsWith("oath:")) {
            const auto parts = key.split(':');
            const int s = parts[1].toInt(), a = parts[2].toInt();
            auto slot = working_.oathSlot(s, a);
            if (!slot.customTemplateId.isEmpty()) {
                const auto *tpl = working_.findCustomTemplate(slot.customTemplateId);
                if (tpl) working_.updateCustomTemplate(tpl->id, editSquadMembers(tpl->record, members));
            } else {
                const auto base = working_.effectiveSlotRecord(slot, baseEnemies_);
                slot.editedRecord = editSquadMembers(base.isEmpty() ? makeStarterRecord(5) : base, members);
                working_.setOathSlot(s, a, slot);
            }
        }
        squadErrorLabel_->clear();
        errorLabel_->clear();
        // Refresh list badges & source combo without disturbing active focus
        const QString curKey = key;
        refreshing_ = true;
        if (auto *item = squadList_->currentItem()) {
            if (curKey == "magnus") {
                const auto &s = working_.magnusSlot();
                QString badge = !s.customTemplateId.isEmpty()
                                    ? QString(" [%1]").arg(working_.findCustomTemplate(s.customTemplateId)->name)
                                    : !s.editedRecord.isEmpty() ? " *" : QString{};
                item->setText("Magnus's Starting Squad" + badge);
                if (s.customTemplateId.isEmpty() && !s.editedRecord.isEmpty())
                    slotSourceCombo_->setCurrentIndex(1);
            } else if (curKey.startsWith("oath:")) {
                const auto parts = curKey.split(':');
                const int si = parts[1].toInt(), ai = parts[2].toInt();
                const auto &s = working_.oathSlot(si, ai);
                QString badge = !s.customTemplateId.isEmpty()
                                    ? QString(" [%1]").arg(working_.findCustomTemplate(s.customTemplateId)->name)
                                    : !s.editedRecord.isEmpty() ? " *" : QString{};
                item->setText(QString("Arch %1 · Squad %2 (%3)%4")
                                  .arg(ai + 1)
                                  .arg(si + 1)
                                  .arg(si < 2 ? "Graduation" : "Tenne Plains")
                                  .arg(badge));
                if (s.customTemplateId.isEmpty() && !s.editedRecord.isEmpty())
                    slotSourceCombo_->setCurrentIndex(1);
            }
        }
        refreshing_ = false;
    } catch (const Error &e) {
        squadErrorLabel_->setText(QString::fromUtf8(e.what()));
    }
}

void GraduationOathDialog::acceptIfValid() {
    try {
        QSet<int> deletedClasses, deletedItems;
        for (const auto &v : project_->deletedContent().value("classes").toArray())
            deletedClasses.insert(v.toInt());
        for (const auto &v : project_->deletedContent().value("items").toArray())
            deletedItems.insert(v.toInt());
        working_.validate(project_->classData(), int(project_->records(Table::Items).size()),
                          deletedClasses, deletedItems);
        errorLabel_->clear();
        accept();
    } catch (const Error &e) {
        errorLabel_->setText(QString::fromUtf8(e.what()));
    }
}

bool editGraduationOath(Project *project, QUndoStack *undo, QWidget *parent,
                        std::function<void()> changed, std::function<void()> openEventRow1) {
    if (!project) return false;
    project->loadGraduationOath();
    if (!project->graduationOath() || !project->graduationOath()->available()) {
        QMessageBox::information(parent, "Graduation Oath",
                                 "Editing the Graduation Oath, gift equipment, and starting squads "
                                 "requires a US Revision 0 ROM.");
        return false;
    }
    const QJsonObject before = project->graduationOath()->json();
    GraduationOathDialog dialog(project, parent, std::move(openEventRow1));
    if (dialog.exec() != QDialog::Accepted)
        return false;
    const QJsonObject after = dialog.result().json();
    if (before == after)
        return false;
    if (undo) {
        undo->push(new GraduationOathCommand(project, before, after, std::move(changed)));
    } else {
        project->setGraduationOath(after);
        if (changed) changed();
    }
    return true;
}

} // namespace lordly
