#include "app/class_setup.h"
#include "engine/squad_members.h"
#include <QGroupBox>
#include <QJsonArray>
#include <QLabel>
#include <QPushButton>
#include <QSet>
#include <QVBoxLayout>
namespace lordly {
QStringList unreachableClassDefaultEquipment(Project *project, int classId) {
    if (!project || project->rom().revision() != 0 || classId < 1 ||
        classId >= project->records(Table::Classes).size() ||
        project->contentDeleted("classes", classId))
        return {};
    const auto classes = project->classData();
    int current = classId;
    try {
        current = classes.initialCurrentClass(classId);
    } catch (const Error &) {
        return {};
    }
    try {
        project->loadPromotion();
    } catch (const std::exception &) {
        return {};
    }
    if (!project->promotion())
        return {};
    const auto &promo = *project->promotion();
    const int promoClass = classes.defaultPromotionClass(classId);
    const int family = (promoClass > 0 && promoClass < promo.classCount())
                           ? promo.families["assignments"].toArray()[promoClass].toInt()
                           : 0;
    const auto autoRoutes = promo.automatic.routes(classId);
    // Only warn for classes the player can actually promote or auto-evolve into.
    if (family <= 0 && autoRoutes.isEmpty())
        return {};
    QVector<int> remaining;
    const int itemCount = int(project->records(Table::Items).size());
    for (int slot = 0; slot < 4; ++slot) {
        const int item = classes.defaultEquipment(classId, current, slot);
        if (item > 0 && item < itemCount && !remaining.contains(item))
            remaining << item;
    }
    if (remaining.isEmpty())
        return {};
    auto markObtainable = [&](int itemId) {
        if (itemId > 0)
            remaining.removeAll(itemId);
    };
    // 1. Fast path: items sold in any non-deleted shop cover the vast majority of classes.
    try {
        project->loadShops();
        if (project->shops()) {
            for (int shop = 1; shop < project->shops()->size() && !remaining.isEmpty(); ++shop) {
                if (project->contentDeleted("shops", shop))
                    continue;
                for (int item : project->shops()->stock(shop).equipment)
                    markObtainable(item);
            }
        }
    } catch (const std::exception &) {
    }
    if (remaining.isEmpty())
        return {};
    // 2. Items inherited from automatic-evolution source classes' default equipment.
    for (const auto &route : autoRoutes) {
        if (route.source < 1 || route.source >= project->records(Table::Classes).size())
            continue;
        try {
            const int srcCurrent = classes.initialCurrentClass(route.source);
            for (int slot = 0; slot < 4; ++slot)
                markObtainable(classes.defaultEquipment(route.source, srcCurrent, slot));
        } catch (const Error &) {
        }
    }
    if (remaining.isEmpty())
        return {};
    // 3. Buried treasures across scenarios.
    try {
        project->loadWorld();
        if (project->world()) {
            for (int key = 1; key < ScenarioResources::keyCount && !remaining.isEmpty(); ++key) {
                if (!ScenarioResources::hasScenario(project->rom(), key))
                    continue;
                const auto &data = project->world()->scenario(key).treasures;
                for (int row = 0; row < ScenarioWorld::treasureCount(data); ++row) {
                    const auto rec = ScenarioWorld::treasureRecord(data, row);
                    if (u8(rec, 3) == 1)
                        markObtainable(u16(rec, 4));
                }
            }
        }
    } catch (const std::exception &) {
    }
    if (remaining.isEmpty())
        return {};
    // 4. Scenario enemy squad defeat drops.
    try {
        project->loadScenarios();
        if (project->scenarios()) {
            for (const auto &scenario : project->scenarios()->entries()) {
                for (int squad = 0; squad < scenario.squads.size() && !remaining.isEmpty(); ++squad) {
                    const auto &dep = scenario.layout.deployments[squad];
                    if (u8(dep, 10) != 0)
                        markObtainable(u16(dep, 11));
                }
            }
        }
    } catch (const std::exception &) {
    }
    if (remaining.isEmpty())
        return {};
    // 5. Neutral encounter creature and custom squad rewards.
    try {
        project->loadEncounters();
        if (project->encounters()) {
            for (int cls = 0; cls < CreatureRewards::count && !remaining.isEmpty(); ++cls) {
                const auto &row = project->encounters()->rewards().row(cls);
                for (int slot = 0; slot < 3; ++slot)
                    if (row.weights[slot] && (row.outcomes[slot] & 0x8000))
                        markObtainable(row.outcomes[slot] & 0x7fff);
            }
            for (const auto &squad : project->encounters()->customSquads().profiles()) {
                for (int slot = 0; slot < 3; ++slot)
                    if (squad.rewards.weights[slot] && (squad.rewards.outcomes[slot] & 0x8000))
                        markObtainable(squad.rewards.outcomes[slot] & 0x7fff);
            }
        }
    } catch (const std::exception &) {
    }
    QStringList names;
    for (int itemId : remaining)
        names << QString("%1 (ID %2)").arg(project->record(Table::Items, itemId).name.simplified()).arg(itemId);
    return names;
}
ClassSetup::ClassSetup(Project *project, std::function<void(const EditLocation &)> navigate, QWidget *parent)
    : QWidget(parent), project_(project) {
    setObjectName("classSetup");
    auto layout = new QVBoxLayout(this);
    layout->setSizeConstraint(QLayout::SetMinimumSize);
    title_ = new QLabel; title_->setWordWrap(true); layout->addWidget(title_);
    portrait_ = new QLabel; portrait_->setObjectName("classSetupPortrait"); layout->addWidget(portrait_);
    auto card = [&](const QString &title, const QString &group, QLabel *&summary) {
        auto box = new QGroupBox(title); auto body = new QVBoxLayout(box);
        body->setSizeConstraint(QLayout::SetMinimumSize);
        box->setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Minimum);
        summary = new QLabel; summary->setWordWrap(true); summary->setTextFormat(Qt::PlainText);
        summary->setObjectName("classSetup" + group + "Summary");
        summary->setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Minimum); body->addWidget(summary);
        auto edit = new QPushButton("Edit " + title.toLower());
        edit->setObjectName("classSetup" + group); body->addWidget(edit);
        connect(edit, &QPushButton::clicked, this, [this, navigate, group] {
            if (id_ >= 0) navigate({"classes", id_, -1, "section:" + group});
        });
        layout->addWidget(box);
    };
    card("Stats", "Stats", stats_);
    card("Starting equipment", "Equipment", equipment_);
    card("Combat actions", "Attacks", actions_);
    card("Family and class change", "Promotion", family_);
    family_->setObjectName("classSetupFamily");
    auto art = new QGroupBox("Artwork and animation"); auto artLayout = new QVBoxLayout(art);
    artLayout->setSizeConstraint(QLayout::SetMinimumSize);
    art->setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Minimum);
    const QVector<QPair<QString, QString>> parts{{"Portraits", "portrait"}, {"Army sprites", "armyClass"}, {"Combat animations", "combatAnimation"}};
    for (const auto &part : parts) {
        auto button = new QPushButton(part.first); button->setObjectName("classSetup_" + part.second);
        artLayout->addWidget(button);
        connect(button, &QPushButton::clicked, this, [this, navigate, kind=part.second] {
            if (id_ >= 0) navigate({kind, id_});
        });
    }
    layout->addWidget(art);
    checklist_ = new QLabel; checklist_->setObjectName("classSetupChecklist"); checklist_->setWordWrap(true);
    checklist_->setTextFormat(Qt::PlainText); layout->addWidget(checklist_); layout->addStretch();
    selectClass(-1);
}
void ClassSetup::selectClass(int id) {
    id_ = id;
    setEnabled(id >= 0 && id < project_->records(Table::Classes).size());
    if (id < 0 || id >= project_->records(Table::Classes).size()) { title_->setText("Select a class to review its setup."); return; }
    title_->setText(QString("<b>%1 · %2</b>").arg(id).arg(project_->record(Table::Classes, id).name.simplified().toHtmlEscaped()));
    QStringList stats, equipment, actions, needs;
    const auto classes=project_->classData();
    int current;
    try { current=classes.initialCurrentClass(id); }
    catch(const Error &e) {
        stats_->clear();equipment_->clear();actions_->clear();family_->clear();portrait_->clear();
        checklist_->setText(QString::fromUtf8(e.what()));return;
    }
    int activeActions = 0, equipped = 0;
    bool hasHighAttackCount = false;
    for (int n = 0; n < fields(Table::Classes).size(); ++n) {
        const auto &f = fields(Table::Classes)[n];
        const auto value = project_->value(Table::Classes, id, n);
        if (f.group == "Stats") stats << f.label + ": " + QString::number(value);
        if (f.key.startsWith("equipment")) {
            const int item=classes.defaultEquipment(id,current,(f.offset-46)/2);
            const auto name = project_->catalog()[f.choices].toObject()[QString::number(item)].toString(QString::number(item));
            equipment << f.label + ": " + (item ? name : "None"); equipped += item != 0;
        }
        if (f.key.startsWith("attack") && !f.key.startsWith("attackCount")) {
            const int row=(f.offset-55)/2;
            const int action=classes.attack(id,current,row), count=classes.attackCount(id,current,row);
            const auto name = project_->catalog()[f.choices].toObject()[QString::number(action)].toString(QString("Action %1").arg(action));
            actions << QString("%1: %2 × %3%4").arg(f.label, action ? name : "None").arg(count).arg(value == 255 || project_->value(Table::Classes,id,n+1)==255 ? " (inherited)" : "");
            activeActions += action != 0 && count != 0;
            if (count >= 4 && count != 255)
                hasHighAttackCount = true;
        }
    }
    stats_->setText(stats.join(" · ")); equipment_->setText(equipment.join('\n')); actions_->setText(actions.join('\n'));
    try {
        project_->loadPromotion();
        const auto &p = *project_->promotion();
        const int source = project_->hasClassData() ? project_->classData().defaultPromotionClass(id) : id;
        if (source > 0 && source < p.classCount()) {
            const int family = p.families["assignments"].toArray()[source].toInt();
            QString name = "None";
            for (const auto &f : p.families["families"].toArray())
                if (f.toObject()["id"].toInt() == family) name = Promotion::familyName(f.toObject());
            family_->setText(source == id
                ? "Class family: " + name + "\nCharacter compatibility and promotion requirements are edited separately here."
                : QString("Default class-change family: %1\nUses %2's class-change options. Open Promotion to view the shared requirements.")
                    .arg(name, project_->record(Table::Classes, source).name.simplified()));
            if (!family) needs << "No class family assigned";
        } else {
            family_->setText("No manual class-change entry for this class's default current class.");
            needs << "No manual class-change entry";
        }
    } catch (const std::exception &e) { family_->setText(QString::fromUtf8(e.what())); }
    try {
        project_->loadAvatarArtwork();
        portrait_->setPixmap(QPixmap::fromImage(project_->avatarArtwork()->image(project_->classData(), id, 0).scaled(96,96,Qt::KeepAspectRatio,Qt::FastTransformation)));
    } catch (const std::exception &) { portrait_->setText("Portrait preview unavailable"); }
    if (!activeActions) needs << "No active combat actions";
    if (!equipped) needs << "No starting equipment";
    const auto unreachable = unreachableClassDefaultEquipment(project_, id);
    if (!unreachable.isEmpty())
        needs << QString("Default equipment not found in shops, treasures, drops, or encounter rewards: %1 "
                         "(verify obtainable or granted by a story event)")
                     .arg(unreachable.join(", "));
    if (hasHighAttackCount && (!project_->tools() || !project_->tools()->highAttack().enabled()))
        needs << "Attack count >= 4 without High Attack enabled (enable in Rules and Balance -> Display and options)";
    checklist_->setText(needs.isEmpty() ? "Family, equipment and combat actions are assigned. Review their values and artwork before testing."
                                     : "Setup to review:\n• " + needs.join("\n• ") + "\nThese choices may be intentional.");
}
}
