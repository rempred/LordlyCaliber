#include "app/attack_editor.h"
#include "app/actor_pose_editor.h"
#include "app/attack_effect_assignment.h"
#include "app/attack_effect_editor.h"
#include "app/content_refresh.h"
#include "app/custom_content.h"
#include "app/effect_composer.h"
#include "app/sound_output.h"
#include "app/text_workspace.h"
#include "engine/attack_data.h"
#include "engine/combat_animation_edit.h"
#include "engine/sound_preview.h"
#include <QButtonGroup>
#include <QCheckBox>
#include <QComboBox>
#include <QCompleter>
#include <QDialog>
#include <QDialogButtonBox>
#include <QFileDialog>
#include <QFormLayout>
#include <QFutureWatcher>
#include <QGridLayout>
#include <QGroupBox>
#include <QHeaderView>
#include <QHideEvent>
#include <QInputDialog>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QPushButton>
#include <QResizeEvent>
#include <QScopedValueRollback>
#include <QScrollArea>
#include <QShowEvent>
#include <QSpinBox>
#include <QSplitter>
#include <QTableWidget>
#include <QTimer>
#include <QUndoStack>
#include <QVBoxLayout>
#include <QtConcurrent>
#include <QtEndian>
#include <algorithm>
#include <climits>
#include <cmath>

namespace lordly {
namespace {
class AttackChange final : public DomainUndoCommand {
    Project *project_;
    QJsonObject before_, after_;

  public:
    AttackChange(Project *p, QString title, QJsonObject before, QJsonObject after)
        : DomainUndoCommand(title, Domain::Attacks), project_(p), before_(std::move(before)), after_(std::move(after)) {}
    void undo() override {
        project_->setAttacks(before_);
    }
    void redo() override {
        project_->setAttacks(after_);
    }
};
class AttackAssignments final : public DomainUndoCommand {
    Project *project_;
    int id_;
    QByteArray before_, after_;

  public:
    AttackAssignments(Project *p, int id, QByteArray before, QByteArray after)
        : DomainUndoCommand("Change class attacks", Domain::Classes), project_(p), id_(id), before_(std::move(before)),
          after_(std::move(after)) {}
    void undo() override {
        project_->replaceBytes(Table::Classes, id_, before_);
    }
    void redo() override {
        project_->replaceBytes(Table::Classes, id_, after_);
    }
};
QLabel *text(const QString &value, QLayout *layout = nullptr) {
    auto label = new QLabel(value);
    label->setWordWrap(true);
    label->setTextInteractionFlags(Qt::TextSelectableByMouse | Qt::LinksAccessibleByMouse);
    if (layout)
        layout->addWidget(label);
    return label;
}
QComboBox *choices(const QMap<int, QString> &values, const char *name) {
    auto box = new QComboBox;
    box->setObjectName(name);
    for (auto it = values.begin(); it != values.end(); ++it)
        box->addItem(it.value(), it.key());
    box->setSizeAdjustPolicy(QComboBox::AdjustToMinimumContentsLengthWithIcon);
    box->setMinimumContentsLength(18);
    return box;
}
void choose(QComboBox *box, int value) {
    if (box->findData(value) < 0)
        box->addItem(QString("Unknown ID %1 (preserved)").arg(value), value);
    box->setCurrentIndex(box->findData(value));
}
QSpinBox *number(const char *name, int min, int max, int initial) {
    auto box = new QSpinBox;
    box->setObjectName(name);
    box->setRange(min, max);
    box->setValue(initial);
    box->setKeyboardTracking(false);
    return box;
}
int classAction(const Project &p, int id, int row) {
    const auto bytes = p.record(Table::Classes, id).bytes;
    int action = u8(bytes, 55 + 2 * row), owner = u8(bytes, 69);
    if (action == 255 && owner && owner < p.records(Table::Classes).size())
        action = u8(p.record(Table::Classes, owner).bytes, 55 + 2 * row);
    return action;
}
QString attackName(const AttackData &attacks, int id) {
    return id > 0 && id < attacks.entries().size() ? AttackData::displayName(attacks.entry(id))
                                                   : QString("ID %1").arg(id);
}
QString nativeSideName(const Attack &a) {
    if (!u8(a.data, 2))
        return "No targets";
    if (u8(a.data, 0) > 5)
        return QString("Unknown target side (execution ID %1)").arg(u8(a.data, 0));
    // Native target builder 00238D94 uses 0020C364's spell-index predicate,
    // not D3. Changing a spell's main effect alone does not change its side.
    const int index = EffectPlayer::retailEffect(a.animation);
    return u8(a.data, 0) >= 2 && ((index >= 32 && index <= 35) || index == 103)
               ? "Allies (including user)"
               : "Opponents";
}
QString nativePatternName(int pattern) {
    switch (pattern) {
    case 0: return "No targets";
    case 1:
    case 8: return "One target";
    case 2:
    case 3:
    case 4:
    case 7: return "Cross through target";
    case 5:
    case 6:
    case 11: return "3 × 3 area around target";
    case 9:
    case 10: return "Six strikes (game-selected targets)";
    case 12: return "User's opposing column (eligible targets)";
    case 14: return "One opponent";
    default: return QString("Unknown pattern ID %1").arg(pattern);
    }
}
QString nativePatternDetail(int pattern) {
    switch (pattern) {
    case 0: return "This entry has no direct targets.";
    case 1:
    case 8:
    case 14: return "The game chooses one eligible target.";
    case 2:
    case 3:
    case 4:
    case 7:
        return "Affects the chosen position and its four adjacent positions. "
               "The original calculation gives the outer positions reduced amounts.";
    case 5:
    case 6:
        return "Affects the chosen position and its eight surrounding positions. "
               "The original calculation gives the outer positions reduced amounts.";
    case 11:
        return "Affects the chosen position and its eight surrounding positions, "
               "using the same calculation rule at each position.";
    case 9:
    case 10:
        return "Selects six strikes from eligible targets around the chosen position. "
               "The same unit can be hit more than once. The diagram shows the possible area, "
               "not six fixed targets.";
    case 12:
        return "Selects eligible opponents in the user's column. The diagram assumes the user "
               "is in the center column; the game's eligibility checks still apply.";
    default: return QString("Pattern ID %1 is preserved; its area is not identified.").arg(pattern);
    }
}
QPair<QString, QString> nativeStatusRule(const Attack &a) {
    const int kind = u8(a.data, 6), effect = u8(a.data, 7), activation = u8(a.data, 9);
    if (kind == 12)
        return {"From equipped weapon",
                "Uses the equipped weapon's on-hit effect and activation rule. "
                "An additional effect selected here is separate from the weapon's effect."};
    if (kind == 0 || kind == 255 || kind == 11)
        return {"None", "No additional status effect is built into this attack. "
                        "Weapon on-hit effects remain separate."};
    if (kind != 8)
        return {QString("Unknown secondary rule ID %1").arg(kind),
                "This unidentified rule is preserved. Raw field IDs are available in Advanced."};
    const auto name = effect == 7 ? QString("Banish eligible undead")
                                  : AttackData::statuses().value(effect, QString("Unknown effect ID %1").arg(effect));
    QString condition;
    switch (activation) {
    case 2: condition = "After each target attempt; no extra chance roll."; break;
    case 4: condition = "After a successful hit; chance is half the calculated hit chance, "
                        "rounded down (80% hit chance → 40% effect chance)."; break;
    case 5: condition = "After a successful hit; no extra chance roll (100% of eligible hits)."; break;
    case 6: condition = "After a successful hit whose calculated amount is at least the target's "
                        "remaining HP; no extra chance roll."; break;
    case 11: condition = "After a successful hit; chance is one quarter of the calculated hit chance, "
                         "rounded down (80% hit chance → 20% effect chance)."; break;
    default: condition = QString("Unknown activation rule ID %1 (preserved).").arg(activation); break;
    }
    return {name, condition + " Target eligibility and immunity still apply."};
}
QPair<QString, QString> nativeAfterRule(const Attack &a) {
    const int kind = u8(a.data, 6), effect = u8(a.data, 7), calculation = u8(a.data, 8);
    if (kind == 0 || kind == 255 || kind == 8 || kind == 12)
        return {"None", "This attack has no built-in drain or recoil."};
    if (kind != 11)
        return {QString("Unknown secondary rule ID %1").arg(kind), "The original rule is preserved."};
    const auto name = effect == 1 ? QString("Damage the attacker (recoil)")
                      : effect == 2 ? QString("Heal the attacker (drain)")
                                    : QString("Unknown after-effect ID %1").arg(effect);
    const auto amount = calculation == 6 ? QString("Last target's calculated amount, including any failed-hit reduction; "
                                                   "not total HP lost or damage capped to remaining HP")
                         : calculation == 5 ? QString("Attacker's alternate physical power / 6")
                                             : AttackData::calculations().value(calculation,
                                                   QString("Unknown calculation ID %1").arg(calculation));
    return {name, amount + ". Applied once after the target loop. " +
                      (effect == 2 ? "Healing is capped by the attacker's missing HP."
                       : effect == 1 ? "Recoil can defeat the attacker." : "")};
}
QVector<QColor> captionPalette() {
    return {Qt::transparent, Qt::black, QColor("#789880"), QColor("#ccffcc")};
}
QImage renderCaption(const QByteArray &pixels) {
    const auto pal = captionPalette();
    QImage image(90, 15, QImage::Format_ARGB32);
    image.fill(Qt::transparent);
    if (pixels.size() < 90 * 15) return image;
    for (int y = 0; y < 15; ++y)
        for (int x = 0; x < 90; ++x)
            image.setPixelColor(x, y, pal.value(u8(pixels, y * 90 + x), Qt::transparent));
    return image;
}
QByteArray quantizeCaption(const QImage &image) {
    if (image.isNull() || image.size() != QSize(90, 15))
        throw Error("Import a 90 × 15 PNG");
    QByteArray out(1350, 0);
    const auto pal = captionPalette();
    for (int y = 0; y < 15; ++y)
        for (int x = 0; x < 90; ++x) {
            const auto c = image.pixelColor(x, y);
            int best = 0, score = INT_MAX;
            if (c.alpha() >= 128)
                for (int i = 1; i < 4; ++i) {
                    const int d = qAbs(c.red() - pal[i].red()) + qAbs(c.green() - pal[i].green()) +
                                  qAbs(c.blue() - pal[i].blue());
                    if (d < score) { score = d; best = i; }
                }
            out[y * 90 + x] = char(best);
        }
    return out;
}
int attackCategory(const Attack &a) {
    if (AttackData::isTemplate(a.behavior)) return 3;
    const int family = u8(a.data, 0);
    if (family < 2) return 1;
    if (family <= 5) return 2;
    return 4;
}
} // namespace
AttackEditor::AttackEditor(Project *p, QUndoStack *undo, std::function<void()> changed,
                           QWidget *parent)
    : QWidget(parent), project_(p), undo_(undo), changed_(std::move(changed)) {
    setObjectName("attackEditor");
    project_->loadAttacks();
    auto layout = new QVBoxLayout(this);
    auto split = new QSplitter;
    split->setChildrenCollapsible(false);
    layout->addWidget(split);
    auto left = new QWidget;
    left->setMinimumWidth(255);
    auto leftLayout = new QVBoxLayout(left);
    search_ = new QLineEdit;
    search_->setObjectName("attackSearch");
    search_->setPlaceholderText("Search attacks, effects, elements or IDs…");
    search_->setClearButtonEnabled(true);
    leftLayout->addWidget(search_);
    categoryFilter_ = new QComboBox;
    categoryFilter_->setObjectName("attackCategoryFilter");
    categoryFilter_->addItem("All categories", 0);
    categoryFilter_->addItem("Physical attacks", 1);
    categoryFilter_->addItem("Spells & invocations", 2);
    categoryFilter_->addItem("Spell arrays (templates)", 3);
    categoryFilter_->addItem("Special / item effects", 4);
    leftLayout->addWidget(categoryFilter_);
    list_ = new QListWidget;
    list_->setObjectName("attackList");
    list_->setTextElideMode(Qt::ElideNone);
    leftLayout->addWidget(list_, 1);
    auto actions = new QHBoxLayout;
    auto add = new QPushButton("New…"), copy = new QPushButton("Duplicate…");
    add->setObjectName("createAttack");
    copy->setObjectName("duplicateAttack");
    actions->addWidget(add);
    actions->addWidget(copy);
    auto remove=new QPushButton("Delete");remove->setObjectName("deleteAttack");actions->addWidget(remove);
    connect(remove,&QPushButton::clicked,this,[this]{if(selected()>=159)deleteCustomEntry(this,project_,undo_,"attacks",selected());});
    leftLayout->addLayout(actions);
    capacity_ = text({}, leftLayout);
    split->addWidget(left);
    auto inspectorSplit = new QSplitter;
    inspectorSplit->setObjectName("attackInspectorSplit");
    inspectorSplit->setChildrenCollapsible(false);
    auto scroll = new QScrollArea;
    scroll->setWidgetResizable(true);
    scroll->setFrameShape(QFrame::NoFrame);
    details_ = new QWidget;
    auto right = new QVBoxLayout(details_);
    auto titleRow = new QHBoxLayout;
    name_ = text({});
    auto renameButton = new QPushButton("Rename…");
    renameButton->setObjectName("renameAttack");
    titleRow->addWidget(name_, 1);
    titleRow->addWidget(renameButton);
    right->addLayout(titleRow);
    shared_ = text({}, right);
    relationship_ = text({}, right);
    relationship_->setTextFormat(Qt::RichText);
    spellPanel_ = new QGroupBox("Spell array");
    auto spellLayout = new QVBoxLayout(spellPanel_);
    text("Choose the attack this command uses for each element or spellbook. "
         "Changes affect every class using this command. Duplicate the command for an independent array.", spellLayout);
    spellLinks_ = new QTableWidget(0, 2);
    spellLinks_->setObjectName("attackSpellLinks");
    spellLinks_->setHorizontalHeaderLabels({"When", "Use attack"});
    spellLinks_->horizontalHeader()->setSectionResizeMode(0, QHeaderView::ResizeToContents);
    spellLinks_->horizontalHeader()->setSectionResizeMode(1, QHeaderView::Stretch);
    spellLinks_->verticalHeader()->hide();
    spellLayout->addWidget(spellLinks_);
    right->addWidget(spellPanel_);
    auto behavior = new QGroupBox("What this attack does");
    effectPanel_ = behavior;
    auto behaviorLayout = new QVBoxLayout(behavior);
    auto basic = new QFormLayout;
    auto elements = AttackData::elements();
    elements.remove(8);
    elements.remove(255);
    element_ = choices(elements, "attackElement");
    effect_ = choices(AttackData::effects(), "attackEffect");
    basic->addRow("Element", element_);
    basic->addRow("Main effect", effect_);
    behaviorLayout->addLayout(basic);
    elementHelp_ = text({}, behaviorLayout);
    amountPanel_ = new QWidget;
    auto amountLayout = new QFormLayout(amountPanel_);
    amountLayout->setContentsMargins(0, 0, 0, 0);
    auto calculations = AttackData::calculations();
    calculations.remove(6); // Supplied amount belongs to native secondary rules.
    calculation_ = choices(calculations, "attackCalculation");
    power_ = number("attackPower", 0, 1000, 100);
    power_->setSuffix(" %");
    amountLayout->addRow("Calculation", calculation_);
    amountLayout->addRow("Incoming power", power_);
    amountLayout->addRow(text("100% keeps incoming power unchanged. 200% doubles power before "
                              "defense and resistance. Half / 80% calculation rules reduce the "
                              "calculated amount afterward. HP-based rules ignore power."));
    behaviorLayout->addWidget(amountPanel_);
    right->addWidget(behavior);
    auto targeting = new QGroupBox("Who it affects");
    auto targetLayout = new QVBoxLayout(targeting);
    auto targetForm = new QFormLayout;
    side_ = choices({{0, "Original target side"},
                     {1, "Opponents"},
                     {2, "Allies (including user)"},
                     {3, "User only"}},
                    "attackSide");
    pattern_ = choices({{0, "Original target pattern"},
                        {1, "One target"},
                        {2, "All occupied positions"},
                        {3, "Front row"},
                        {4, "Middle row"},
                        {5, "Rear row"},
                        {6, "Target's column"},
                        {7, "Target's row"},
                        {8, "Cross through target"},
                        {9, "User only"},
                        {10, "3 × 3 area around target"},
                        {11, "Repeated strikes near target (Pedra)"},
                        {12, "Custom positions…"}},
                       "attackPattern");
    targetForm->addRow("Target side", side_);
    targetForm->addRow("Pattern", pattern_);
    strikePanel_ = new QWidget;
    auto strikeForm = new QFormLayout(strikePanel_);
    strikeForm->setContentsMargins(0, 0, 0, 0);
    strikeCount_ = number("attackStrikeCount", 1, AttackData::maximumStrikes, 6);
    strikeForm->addRow("Number of strikes", strikeCount_);
    targetForm->addRow(strikePanel_);
    auto targetingRow = new QHBoxLayout;
    targetingRow->addLayout(targetForm, 1);
    targetLayout->addLayout(targetingRow);
    auto grid = new QGridLayout;
    for (int row = 0; row < 3; ++row) {
        grid->addWidget(new QLabel(QStringList{"Front", "Middle", "Rear"}[row]), row, 0);
        for (int col = 0; col < 3; ++col) {
            auto cell = new QCheckBox;
            cell->setObjectName(QString("attackCell%1").arg(row * 3 + col));
            cell->setText(QString::number(col + 1));
            cell->setMinimumSize(64, 34);
            grid->addWidget(cell, row, col + 1);
            cells_ << cell;
            connect(cell, &QCheckBox::clicked, this, [this] {
                int mask = 0;
                for (int i = 0; i < cells_.size(); ++i)
                    if (cells_[i]->isChecked())
                        mask |= 1 << i;
                if (!mask) {
                    showAttack();
                    return;
                }
                edit("Change target positions", [mask](Attack &a) {
                    a.targetPattern = 12;
                    a.targetMask = mask;
                });
            });
        }
    }
    targetingRow->addSpacing(16);
    targetingRow->addLayout(grid);
    targetHelp_ = text({}, targetLayout);
    playbackMode_ = choices({{0, "Strike each target separately"},
                             {1, "One strike — hit all targets together"}}, "attackPlaybackMode");
    auto playbackForm = new QFormLayout;
    playbackForm->addRow("Attack playback", playbackMode_);
    targetLayout->addLayout(playbackForm);
    playback_ = text({}, targetLayout);
    playback_->setObjectName("attackPlayback");
    right->addWidget(targeting);
    auto secondary = new QGroupBox("Additional status effect");
    auto secondaryLayout = new QVBoxLayout(secondary);
    auto statusForm = new QFormLayout;
    auto statuses = AttackData::statuses();
    statuses[-1] = "Original additional effect";
    status_ = choices(statuses, "attackStatus");
    statusForm->addRow("Effect", status_);
    secondaryLayout->addLayout(statusForm);
    conditionPanel_ = new QWidget;
    auto conditionLayout = new QFormLayout(conditionPanel_);
    conditionLayout->setContentsMargins(0, 0, 0, 0);
    condition_ = choices({{0, "After each target attempt"}, {1, "After a successful hit"}, {2, "On a successful killing blow"}},
                         "attackCondition");
    chance_ = number("attackChance", 0, 100, 100);
    chance_->setSuffix(" %");
    conditionLayout->addRow("Apply when", condition_);
    conditionLayout->addRow("Chance per eligible target", chance_);
    secondaryLayout->addWidget(conditionPanel_);
    nativeStatus_ = text({}, secondaryLayout);
    nativeStatus_->setObjectName("attackNativeStatus");
    right->addWidget(secondary);
    auto aftermath = new QGroupBox("Drain and recoil");
    auto afterLayout = new QVBoxLayout(aftermath);
    auto afterForm = new QFormLayout;
    after_ = choices({{-1, "Original drain / recoil"},
                      {0, "None"},
                      {1, "Heal the attacker (drain)"},
                      {2, "Damage the attacker (recoil)"}},
                     "attackAfter");
    afterForm->addRow("After the attack", after_);
    afterLayout->addLayout(afterForm);
    afterPanel_ = new QWidget;
    auto basisLayout = new QFormLayout(afterPanel_);
    basisLayout->setContentsMargins(0, 0, 0, 0);
    basis_ = choices({{0, "Total HP lost by all main-effect targets"},
                      {1, "Last target's calculated amount"},
                      {2, "Attacker HP before this attack"},
                      {3, "Attacker maximum HP"}},
                     "attackAfterBasis");
    afterPercent_ = number("attackAfterPercent", 0, 1000, 100);
    afterPercent_->setSuffix(" %");
    basisLayout->addRow("Amount based on", basis_);
    basisLayout->addRow("Share of that amount", afterPercent_);
    afterLayout->addWidget(afterPanel_);
    nativeAfter_ = text({}, afterLayout);
    nativeAfter_->setObjectName("attackNativeAfter");
    right->addWidget(aftermath);
    auto used = new QGroupBox("Used by these classes");
    auto usedLayout = new QVBoxLayout(used);
    text("Front, middle and rear assignments are the same settings shown in Classes. Count 255 "
         "inherits the current class's count. A row marked “via template” reaches this attack "
         "through an elemental spell template.",
         usedLayout);
    users_ = new QTableWidget(0, 7);
    users_->setObjectName("attackUsers");
    users_->setHorizontalHeaderLabels(
        {"Class", "Front", "Count", "Middle", "Count", "Rear", "Count"});
    users_->horizontalHeader()->setSectionResizeMode(QHeaderView::ResizeToContents);
    users_->horizontalHeader()->setSectionResizeMode(0, QHeaderView::Stretch);
    users_->verticalHeader()->hide();
    users_->setMinimumHeight(180);
    usedLayout->addWidget(users_);
    auto noUsers = text("No classes use this attack yet.", usedLayout);
    noUsers->setObjectName("attackNoUsers");
    auto assign = new QPushButton("Assign to a class…");
    assign->setObjectName("assignAttack");
    usedLayout->addWidget(assign);
    right->addWidget(used);
    auto advancedToggle = new QCheckBox("Advanced: preserved field IDs");
    right->addWidget(advancedToggle);
    advanced_ = text({}, right);
    advanced_->hide();
    connect(advancedToggle, &QCheckBox::toggled, advanced_, &QWidget::setVisible);
    notice_ = text({}, right);
    notice_->setObjectName("attackNotice");
    right->addStretch();
    scroll->setWidget(details_);
    inspectorSplit->addWidget(scroll);

    // Right Presentation Column: Inline Battle Name Banner, Visual Effect & Audio, Live Class Motion Stage
    auto presentationScroll = new QScrollArea;
    presentationScroll->setWidgetResizable(true);
    presentationScroll->setFrameShape(QFrame::NoFrame);
    presentationScroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    auto presentationPane = new QWidget;
    presentationPane->setObjectName("attackPresentationPane");
    auto presLayout = new QVBoxLayout(presentationPane);

    auto bannerBox = new QGroupBox("Battle name banner (90 × 15)");
    bannerBox->setObjectName("attackBannerBox");
    auto bannerLayout = new QVBoxLayout(bannerBox);
    bannerPreview_ = new QLabel;
    bannerPreview_->setObjectName("attackInlineBanner");
    bannerPreview_->setAlignment(Qt::AlignCenter);
    bannerPreview_->setMinimumHeight(52);
    bannerPreview_->setStyleSheet("background: #1b241d; border: 1px solid #8c6c3b; border-radius: 4px; padding: 6px;");
    bannerLayout->addWidget(bannerPreview_);
    bannerStatus_ = text({}, bannerLayout);
    bannerStatus_->setObjectName("attackBannerStatus");
    auto bannerBtns = new QHBoxLayout;
    auto genCaption = new QPushButton("Auto-generate");
    genCaption->setObjectName("attackGenerateCaption");
    genCaption->setToolTip("Generate 90 × 15 battle lettering from the current attack name.");
    auto importCaption = new QPushButton("Import PNG…");
    importCaption->setObjectName("attackImportCaption");
    auto captionButton = new QPushButton("Paint pixels…");
    captionButton->setObjectName("editAttackCaption");
    resetCaption_ = new QPushButton("Reset");
    resetCaption_->setObjectName("attackResetCaption");
    bannerBtns->addWidget(genCaption);
    bannerBtns->addWidget(importCaption);
    bannerBtns->addWidget(captionButton);
    bannerBtns->addWidget(resetCaption_);
    bannerLayout->addLayout(bannerBtns);
    connect(captionButton, &QPushButton::clicked, this, [this] { emit editCaption(selected()); });
    connect(genCaption, &QPushButton::clicked, this, [this] {
        if (selected() < 1) return;
        try {
            auto data = *project_->attacks();
            auto a = data.entry(selected());
            a.caption = data.generateCaption(a.name);
            data.set(selected(), a);
            publish(data, "Generate attack caption");
        } catch (const std::exception &e) { notice_->setText(e.what()); }
    });
    connect(importCaption, &QPushButton::clicked, this, [this] {
        if (selected() < 1) return;
        const auto path = QFileDialog::getOpenFileName(this, "Import 90 × 15 caption", {}, "PNG (*.png)");
        if (path.isEmpty()) return;
        try {
            auto data = *project_->attacks();
            auto a = data.entry(selected());
            a.caption = quantizeCaption(QImage(path));
            data.set(selected(), a);
            publish(data, "Import attack caption");
        } catch (const std::exception &e) { notice_->setText(e.what()); }
    });
    connect(resetCaption_, &QPushButton::clicked, this, [this] {
        if (selected() < 1) return;
        try {
            auto data = *project_->attacks();
            data.restoreCaption(selected());
            publish(data, "Restore attack caption");
        } catch (const std::exception &e) { notice_->setText(e.what()); }
    });
    presLayout->addWidget(bannerBox);

    auto descBox = new QGroupBox("In-game help description");
    descBox->setObjectName("attackDescriptionBox");
    auto descLayout = new QVBoxLayout(descBox);
    descriptionPanel_ = new DescriptionPanel(project_, undo_, [this] {
        if (changed_)
            changed_();
    });
    descriptionPanel_->setObjectName("attackDescriptionPanel");
    descLayout->addWidget(descriptionPanel_);
    presLayout->addWidget(descBox);

    auto visualBox = new QGroupBox("Visual effect && sound");
    visualBox->setObjectName("attackVisualBox");
    auto visualLayout = new QVBoxLayout(visualBox);
    effectSummary_ = text({}, visualLayout);
    effectSummary_->setObjectName("attackEffectSummary");
    effectPreview_ = new QLabel;
    effectPreview_->setObjectName("attackInlineEffectPreview");
    effectPreview_->setAlignment(Qt::AlignCenter);
    effectPreview_->setWordWrap(true);
    effectPreview_->setMinimumSize(320, 220);
    effectPreview_->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Expanding);
    effectPreview_->setStyleSheet(
        "background: #242932; color: #f5e8cc; border: 1px solid #8c6c3b; border-radius: 4px; padding: 8px;");
    visualLayout->addWidget(effectPreview_, 1);
    auto effectPlaybackRow = new QHBoxLayout;
    effectPlay_ = new QPushButton("Play");
    effectPlay_->setObjectName("attackEffectPlay");
    effectStep_ = new QPushButton("Step");
    effectStep_->setObjectName("attackEffectStep");
    effectStep_->setToolTip("Pause and advance one game tick (1/30 second).");
    effectLoop_ = new QCheckBox("Loop");
    effectLoop_->setObjectName("attackEffectLoop");
    effectSoundOutput_ = new SoundOutput(this);
    effectSound_ = new QCheckBox("Sound");
    effectSound_->setObjectName("attackEffectSound");
    effectSound_->setChecked(true);
    effectPlaybackRow->addWidget(effectPlay_);
    effectPlaybackRow->addWidget(effectStep_);
    effectPlaybackRow->addWidget(effectLoop_);
    effectPlaybackRow->addWidget(effectSound_);
    effectPlaybackRow->addStretch();
    effectPlaybackRow->addWidget(new QLabel("View"));
    auto viewSides = new QButtonGroup(this);
    for (int side = 0; side < 2; ++side) {
        auto btn = new QPushButton(side ? "Enemy" : "Player");
        btn->setObjectName(side ? "attackEffectViewEnemy" : "attackEffectViewPlayer");
        btn->setCheckable(true);
        btn->setChecked(!side);
        viewSides->addButton(btn, side);
        effectPlaybackRow->addWidget(btn);
    }
    visualLayout->addLayout(effectPlaybackRow);
    effectFramePos_ = text({}, visualLayout);
    effectFramePos_->setObjectName("attackEffectFramePos");
    editEffectButton_ = new QPushButton("Edit visual effect && sound cues…");
    editEffectButton_->setObjectName("attackEditEffect");
    visualLayout->addWidget(editEffectButton_);
    auto effectSecondaryBtns = new QHBoxLayout;
    composeEffect_ = new QPushButton("Compose multi-part effect…");
    composeEffect_->setObjectName("attackComposeEffect");
    resetEffect_ = new QPushButton("Reset to original");
    resetEffect_->setObjectName("attackResetEffect");
    effectSecondaryBtns->addWidget(composeEffect_);
    effectSecondaryBtns->addWidget(resetEffect_);
    visualLayout->addLayout(effectSecondaryBtns);
    connect(viewSides, &QButtonGroup::idClicked, this, [this](int side) {
        if (effectEnemyView_ == bool(side))
            return;
        effectEnemyView_ = bool(side);
        updateEffectStage();
    });
    connect(effectSound_, &QCheckBox::toggled, this, [this] {
        const bool resume = effectPlaying_ || effectPlayRequested_;
        pauseEffectPlayback();
        if (resume)
            startEffectPlayback();
    });
    connect(effectPlay_, &QPushButton::clicked, this, [this] {
        if (effectPlaying_ || effectPlayRequested_)
            pauseEffectPlayback();
        else
            startEffectPlayback();
        showEffectFrame();
    });
    connect(effectStep_, &QPushButton::clicked, this, [this] {
        if (effectClipTicks_ <= 0)
            return;
        const int next = effectLoop_->isChecked()
                             ? (currentEffectTick() + 1) % effectClipTicks_
                             : qMin(currentEffectTick() + 1, effectClipTicks_ - 1);
        pauseEffectPlayback();
        effectPausedMs_ = (qint64(next) * 1000 + 29) / 30;
        effectRestartOnPlay_ = next == effectClipTicks_ - 1;
        showEffectFrame();
    });
    effectTimer_ = new QTimer(this);
    effectTimer_->setInterval(33);
    connect(effectTimer_, &QTimer::timeout, this, [this] {
        if (effectPlaying_)
            showEffectFrame();
    });
    effectTimer_->start();
    connect(editEffectButton_, &QPushButton::clicked, this, &AttackEditor::editEffect);
    connect(composeEffect_, &QPushButton::clicked, this, &AttackEditor::composeEffect);
    connect(resetEffect_, &QPushButton::clicked, this, [this] {
        edit("Restore original attack effect", [](Attack &a) { a.visual = {}; });
    });
    presLayout->addWidget(visualBox, 1);

    auto animation = new QGroupBox("Class motion");
    animation->setObjectName("attackMotionBox");
    auto animationLayout = new QVBoxLayout(animation);
    auto classRow = new QHBoxLayout;
    classRow->addWidget(new QLabel("Assigned / caster class"));
    previewClass_ = new QComboBox;
    previewClass_->setObjectName("attackPreviewClass");
    previewClass_->setMinimumContentsLength(14);
    previewClass_->setSizeAdjustPolicy(QComboBox::AdjustToMinimumContentsLengthWithIcon);
    classRow->addWidget(previewClass_, 1);
    animationLayout->addLayout(classRow);
    motionSummary_ = text({}, animationLayout);
    motionSummary_->setObjectName("attackMotionSummary");
    auto animationRow = new QHBoxLayout;
    auto previewButton = new QPushButton("Pop-out motion preview…"),
         animationButton = new QPushButton("Edit in Combat Animations…");
    previewButton->setObjectName("attackPreview");
    animationButton->setObjectName("attackEditAnimation");
    animationRow->addWidget(previewButton);
    animationRow->addWidget(animationButton);
    animationLayout->addLayout(animationRow);
    presLayout->addWidget(animation);

    presentationScroll->setWidget(presentationPane);
    inspectorSplit->addWidget(presentationScroll);
    inspectorSplit->setStretchFactor(0, 5);
    inspectorSplit->setStretchFactor(1, 4);
    inspectorSplit->setSizes({520, 480});
    split->addWidget(inspectorSplit);
    split->setStretchFactor(0, 0);
    split->setStretchFactor(1, 1);
    split->setSizes({265, 1020});
    connect(search_, &QLineEdit::textChanged, this, [this] { filter(); });
    connect(categoryFilter_, &QComboBox::currentIndexChanged, this, [this] { filter(); });
    connect(previewClass_, &QComboBox::currentIndexChanged, this, [this] {
        if (!refreshing_) {
            updateMotionSummary();
            updateEffectStage();
        }
    });
    connect(list_, &QListWidget::currentRowChanged, this, [this] {
        if (!refreshing_)
            showAttack();
    });
    connect(renameButton, &QPushButton::clicked, this, &AttackEditor::rename);
    connect(add, &QPushButton::clicked, this, [this] { create(false); });
    connect(copy, &QPushButton::clicked, this, [this] { create(true); });
    connect(assign, &QPushButton::clicked, this, &AttackEditor::assignClass);
    connect(previewButton, &QPushButton::clicked, this, &AttackEditor::preview);
    connect(animationButton, &QPushButton::clicked, this,
            [this] { emit editAnimation(previewClass_->currentData().toInt(), selected()); });
    connect(relationship_, &QLabel::linkActivated, this,
            [this](const QString &id) { selectAttack(id.toInt()); });
    const auto field = [this](QComboBox *box, int offset, const QString &title) {
        connect(box, &QComboBox::activated, this, [this, box, offset, title] {
            int n = box->currentData().toInt();
            edit(title, [=](Attack &a) {
                put8(a.data, offset, n);
                if (offset == 3) {
                    put8(a.data, 5, n == 2 ? 9 : 1);
                    if (n && !u8(a.data, 2))
                        put8(a.data, 2, 1);
                }
            });
        });
    };
    field(element_, 1, "Change attack element");
    field(effect_, 3, "Change attack effect");
    field(calculation_, 4, "Change attack calculation");
    connect(playbackMode_, &QComboBox::activated, this, [this] {
        const int mode = playbackMode_->currentData().toInt();
        edit("Change attack playback", [mode](Attack &a) { a.playback = mode; });
    });
    connect(side_, &QComboBox::activated, this, [this] {
        const int n = side_->currentData().toInt();
        edit("Change target side", [=](Attack &a) {
            a.targetSide = n;
            if (n && !a.targetPattern)
                a.targetPattern = 1;
        });
    });
    connect(pattern_, &QComboBox::activated, this, [this] {
        const int n = pattern_->currentData().toInt();
        edit("Change target pattern", [=](Attack &a) {
            // Self is implied by pattern 9. Do not persist that implication as
            // a side override; clear the old UI's redundant override on exit.
            if (a.targetPattern == 9 && a.targetSide == 3 && n != 9)
                a.targetSide = 0;
            a.targetPattern = n;
            if (n == 12 && !a.targetMask)
                a.targetMask = 16;
        });
    });
    connect(strikeCount_, &QSpinBox::editingFinished, this, [this] {
        if (refreshing_ || selected() < 1) return;
        const int count = strikeCount_->value();
        const auto &attack = project_->attacks()->entry(selected());
        if (count == (attack.targetPattern == 0 ? 6 : attack.strikeCount)) return;
        edit("Change number of strikes", [count](Attack &a) {
            a.targetPattern = 11;
            a.strikeCount = count;
        });
    });
    const auto choice = [this](QComboBox *box, int Attack::*member, const QString &title) {
        connect(box, &QComboBox::activated, this, [this, box, member, title] {
            const int n = box->currentData().toInt();
            edit(title, [=](Attack &a) { a.*member = n; });
        });
    };
    connect(status_, &QComboBox::activated, this, [this] {
        const int value = status_->currentData().toInt();
        edit("Change additional effect", [=](Attack &a) {
            if (a.status == 7 && value != 7) a.condition = 1;
            a.status = value;
            if (value == 7) a.condition = 2;
        });
    });
    choice(condition_, &Attack::condition, "Change effect condition");
    choice(after_, &Attack::afterEffect, "Change drain / recoil");
    choice(basis_, &Attack::afterBasis, "Change after-effect basis");
    const auto scalar = [this](QSpinBox *box, int Attack::*member, const QString &title) {
        connect(box, &QSpinBox::editingFinished, this, [this, box, member, title] {
            const int n = box->value();
            edit(title, [=](Attack &a) { a.*member = n; });
        });
    };
    scalar(power_, &Attack::powerPercent, "Change incoming power");
    scalar(chance_, &Attack::chance, "Change status chance");
    scalar(afterPercent_, &Attack::afterPercent, "Change after-effect amount");
    watchProjectChanges(undo_, this, Domain::Attacks | Domain::Classes | Domain::Artwork | Domain::Names,
                        [this](const ProjectChangeSet &) {
        refresh();
        changed_();
    });
    refresh();
}
AttackEditor::~AttackEditor() {
    if (effectSoundOutput_)
        effectSoundOutput_->stop();
    if (effectCancel_)
        effectCancel_->store(true);
}
void AttackEditor::showEvent(QShowEvent *event) {
    QWidget::showEvent(event);
    updateEffectStage();
}
void AttackEditor::hideEvent(QHideEvent *event) {
    pauseEffectPlayback();
    QWidget::hideEvent(event);
}
void AttackEditor::resizeEvent(QResizeEvent *event) {
    QWidget::resizeEvent(event);
    if (!effectClip_.isEmpty())
        showEffectFrame();
}
int AttackEditor::selected() const {
    return list_->currentItem() ? list_->currentItem()->data(Qt::UserRole).toInt() : -1;
}
void AttackEditor::selectAttack(int id) {
    search_->clear();
    if (categoryFilter_) {
        const QSignalBlocker block(categoryFilter_);
        categoryFilter_->setCurrentIndex(0);
    }
    filter();
    for (int i = 0; i < list_->count(); ++i)
        if (list_->item(i)->data(Qt::UserRole).toInt() == id) {
            list_->setCurrentRow(i);
            return;
        }
}
void AttackEditor::filter() {
    const int wantedCat = categoryFilter_ ? categoryFilter_->currentData().toInt() : 0;
    for (int i = 0; i < list_->count(); ++i) {
        auto item = list_->item(i);
        const bool matchText =
            item->data(Qt::UserRole + 1).toString().contains(search_->text(), Qt::CaseInsensitive);
        const bool matchCat = !wantedCat || item->data(Qt::UserRole + 2).toInt() == wantedCat;
        item->setHidden(!(matchText && matchCat));
    }
}
void AttackEditor::refresh() {
    if (refreshing_)
        return;
    QScopedValueRollback guard(refreshing_, true);
    int id = selected();
    if (id < 1)
        id = 1;
    const auto &attacks = *project_->attacks();
    list_->clear();
    for (int i = 1; i < attacks.entries().size(); ++i) {
        if(project_->contentDeleted("attacks",i))continue;
        const auto &a = attacks.entry(i);
        auto item =
            new QListWidgetItem(QString("%1 · %2%3")
                                    .arg(i)
                                    .arg(AttackData::displayName(a),
                                         AttackData::isTemplate(a.behavior) ? "  [template]" : ""),
                                list_);
        item->setData(Qt::UserRole, i);
        item->setData(Qt::UserRole + 1, item->text() + " " +
                                            AttackData::effects().value(u8(a.data, 3)) + " " +
                                            AttackData::elements().value(u8(a.data, 1)));
        item->setData(Qt::UserRole + 2, attackCategory(a));
    }
    for(int row=0;row<list_->count();++row)if(list_->item(row)->data(Qt::UserRole).toInt()==id)list_->setCurrentRow(row);
    if(!list_->currentItem()&&list_->count())list_->setCurrentRow(0);
    findChild<QPushButton *>("deleteAttack")->setEnabled(selected()>=159);
    filter();
    capacity_->setText(QString("%1 / 254 attack IDs used · %2 available")
                           .arg(list_->count())
                           .arg(254 - list_->count()));
    findChild<QPushButton *>("createAttack")->setEnabled(project_->nextContentId("attacks",attacks.entries().size()) < 255);
    findChild<QPushButton *>("duplicateAttack")->setEnabled(project_->nextContentId("attacks",attacks.entries().size()) < 255);
    const int preview = previewClass_->currentData().toInt();
    previewClass_->clear();
    for (const auto &row : project_->records(Table::Classes)) if (!project_->contentDeleted("classes",row.id))
        if (row.id)
            previewClass_->addItem(QString("%1 · %2").arg(row.id).arg(row.name), row.id);
    previewClass_->setCurrentIndex(std::max(0, previewClass_->findData(preview)));
    showAttack();
}
void AttackEditor::showAttack() {
    findChild<QPushButton *>("deleteAttack")->setEnabled(selected()>=159);
    const int id = selected();
    if (id < 1)
        return;
    QScopedValueRollback guard(refreshing_, true);
    const auto &attacks = *project_->attacks();
    const auto &a = attacks.entry(id);
    name_->setText(
        QString("<h2>%1</h2>Attack %2").arg(AttackData::displayName(a).toHtmlEscaped()).arg(id));
    const auto shared = attacks.sharingName(id);
    QStringList names;
    for (int n : shared)
        if (n != id)
            names << QString::number(n);
    shared_->setText(
        shared.size() > 1
            ? "Name shared with attack IDs " + names.join(", ") +
                  ". Rename can change the shared name or give this attack an independent name."
            : "Independent name. Behavior edits affect every class using this attack.");
    const bool templ = AttackData::isTemplate(a.behavior);
    spellPanel_->setVisible(templ);
    spellLinks_->setRowCount(0);
    QStringList links;
    if (templ) {
        const auto targets = attacks.resolvedTargets(id);
        const auto originals = AttackData::templateTargets(a.behavior);
        for (auto it = targets.begin(); it != targets.end(); ++it) {
            const QString label = it.key() <= -249 ? project_->record(Table::Items, -it.key()).name + " equipped"
                                : it.key() < 0 ? "Default spell" : AttackData::elements().value(it.key());
            const int row = spellLinks_->rowCount(), original = originals.value(it.key());
            spellLinks_->insertRow(row);
            auto cell = new QTableWidgetItem(label);cell->setFlags(Qt::ItemIsEnabled | Qt::ItemIsSelectable);
            spellLinks_->setItem(row, 0, cell);
            auto box = new QComboBox;box->setObjectName(QString("attackSpellLink%1").arg(it.key()));
            box->setSizeAdjustPolicy(QComboBox::AdjustToMinimumContentsLengthWithIcon);
            for (int target = 1; target < attacks.entries().size(); ++target)
                if (canAssignAttackEffect(*project_, target) && u8(attacks.entry(target).data, 0) <= 5)
                    box->addItem(QString("%1 · %2").arg(target).arg(attackName(attacks, target)), target);
            box->setCurrentIndex(box->findData(it.value()));
            spellLinks_->setCellWidget(row, 1, box);
            connect(box, &QComboBox::activated, this, [this, box, original] {
                const int target = box->currentData().toInt();
                edit("Change spell array", [=](Attack &edited) {
                    if (target == original) edited.spellLinks.remove(original);
                    else edited.spellLinks[original] = target;
                });
            });
            links << QString("%1 → <a href=\"%2\">%3</a>")
                         .arg(it.key() <= -249
                                  ? project_->record(Table::Items, -it.key()).name.toHtmlEscaped() +
                                        " equipped"
                              : it.key() < 0 ? "Fixed spell"
                                             : AttackData::elements().value(it.key()))
                         .arg(it.value())
                         .arg(attackName(attacks, it.value()).toHtmlEscaped());
        }
        spellLinks_->resizeRowsToContents();
        spellLinks_->setMinimumHeight(qMin(390, 34 + targets.size() * 36));
        relationship_->setText(
            "<b>Spell array.</b> This command chooses an attack from its element / equipment. "
            "Edit the links below, or open a linked attack to change its effect. " +
            (a.behavior == 49 || a.behavior == 50
                 ? QString("Uses the strongest estimated result among these spells. ")
                 : QString()) +
            links.join(" · "));
    } else {
        for (int n = 1; n < attacks.entries().size(); ++n)
            if (attacks.resolvedTargets(n).values().contains(id))
                links << QString("<a href=\"%1\">%2</a>")
                             .arg(n)
                             .arg(attackName(attacks, n).toHtmlEscaped());
        relationship_->setText(links.isEmpty() ? QString()
                                               : "Resolved spell used by " + links.join(", "));
    }
    effectPanel_->setEnabled(!templ);
    if (u8(a.data, 1) != 8 && element_->findData(8) >= 0)
        element_->removeItem(element_->findData(8));
    if (u8(a.data, 1) == 8 && element_->findData(8) < 0)
        element_->addItem("Resolved by spell template", 8);
    choose(element_, u8(a.data, 1) == 255 ? 15 : u8(a.data, 1));
    choose(effect_, u8(a.data, 3));
    choose(calculation_, u8(a.data, 4));
    power_->setValue(a.powerPercent);
    const int rule=u8(a.data,4);
    power_->setEnabled(rule!=3 && rule!=4 && rule!=6 && rule!=9);
    const int effect = u8(a.data, 3);
    amountPanel_->setVisible(effect == 1 || effect == 2);
    elementHelp_->setText(
        u8(a.data, 1) == 15 || u8(a.data, 1) == 255
            ? (u8(a.data, 0) == 3
                   ? "Element comes from the first equipped spellbook; no matching book gives "
                     "Physical."
                   : "Element comes from the first equipped weapon; no weapon gives Physical.")
        : u8(a.data, 1) == 8
            ? "Existing template setting: resolves from a spellbook, weapon or the character's "
              "element. Select the resolved spell above to edit its element."
            : "Element changes resistance and elemental bonuses. It keeps the assigned animation "
              "and physical / magic calculation family.");
    const int element = u8(a.data, 1);
    if (element >= 9 && element <= 14) {
        const int reduced[] = {1, 2, 3, 4, 1, 2};
        elementHelp_->setText(QString("This combined element uses %1 resistance and bonuses. It "
                                      "keeps the assigned animation.")
                                  .arg(AttackData::elements().value(reduced[element - 9])));
    }
    const int originalPattern = retailTargetPattern(project_->rom(), a);
    const QString automaticSide = effect == 2 || effect == 5 || effect == 6 || effect == 11
                                      ? "Allies (including user)" : "Opponents";
    side_->setItemText(side_->findData(0), templ ? "From resolved spell"
                         : a.targetPattern || a.targetSide
                             ? automaticSide + " (from main effect)"
                             : nativeSideName(a) + " (game rule)");
    pattern_->setItemText(pattern_->findData(0), templ ? "From resolved spell"
                          : a.targetSide ? "One target (chosen side)"
                                         : nativePatternName(originalPattern) + " (game rule)");
    choose(side_, a.targetPattern == 9 ? 3 : a.targetSide);
    choose(pattern_, a.targetPattern);
    side_->setEnabled(!templ && a.targetPattern != 9);
    pattern_->setEnabled(!templ);
    const bool retailStrikes = usesRetailSixStrikes(a,originalPattern);
    strikePanel_->setVisible(!templ && (retailStrikes || a.targetPattern == 11));
    strikeCount_->setValue(retailStrikes ? 6 : a.strikeCount);
    int mask = a.targetPattern == 12                          ? a.targetMask
               : a.targetPattern == 2 || a.targetPattern == 10 || a.targetPattern == 11 ? 511
               : a.targetPattern >= 3 && a.targetPattern <= 5 ? 7 << ((a.targetPattern - 3) * 3)
               : a.targetPattern == 6                         ? 146
               : a.targetPattern == 7                         ? 56
               : a.targetPattern == 8                         ? 186
                                                              : 16;
    if (!a.targetPattern && !a.targetSide)
        mask = originalPattern == 1 || originalPattern == 8                            ? 16
               : originalPattern >= 2 && originalPattern <= 4                          ? 186
               : originalPattern == 5 || originalPattern == 6 || originalPattern == 11 ? 511
               : originalPattern == 7                                                  ? 186
               : originalPattern == 9 || originalPattern == 10                        ? 511
               : originalPattern == 12                                                 ? 146
               : originalPattern == 14                                                 ? 16
                                                                                       : 0;
    if (templ)
        mask = 0;
    for (int i = 0; i < 9; ++i) {
        cells_[i]->setChecked(mask & (1 << i));
        cells_[i]->setEnabled(!templ && a.targetPattern == 12);
    }
    targetHelp_->setText(
        templ ? "Select a resolved spell above to see its targets and effects."
        : a.targetPattern == 0 && !a.targetSide
            ? nativePatternDetail(originalPattern) +
                  " The diagram assumes a center target. Selecting another pattern replaces this game rule."
        : a.targetPattern == 10 ? "Affects the target and adjacent positions, including diagonals. "
                                  "The area stops at the formation's edge. Each target uses the selected calculation."
        : a.targetPattern == 11 ? QString("Selects %1 strikes from the target and adjacent positions, including diagonals. "
                                         "The primary target is favored; the same unit can be hit more than once. "
                                         "Empty positions are skipped. The diagram shows possible targets, not guaranteed hits. "
                                         "Spell and Pedra effects show each strike and apply its result at impact. "
                                         "Supports 1–%2 strikes; retail uses 6.").arg(a.strikeCount).arg(AttackData::maximumStrikes)
        : a.targetPattern == 12 ? "Checked positions are fixed in the chosen side's formation. "
                                  "Empty cells are skipped. Front is nearest the opposing squad."
                                : "Diagram uses a center target. Row, column and cross patterns "
                                  "follow the selected target. Empty positions are skipped.");
    const bool physical = !templ && u8(a.data, 0) < 2;
    playbackMode_->setEnabled(physical);
    playbackMode_->setItemText(0, physical ? "Strike each target separately" :
        a.targetPattern == 11 ? "One effect impact per strike" : "Shared spell sequence (game rule)");
    choose(playbackMode_, physical ? a.playback : 0);
    playback_->setText(templ ? "<b>Animation playback:</b> Uses the resolved spell's animation and targeting."
        : physical && a.playback == 1
            ? "<b>One strike, simultaneous targets.</b> Melee attacks strike the closest affected unit; "
              "ranged attacks use the first selected target. All selected units receive their own hit or miss reaction at the shared impact. "
              "Accuracy, damage and additional effects are calculated separately for each unit, using one attack count."
        : u8(a.data, 0) < 2
            ? "<b>Animation playback: one strike per target.</b> The class attack animation repeats for each "
              "selected unit. A column of three occupied positions means three strikes, using one attack count. "
              "An added visual effect plays afterward over the target selection."
        : a.targetPattern == 11
            ? "<b>Animation playback: one effect impact per strike.</b> Summons enter once, deliver the strikes, "
              "then leave. Other spell effects play once per strike. Each hit or miss resolves at its impact; "
              "this still uses one class attack count. Hits aimed at a unit already defeated by this attack are skipped."
            : "<b>Animation playback: one sequence for the target selection.</b> The class animation is "
              "shared across the targets. The visual effect controls whether its artwork repeats over each "
              "unit or covers the squad; changing the target pattern does not duplicate the class animation.");
    const auto originalStatus = nativeStatusRule(a);
    status_->setItemText(status_->findData(-1), templ ? "From resolved spell"
                                                     : originalStatus.first + " (game rule)");
    choose(status_, a.status);
    choose(condition_, a.condition);
    condition_->setEnabled(a.status != 7);
    chance_->setValue(a.chance);
    conditionPanel_->setVisible(a.status > 0);
    status_->setEnabled(!templ);
    nativeStatus_->setText(
        templ ? "The resolved spell supplies its additional effect and activation rule."
        : a.status == 7 ? "Permanently removes an eligible Zombie, Skeleton or Ghost after a successful killing blow. "
                         "Works with any element. Chance is rolled for each killing blow; the game's scripted-death and training rules remain."
        : a.status < 0
            ? originalStatus.second
            : "Weapon on-hit effects remain separate. Chance is rolled separately for each "
              "eligible target. Immunity and existing ailment "
              "restrictions still apply. Status strength and natural recovery use Rules and Balance → Status "
              "effects; effects without a recovery timer keep that behavior.");
    const auto originalAfter = nativeAfterRule(a);
    after_->setItemText(after_->findData(-1), templ ? "From resolved spell"
                                                   : originalAfter.first + " (game rule)");
    choose(after_, a.afterEffect);
    choose(basis_, a.afterBasis);
    afterPercent_->setValue(a.afterPercent);
    afterPanel_->setVisible(a.afterEffect > 0);
    after_->setEnabled(!templ);
    nativeAfter_->setText(
        templ ? "The resolved spell supplies its drain or recoil rule."
        : a.afterEffect < 0 ? originalAfter.second
                          : "Applied once after all targets. Drain is capped by missing HP; recoil "
                            "can defeat the attacker. Total HP lost counts the main effect only, "
                            "before additional status effects.");
    if (a.afterEffect > 0)
        nativeAfter_->setText(nativeAfter_->text() +
                              " Combined spells use their first caster. Pedra items have no acting "
                              "character, so they do not apply drain or recoil.");
    advanced_->setText(QString("D0 execution family: %1 · D2 native target selector: %2 · D5 "
                               "condition ID: %3\nD6/D7/D8/D9 native secondary IDs: %4 / %5 / %6 / "
                               "%7\nD10: %8 · D11: %9 (unidentified, preserved)\nBehavior origin: "
                               "%10 · Animation origin: %11\nRaw D0–D11: %12")
                           .arg(u8(a.data, 0))
                           .arg(u8(a.data, 2))
                           .arg(u8(a.data, 5))
                           .arg(u8(a.data, 6))
                           .arg(u8(a.data, 7))
                           .arg(u8(a.data, 8))
                           .arg(u8(a.data, 9))
                           .arg(u8(a.data, 10))
                           .arg(u8(a.data, 11))
                           .arg(a.behavior)
                           .arg(a.animation)
                           .arg(QString::fromLatin1(a.data.toHex(' '))));
    showUsers();
    if (descriptionPanel_)
        descriptionPanel_->selectDescription("actions", id);
    if (bannerPreview_) {
        const auto pixels = attacks.captionPixels(id);
        bannerPreview_->setPixmap(QPixmap::fromImage(renderCaption(pixels))
                                      .scaled(270, 45, Qt::KeepAspectRatio, Qt::FastTransformation));
        bannerStatus_->setText(
            templ ? "Spell arrays show the resolved spell's banner in battle."
                  : (a.caption.isEmpty() ? "Original ROM banner · 4 shades"
                                         : "Custom project banner · 4 shades"));
        if (resetCaption_) resetCaption_->setEnabled(!templ && !a.caption.isEmpty());
    }
    if (effectSummary_) {
        const int retailEff = u8(a.data, 0) < 2 ? -1 : EffectPlayer::retailEffect(a.animation);
        const auto effNames = effectNames(project_->rom());
        QStringList summaryParts;
        if (templ) {
            summaryParts << "Uses the resolved spell's visual effect and sound cues.";
        } else {
            if (a.visual.frames) {
                summaryParts << QString("<b>Custom frame sequence:</b> %1 frames · start delay %2 ticks")
                                    .arg(a.visual.frames->frames.size())
                                    .arg(a.visual.delay);
            } else if (a.visual.nativeEffect >= 0) {
                const auto label = effNames.value(a.visual.nativeEffect);
                summaryParts << QString("<b>ROM effect #%1</b>%2 (override)")
                                    .arg(a.visual.nativeEffect)
                                    .arg(label.isEmpty() ? QString() : " · " + label.toHtmlEscaped());
            } else if (retailEff >= 0) {
                const auto label = effNames.value(retailEff);
                summaryParts << QString("<b>Original ROM effect #%1</b>%2")
                                    .arg(retailEff)
                                    .arg(label.isEmpty() ? QString() : " · " + label.toHtmlEscaped());
            } else {
                summaryParts << "<b>Physical strike</b> (no separate visual overlay assigned)";
            }
            if (a.visual.nativeEdited())
                summaryParts << "Tint / size / offset customized";
            if (a.visual.audio.enabled)
                summaryParts << QString("Custom sound cues (%1)").arg(a.visual.audio.sounds.size());
        }
        effectSummary_->setText(summaryParts.join("<br>"));
        const bool hasCustomVisual = a.visual.modified();
        if (editEffectButton_) editEffectButton_->setEnabled(!templ);
        if (resetEffect_) resetEffect_->setEnabled(!templ && hasCustomVisual);
        if (composeEffect_) composeEffect_->setEnabled(!templ);
    }
    updateMotionSummary();
    updateEffectStage();
    notice_->clear();
}
void AttackEditor::updateMotionSummary() {
    if (!motionSummary_ || selected() < 1)
        return;
    const int id = selected();
    const auto &a = project_->attacks()->entry(id);
    if (AttackData::isTemplate(a.behavior)) {
        motionSummary_->setText(
            "Spell arrays use the resolved spell's character motion. Select a linked spell above to inspect or edit it.");
        return;
    }
    const int cls = previewClass_->currentIndex() >= 0 ? previewClass_->currentData().toInt() : 1;
    const QString clsText = previewClass_->currentText();
    bool assigned = false, indirect = false;
    for (int row = 0; row < users_->rowCount(); ++row) {
        if (users_->item(row, 0)->data(Qt::UserRole).toInt() == cls) {
            assigned = true;
            indirect = users_->item(row, 0)->text().contains("via spell array");
            break;
        }
    }
    QString poseText;
    try {
        const int pose = combatAnimationPose(*project_, {cls, 0, id, false});
        poseText = QString(" · Pose state %1").arg(pose);
    } catch (...) {
    }
    const QString assignment =
        assigned ? (indirect ? QString("Assigned to <b>%1</b> (via spell array)")
                             : QString("Assigned to <b>%1</b>"))
                       .arg(clsText.toHtmlEscaped())
                 : QString("Previewing caster <b>%1</b> (not assigned to this attack)")
                       .arg(clsText.toHtmlEscaped());
    motionSummary_->setText(assignment + poseText +
                            ". Character movement frames are edited in Combat Animations.");
}
void AttackEditor::updateEffectStage() {
    if (!effectPreview_ || selected() < 1)
        return;
    if (!isVisible()) {
        effectStageKey_ = {};
        return;
    }
    const int id = selected();
    const int cls = previewClass_->currentIndex() >= 0 ? previewClass_->currentData().toInt() : 1;
    const auto &a = project_->attacks()->entry(id);
    const bool templ = AttackData::isTemplate(a.behavior);
    const EffectStageKey nextKey{id,
                                 cls,
                                 a.animation,
                                 a.targetPattern,
                                 a.targetSide,
                                 a.strikeCount,
                                 u8(a.data, 0),
                                 u8(a.data, 3),
                                 effectEnemyView_,
                                 templ,
                                 a.visual};
    if (nextKey == effectStageKey_)
        return;
    effectStageKey_ = nextKey;
    pauseEffectPlayback();
    effectRestartOnPlay_ = false;
    effectSoundTrack_.clear();
    effectCues_.clear();
    effectSoundReady_ = false;
    effectSoundPreparing_ = false;
    if (effectCancel_)
        effectCancel_->store(true);
    effectCancel_ = std::make_shared<std::atomic_bool>(false);
    const auto cancel = effectCancel_;
    const int generation = ++effectGeneration_;
    effectClip_.clear();
    effectHolds_.clear();
    effectClipTicks_ = 0;
    effectPausedMs_ = 0;
    effectPlay_->setEnabled(false);
    effectStep_->setEnabled(false);
    effectFramePos_->clear();
    effectPreview_->setPixmap({});
    if (templ) {
        effectPreview_->setText(
            "Spell array — choose one of the linked spells in Spell array to preview or edit its visual effect and sound cues.");
        return;
    }
    const int inherited = u8(a.data, 0) < 2 ? -1 : EffectPlayer::retailEffect(a.animation);
    if (inherited < 0 && a.visual.nativeEffect < 0 && !a.visual.frames) {
        effectPreview_->setText(
            "Physical strike — uses the character's combat motion with no separate spell overlay.\n\n"
            "Click “Edit visual effect & sound cues…” or “Compose multi-part effect…” below to add a visual effect.");
        return;
    }
    effectPreview_->setText("Preparing effect preview…");
    auto watcher = new QFutureWatcher<EffectClip>(this);
    const auto rom = project_->rom();
    const auto bodyAnimations = project_->bodyAnimationData();
    const auto visual = a.visual;
    const bool enemyPreview = effectEnemyView_;
    const int inheritedId = std::max(0, inherited);
    const bool retailStrikes = usesRetailSixStrikes(a, retailTargetPattern(rom, a));
    const int fixedTarget = -1;
    const bool allies = effectTargetsAllies(a);
    const int targetCount =
        a.targetPattern == 9 || a.targetSide == 3 || a.targetPattern == 1 ? 1 : 5;
    const int strikes = a.targetPattern == 11 ? a.strikeCount : 0;
    const int attackAnim = a.animation;
    connect(watcher, &QFutureWatcher<EffectClip>::finished, this, [this, watcher, generation] {
        const auto result = watcher->result();
        watcher->deleteLater();
        if (generation != effectGeneration_)
            return;
        if (!result.error.isEmpty()) {
            effectPreview_->setPixmap({});
            effectPreview_->setText(result.error);
            return;
        }
        effectClip_ = result.images;
        effectHolds_ = result.holds;
        effectClipTicks_ = result.ticks;
        effectCues_ = result.audio;
        auto visibleSamples = [](const QImage &img) {
            if (img.isNull())
                return 0;
            const QImage rgba = img.format() == QImage::Format_RGBA8888
                                    ? img
                                    : img.convertToFormat(QImage::Format_RGBA8888);
            int count = 0;
            const int sx = std::max(1, rgba.width() / 64);
            const int sy = std::max(1, rgba.height() / 64);
            for (int y = 0; y < rgba.height(); y += sy) {
                const uchar *line = rgba.constScanLine(y);
                for (int x = 0; x < rgba.width(); x += sx)
                    if (line[x * 4 + 3] >= 16)
                        ++count;
            }
            return count;
        };
        auto frameAtTick = [&](int targetTick) {
            int t = std::clamp(targetTick, 0, std::max(0, effectClipTicks_ - 1)), idx = 0;
            while (idx + 1 < effectHolds_.size() && t >= effectHolds_[idx])
                t -= effectHolds_[idx++];
            return idx;
        };
        int previewTick = 0;
        if (!effectClip_.isEmpty() && effectClipTicks_ > 0 && visibleSamples(effectClip_[0]) <= 8) {
            bool found = false;
            for (const auto &hit : result.contacts) {
                if (hit.tick >= 0 && hit.tick < effectClipTicks_ &&
                    visibleSamples(effectClip_[frameAtTick(hit.tick)]) > 8) {
                    previewTick = hit.tick;
                    found = true;
                    break;
                }
            }
            if (!found) {
                int bestScore = 0, accumTick = 0;
                for (int i = 0; i < effectClip_.size(); ++i) {
                    const int score = visibleSamples(effectClip_[i]);
                    const int hold = i < effectHolds_.size() ? effectHolds_[i] : 1;
                    if (score > bestScore) {
                        bestScore = score;
                        previewTick = std::clamp(accumTick + hold / 2, 0, effectClipTicks_ - 1);
                    }
                    accumTick += hold;
                }
            }
        }
        effectPausedMs_ = (qint64(previewTick) * 1000 + 29) / 30;
        effectRestartOnPlay_ = previewTick > 0;
        effectPlay_->setEnabled(effectClipTicks_ > 0);
        effectStep_->setEnabled(effectClipTicks_ > 0);
        effectPlaying_ = false;
        effectPlay_->setText("Play");
        showEffectFrame();
    });
    watcher->setFuture(QtConcurrent::run(
        [rom, bodyAnimations, visual, inheritedId, cls, cancel, enemyPreview, allies, targetCount,
         strikes, attackAnim, fixedTarget, retailStrikes] {
            EffectPlayer::Scene scene;
            scene.bodyAnimations = bodyAnimations;
            scene.sourceClass = cls;
            scene.enemyCaster = enemyPreview;
            scene.allies = allies;
            scene.fixedTargetCell = fixedTarget;
            scene.retailSixStrikes = retailStrikes;
            scene.targetCount = fixedTarget >= 0 ? 1 : targetCount;
            scene.strikeCount = strikes;
            scene.attack = attackAnim;
            return renderEffectClip(rom, visual, inheritedId, scene, cancel);
        }));
}
int AttackEditor::currentEffectTick() const {
    if (effectClipTicks_ <= 0)
        return 0;
    return int(qMin<qint64>(effectPlaybackPosition() * 30 / 1000, effectClipTicks_ - 1));
}
qint64 AttackEditor::effectPlaybackPosition() const {
    return effectPlaying_
               ? (effectSoundPlaying_ ? effectSoundOffsetMs_ + effectSoundOutput_->positionMs()
                                      : effectPausedMs_ + effectClock_.elapsed())
               : effectPausedMs_;
}
qint64 AttackEditor::effectPlaybackDuration() const {
    const qint64 visual = qint64(effectClipTicks_) * 1000 / 30;
    return effectSound_->isChecked() ? qMax(visual, qint64(effectSoundTrack_.size() / 128))
                                     : visual;
}
void AttackEditor::pauseEffectPlayback() {
    effectPausedMs_ = effectPlaybackPosition();
    effectPlaying_ = effectPlayRequested_ = effectSoundPlaying_ = false;
    if (effectSoundOutput_)
        effectSoundOutput_->stop();
    if (effectPlay_)
        effectPlay_->setText("Play");
}
void AttackEditor::startEffectPlayback() {
    if (effectClipTicks_ <= 0)
        return;
    if (effectRestartOnPlay_) {
        effectPausedMs_ = 0;
        effectRestartOnPlay_ = false;
    }
    effectPlayRequested_ = true;
    if (effectSound_->isChecked() && !effectCues_.isEmpty() && !effectSoundReady_) {
        effectPlay_->setText("Loading…");
        if (effectSoundPreparing_)
            return;
        effectSoundPreparing_ = true;
        struct SoundResult {
            SoundPreview sound;
            QString error;
        };
        auto watcher = new QFutureWatcher<SoundResult>(this);
        const int generation = effectGeneration_;
        connect(watcher, &QFutureWatcherBase::finished, this, [this, watcher, generation] {
            const auto result = watcher->result();
            watcher->deleteLater();
            if (generation != effectGeneration_)
                return;
            effectSoundPreparing_ = false;
            effectSoundReady_ = true;
            effectSoundTrack_ = result.sound.pcm;
            if (!result.error.isEmpty())
                notice_->setText("Sound preview unavailable: " + result.error);
            if (effectPlayRequested_)
                startEffectPlayback();
        });
        watcher->setFuture(QtConcurrent::run(
            [rom = project_->rom(), cues = effectCues_, ticks = effectClipTicks_,
             cancel = effectCancel_] {
                SoundResult result;
                try {
                    result.sound = renderSoundTimeline(rom, cues, ticks, cancel);
                } catch (const std::exception &e) {
                    result.error = QString::fromUtf8(e.what());
                }
                return result;
            }));
        return;
    }
    if (effectPausedMs_ >= effectPlaybackDuration() - 1)
        effectPausedMs_ = 0;
    effectSoundPlaying_ = false;
    if (effectSound_->isChecked() && !effectSoundTrack_.isEmpty()) {
        const auto offset = qBound<qint64>(0, effectPausedMs_ * 32 * 4, effectSoundTrack_.size());
        auto pcm = effectSoundTrack_.mid(offset);
        if (!pcm.isEmpty()) {
            try {
                effectSoundOutput_->play(std::move(pcm));
                effectSoundPlaying_ = true;
                effectSoundOffsetMs_ = effectPausedMs_;
            } catch (const std::exception &e) {
                notice_->setText(QString::fromUtf8(e.what()));
            }
        }
    }
    effectPlaying_ = true;
    effectPlayRequested_ = false;
    effectClock_.restart();
    effectPlay_->setText("Pause");
}
void AttackEditor::showEffectFrame() {
    if (effectPlaying_ && effectPlaybackPosition() >= effectPlaybackDuration()) {
        pauseEffectPlayback();
        if (effectLoop_->isChecked()) {
            effectPausedMs_ = 0;
            startEffectPlayback();
        }
    }
    if (effectClip_.isEmpty() || effectClipTicks_ <= 0)
        return;
    int tick = currentEffectTick(), index = 0;
    while (index + 1 < effectHolds_.size() && tick >= effectHolds_[index])
        tick -= effectHolds_[index++];
    const auto &image = effectClip_[index];
    if (image.isNull())
        return;
    const QString cuesText =
        effectCues_.isEmpty() ? QString("no sound cues")
                              : QString("%1 sound %2")
                                    .arg(effectCues_.size())
                                    .arg(effectCues_.size() == 1 ? "cue" : "cues");
    effectFramePos_->setText(
        QString("Frame %1 / %2 · 30 fps · %3").arg(currentEffectTick() + 1).arg(effectClipTicks_).arg(cuesText));
    const QSize targetSize = effectPreview_->contentsRect().size();
    effectPreview_->setPixmap(
        QPixmap::fromImage(effectChecker(image))
            .scaled(targetSize.width() > 16 ? targetSize : QSize(320, 210), Qt::KeepAspectRatio,
                    Qt::FastTransformation));
}
void AttackEditor::publish(const AttackData &next, const QString &title) {
    if (next.json() != project_->attacks()->json())
        undo_->push(new AttackChange(project_, title, project_->attacks()->json(), next.json()));
}
void AttackEditor::edit(const QString &title, const std::function<void(Attack &)> &fn) {
    if (refreshing_ || selected() < 1)
        return;
    try {
        auto next = *project_->attacks();
        auto a = next.entry(selected());
        fn(a);
        next.set(selected(), a);
        publish(next, title);
    } catch (const std::exception &e) {
        notice_->setText(e.what());
    }
}
void AttackEditor::editEffect() {
    if (selected() < 1)
        return;
    pauseEffectPlayback();
    try {
        const int id = selected();
        const auto before = project_->attacks()->entry(id);
        if (!canAssignAttackEffect(*project_, id)) {
            notice_->setText("Choose a resolved spell above to edit its visual effect.");
            return;
        }
        AttackEffectEditor dialog(project_, id, previewClass_->currentData().toInt(), this);
        if (dialog.exec() != QDialog::Accepted || dialog.visual() == before.visual)
            return;
        if (!canAssignAttackEffect(*project_, id) || project_->attacks()->entry(id) != before)
            throw Error("The attack changed while its effect editor was open");
        auto next = *project_->attacks();
        auto edited = before;
        edited.visual = dialog.visual();
        next.set(id, edited);
        publish(next, "Edit attack visual effect");
    } catch (const std::exception &e) {
        notice_->setText(e.what());
    }
}
void AttackEditor::composeEffect() {
    if (selected() < 1) return;
    pauseEffectPlayback();
    try {
        const int id = selected();
        const auto before = project_->attacks()->entry(id);
        if (!canAssignAttackEffect(*project_, id)) {
            notice_->setText("Choose a resolved spell above to compose its visual effect.");
            return;
        }
        EffectComposition model;
        const bool existing = before.visual.frames && EffectComposition::contains(*before.visual.frames);
        if (existing) model = EffectComposition::fromAsset(*before.visual.frames);
        EffectComposer dialog(project_, model, this);
        if (before.visual.nativeEdited())
            text(visualReplacementNotice, dialog.layout());
        if (!existing && before.visual.frames) dialog.addPiece(*before.visual.frames);
        if (dialog.exec() != QDialog::Accepted) return;
        if (!canAssignAttackEffect(*project_, id) || project_->attacks()->entry(id) != before)
            throw Error("The attack changed while its effect composer was open");
        auto next = *project_->attacks();
        auto edited = before;
        edited.visual = replaceVisualSource(before.visual, dialog.asset());
        next.set(id, edited);
        publish(next, "Compose attack visual effect");
    } catch (const std::exception &e) {
        notice_->setText(e.what());
    }
}
void AttackEditor::rename() {
    if (selected() < 1)
        return;
    QDialog dialog(this);
    dialog.setWindowTitle("Rename attack");
    auto layout = new QVBoxLayout(&dialog);
    auto name = new QLineEdit(attackName(*project_->attacks(), selected()));
    layout->addWidget(name);
    auto shared = new QCheckBox("Rename all attacks sharing this name");
    shared->setVisible(project_->attacks()->sharingName(selected()).size() > 1);
    layout->addWidget(shared);
    text("Leave unchecked to give this attack an independent name.", layout);
    auto buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel);
    layout->addWidget(buttons);
    connect(buttons, &QDialogButtonBox::accepted, &dialog, &QDialog::accept);
    connect(buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
    if (dialog.exec() != QDialog::Accepted)
        return;
    try {
        auto next = *project_->attacks();
        next.rename(selected(), name->text(), shared->isChecked());
        publish(next, "Rename attack");
    } catch (const std::exception &e) {
        notice_->setText(e.what());
    }
}
void AttackEditor::create(bool copy) {
    QString name;
    int starting = selected();
    if (copy) {
        bool ok = false;
        name = QInputDialog::getText(this, "Duplicate attack", "Name", QLineEdit::Normal,
                                     attackName(*project_->attacks(), selected()) + " copy", &ok);
        if (!ok)
            return;
    } else {
        QDialog dialog(this);
        dialog.setWindowTitle("Create attack");
        auto layout = new QFormLayout(&dialog);
        auto enteredName = new QLineEdit("New attack");
        enteredName->setObjectName("attackNewName");
        auto source = new QComboBox;
        source->setObjectName("attackStartingPoint");
        const auto &attacks = *project_->attacks();
        auto kind = choices({{0, "Attack"}, {1, "Spell array"}}, "attackNewKind");
        auto populate = [this, source, &attacks](bool array) {
        source->clear();
        for (int id = 1; id < attacks.entries().size(); ++id)
            if (!project_->contentDeleted("attacks", id) &&
                AttackData::isTemplate(attacks.entry(id).behavior) == array)
                source->addItem(QString("%1 · %2 — %3")
                                    .arg(id)
                                    .arg(attackName(attacks, id),
                                         array ? [&] {
                                             QStringList examples;
                                             for (const int spell : attacks.resolvedTargets(id)) {
                                                 const auto label = attackName(attacks, spell);
                                                 if (!examples.contains(label)) examples << label;
                                                 if (examples.size() == 3) break;
                                             }
                                             return examples.join(", ");
                                         }() : AttackData::effects().value(u8(attacks.entry(id).data, 3), "Existing effect")),
                                id);
        source->setCurrentIndex(source->findData(array ? 45 : 5));
        };
        populate(false);
        connect(kind, &QComboBox::currentIndexChanged, &dialog, [=] { populate(kind->currentData().toInt() == 1); });
        layout->addRow("Name", enteredName);
        layout->addRow("Create", kind);
        layout->addRow("Start from", source);
        layout->addRow(text("Creates a new ID with independent settings and name. A spell array gets its "
                            "own links, but the attacks it selects remain shared. Duplicate a linked attack "
                            "too if it needs independent edits. No classes are assigned automatically."));
        auto buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel);
        layout->addRow(buttons);
        connect(buttons, &QDialogButtonBox::accepted, &dialog, &QDialog::accept);
        connect(buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
        if (dialog.exec() != QDialog::Accepted)
            return;
        name = enteredName->text();
        starting = source->currentData().toInt();
    }
    try {
        auto next=*project_;const int id=next.createAttack(name,starting);
        pushContentProject(project_,undo_,std::move(next),copy?"Duplicate attack":"Create attack");
        refresh();
        selectAttack(id);
    } catch (const std::exception &e) {
        notice_->setText(e.what());
    }
}
void AttackEditor::showUsers() {
    const auto &attacks = *project_->attacks();
    QByteArray signature = QByteArray::number(selected()) + '\0';
    for (const auto &record : project_->records(Table::Classes)) if (!project_->contentDeleted("classes",record.id))
        signature +=
            record.name.toUtf8() + '\0' + record.bytes.mid(55, 6) + record.bytes.mid(69, 1);
    for (const auto &attack : attacks.entries()) {
        signature += attack.name + '\0' + char(attack.behavior);
        for (auto it = attack.spellLinks.cbegin(); it != attack.spellLinks.cend(); ++it)
            signature += QByteArray::number(it.key()) + ':' + QByteArray::number(it.value()) + ';';
    }
    if (users_->property("assignmentSignature").toByteArray() == signature)
        return;
    users_->setProperty("assignmentSignature", signature);
    users_->setRowCount(0);
    for (const auto &record : project_->records(Table::Classes)) if (!project_->contentDeleted("classes",record.id)) {
        if (!record.id)
            continue;
        bool used = false, indirect = false;
        for (int row = 0; row < 3; ++row) {
            const int a = classAction(*project_, record.id, row);
            if (a == selected())
                used = true;
            else if (a > 0 && a < attacks.entries().size() &&
                     attacks.resolvedTargets(a)
                         .values()
                         .contains(selected())) {
                used = true;
                indirect = true;
            }
        }
        if (!used)
            continue;
        const int row = users_->rowCount();
        users_->insertRow(row);
        auto item = new QTableWidgetItem(record.name + (indirect ? " (via spell array)" : ""));
        item->setFlags(Qt::ItemIsEnabled | Qt::ItemIsSelectable);
        item->setData(Qt::UserRole, record.id);
        users_->setItem(row, 0, item);
        for (int rank = 0; rank < 3; ++rank) {
            QMap<int, QString> names{{0, "None"}, {255, "Inherit current class"}};
            for (int n = 1; n < attacks.entries().size(); ++n)
                names[n] = QString("%1 · %2").arg(n).arg(attackName(attacks, n));
            auto action = choices(names, "attackClassAction");
            choose(action, u8(record.bytes, 55 + rank * 2));
            auto count = number("attackClassCount", 0, 255, u8(record.bytes, 56 + rank * 2));
            users_->setCellWidget(row, rank * 2 + 1, action);
            users_->setCellWidget(row, rank * 2 + 2, count);
            const auto apply = [this, id = record.id, rank, action, count] {
                if (refreshing_)
                    return;
                auto before = project_->record(Table::Classes, id).bytes, after = before;
                put8(after, 55 + rank * 2, action->currentData().toInt());
                put8(after, 56 + rank * 2, count->value());
                if (before != after)
                    undo_->push(new AttackAssignments(project_, id, before, after));
            };
            connect(action, &QComboBox::activated, this, apply);
            connect(count, &QSpinBox::editingFinished, this, apply);
        }
    }
    users_->setVisible(users_->rowCount() > 0);
    findChild<QLabel *>("attackNoUsers")->setVisible(users_->rowCount() == 0);
    if (users_->rowCount()) {
        bool present = false;
        for (int row = 0; row < users_->rowCount(); ++row)
            present |= users_->item(row, 0)->data(Qt::UserRole).toInt() ==
                       previewClass_->currentData().toInt();
        if (!present)
            previewClass_->setCurrentIndex(
                previewClass_->findData(users_->item(0, 0)->data(Qt::UserRole)));
    }
}
void AttackEditor::assignClass() {
    QDialog dialog(this);
    dialog.setWindowTitle("Assign attack to a class");
    auto layout = new QFormLayout(&dialog);
    auto classes = new QComboBox;
    for (const auto &c : project_->records(Table::Classes)) if (!project_->contentDeleted("classes",c.id))
        if (c.id)
            classes->addItem(QString("%1 · %2").arg(c.id).arg(c.name), c.id);
    auto row = choices({{0, "Front"}, {1, "Middle"}, {2, "Rear"}}, "attackAssignRow");
    auto count = number("attackAssignCount", 1, 255, 1);
    layout->addRow("Class", classes);
    layout->addRow("Formation row", row);
    layout->addRow("Attack count", count);
    auto buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel);
    layout->addRow(buttons);
    connect(buttons, &QDialogButtonBox::accepted, &dialog, &QDialog::accept);
    connect(buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
    if (dialog.exec() != QDialog::Accepted)
        return;
    const int id = classes->currentData().toInt(), rank = row->currentData().toInt();
    auto before = project_->record(Table::Classes, id).bytes, after = before;
    put8(after, 55 + rank * 2, selected());
    put8(after, 56 + rank * 2, count->value());
    if (before != after)
        undo_->push(new AttackAssignments(project_, id, before, after));
    previewClass_->setCurrentIndex(previewClass_->findData(id));
}
void AttackEditor::preview() {
    try {
        project_->loadCombatArtwork();
        auto dialog = new QDialog(this);
        dialog->setAttribute(Qt::WA_DeleteOnClose);
        dialog->setWindowTitle("Attack animation preview");
        auto layout = new QVBoxLayout(dialog);
        text(previewClass_->currentText() + " · " + attackName(*project_->attacks(), selected()) +
                 " · Player / base artwork",
             layout);
        auto preview = new ActorPoseEditor(project_->rom(), nullptr, project_->bodyAnimationData());
        preview->setArtwork(project_->combatArtwork()->previewEdits());
        preview->selectPrivateSequence(
            previewClass_->currentData().toInt(), 0,
            combatAnimationPose(*project_,
                                {previewClass_->currentData().toInt(), 0, selected(), false}));
        preview->showReplacementPreview();
        layout->addWidget(preview);
        dialog->resize(760, 620);
        dialog->show();
    } catch (const std::exception &e) {
        notice_->setText(e.what());
    }
}

} // namespace lordly
