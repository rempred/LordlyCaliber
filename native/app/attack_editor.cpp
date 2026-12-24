#include "app/attack_editor.h"
#include "app/notice_banner.h"
#include "app/actor_pose_editor.h"
#include "app/attack_caption_codec.h"
#include "app/attack_catalog_model.h"
#include "app/attack_controls.h"
#include "app/attack_effect_assignment.h"
#include "app/attack_effect_editor.h"
#include "app/attack_targeting_presenter.h"
#include "app/attack_usage_model.h"
#include "app/content_refresh.h"
#include "app/custom_content.h"
#include "app/effect_composer.h"
#include "app/effect_preview_widget.h"
#include "engine/attack_data.h"
#include "engine/combat_animation_edit.h"
#include <QCheckBox>
#include <QComboBox>
#include <QDialog>
#include <QDialogButtonBox>
#include <QFormLayout>
#include <QGroupBox>
#include <QHeaderView>
#include <QInputDialog>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QPushButton>
#include <QScopedValueRollback>
#include <QScrollArea>
#include <QShowEvent>
#include <QSpinBox>
#include <QSplitter>
#include <QStackedLayout>
#include <QTableWidget>
#include <QUndoStack>
#include <QVBoxLayout>
#include <algorithm>
#include <memory>
namespace lordly {
using namespace attack_controls;
namespace {
class AttackChange final : public DomainUndoCommand {
    Project *project_;
    QJsonObject before_, after_;

  public:
    AttackChange(Project *p, QString title, QJsonObject before, QJsonObject after)
        : DomainUndoCommand(title, Domain::Attacks), project_(p), before_(std::move(before)),
          after_(std::move(after)) {}
    void undo() override {
        project_->setAttacks(before_);
    }
    void redo() override {
        project_->setAttacks(after_);
    }
};
QString attackName(const AttackData &attacks, int id) {
    return id > 0 && id < attacks.entries().size() ? AttackData::displayName(attacks.entry(id))
                                                   : QString("ID %1").arg(id);
}
bool isCombinedSpellOutput(int id) {
    switch (id) {
    case 56: case 57: case 58: case 64: case 65: case 66: case 72: case 73: case 74:
    case 80: case 81: case 82: case 88: case 90: case 92: case 93: case 94:
    case 104: case 105: case 106: case 108: case 109:
    case 111: case 112: case 113: case 115: case 116:
    case 118: case 119: case 120: case 122: case 123:
    case 125: case 126: case 127: case 129: case 130:
    case 132: case 133: case 134: case 136: case 137:
    case 139: case 140: case 141: case 143: case 144:
        return true;
    default:
        return false;
    }
}
QString attackRoleTag(const Rom &rom, const AttackData &attacks, int id, const Attack &a,
                      const QMap<QString, int> &nameCounts) {
    if (AttackData::isTemplate(a.behavior)) {
        switch (a.behavior) {
        case 45: return "  [by weapon/book · Tier 1]";
        case 46: return "  [by weapon/book · Tier 2]";
        case 47: return "  [by spellbook · Tier 3]";
        case 48: return "  [by spellbook · Tier 4]";
        case 49:
        case 50: return "  [best elemental spell]";
        case 51:
        case 52:
        case 53:
        case 54: {
            const int target = attacks.resolvedTargets(id).value(-1, 0);
            return QString("  [fixed · %1 · ignores gear]").arg(attackName(attacks, target));
        }
        case 145: return "  [Pedra · by element]";
        default: return "  [template]";
        }
    }
    if (nameCounts.value(AttackData::displayName(a)) <= 1)
        return {};
    const int pat = retailTargetPattern(rom, a);
    const QString area = pat == 1 || pat == 8 || pat == 14 ? "Single"
                       : pat == 2 || pat == 3 || pat == 4 || pat == 7 ? "Cross"
                       : pat == 5 || pat == 6 || pat == 11 ? "3x3"
                       : pat == 9 || pat == 10 ? "6 strikes"
                                               : QString();
    // Distinguish summon variants (base vs extra slots).
    if (id == 60 || id == 68 || id == 76 || id == 84 || id == 96 || id == 154)
        return "  [Tier 4 · 6 strikes]";
    if (id == 61 || id == 69 || id == 77 || id == 85 || id == 97 || id == 155)
        return "  [Variant 2 · 6 strikes]";
    if (id == 62 || id == 70 || id == 78 || id == 86 || id == 98 || id == 156)
        return "  [Variant 3 · 6 strikes]";
    if (id == 88)
        return "  [Combined · Cross + Cure]";
    if (id == 90)
        return "  [Combined · Cross/3x3 + Cure]";
    if (id == 89)
        return "  [1-caster · Cross]";
    if (isCombinedSpellOutput(id)) {
        // Tier 2 elemental spells (57, 65, 73, 81, 93) are both 1-caster Tier 2 and combined outputs.
        const bool alsoSoloTier2 = id == 57 || id == 65 || id == 73 || id == 81 || id == 93;
        if (alsoSoloTier2)
            return "  [1-caster / Combined · Cross]";
        return area.isEmpty() ? "  [Combined]" : QString("  [Combined · %1]").arg(area);
    }
    if (id == 55 || id == 63 || id == 71 || id == 79 || id == 87 || id == 91)
        return "  [1-caster · Single]";
    if (id == 23)
        return "  [Allies]";
    if (id == 24)
        return "  [Opponents]";
    return area.isEmpty() ? QString() : QString("  [%1]").arg(area);
}
int attackCategory(const Attack &a) {
    if (AttackData::isTemplate(a.behavior))
        return 3;
    const int family = u8(a.data, 0);
    if (family < 2)
        return 1;
    if (family <= 5)
        return 2;
    return 4;
}
} // namespace
AttackEditor::AttackEditor(Project *p, QUndoStack *undo, std::function<void()> changed,
                           QWidget *parent)
    : QWidget(parent), project_(p), undo_(undo), changed_(std::move(changed)) {
    setObjectName("attackEditor");
    project_->loadAttacks();

    pages_ = new QStackedLayout(this);
    auto split = new QSplitter;
    split->setChildrenCollapsible(false);
    pages_->addWidget(split);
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
    auto remove = new QPushButton("Delete");
    remove->setObjectName("deleteAttack");
    actions->addWidget(remove);
    connect(remove, &QPushButton::clicked, this, [this] {
        if (selected() >= 159)
            deleteCustomEntry(this, project_, undo_, "attacks", selected());
    });
    leftLayout->addLayout(actions);
    capacity_ = note({}, leftLayout);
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
    name_ = note({});
    auto renameButton = new QPushButton("Rename…");
    renameButton->setObjectName("renameAttack");
    titleRow->addWidget(name_, 1);
    titleRow->addWidget(renameButton);
    right->addLayout(titleRow);
    shared_ = note({}, right);
    relationship_ = note({}, right);
    relationship_->setObjectName("attackRelationship");
    relationship_->setTextFormat(Qt::RichText);
    spellPanel_ = new QGroupBox("Spell array");
    auto spellLayout = new QVBoxLayout(spellPanel_);
    note("Choose the attack this command uses for each element or spellbook. "
         "Changes affect every class using this command. Duplicate the command for an independent "
         "array.",
         spellLayout);
    spellLinks_ = new QTableWidget(0, 2);
    spellLinks_->setObjectName("attackSpellLinks");
    spellLinks_->setHorizontalHeaderLabels({"When", "Use attack"});
    spellLinks_->horizontalHeader()->setSectionResizeMode(0, QHeaderView::ResizeToContents);
    spellLinks_->horizontalHeader()->setSectionResizeMode(1, QHeaderView::Stretch);
    spellLinks_->verticalHeader()->hide();
    spellLayout->addWidget(spellLinks_);
    right->addWidget(spellPanel_);
    buildRules(right);
    auto used = new QGroupBox("Used by these classes");
    auto usedLayout = new QVBoxLayout(used);
    note("Front, middle and rear assignments are the same settings shown in Classes. Count 255 "
         "inherits the current class's count. A row marked “via spell array” reaches this attack "
         "through an elemental spell template.",
         usedLayout);

    users_ = new QTableView;
    users_->setObjectName("attackUsers");
    usage_ = new AttackUsageModel(project_, undo_, users_);
    users_->setModel(usage_);
    users_->setItemDelegate(new AttackUsageDelegate(project_, users_));
    users_->setEditTriggers(QAbstractItemView::DoubleClicked | QAbstractItemView::SelectedClicked |
                            QAbstractItemView::EditKeyPressed);
    users_->horizontalHeader()->setSectionResizeMode(QHeaderView::ResizeToContents);
    users_->horizontalHeader()->setSectionResizeMode(0, QHeaderView::Stretch);
    users_->verticalHeader()->hide();
    users_->setMinimumHeight(180);
    usedLayout->addWidget(users_);
    auto noUsers = note("No classes use this attack yet.", usedLayout);
    noUsers->setObjectName("attackNoUsers");
    auto assign = new QPushButton("Assign to a class…");
    assign->setObjectName("assignAttack");
    usedLayout->addWidget(assign);
    right->addWidget(used);
    auto advancedToggle = new QCheckBox("Advanced: preserved field IDs");
    right->addWidget(advancedToggle);
    advanced_ = note({}, right);
    advanced_->hide();
    connect(advancedToggle, &QCheckBox::toggled, advanced_, &QWidget::setVisible);
    notice_ = note({}, right);
    notice_->setObjectName("attackNotice");
    right->addStretch();
    scroll->setWidget(details_);
    inspectorSplit->addWidget(scroll);

    buildPresentation(inspectorSplit);
    split->addWidget(inspectorSplit);
    split->setStretchFactor(0, 0);
    split->setStretchFactor(1, 1);
    split->setSizes({265, 1020});
    connect(search_, &QLineEdit::textChanged, this, [this] { filter(); });
    connect(categoryFilter_, &QComboBox::currentIndexChanged, this, [this] { filter(); });
    connect(list_, &QListWidget::currentRowChanged, this, [this] {
        if (!refreshing_)
            showAttack();
    });
    connect(renameButton, &QPushButton::clicked, this, &AttackEditor::rename);
    connect(add, &QPushButton::clicked, this, [this] { create(false); });
    connect(copy, &QPushButton::clicked, this, [this] { create(true); });
    connect(assign, &QPushButton::clicked, this, &AttackEditor::assignClass);
    connect(relationship_, &QLabel::linkActivated, this,
            [this](const QString &id) { selectAttack(id.toInt()); });
    watchProjectChanges(undo_, this,
                        Domain::Attacks | Domain::Classes | Domain::Artwork | Domain::Names | Domain::GameRules,
                        [this](const ProjectChangeSet &) {
                            refresh();
                            changed_();
                        });
    refresh();
}
void AttackEditor::showEvent(QShowEvent *event) {
    QWidget::showEvent(event);
    updateEffectStage();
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

    const auto ids = AttackCatalogModel(*project_).ids(AttackCatalogModel::All);
    QMap<QString, int> nameCounts;
    for (int i : ids)
        ++nameCounts[AttackData::displayName(attacks.entry(i))];
    for (int i : ids) {
        const auto &a = attacks.entry(i);
        const QString roleTag = attackRoleTag(project_->rom(), attacks, i, a, nameCounts);
        auto item =
            new QListWidgetItem(QString("%1 · %2%3")
                                    .arg(i)
                                    .arg(AttackData::displayName(a), roleTag),
                                list_);
        item->setData(Qt::UserRole, i);
        item->setData(Qt::UserRole + 1, item->text() + " " +
                                            (AttackData::isTemplate(a.behavior) ? "template " : "") +
                                            AttackData::effects().value(u8(a.data, 3)) + " " +
                                            AttackData::elements().value(u8(a.data, 1)));
        item->setData(Qt::UserRole + 2, attackCategory(a));
    }
    for (int row = 0; row < list_->count(); ++row)
        if (list_->item(row)->data(Qt::UserRole).toInt() == id)
            list_->setCurrentRow(row);
    if (!list_->currentItem() && list_->count())
        list_->setCurrentRow(0);
    findChild<QPushButton *>("deleteAttack")->setEnabled(selected() >= 159);
    filter();
    capacity_->setText(QString("%1 / 254 attack IDs used · %2 available")
                           .arg(list_->count())
                           .arg(254 - list_->count()));
    findChild<QPushButton *>("createAttack")
        ->setEnabled(project_->nextContentId("attacks", attacks.entries().size()) < 255);
    findChild<QPushButton *>("duplicateAttack")
        ->setEnabled(project_->nextContentId("attacks", attacks.entries().size()) < 255);
    const int preview = previewClass_->currentData().toInt();
    previewClass_->clear();
    for (const auto &row : project_->records(Table::Classes))
        if (!project_->contentDeleted("classes", row.id))
            if (row.id)
                previewClass_->addItem(QString("%1 · %2").arg(row.id).arg(row.name), row.id);
    previewClass_->setCurrentIndex(std::max(0, previewClass_->findData(preview)));
    showAttack();
}
void AttackEditor::showAttack() {
    findChild<QPushButton *>("deleteAttack")->setEnabled(selected() >= 159);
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
            const QString label = it.key() <= -249
                                      ? project_->record(Table::Items, -it.key()).name + " equipped"
                                  : it.key() < 0 ? "Default spell"
                                                 : AttackData::elements().value(it.key());
            const int row = spellLinks_->rowCount(), original = originals.value(it.key());
            spellLinks_->insertRow(row);
            auto cell = new QTableWidgetItem(label);
            cell->setFlags(Qt::ItemIsEnabled | Qt::ItemIsSelectable);
            spellLinks_->setItem(row, 0, cell);
            auto box = new QComboBox;
            box->setObjectName(QString("attackSpellLink%1").arg(it.key()));
            box->setSizeAdjustPolicy(QComboBox::AdjustToMinimumContentsLengthWithIcon);

            for (int target : AttackCatalogModel(*project_).ids(AttackCatalogModel::SpellLinks))
                box->addItem(QString("%1 · %2").arg(target).arg(attackName(attacks, target)),
                             target);
            box->setCurrentIndex(box->findData(it.value()));
            spellLinks_->setCellWidget(row, 1, box);
            connect(box, &QComboBox::activated, this, [this, box, original] {
                const int target = box->currentData().toInt();
                edit("Change spell array", [=](Attack &edited) {
                    if (target == original)
                        edited.spellLinks.remove(original);
                    else
                        edited.spellLinks[original] = target;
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
        const bool fixedTemplate = a.behavior >= 51 && a.behavior <= 54;
        const QString fixedWarning =
            fixedTemplate
                ? "<div style='margin-top:6px; padding:6px 8px; background:#fff3d6; "
                  "border:1px solid #c9912e; border-radius:4px; color:#5c3a00;'>"
                  "<b>Fixed spell template:</b> Always casts the single Default spell below and "
                  "<b>ignores</b> the unit's equipped weapon or spellbook element (only the 4 unique "
                  "endgame spellbooks override it). To vary spells by equipped element, duplicate "
                  "Attack <b>45</b> (Tier 1) or <b>46</b> (Tier 2) instead.</div>"
                : QString();
        relationship_->setText(
            "<b>Spell array.</b> " +
            (fixedTemplate
                 ? QString("This fixed command always casts its Default spell below unless a unique "
                           "endgame spellbook is equipped. ")
                 : QString("This command chooses an attack from its element / equipment. ")) +
            "Edit the links below, or open a linked attack to change its effect. " +
            (a.behavior == 49 || a.behavior == 50
                 ? QString("Uses the strongest estimated result among these spells. ")
                 : QString()) +
            links.join(" · ") + fixedWarning);
    } else {
        for (int n : AttackCatalogModel(*project_).ids(AttackCatalogModel::SpellArrays))
            if (attacks.resolvedTargets(n).values().contains(id))
                links << QString("<a href=\"%1\">%2</a>")
                             .arg(n)
                             .arg(attackName(attacks, n).toHtmlEscaped());
        relationship_->setText(links.isEmpty() ? QString()
                                               : "Resolved spell used by " + links.join(", "));
    }

    showRules(a);
    showUsers();
    showPresentation(id);
    clearNotice(notice_);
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
        setNotice(notice_, NoticeSeverity::Error, QString::fromUtf8(e.what()));
    }
}

void AttackEditor::openPresentation(bool compose) {
    const int id = selected();
    if (pages_->currentIndex() != 0 ||
        !AttackCatalogModel(*project_).accepts(id, AttackCatalogModel::Resolved))
        return;
    try {
        const auto before = project_->attacks()->entry(id);
        QDialog *page;
        std::function<AttackVisual()> candidate;
        if (compose) {
            EffectComposition model;
            const auto &frames = before.visual.frames;
            const bool existing = frames && EffectComposition::contains(*frames);
            if (existing)
                model = EffectComposition::fromAsset(*frames);
            auto composer = std::make_unique<EffectComposer>(project_, model, this);
            if (before.visual.nativeEdited())
                note(visualReplacementNotice, composer->layout());
            if (!existing && frames && !composer->addPiece(*frames))
                return;
            candidate = [editor = composer.get(), original = before.visual] {
                return replaceVisualSource(original, editor->asset());
            };
            page = composer.release();
        } else {
            auto editor =
                new AttackEffectEditor(project_, id, previewClass_->currentData().toInt(), this);
            candidate = [editor] { return editor->visual(); };
            page = editor;
        }
        page->setWindowFlags(Qt::Widget);
        pages_->addWidget(page);
        pages_->setCurrentWidget(page);
        connect(page, &QDialog::finished, this, [this, page, id, before, candidate](int result) {
            pages_->setCurrentIndex(0);
            pages_->removeWidget(page);
            page->deleteLater();
            try {
                if (result == QDialog::Accepted) {
                    if (!AttackCatalogModel(*project_).accepts(id, AttackCatalogModel::Resolved) ||
                        project_->attacks()->entry(id) != before)
                        throw Error("The attack changed while Attack Presentation was open. Reopen "
                                    "it to edit the current version.");
                    auto next = *project_->attacks();
                    auto edited = before;
                    edited.visual = candidate();
                    next.set(id, edited);
                    publish(next, "Edit attack presentation");
                }
            } catch (const std::exception &e) {
                setNotice(notice_, NoticeSeverity::Error, QString::fromUtf8(e.what()));
            }
            updateEffectStage();
        });
    } catch (const std::exception &e) {
        setNotice(notice_, NoticeSeverity::Error, QString::fromUtf8(e.what()));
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
    note("Leave unchecked to give this attack an independent name.", layout);
    auto buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel);
    layout->addWidget(buttons);
    connect(buttons, &QDialogButtonBox::accepted, &dialog, &QDialog::accept);
    connect(buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
    if (dialog.exec() != QDialog::Accepted)
        return;
    try {
        auto next = *project_->attacks();

        if (!AttackCaptionCodec::rename(this, next, selected(), name->text(), shared->isChecked()))
            return;
        publish(next, "Rename attack");
    } catch (const std::exception &e) {
        setNotice(notice_, NoticeSeverity::Error, QString::fromUtf8(e.what()));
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

            for (int id : AttackCatalogModel(*project_).ids(array ? AttackCatalogModel::SpellArrays
                                                                  : AttackCatalogModel::Resolved)) {
                const auto &entry = attacks.entry(id);
                const int d0 = u8(entry.data, 0);
                const QString typeTag =
                    d0 == 0 ? "Melee" : d0 == 1 ? "Ranged" : d0 == 3 ? "Spell" : (d0 == 4 || d0 == 5) ? "Special" : QString("Type %1").arg(d0);
                const QString scaleTag =
                    entry.scaling == 1 ? "STR" : entry.scaling == 2 ? "INT" : entry.scaling == 3 ? "DEX"
                    : d0 == 3 ? "INT" : (d0 == 4 || d0 == 5) ? "DEX" : "STR";
                source->addItem(QString("%1 · %2 · %3")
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
                                         }() : QString("%1 · %2 · %3").arg(
                                             typeTag, scaleTag,
                                             AttackData::effects().value(u8(entry.data, 3), "Existing effect"))),
                                id);
            }
            source->setCurrentIndex(source->findData(array ? 45 : 5));
        };
        populate(false);
        connect(kind, &QComboBox::currentIndexChanged, &dialog,
                [=] { populate(kind->currentData().toInt() == 1); });
        layout->addRow("Name", enteredName);
        layout->addRow("Create", kind);
        layout->addRow("Start from", source);
        layout->addRow(
            note("Creates a new ID with independent settings and name. A spell array gets its "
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
        auto next = *project_;
        const int id = next.createAttack(name, starting);
        pushContentProject(project_, undo_, std::move(next),
                           copy ? "Duplicate attack" : "Create attack");
        if (!isVisible())
            flushPendingProjectRefresh(this);
        selectAttack(id);
    } catch (const std::exception &e) {
        setNotice(notice_, NoticeSeverity::Error, QString::fromUtf8(e.what()));
    }
}
void AttackEditor::showUsers() {

    const bool changed = usage_->select(selected());
    users_->setVisible(usage_->rowCount() > 0);
    findChild<QLabel *>("attackNoUsers")->setVisible(usage_->rowCount() == 0);
    if (changed && usage_->rowCount() && usage_->rowFor(previewClass_->currentData().toInt()) < 0)
        previewClass_->setCurrentIndex(
            previewClass_->findData(usage_->index(0, 0).data(Qt::UserRole)));
}
void AttackEditor::assignClass() {
    QDialog dialog(this);
    dialog.setWindowTitle("Assign attack to a class");
    auto layout = new QFormLayout(&dialog);
    auto classes = new QComboBox;
    for (const auto &c : project_->records(Table::Classes))
        if (!project_->contentDeleted("classes", c.id))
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

    usage_->assign(id, rank, selected(), count->value());
    previewClass_->setCurrentIndex(previewClass_->findData(id));
}
void AttackEditor::preview() {
    try {
        project_->loadCombatArtwork();
        auto dialog = new QDialog(this);
        dialog->setAttribute(Qt::WA_DeleteOnClose);
        dialog->setWindowTitle("Attack animation preview");
        auto layout = new QVBoxLayout(dialog);
        note(previewClass_->currentText() + " · " + attackName(*project_->attacks(), selected()) +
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
        setNotice(notice_, NoticeSeverity::Error, QString::fromUtf8(e.what()));
    }
}

} // namespace lordly
