#include "app/content_refresh.h"
#include "app/promotion_editor.h"
#include "app/notice_banner.h"
#include "app/custom_content.h"
#include <QDialog>
#include <QDialogButtonBox>
#include "app/view_position.h"
#include <QCheckBox>
#include <QComboBox>
#include <QFormLayout>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QJsonArray>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QPointer>
#include <QPushButton>
#include <QSignalBlocker>
#include <QSpinBox>
#include <QTabBar>
#include <QVBoxLayout>
namespace lordly {
namespace {
const QStringList compatibilityNames{"Male", "Female", "Angels / undead", "Hawkmen / other small creatures",
                                     "Dragons", "Beasts", "Golems", "Goblins / ogres / Gorgon"};
QString compatibilityName(int mask) {
    QStringList names;
    for (int bit=0;bit<compatibilityNames.size();++bit)
        if (mask & (1<<bit)) names << compatibilityNames[bit];
    return names.isEmpty() ? QString("None") : names.join(" + ");
}
}
class PromotionCommand final : public QUndoCommand {
  public:
    PromotionCommand(Project *project, const QString &label, QJsonObject before, QJsonObject after,
                     std::function<void()> changed)
        : QUndoCommand(label), project_(project), before_(std::move(before)),
          after_(std::move(after)), changed_(std::move(changed)) {}
    void undo() override {
        project_->setPromotion(before_);
        changed_();
    }
    void redo() override {
        project_->setPromotion(after_);
        changed_();
    }

  private:
    Project *project_;
    QJsonObject before_, after_;
    std::function<void()> changed_;
};
class FamilyIconCommand final : public QUndoCommand {
  public:
    FamilyIconCommand(Project *p, QJsonObject after)
        : QUndoCommand("Assign family tab icon"), p_(p), before_(p->categoryIcons()->json()),
          after_(after) {}
    void undo() override {
        p_->setCategoryIcons(before_);
    }
    void redo() override {
        p_->setCategoryIcons(after_);
    }

  private:
    Project *p_;
    QJsonObject before_, after_;
};
PromotionEditor::PromotionEditor(Project *project, QUndoStack *undo, std::function<void()> changed,
                                 QWidget *parent, bool compactMode)
    : QWidget(parent), project_(project), undo_(undo), changed_(std::move(changed)) {
    setObjectName("promotionEditor");
    auto outer = new QVBoxLayout(this);
    notice_ = new QLabel;
    notice_->setObjectName("promotionNotice");
    notice_->setTextFormat(Qt::PlainText);
    notice_->setWordWrap(true);
    outer->addWidget(notice_);
    goToSource_ = new QPushButton;
    goToSource_->setObjectName("goToPromotionClass");
    outer->addWidget(goToSource_);
    connect(goToSource_, &QPushButton::clicked, this, [this] {
        if (ownEntry_) {
            ownEntry_ = false;
            refresh();
        } else if (sourceId_ > 0 && sourceId_ != id_) {
            emit promotionClassRequested(sourceId_);
        }
    });
    details_ = new QWidget;
    details_->setObjectName("promotionDetails");
    outer->addWidget(details_);
    outer->addStretch();
    auto layout = new QVBoxLayout(details_);
    layout->setContentsMargins(0, 0, 0, 0);
    auto form = new QFormLayout;
    layout->addLayout(form);
    families_ = new QComboBox;
    families_->setObjectName("classFamily");
    form->addRow("Class family", families_);
    auto familyHelp = new QLabel("Groups classes for the class-change menu. Choose Male here to put a class in the Male family. "
                                 "Character compatibility below is a separate eligibility filter.");
    familyHelp->setWordWrap(true);
    form->addRow(familyHelp);
    familyNoneNotice_ = new QLabel;
    familyNoneNotice_->setObjectName("promotionFamilyNoneNotice");
    familyNoneNotice_->setWordWrap(true);
    familyNoneNotice_->setStyleSheet("color: #6b553b;");
    familyNoneNotice_->hide();
    form->addRow(familyNoneNotice_);
    auto iconRow = new QWidget;
    auto iconLayout = new QHBoxLayout(iconRow);
    iconLayout->setContentsMargins(0, 0, 0, 0);
    familyIconPreview_ = new QLabel;
    familyIconPreview_->setFixedSize(42, 42);
    iconLayout->addWidget(familyIconPreview_);
    familyIcon_ = new QComboBox;
    familyIcon_->setObjectName("familyTabIcon");
    familyIcon_->setSizeAdjustPolicy(QComboBox::AdjustToMinimumContentsLengthWithIcon);
    familyIcon_->setMinimumContentsLength(10);
    iconLayout->addWidget(familyIcon_, 1);
    form->addRow("List Classes icon", iconRow);
    auto iconActions = new QHBoxLayout;
    auto editIcon = new QPushButton("Edit icon…");
    editIcon->setObjectName("editFamilyIcon");
    iconActions->addWidget(editIcon);
    auto createIcon = new QPushButton("Create icon…");
    createIcon->setObjectName("createFamilyIcon");
    form->addRow(iconActions);
    auto iconHelp = new QLabel(
        "Choose an icon to give this family its own List Classes tab. Classes still follow the "
        "game's discovery rules. Shared icons change for every family using them.");
    iconHelp->setWordWrap(true);
    form->addRow(iconHelp);
    connect(editIcon, &QPushButton::clicked, this, [this] {
        emit editFamilyIconRequested(families_->currentData().toInt(),
                                     familyIcon_->currentData().toInt(), false);
    });
    connect(createIcon, &QPushButton::clicked, this, [this] {
        emit editFamilyIconRequested(families_->currentData().toInt(),
                                     familyIcon_->currentData().toInt(), true);
    });
    connect(familyIcon_, &QComboBox::currentIndexChanged, this, [this] {
        if (refreshing_ || sourceId_ != id_ || !project_->categoryIcons() || families_->currentData().toInt() < 1)
            return;
        auto edited = *project_->categoryIcons();
        try {
            edited.assignFamily(families_->currentData().toInt(),
                                familyIcon_->currentData().toInt());
            if (edited.json() != project_->categoryIcons()->json())
                undo_->push(new FamilyIconCommand(project_, edited.json()));
            refresh();
            changed_();
        } catch (const std::exception &e) {
            refresh();
            setNotice(notice_, NoticeSeverity::Error, QString::fromUtf8(e.what()));
        }
    });
    watchContentChanges(undo_, this, [this] { refresh(); });
    auto reqBox = new QGroupBox("Promotion requirements");
    reqBox->setObjectName("promotionRequirementsBox");
    auto reqLayout = new QVBoxLayout(reqBox);
    requirementTabs_ = new QTabBar;
    requirementTabs_->setObjectName("promotionRequirementTabs");
    requirementTabs_->setExpanding(false);
    requirementTabs_->setDrawBase(false);
    reqLayout->addWidget(requirementTabs_);
    requirementHint_ = new QLabel;
    requirementHint_->setObjectName("promotionRequirementHint");
    requirementHint_->setWordWrap(true);
    reqLayout->addWidget(requirementHint_);
    requirementsForm_ = new QFormLayout;
    reqLayout->addLayout(requirementsForm_);
    connect(requirementTabs_, &QTabBar::currentChanged, this, [this](int index) {
        if (refreshing_ || index < 0) return;
        selectedRoute_ = requirementTabs_->tabData(index).toInt();
        refresh();
    });
    const QStringList labels = {"Strength", "Vitality",  "Intelligence",      "Mentality",
                                "Agility",  "Dexterity", "Alignment minimum", "Alignment maximum"};
    for (int n = 0; n < labels.size(); ++n) {
        auto spin = new QSpinBox;
        spin->setRange(0, 255);
        spin->setKeyboardTracking(false);
        spin->setObjectName(QString("promotionGate%1").arg(n));
        if (n < 6)
            spin->setSpecialValueText("No requirement");
        gates_ << spin;
        requirementsForm_->addRow(labels[n], spin);
        connect(spin, &QSpinBox::valueChanged, this, [this, n](int v) {
            edit("Edit class requirement", [=, this](Promotion &p) {
                if (selectedRoute_ < 0) p.setGate(id_, n, v);
                else p.automatic.set(selectedRoute_, n, v);
            });
        });
    }
    layout->addWidget(reqBox);
    auto eligibilityForm = new QFormLayout;
    layout->addLayout(eligibilityForm);
    mask_ = new QComboBox;
    mask_->setMinimumContentsLength(18);
    mask_->setSizeAdjustPolicy(QComboBox::AdjustToMinimumContentsLengthWithIcon);
    mask_->setObjectName("compatibilityMask");
    mask_->setToolTip("A separate character-category filter for class-change eligibility and the original List Classes tabs. "
                      "It does not assign a class family or guarantee a class change.");
    eligibilityForm->addRow("Character compatibility", mask_);
    auto categoryHelp = new QLabel("Filters which character categories can be compatible with this class; family rules, stats, equipment and other conditions still apply. "
        "This does not assign Class family. For example, Lich has family None and Male + Female compatibility for its special class-change routes. "
        "New classes start with family None and None compatibility. This filter also supplies the original List Classes categories unless the family has its own tab icon.");
    categoryHelp->setWordWrap(true);eligibilityForm->addRow(categoryHelp);
    connect(mask_, &QComboBox::currentIndexChanged, this, [this] {
        if (refreshing_ || !mask_->isEnabled() || mask_->currentIndex()<0) return;
        int value=mask_->currentData().toInt();
        if (value<0) {
            QDialog dialog(this);dialog.setObjectName("compatibilityCategoryDialog");
            dialog.setWindowTitle("Choose compatibility categories");
            auto layout=new QVBoxLayout(&dialog);
            QVector<QCheckBox *> bits;
            const int current=u8(project_->promotion()->masks,id_);
            for (int bit=0;bit<compatibilityNames.size();++bit) {
                auto check=new QCheckBox(compatibilityNames[bit]);
                check->setObjectName(QString("compatibilityBit_%1").arg(1<<bit));
                check->setChecked(current & (1<<bit));bits << check;layout->addWidget(check);
            }
            auto buttons=new QDialogButtonBox(QDialogButtonBox::Ok|QDialogButtonBox::Cancel);
            layout->addWidget(buttons);
            connect(buttons,&QDialogButtonBox::accepted,&dialog,&QDialog::accept);
            connect(buttons,&QDialogButtonBox::rejected,&dialog,&QDialog::reject);
            if (dialog.exec()!=QDialog::Accepted) {refresh();return;}
            value=0;for (int bit=0;bit<bits.size();++bit) if(bits[bit]->isChecked())value|=1<<bit;
        }
        edit("Edit compatibility category", [=, this](Promotion &p) { p.setMask(id_, value); });
        refresh();
    });
    equipmentSets_ = new QCheckBox("Available after discovery");
    equipmentSets_->setObjectName("standardEquipmentList");
    equipmentSets_->setToolTip("Include this class's standard equipment set in the Army purchase "
                               "list. Normal Goth and inventory checks apply.");
    eligibilityForm->addRow("Standard equipment set", equipmentSets_);
    connect(equipmentSets_, &QCheckBox::toggled, this, [this](bool listed) {
        edit("Edit standard-equipment availability",
             [=, this](Promotion &p) { p.setEquipmentSetListed(id_, listed); });
    });
    connect(families_, &QComboBox::currentIndexChanged, this, [this] {
        if (refreshing_) return;
        selectedRoute_ = -2;
        const int fam = families_->currentData().toInt();
        edit("Assign class family", [this, fam](Promotion &p) {
            p.assign(id_, fam);
            if (fam == 0 && id_ != 38 && id_ != 43)
                p.setEquipmentSetListed(id_, false);
        });
    });
    layout->addSpacing(8);
    auto manageFamiliesToggle = new QPushButton("Manage class families && links…");
    manageFamiliesToggle->setObjectName("promotionManageFamiliesToggle");
    manageFamiliesToggle->setCheckable(true);
    manageFamiliesToggle->setChecked(!compactMode);
    layout->addWidget(manageFamiliesToggle, 0, Qt::AlignLeft);
    auto familyAdminBox = new QGroupBox("Class Families && Cross-Family Links", this);
    familyAdminBox->setObjectName("promotionFamilyAdminBox");
    connect(manageFamiliesToggle, &QPushButton::toggled, familyAdminBox, &QWidget::setVisible);
    auto adminLayout = new QVBoxLayout(familyAdminBox);
    layout->addWidget(familyAdminBox);
    familyAdminBox->setVisible(!compactMode);
    auto heading = new QLabel("<b>Create a family</b>");
    adminLayout->addWidget(heading);
    auto familyForm = new QFormLayout;
    adminLayout->addLayout(familyForm);
    name_ = new QLineEdit;
    name_->setPlaceholderText("Family name");
    name_->setMaxLength(80);
    name_->setObjectName("newFamilyName");
    rules_ = new QComboBox;
    rules_->setObjectName("newFamilyRules");
    rules_->addItem("Within family", int(Promotion::FamilyRules::WithinFamily));
    rules_->addItem("Within family + Lich", int(Promotion::FamilyRules::WithLich));
    rules_->addItem("Within family + Lich / Vampire",
                    int(Promotion::FamilyRules::WithLichAndVampire));
    rules_->addItem("No manual class changes", int(Promotion::FamilyRules::NoManualChanges));
    rules_->setToolTip("Within family uses normal stat, equipment and compatibility checks. "
                       "It also permits category 0x08 changes between classes using this rule. "
                       "Lich/Vampire options add the game's special targets; their other "
                       "requirements still apply.");
    familyForm->addRow("Name", name_);
    familyForm->addRow("Class-change rules", rules_);
    auto add = new QPushButton("Create and assign family");
    add->setObjectName("createFamily");
    auto createActions = new QHBoxLayout;
    createActions->addWidget(add);
    createActions->addWidget(createIcon);
    auto deleteFamily=new QPushButton("Delete family…");deleteFamily->setObjectName("deleteFamily");createActions->addWidget(deleteFamily);
    connect(deleteFamily,&QPushButton::clicked,this,[this]{showCustomContent(this,project_,undo_,"families");});
    adminLayout->addLayout(createActions);
    connect(add, &QPushButton::clicked, this, [this] {
        selectedRoute_ = -2;
        edit("Create class family", [this](Promotion &p) {
            p.assign(id_, p.createFamily(name_->text(),
                                         Promotion::FamilyRules(rules_->currentData().toInt())));
        });
    });
    auto detail =
        new QLabel("Creates a new family containing only this class. Assign other classes to it "
                   "using Class family above. No members or promotion requirements are copied. "
                   "Class-change rules control manual changes and optional special targets; "
                   "compatibility, stats, equipment and story conditions still apply.");
    detail->setWordWrap(true);
    adminLayout->addWidget(detail);
    adminLayout->addSpacing(10);
    auto linkHeading = new QLabel("<b>Family links — editor feature</b>");
    adminLayout->addWidget(linkHeading);
    auto linkHelp = new QLabel(
        "<p><b>Retail does not use links between separate class families.</b> This editor feature "
        "lets you keep separate families while sharing manual class-change choices.</p>"
        "<p><b>Example:</b> Split Male into <b>Warriors</b> (Knight, Berserker, Paladin) and "
        "<b>Spellcasters</b> (Wizard, Archmage), both using normal within-family rules. Give each "
        "family its own icon for separate List Classes tabs, then link them. An eligible Knight "
        "can still become a Wizard while the two families keep their separate tabs.</p>"
        "<p>Links apply to every class in both families and extend through other linked families. "
        "Character compatibility, manual-change rules, discovery, stats and equipment still "
        "apply. Family None cannot be linked.</p>");
    linkHelp->setObjectName("familyLinksHelp");
    linkHelp->setWordWrap(true);
    adminLayout->addWidget(linkHelp);
    linksTitle_ = new QLabel;
    linksTitle_->setWordWrap(true);
    adminLayout->addWidget(linksTitle_);
    links_ = new QListWidget;
    links_->setObjectName("familyLinks");
    links_->setMaximumHeight(170);
    adminLayout->addWidget(links_);
    auto applyLinks = new QPushButton("Apply family links");
    applyLinks->setObjectName("applyFamilyLinks");
    adminLayout->addWidget(applyLinks);
    connect(applyLinks, &QPushButton::clicked, this, [this] {
        QSet<int> links;
        for (int row = 0; row < links_->count(); ++row)
            if (links_->item(row)->checkState() == Qt::Checked)
                links.insert(links_->item(row)->data(Qt::UserRole).toInt());
        edit("Link class-change families", [this, links](Promotion &p) {
            p.setFamilyLinks(families_->currentData().toInt(), links);
        });
    });
    layout->addStretch();
    refresh();
}
void PromotionEditor::selectClass(int id) {
    if (id != id_) { ownEntry_ = false; selectedRoute_ = -2; }
    id_ = id;
    refresh();
}
void PromotionEditor::showOwnEntry() {
    ownEntry_ = true;
    selectedRoute_ = -2;
    refresh();
}
void PromotionEditor::refresh() {
    const ViewPosition keepView(this);
    refreshing_ = true;
    const bool available = project_->promotion().has_value();
    const bool selected = id_ > 0 && id_ < project_->records(Table::Classes).size();
    const int defaultSource = selected ? (project_->hasClassData()
        ? project_->classData().defaultPromotionClass(id_) : id_) : -1;
    sourceId_ = ownEntry_ && selected ? id_ : defaultSource;
    const bool hasSource = available && sourceId_ > 0 && sourceId_ < project_->promotion()->classCount();
    const bool redirected = hasSource && sourceId_ != id_;
    const bool editable = hasSource && !redirected;
    details_->setVisible(hasSource);
    goToSource_->setVisible(redirected || (hasSource && ownEntry_ && defaultSource != id_));
    families_->setEnabled(editable);
    mask_->setEnabled(editable);
    equipmentSets_->setEnabled(editable);
    name_->setEnabled(editable);
    rules_->setEnabled(editable);
    findChild<QPushButton *>("createFamily")->setEnabled(editable);
    for (auto spin : gates_)
        spin->setEnabled(editable);
    notice_->setText(!selected ? "Select a class to see its class-change options."
        : !available ? "Class-change settings are unavailable for this ROM."
        : !hasSource ? "This class has no manual class-change entry for its default current class. "
                       "No family or requirements are available here."
        : "Manual class-change requirements. Equipment, story and character conditions also apply.");
    families_->clear();
    mask_->clear();
    equipmentSets_->setChecked(false);
    links_->clear();
    {
        QSignalBlocker blockTabs(requirementTabs_);
        while (requirementTabs_->count() > 0)
            requirementTabs_->removeTab(0);
    }
    requirementTabs_->setVisible(false);
    requirementHint_->clear();
    for (auto spin : gates_)
        spin->setValue(0);
    if (available) {
        const auto &p = *project_->promotion();
        for (auto f : p.families["families"].toArray()) {
            auto o = f.toObject();
            auto id = o["id"].toInt();
            auto label = QString("%1 · %2").arg(id).arg(Promotion::familyName(o));
            families_->addItem(label, id);
        }
        families_->setCurrentIndex(-1);
        if (hasSource) {
            const int assignedFamily = p.families["assignments"].toArray()[sourceId_].toInt();
            bool manualAllowed = false;
            for (const auto &v : p.families["families"].toArray()) {
                const auto obj = v.toObject();
                if (obj["id"].toInt() == assignedFamily) {
                    const int behavior = obj["behavior"].toInt();
                    manualAllowed = assignedFamily > 0 && (behavior == 1 || behavior == 2 || behavior == 5);
                    break;
                }
            }
            const auto routes = p.automatic.routes(sourceId_);
            QVector<QPair<QString, int>> autoTabs;
            for (const auto &route : routes) {
                const QString from = route.source > 0 && route.source < project_->records(Table::Classes).size()
                    ? QString("From %1 · %2").arg(project_->record(Table::Classes, route.source).name.simplified(), route.label)
                    : route.label;
                autoTabs << qMakePair(from, route.id);
            }
            // The male/female Zombie rows have the same retail display name.
            // Distinguish any repeated labels without assigning new semantics.
            for (int a = 0; a < autoTabs.size(); ++a)
                for (int b = a + 1; b < autoTabs.size(); ++b)
                    if (autoTabs[a].first == autoTabs[b].first) {
                        autoTabs[a].first += QString(" · class %1").arg(routes[a].source);
                        autoTabs[b].first += QString(" · class %1").arg(routes[b].source);
                    }
            {
                QSignalBlocker blockTabs(requirementTabs_);
                if (manualAllowed) {
                    const int idx = requirementTabs_->addTab("Manual class change");
                    requirementTabs_->setTabData(idx, -1);
                }
                for (const auto &tab : autoTabs) {
                    const int idx = requirementTabs_->addTab(tab.first);
                    requirementTabs_->setTabData(idx, tab.second);
                }
                if (!manualAllowed) {
                    const int idx = requirementTabs_->addTab("Manual class change");
                    requirementTabs_->setTabData(idx, -1);
                }
                int activeTab = -1;
                for (int i = 0; i < requirementTabs_->count(); ++i)
                    if (requirementTabs_->tabData(i).toInt() == selectedRoute_) {
                        activeTab = i;
                        break;
                    }
                if (activeTab < 0) {
                    activeTab = 0;
                    selectedRoute_ = requirementTabs_->tabData(0).toInt();
                }
                requirementTabs_->setCurrentIndex(activeTab);
            }
            requirementTabs_->setVisible(requirementTabs_->count() > 1);
            families_->setCurrentIndex(families_->findData(assignedFamily));
            for (int n = 0; n < gates_.size(); ++n) {
                const bool supported = selectedRoute_ < 0 || p.automatic.supports(selectedRoute_, n);
                requirementsForm_->setRowVisible(gates_[n], supported);
                gates_[n]->setEnabled(editable && supported);
                if (supported) gates_[n]->setValue(selectedRoute_ < 0
                    ? u8(p.gates, sourceId_ * 8 + n) : p.automatic.value(selectedRoute_, n));
            }
            requirementHint_->setText(selectedRoute_ < 0
                ? (autoTabs.isEmpty()
                    ? "Manual Change Class menu requirements. Equipment, story, and character compatibility checks still apply."
                    : "Manual Change Class menu requirements (separate from the automatic transformation tab beside this).")
                : selectedRoute_ < 16
                    ? "Automatic battle evolution requirements (uses battle stats after combat). Source class, element, equipment, and other evolution conditions still apply."
                : selectedRoute_ < AutomaticPromotion::angelRoute
                    ? "Automatic in-battle transformation requirements (uses base Strength and Vitality). The triggering attack, equipment, and normal-battle checks still apply."
                : selectedRoute_ == 22
                    ? "Automatic after-mission Zombie transformation: no minimum stats are checked. Eligible fallen characters use the game's Zombie chance and Mastaba's Barrier protection."
                : p.automatic.supports(selectedRoute_, 2)
                    ? "Automatic after-mission Angel Knight transformation (uses base stats of an eligible fallen woman). Spare equipment and the Luck roll still apply."
                    : "This ROM's Angel Knight requirement code is not recognized; it is preserved unchanged.");
            const int mask=u8(p.masks,sourceId_);
            mask_->clear();
            for (int value : {0,1,2,3,4,8,16,32,64,128}) mask_->addItem(compatibilityName(value),value);
            if(mask_->findData(mask)<0)mask_->addItem(compatibilityName(mask),mask);
            mask_->addItem("Custom combination…",-1);
            mask_->setCurrentIndex(mask_->findData(mask));
            equipmentSets_->setChecked((u8(p.flags, sourceId_) & 0x80) != 0);
        }
    }
    if (hasSource && selectedRoute_ >= 0)
        notice_->setText("Class requirements for the selected transformation.");
    const int family = families_->currentData().toInt();
    if (familyNoneNotice_) {
        const bool showNoneNotice = hasSource && family == 0;
        familyNoneNotice_->setVisible(showNoneNotice);
        if (showNoneNotice) {
            if (sourceId_ == 38 || sourceId_ == 43) {
                familyNoneNotice_->setText(
                    "This special class has no family of its own, yet still appears as a promotion "
                    "target for families using Lich or Vampire rules.");
            } else {
                familyNoneNotice_->setText(
                    "Classes with Class family None cannot be manually promoted into and do not use "
                    "Buy Equipment Set unless re-enabled. Character compatibility only filters which "
                    "List Classes tab displays this class.");
            }
        }
    }
    if (redirected) {
        const auto name = project_->record(Table::Classes, sourceId_).name.simplified();
        QString familyName;
        for (const auto &value : project_->promotion()->families["families"].toArray())
            if (value.toObject()["id"].toInt() == family)
                familyName = Promotion::familyName(value.toObject());
        notice_->setText(QString("Uses %1's class-change options — family: %2.\n"
            "Shown for a character starting in this class. After changing class, their current class determines the menu. "
            "Open %1 below to edit these shared settings.").arg(name, familyName));
        goToSource_->setText(QString("Go to %1 requirements").arg(name));
    } else if (hasSource && ownEntry_ && defaultSource != id_) {
        // A referenced current-class row can itself be a named identity. Open
        // that exact row rather than following a second, incorrect alias hop.
        notice_->setText("Editing this class's own promotion entry, as referenced by the previous class. "
                         "Its default character setup can use different class-change options.");
        goToSource_->setText("Show default class-change options");
    }
    try {
        project_->loadCategoryIcons();
    } catch (const std::exception &) {
    }
    familyIcon_->clear();
    familyIcon_->addItem("Use existing categories", 0);
    if (project_->categoryIcons())
        for (int icon : project_->categoryIcons()->iconIds())
            familyIcon_->addItem(QPixmap::fromImage(project_->categoryIcons()->image(icon).scaled(
                                     28, 28, Qt::IgnoreAspectRatio, Qt::FastTransformation)),
                                 project_->categoryIcons()->label(icon), icon);
    const int selectedIcon =
        project_->categoryIcons() ? project_->categoryIcons()->familyIcon(family) : 0;
    familyIcon_->setCurrentIndex(familyIcon_->findData(selectedIcon));
    familyIconPreview_->setPixmap(
        selectedIcon
            ? QPixmap::fromImage(project_->categoryIcons()
                                     ->image(selectedIcon)
                                     .scaled(42, 42, Qt::IgnoreAspectRatio, Qt::FastTransformation))
            : QPixmap{});
    familyIcon_->setEnabled(editable && family > 0 && project_->categoryIcons().has_value());
    findChild<QPushButton *>("createFamilyIcon")->setEnabled(familyIcon_->isEnabled());
    findChild<QPushButton *>("editFamilyIcon")->setEnabled(editable && project_->categoryIcons().has_value());
    linksTitle_->setText(QString("Link %1 to other families — shares manual class-change destinations. The current family is omitted.").arg(families_->currentText()));
    links_->setEnabled(editable && family != 0);
    findChild<QPushButton *>("applyFamilyLinks")->setEnabled(editable && family != 0);
    if (hasSource) {
        const auto &p = *project_->promotion();
        const auto selectedLinks = p.linkedFamilies(family);
        const auto assignments = p.families["assignments"].toArray();
        for (const auto &value : p.families["families"].toArray()) {
            const auto f = value.toObject();
            const int id = f["id"].toInt();
            if (!id || id == family)
                continue;
            QStringList examples;
            for (int cl = 1; cl < assignments.size() && examples.size() < 3; ++cl)
                if (assignments[cl] == id)
                    examples
                        << QString(project_->record(Table::Classes, cl).name).replace('\n', ' ');
            auto row =
                new QListWidgetItem(QString("%1 · %2%3")
                                        .arg(id)
                                        .arg(Promotion::familyName(f),
                                             examples.isEmpty() ? "" : " — " + examples.join(", ")),
                                    links_);
            row->setData(Qt::UserRole, id);
            row->setCheckState(selectedLinks.contains(id) ? Qt::Checked : Qt::Unchecked);
        }
    }
    refreshing_ = false;
}
void PromotionEditor::edit(const QString &label,
                           const std::function<void(Promotion &)> &operation) {
    if (refreshing_ || !project_->promotion() || id_ < 1 || sourceId_ != id_ ||
        id_ >= project_->promotion()->classCount())
        return;
    try {
        auto before = project_->promotion()->json();
        auto candidate = *project_->promotion();
        operation(candidate);
        auto after = candidate.json();
        if (before != after) {
            QPointer<PromotionEditor> self(this);
            undo_->push(new PromotionCommand(project_, label, before, after, [self] {
                if (self) {
                    self->refresh();
                    self->changed_();
                }
            }));
        }
    } catch (const std::exception &e) {
        setNotice(notice_, NoticeSeverity::Error, QString::fromUtf8(e.what()));
    }
}
} // namespace lordly
