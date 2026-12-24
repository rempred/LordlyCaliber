#include "app/bugfix_editor.h"
#include "app/content_refresh.h"
#include "app/notice_banner.h"
#include "app/view_position.h"
#include "engine/bugfix_pack.h"
#include <QCheckBox>
#include <QFrame>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QScrollArea>
#include <QSignalBlocker>
#include <QToolButton>
#include <QVBoxLayout>
#include <algorithm>

namespace lordly {
namespace {

class BugfixSetCommand final : public GameRuleUndoCommand {
  public:
    BugfixSetCommand(Project *project, const QString &label, QSet<QString> next,
                     std::function<void()> afterApply)
        : GameRuleUndoCommand(label), project_(project),
          beforeTools_(project->tools()->json()), afterTools_(beforeTools_),
          afterApply_(std::move(afterApply)) {
        const bool hadFix33 =
            project->tools()->bugfixes().isEnabled("fix_leader_affinity_fallthrough_and_petrify");
        const bool hasFix33 = next.contains("fix_leader_affinity_fallthrough_and_petrify");
        QStringList sorted = next.values();
        std::sort(sorted.begin(), sorted.end());
        QJsonArray arr;
        for (const auto &id : sorted)
            arr.append(id);
        afterTools_["bugfixes"] = arr;
        // Keep a custom leader-affinity table consistent with Bugfix 3.3 regardless of the
        // order in which the user edited Leader Affinity vs. checked the bugfix. Untouched
        // vanilla tamer rows track the toggle; user-customized rows are never overwritten.
        if (hadFix33 != hasFix33) {
            auto affinity = project->tools()->leaderAffinity();
            if ((affinity.modified() || affinity.extended()) &&
                affinity.syncUntouchedFallthroughBaseline(hasFix33)) {
                afterTools_["leaderAffinity"] = affinity.json();
            }
        }
    }

    void undo() override { apply(beforeTools_); }
    void redo() override { apply(afterTools_); }

  private:
    void apply(const QJsonObject &settings) {
        project_->setTools(settings);
        if (afterApply_)
            afterApply_();
    }

    Project *project_;
    QJsonObject beforeTools_;
    QJsonObject afterTools_;
    std::function<void()> afterApply_;
};

struct TierMeta {
    int tier;
    const char *title;
    const char *description;
    bool alwaysExpanded;
};

constexpr TierMeta kTierMetas[] = {
    {1, "Tier 1: Core Crashes, Softlocks, Memory Safety and Exploits",
     "Fixes hard freezes, crashes, out-of-bounds memory access, save/roster corruption, and "
     "infinite Goth or item duplication exploits while preserving intended vanilla balance.",
     false},
    {2, "Tier 2: Combat, AI and Stage Gameplay Correctness",
     "Fixes verified combat math, status effect, pathfinding, legion, camping, and stage rule "
     "bugs with low to moderate gameplay impact.",
     false},
    {3, "Tier 3: Balance-Altering Fixes (Individual Opt-In)",
     "Each fix below corrects a verified vanilla bug that materially changes difficulty, healing "
     "output, boss strength, or established strategies. Enable individually as desired.",
     true},
    {4, "Tier 4: UI, Stat Previews, Audio and Visual Polish",
     "Fixes misleading stat previews, menu glitches, boss music loops, summon sound effects, and "
     "visual bugs with zero gameplay balance impact.",
     false},
    {5, "Tier 5: Mod-Authoring and Latent Engine Safeguards",
     "Fixes real bugs that are dormant or rare in unmodded retail play but protect custom classes, "
     "custom items, expanded events, and ROM hacks.",
     false},
};

} // namespace

BugfixEditor::BugfixEditor(Project *project, QUndoStack *undo, std::function<void()> changed,
                           QWidget *parent)
    : QWidget(parent), project_(project), undo_(undo), changed_(std::move(changed)) {
    setObjectName("bugfixEditor");
    auto *outer = new QVBoxLayout(this);
    outer->setContentsMargins(0, 0, 0, 0);

    scroll_ = new QScrollArea;
    scroll_->setWidgetResizable(true);
    scroll_->setFrameShape(QFrame::NoFrame);
    auto *content = new QWidget;
    scroll_->setWidget(content);
    outer->addWidget(scroll_);

    auto *layout = new QVBoxLayout(content);
    layout->setSpacing(10);

    auto *intro = new QLabel(
        "All vanilla bugfixes start disabled so untouched US Rev 0 exports remain byte-identical "
        "to retail. Choose a preset or customize individual fixes below.");
    intro->setWordWrap(true);
    layout->addWidget(intro);

    notice_ = new QLabel;
    notice_->setObjectName("bugfixNotice");
    notice_->setWordWrap(true);
    notice_->hide();
    layout->addWidget(notice_);

    auto *topRow = new QHBoxLayout;
    coreBtn_ = new QPushButton("Core Fixes (Tier 1)");
    coreBtn_->setObjectName("bugfixPresetCore");
    recommendedBtn_ = new QPushButton("Recommended (Tiers 1, 2, 4, 5)");
    recommendedBtn_->setObjectName("bugfixPresetRecommended");
    resetBtn_ = new QPushButton("Reset All to Retail");
    resetBtn_->setObjectName("bugfixPresetReset");
    restoreBtn_ = new QPushButton("Restore Loaded");
    restoreBtn_->setObjectName("bugfixRestoreLoaded");
    topRow->addWidget(coreBtn_);
    topRow->addWidget(recommendedBtn_);
    topRow->addWidget(resetBtn_);
    topRow->addWidget(restoreBtn_);
    topRow->addStretch();
    layout->addLayout(topRow);

    auto *filterRow = new QHBoxLayout;
    search_ = new QLineEdit;
    search_->setObjectName("bugfixSearch");
    search_->setPlaceholderText("Filter bugfixes by number, title, system, or description...");
    search_->setClearButtonEnabled(true);
    summary_ = new QLabel;
    summary_->setObjectName("bugfixSummary");
    filterRow->addWidget(search_, 1);
    filterRow->addWidget(summary_);
    layout->addLayout(filterRow);

    const auto &defs = BugfixPack::catalog();
    for (const auto &meta : kTierMetas) {
        TierSection sec;
        sec.tier = meta.tier;
        sec.userExpanded = meta.alwaysExpanded;

        auto *group = new QGroupBox(QString::fromUtf8(meta.title));
        group->setObjectName(QString("bugfixTier%1Box").arg(meta.tier));
        sec.box = group;
        auto *gl = new QVBoxLayout(group);
        gl->setSpacing(6);

        auto *headerRow = new QHBoxLayout;
        if (!meta.alwaysExpanded) {
            sec.master = new QCheckBox(QString("Enable all Tier %1 fixes").arg(meta.tier));
            sec.master->setObjectName(QString("bugfixTier%1Master").arg(meta.tier));
            sec.master->setTristate(true);
            headerRow->addWidget(sec.master);
        }
        sec.countLabel = new QLabel;
        sec.countLabel->setObjectName(QString("bugfixTier%1Count").arg(meta.tier));
        headerRow->addWidget(sec.countLabel);
        headerRow->addStretch();

        if (!meta.alwaysExpanded) {
            sec.expandButton = new QToolButton;
            sec.expandButton->setObjectName(QString("bugfixTier%1Expand").arg(meta.tier));
            sec.expandButton->setCheckable(true);
            sec.expandButton->setChecked(false);
            sec.expandButton->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);
            sec.expandButton->setArrowType(Qt::RightArrow);
            sec.expandButton->setText("Customize individual fixes...");
            headerRow->addWidget(sec.expandButton);
        }
        gl->addLayout(headerRow);

        auto *desc = new QLabel(QString::fromUtf8(meta.description));
        desc->setWordWrap(true);
        gl->addWidget(desc);

        sec.listContainer = new QWidget(group);
        auto *listLayout = new QVBoxLayout(sec.listContainer);
        listLayout->setContentsMargins(meta.alwaysExpanded ? 4 : 16, 4, 4, 4);
        listLayout->setSpacing(6);

        QString lastSubgroup;
        for (const auto &d : defs) {
            if (d.tier != meta.tier)
                continue;
            if (!d.subgroup.isEmpty() && d.subgroup != lastSubgroup) {
                lastSubgroup = d.subgroup;
                auto *sub = new QLabel(QString("<b>%1</b>").arg(d.subgroup.toHtmlEscaped()));
                sub->setContentsMargins(0, 4, 0, 2);
                listLayout->addWidget(sub);
                sec.subgroupHeaders.insert(d.subgroup, sub);
            }

            auto *rowWidget = new QWidget;
            auto *rowLayout = new QVBoxLayout(rowWidget);
            rowLayout->setContentsMargins(0, 2, 0, 4);
            rowLayout->setSpacing(2);

            const QString cbLabel = QString("[%1] %2").arg(d.catalogNumber, d.title).replace('&', "&&");
            auto *cb = new QCheckBox(cbLabel);
            cb->setObjectName("bugfix_" + d.id);
            rowLayout->addWidget(cb);

            if (!d.summary.isEmpty()) {
                auto *sum = new QLabel(d.summary);
                sum->setWordWrap(true);
                sum->setContentsMargins(22, 0, 0, 0);
                rowLayout->addWidget(sum);
            }
            if (!d.balanceWarning.isEmpty()) {
                auto *warn = new QLabel(rowWidget);
                warn->setWordWrap(true);
                warn->setContentsMargins(22, 2, 0, 2);
                rowLayout->addWidget(warn);
                setNotice(warn, NoticeSeverity::Warning, "Balance note: " + d.balanceWarning);
            }

            listLayout->addWidget(rowWidget);

            const QString id = d.id;
            const QString title = d.title;
            connect(cb, &QCheckBox::toggled, this, [this, id, title](bool on) {
                if (!project_->tools()->bugfixes().available())
                    return;
                auto next = project_->tools()->bugfixes().enabled();
                if (on)
                    next.insert(id);
                else
                    next.remove(id);
                if (next != project_->tools()->bugfixes().enabled())
                    pushSet((on ? "Enable bugfix: " : "Disable bugfix: ") + title, next);
            });

            ItemRow row;
            row.id = d.id;
            row.tier = d.tier;
            row.searchHaystack =
                (d.catalogNumber + ' ' + d.id + ' ' + d.subgroup + ' ' + d.title + ' ' +
                 d.summary + ' ' + d.balanceWarning + ' ' + d.scopes.join(' '))
                    .toLower();
            row.container = rowWidget;
            row.checkbox = cb;
            rows_.append(std::move(row));
        }

        gl->addWidget(sec.listContainer);
        sec.listContainer->setVisible(meta.alwaysExpanded);
        layout->addWidget(group);

        const int tierNum = meta.tier;
        if (sec.master) {
            connect(sec.master, &QCheckBox::clicked, this, [this, tierNum](bool) {
                if (!project_->tools()->bugfixes().available())
                    return;
                const auto tierSet = BugfixPack::tierIds(tierNum);
                auto next = project_->tools()->bugfixes().enabled();
                bool allEnabled = true;
                for (const auto &id : tierSet)
                    if (!next.contains(id))
                        allEnabled = false;
                if (allEnabled) {
                    for (const auto &id : tierSet)
                        next.remove(id);
                    pushSet(QString("Disable all Tier %1 bugfixes").arg(tierNum), next);
                } else {
                    for (const auto &id : tierSet)
                        next.insert(id);
                    pushSet(QString("Enable all Tier %1 bugfixes").arg(tierNum), next);
                }
            });
        }
        if (sec.expandButton) {
            connect(sec.expandButton, &QToolButton::toggled, this, [this, tierNum](bool open) {
                auto &s = tiers_[tierNum];
                s.userExpanded = open;
                s.expandButton->setArrowType(open ? Qt::DownArrow : Qt::RightArrow);
                s.listContainer->setVisible(open || !search_->text().trimmed().isEmpty());
            });
        }
        tiers_.insert(meta.tier, std::move(sec));
    }

    layout->addStretch();

    connect(coreBtn_, &QPushButton::clicked, this, [this] {
        pushSet("Apply Core Fixes (Tier 1) preset", BugfixPack::corePresetIds());
    });
    connect(recommendedBtn_, &QPushButton::clicked, this, [this] {
        pushSet("Apply Recommended bugfix preset", BugfixPack::recommendedPresetIds());
    });
    connect(resetBtn_, &QPushButton::clicked, this, [this] {
        pushSet("Reset all bugfixes to retail", {});
    });
    connect(restoreBtn_, &QPushButton::clicked, this, [this] {
        pushSet("Restore loaded bugfixes", project_->tools()->bugfixes().loaded());
    });
    connect(search_, &QLineEdit::textChanged, this, [this] { applyFilter(); });

    refresh();
}

void BugfixEditor::pushSet(const QString &label, const QSet<QString> &next) {
    if (!project_->tools()->bugfixes().available() ||
        next == project_->tools()->bugfixes().enabled())
        return;
    undo_->push(new BugfixSetCommand(project_, label, next, [this] {
        refresh();
        if (changed_)
            changed_();
    }));
}

void BugfixEditor::applyFilter() {
    const QString query = search_->text().trimmed().toLower();
    QMap<int, int> visibleByTier;
    QMap<int, QSet<QString>> visibleSubgroups;

    for (const auto &row : std::as_const(rows_)) {
        const bool match = query.isEmpty() || row.searchHaystack.contains(query);
        row.container->setVisible(match);
        if (match) {
            visibleByTier[row.tier] += 1;
            if (const auto *def = BugfixPack::find(row.id))
                visibleSubgroups[row.tier].insert(def->subgroup);
        }
    }

    for (auto it = tiers_.begin(); it != tiers_.end(); ++it) {
        const int t = it.key();
        auto &sec = it.value();
        const int vis = visibleByTier.value(t, 0);
        sec.box->setVisible(query.isEmpty() || vis > 0);
        for (auto sit = sec.subgroupHeaders.begin(); sit != sec.subgroupHeaders.end(); ++sit)
            sit.value()->setVisible(query.isEmpty() || visibleSubgroups[t].contains(sit.key()));
        if (sec.expandButton) {
            const bool showList = !query.isEmpty() ? (vis > 0) : sec.userExpanded;
            sec.listContainer->setVisible(showList);
        }
    }
}

void BugfixEditor::refresh() {
    const ViewPosition keepView(this);
    const auto &pack = project_->tools()->bugfixes();
    const bool avail = pack.available();
    const auto &enabled = pack.enabled();

    if (avail) {
        clearNotice(notice_);
        notice_->hide();
    } else {
        setNotice(notice_, NoticeSeverity::Warning, pack.unavailableReason());
    }

    coreBtn_->setEnabled(avail);
    recommendedBtn_->setEnabled(avail);
    resetBtn_->setEnabled(avail && pack.anyEnabled());
    restoreBtn_->setEnabled(avail && pack.modified());

    const int totalCatalog = int(BugfixPack::catalog().size());
    int enabledBugs = 0;
    QMap<int, int> enabledByTier, totalByTier;
    for (const auto &d : BugfixPack::catalog()) {
        totalByTier[d.tier] += 1;
        if (enabled.contains(d.id)) {
            enabledByTier[d.tier] += 1;
            enabledBugs += d.subBugCount;
        }
    }

    summary_->setText(QString("%1 of %2 fixes enabled")
                          .arg(enabled.size())
                          .arg(totalCatalog));

    for (const auto &row : std::as_const(rows_)) {
        const QSignalBlocker b(row.checkbox);
        row.checkbox->setEnabled(avail);
        row.checkbox->setChecked(enabled.contains(row.id));
    }

    for (auto it = tiers_.begin(); it != tiers_.end(); ++it) {
        const int t = it.key();
        auto &sec = it.value();
        const int on = enabledByTier.value(t, 0);
        const int total = totalByTier.value(t, 0);
        sec.countLabel->setText(QString("(%1 / %2 enabled)").arg(on).arg(total));
        if (sec.master) {
            const QSignalBlocker b(sec.master);
            sec.master->setEnabled(avail);
            if (on == 0)
                sec.master->setCheckState(Qt::Unchecked);
            else if (on == total)
                sec.master->setCheckState(Qt::Checked);
            else
                sec.master->setCheckState(Qt::PartiallyChecked);
        }
    }
}

bool BugfixEditor::focusBugfix(const QString &id) {
    if (id.isEmpty())
        return false;
    for (const auto &row : std::as_const(rows_)) {
        if (row.id != id)
            continue;
        if (search_ && !search_->text().trimmed().isEmpty() && !row.container->isVisible())
            search_->clear();
        if (tiers_.contains(row.tier)) {
            auto &sec = tiers_[row.tier];
            if (sec.expandButton && !sec.expandButton->isChecked())
                sec.expandButton->setChecked(true);
            if (sec.listContainer)
                sec.listContainer->setVisible(true);
        }
        if (scroll_ && row.container)
            scroll_->ensureWidgetVisible(row.container, 16, 48);
        if (row.checkbox)
            row.checkbox->setFocus(Qt::OtherFocusReason);
        return true;
    }
    return false;
}

} // namespace lordly
