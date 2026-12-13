#include "app/content_refresh.h"
#include "app/main_window.h"
#include "app/attack_caption_editor.h"
#include "app/campaign_editor.h"
#include "app/category_icon_editor.h"
#include "app/combat_animation_editor.h"
#include "app/combat_editor.h"
#include "app/cutscene_editor.h"
#include "app/effect_library_editor.h"
#include "app/movement_types_editor.h"
#include "app/names_text_editor.h"
#include "app/portrait_editor.h"
#include "app/save_editor.h"
#include "app/shop_editor.h"
#include "app/sprite_editor.h"
#include "app/story_flags_editor.h"
#include "app/testing_editor.h"
#include "app/tools_editor.h"
#include "app/scenario_editor.h"
#include "app/scenario_event_editor.h"
#include "app/scenario_map_editor.h"
#include "app/scenario_route_editor.h"
#include "app/scenario_squad_panel.h"
#include "app/text_workspace.h"
#include "app/dialogue_inspector.h"
#include "app/army_editor.h"
#include "app/art_editor.h"
#include "app/attack_editor.h"
#include "engine/event_script.h"
#include <QAction>
#include <QButtonGroup>
#include <QCheckBox>
#include <QDialog>
#include <QDialogButtonBox>
#include <QHBoxLayout>
#include <QKeyEvent>
#include <QLabel>
#include <QMenu>
#include <QMenuBar>
#include <QTabBar>
#include <QScrollArea>
#include "app/project_review_dialog.h"
#include <QComboBox>
#include <QLineEdit>
#include <QJsonArray>
#include <QListWidget>
#include <QStackedWidget>
#include <QTabWidget>
#include <QTableView>
#include <QTableWidget>
#include <QTreeWidget>
#include <QPushButton>
#include <QTimer>
#include <QVBoxLayout>
#include <algorithm>

namespace lordly {
namespace {
template <typename T>
T *findTypedWidget(QWidget *root) {
    if (!root)
        return nullptr;
    for (auto *w : root->findChildren<QWidget *>())
        if (auto *typed = dynamic_cast<T *>(w))
            return typed;
    return nullptr;
}
}
void MainWindow::navigateTo(const EditLocation &location) {
    if (!project_ || loading_) return;
    try {
        if (registry_.find(location.editor)) {
            if (!registry_.open(location))
                throw Error(location.editor == "scene"
                                ? "Unknown scene selector, resourceKey, or authoredId for navigate"
                                : "This workspace is unavailable for the current ROM.");
        } else {
            openDetail(location);
        }
    } catch (const std::exception &e) {
        if (agentSession_)
            throw;
        report(QString::fromUtf8(e.what()));
    }
}
// Record and sub-widget selection stays with the existing inspectors.
void MainWindow::openDetail(const EditLocation &location) {
    auto clear = [this](const QString &name) {
        if (auto search = findChild<QLineEdit *>(name)) search->clear();
    };
    auto list = [this](const QString &name, const QVariant &value) -> QWidget * {
        auto rows = findChild<QListWidget *>(name);
        if (!rows)
            return nullptr;
        for (int i = 0; i < rows->count(); ++i) {
            auto item = rows->item(i);
            if (item->data(Qt::UserRole) == value) {
                item->setHidden(false);
                rows->setCurrentItem(item);
                rows->scrollToItem(item);
                return rows;
            }
        }
        if (agentSession_)
            throw Error("No matching entry in " + name);
        return rows;
    };
    auto combo = [this](const QString &name, const QVariant &value) -> QWidget * {
        auto box = findChild<QComboBox *>(name);
        if (box) {
            const int idx = box->findData(value);
            if (idx >= 0)
                box->setCurrentIndex(idx);
            else if (agentSession_)
                throw Error("No matching option in " + name);
        }
        return box;
    };
    QWidget *destination = nullptr;
    const auto &kind = location.editor;
    if (kind == "agents") {
        if (auto page = findChild<QWidget *>("agentsPage"))
            WorkspaceRegistry::reveal(page);
        else if (auto action = findChild<QAction *>("showAgentsDialog"))
            QTimer::singleShot(0, action, &QAction::trigger);
        return;
    }
    if (kind == "Code patches") {
        if (auto action = findChild<QAction *>("showProjectCodePatches")) action->trigger();
        return;
    }
    int id = location.id;
    if (kind == "classes" || kind == "items" || kind == "consumables") {
        clear(kind + "Search");
        auto table = findChild<QTableView *>(kind + "Table");
        if (table) {
            bool matchedRow = false;
            for (int row = 0; row < table->model()->rowCount(); ++row)
                if (table->model()->index(row, 0).data(Qt::EditRole).toInt() == id) {
                    table->setCurrentIndex(table->model()->index(row, 1));
                    table->scrollTo(table->currentIndex());
                    matchedRow = true;
                    break;
                }
            if (agentSession_ && id >= 0 && !matchedRow)
                throw Error(QString("Unknown %1 ID: %2").arg(kind).arg(id));
            destination = location.key == "promotionEditor" ? findChild<QWidget *>(location.key) : table;
            if (location.key.startsWith("section:")) {
                auto section = findChild<QComboBox *>(kind + "InspectorSection");
                if (section) {
                    section->setCurrentIndex(section->findText(location.key.mid(8)));
                    destination = section;
                }
            }
        }
    } else if (kind == "family") {
        // Open a member of this family; this selects the family without changing assignment.
        project_->loadPromotion();
        const auto assignments = project_->promotion()->families["assignments"].toArray();
        for (int member = 1; member < assignments.size(); ++member)
            if (assignments[member].toInt() == id) { navigateTo({"classes", member, -1, "promotionEditor"}); return; }
        destination = findChild<QWidget *>("promotionEditor");
    } else if (kind == "rule") {
        destination=findChild<QWidget *>("rule_"+location.key);
    } else if (kind == "categoryIcon") {
        destination=list("categoryIcons",id);
    } else if (kind == "training") {
        combo("trainingLocation",id); destination=combo("trainingOpponent",location.child);
    } else if (kind == "shops") {
        combo("shopScope", 1);
        clear("shopSearch"); destination = list("shopList", id);
    } else if (kind == "encounterMap") {
        if(auto scenarios=dynamic_cast<ScenarioEditor *>(findChild<QWidget *>("scenarioEditor")))scenarios->selectScenario(location.child);
        destination = combo("encounterMapKey", location.child);
    } else if (kind == "encounters") {
        const auto keys=project_->encounters()->scenarioKeys(id);
        if(!keys.isEmpty())if(auto scenarios=dynamic_cast<ScenarioEditor *>(findChild<QWidget *>("scenarioEditor")))scenarios->selectScenario(keys.first());
        destination = findChild<QWidget *>("encounterEditor");
    } else if (kind == "encounterReward") {
        clear("rewardSearch"); destination = list("rewardClasses", id);
    } else if (kind == "customEncounter") {
        clear("customSearch"); destination = list("customSquadList", CustomSquads::key(id, location.child));
    } else if (kind == "squad-order-draft") {
        clear("scenarioSearch"); WorkspaceRegistry::reveal(list("scenarioList", id));
        const auto &rows = project_->scenarios()->scenario(id).layout.deployments;
        int squad = -1;
        for (int i = 0; i < rows.size(); ++i) if ((u8(rows[i], 0) & 127) == location.child) squad = i;
        if (auto tabs = findChild<QTabBar *>("scenarioNavigation")) tabs->setCurrentIndex(0);
        for (auto widget : findChildren<QWidget *>())
            if (auto map = dynamic_cast<ScenarioMapEditor *>(widget)) {
                map->openSquadOrders(squad);
                break;
            }
        destination = findChild<QWidget *>(location.key);
        if (!destination)
            destination = findChild<QWidget *>("mapSimpleOrders");
    } else if (kind == "route-draft") {
        clear("scenarioSearch"); WorkspaceRegistry::reveal(list("scenarioList", id));
        if (auto tabs = findChild<QTabBar *>("scenarioNavigation")) tabs->setCurrentIndex(0);
        if (auto squadTabs = findChild<QTabWidget *>("mapSquadTabs")) {
            squadTabs->setCurrentIndex(0);
            squadTabs->setVisible(true);
        }
        for (auto widget : findChildren<QWidget *>()) if (auto routes = dynamic_cast<ScenarioRouteEditor *>(widget)) {
            routes->selectDraft(location.key, location.child); destination = routes; break;
        }
    } else if (kind == "scenario-event-rule") {
        project_->loadSceneEvents();
        project_->loadScenarios();
        int scenario = -1;
        const auto bytes = SceneEvents::retailRow(project_->rom(), id);
        for (int at = 0; at + 5 < bytes.size(); at += 2)
            if (u8(bytes, at) == 0x68 && bytes.mid(at + 2, 4) == QByteArray::fromHex("70e970e7")) {
                scenario = u8(bytes, at + 1);
                break;
            }
        if (scenario < 0 && project_->scenarios()) {
            for (const auto &s : project_->scenarios()->entries())
                if (project_->sceneEvents()->scenarioRows(s.key).contains(id)) {
                    scenario = s.key;
                    break;
                }
        }
        if (scenario >= 0) {
            clear("scenarioSearch");
            WorkspaceRegistry::reveal(list("scenarioList", scenario));
            destination = findChild<QWidget *>("scenarioEvents");
            WorkspaceRegistry::reveal(destination);
            if (auto *se = dynamic_cast<ScenarioEventEditor *>(destination))
                se->selectEventRule(id, location.child, location.key);
        } else {
            for (auto widget : findChildren<QWidget *>())
                if (auto campaign = dynamic_cast<CampaignEditor *>(widget)) {
                    campaign->selectEvent(id, location.child, location.key);
                    destination = findChild<QWidget *>("storylineEvents");
                    break;
                }
        }
    } else if (kind == "scenario-event") {
        project_->loadSceneEvents();
        const auto bytes = SceneEvents::retailRow(project_->rom(), id);
        int scenario = -1;
        for (int at = 0; at + 5 < bytes.size(); at += 2)
            if (u8(bytes, at) == 0x68 && bytes.mid(at + 2, 4) == QByteArray::fromHex("70e970e7")) {
                scenario = u8(bytes, at + 1); break;
            }
        if (scenario >= 0) {
            clear("scenarioSearch"); WorkspaceRegistry::reveal(list("scenarioList", scenario));
            destination = findChild<QWidget *>("scenarioEvents"); WorkspaceRegistry::reveal(destination);
            if (auto *se = dynamic_cast<ScenarioEventEditor *>(destination)) {
                if (location.child >= 0)
                    se->setRawInstructions(true);
                se->selectEventRow(id, location.child);
            } else {
                combo("scenarioEventRow", id);
            }
            auto steps = destination ? destination->findChild<QTreeWidget *>("scenarioEventSteps")
                                     : findChild<QTreeWidget *>("scenarioEventSteps");
            auto selectStepAt = [&](QTreeWidget *tree) {
                if (!tree || location.child < 0)
                    return false;
                for (int h = 0; h < tree->topLevelItemCount(); ++h)
                    for (int n = 0; n < tree->topLevelItem(h)->childCount(); ++n) {
                        auto step = tree->topLevelItem(h)->child(n);
                        if (step->data(0, Qt::UserRole).toInt() == location.child) {
                            tree->topLevelItem(h)->setExpanded(true);
                            tree->setCurrentItem(step);
                            tree->scrollToItem(step);
                            return true;
                        }
                    }
                return false;
            };
            if (steps && location.child >= 0 && !selectStepAt(steps)) {
                if (auto *all = destination ? destination->findChild<QCheckBox *>("scenarioEventAll")
                                            : findChild<QCheckBox *>("scenarioEventAll")) {
                    all->setChecked(true);
                    selectStepAt(steps);
                }
            }
        } else {
            for(auto widget:findChildren<QWidget *>())if(auto campaign=dynamic_cast<CampaignEditor *>(widget)) {
                campaign->selectEvent(id, location.child);destination=findChild<QWidget *>("storylineEvents");break;
            }
        }
    } else if (kind == "scenarios" || kind == "scenarioSettings" || kind == "map" || kind == "town" || kind == "battlefield") {
        int siteRow = -1;
        if (kind == "battlefield") { project_->loadMapEdits(); id = project_->mapEdits()->scenarioForModel(id); }
        if (kind == "town") {
            id = -1;
            project_->loadWorld();
            for (int key = 1; key < ScenarioResources::keyCount && id < 0; ++key)
                for (int row = 0; row < project_->world()->siteCount(key); ++row)
                    if (u16(project_->world()->scenario(key).sites, 1 + row * 4) == location.id) {
                        id = key; siteRow = row; break;
                    }
        }
        clear("scenarioSearch"); destination = list("scenarioList", id);
        if (auto tabs = findChild<QTabBar *>("scenarioNavigation")) tabs->setCurrentIndex(kind == "scenarioSettings" ? 2 : kind == "scenarios" ? 1 : 0);
        if (kind == "scenarioSettings") destination=findChild<QWidget *>("scenarioStartingTime");
        if (kind == "scenarios" && location.child >= 0) {
            if (auto squads = findChild<QListWidget *>("scenarioSquads")) {
                squads->setCurrentRow(location.child); destination = squads;
            }
        }
        if (auto objects = findChild<QListWidget *>("mapObjects"))
            for (int row = 0; row < objects->count(); ++row) {
                const auto item = objects->item(row);
                const int requestedSite = location.key == "site" ? location.child : siteRow;
                const bool site = requestedSite >= 0 && item->data(Qt::UserRole).toInt() == int(MapObject::Site) && item->data(Qt::UserRole + 1).toInt() == requestedSite;
                const bool treasure = location.key == "treasure" && item->data(Qt::UserRole).toInt() == int(MapObject::Treasure) && item->data(Qt::UserRole + 1).toInt() == location.child;
                if (site || treasure) { objects->setCurrentRow(row); destination = objects; break; }
            }
    } else if (kind == "story-branch") {
        combo("storylineNode", id);
        destination = findChild<QWidget *>("storylineRules");
    } else if (kind == "combatAnimation") {
        destination = combo("combatAnimationClass", id);
        if (location.child >= 0) {
            combo("combatAnimationSide", location.child & 1);
            combo("combatAnimationVariant", location.child >> 1);
        }
    } else if (kind == "animation") {
        destination = combo("combatAnimationClass", id);
        if (!destination)
            destination = findChild<QWidget *>("combatAnimationEditor");
    }
    else if (kind == "portrait") {
        clear("portraitSearch"); destination = list("portraitClasses", id);
        if(location.child>=0) if(auto variant=findChild<QComboBox *>("portraitVariant")) variant->setCurrentIndex(location.child);
    }
    else if (kind == "army" || kind == "armyClass") {
        clear("armySearch");
        if (kind == "army") {
            if(auto mode=findChild<QComboBox *>("armyViewMode")) mode->setCurrentIndex(1);
            combo("armyAtlas", id); destination = list("armyModels", location.child);
        } else if(auto editor=findChild<ArmyEditor *>()) {editor->selectClass(id);destination=editor;}
    } else if (kind == "sprites") destination = list("spriteAssets", location.key);
    else if (kind == "combatSprite") {
        clear("combatSearch");
        project_->loadCombatArtwork();
        if (project_->combatArtwork()->bindings().contains(location.key)) {
            const auto &binding = project_->combatArtwork()->binding(location.key);
            combo("combatDescriptor", binding.descriptorKey);
            destination = list("combatMembers", location.key);
            combo("combatChild", location.child);
        }
    }
    else if (kind == "icon") {
        if (auto editor = findChild<ArtEditor *>()) {
            editor->selectIcon(quint16(id));
            destination = editor;
        }
    } else if (kind == "Scenario events") {
        destination = findChild<QWidget *>("scenarioEvents");
        if (!destination)
            destination = findChild<QWidget *>("storylineEvents");
    } else if (location.key == "description") {
        if (agentSession_ && registry_.open({"names"}))
            return;
        editDescription(this, project_.get(), undo_, kind, id, [this] { updateStatus(); });
        return;
    }
    if (!destination) throw Error("This change has no editable record in the current workspace.");
    const auto equipment = location.key.split(':');
    if (equipment.size() == 3 && equipment[0] == "equipment" && (kind == "training" || kind == "customEncounter")) {
        const auto prefix = kind == "training" ? QString("training") : QString("custom");
        const int member = equipment[1].toInt(), slot = equipment[2].toInt();
        auto box = findChild<QComboBox *>(prefix+QString("Equipment_%1_%2").arg(member).arg(slot));
        if (box) {
            if (auto table = findChild<QTableWidget *>(prefix+"Members")) table->setCurrentCell(member, slot+2);
            destination = box;
        }
    }
    WorkspaceRegistry::reveal(destination);
    if (kind == "scenarios" && equipment.size() == 3 && equipment[0] == "equipment") {
        if (auto button = findChild<QPushButton *>("scenarioEditMembers"))
            if (auto panel = dynamic_cast<ScenarioSquadPanel *>(button->parentWidget()))
                panel->editMembers(equipment[1].toInt(), equipment[2].toInt());
    }
    if (location.key == "description" && !agentSession_)
        editDescription(this, project_.get(), undo_, kind,
                        kind == "classes" ? project_->classDescriptionIndex(id) : id,
                        [this] { updateStatus(); });
}

void MainWindow::showUses() {
    if (!project_ || loading_) return;
    EditLocation query;
    for (const auto &kind : {QString("classes"), QString("items"), QString("consumables")}) {
        auto table = findChild<QTableView *>(kind + "Table");
        if (table && table->isVisible() && table->currentIndex().isValid()) {
            query = {kind, table->currentIndex().siblingAtColumn(0).data(Qt::EditRole).toInt()};
            break;
        }
    }
    for (const auto &pair : {qMakePair(QString("shopList"), QString("shops")),
                            qMakePair(QString("spriteAssets"), QString("sprites")),
                            qMakePair(QString("combatMembers"), QString("combatSprite")),
                            qMakePair(QString("portraitClasses"), QString("classes"))}) {
        auto rows = findChild<QListWidget *>(pair.first);
        if (rows && rows->isVisible() && rows->currentItem()) {
            const auto value = rows->currentItem()->data(Qt::UserRole);
            query = {pair.second, value.toInt(), -1, value.toString()}; break;
        }
    }
    if (query.editor.isEmpty()) {
        if (auto classes = findChild<QComboBox *>("combatAnimationClass"); classes && classes->isVisible())
            query = {"classes", classes->currentData().toInt()};
        if (auto icons = findChild<QListWidget *>("artIcons"); icons && icons->isVisible() && icons->currentItem()) {
            const int id = icons->currentItem()->data(Qt::UserRole).toInt();
            query = {id & 0x200 ? "consumables" : "items", id & 0x1ff};
        }
    }
    if (query.editor.isEmpty()) {
        auto models=findChild<QListWidget *>("armyModels"); auto atlas=findChild<QComboBox *>("armyAtlas");
        if(models && atlas && models->isVisible() && models->currentItem())
            query={"armySprite",atlas->currentIndex(),-1,models->currentItem()->data(Qt::UserRole).toString()};
    }
    if (query.editor.isEmpty()) {
        report("Select a class, item, shop or sprite, then click ? to find where it is used.");
        return;
    }
    ProjectReviewDialog dialog(*project_, query, this);
    connect(&dialog, &ProjectReviewDialog::editRequested, this, &MainWindow::navigateTo);
    dialog.exec();
}

void MainWindow::registerWorkspaces() {
    const bool rev0 = project_->rom().revision() == 0;
    auto named = [this](const QString &name) { return workspaces_->findChild<QWidget *>(name); };
    auto campaign = findTypedWidget<CampaignEditor>(workspaces_);
    auto cutscenes = workspaces_->findChild<CutsceneEditor *>();
    auto attacks = workspaces_->findChild<AttackEditor *>();
    auto dialogue = workspaces_->findChild<DialogueInspector *>();
    auto flags = workspaces_->findChild<StoryFlagsEditor *>();
    auto effects = findTypedWidget<EffectLibraryEditor>(workspaces_);
    QString group = "Units & Combat";
    auto add = [&](QString id, QString title, QStringList aliases, QWidget *widget,
                   QString action, QString breadcrumb, QString terms,
                   std::function<bool(const EditLocation &)> open = {}) {
        registry_.add({id, title, aliases, group, breadcrumb, widget, {}, std::move(open),
                       {}, {}, action, terms});
    };
    auto detail = [this](const EditLocation &where) {
        if (where.id >= 0 || !where.key.isEmpty())
            openDetail(where);
        return true;
    };
    add("classes", "Class Roster", {}, named("classesTable"), "navClassRoster",
        "Classes → Class Roster", "units jobs stats", detail);
    add("promotion", "Promotions & Class Families", {"Class families", "Promotions"},
        named("promotionEditor"), "navPromotions", "Classes → Class Roster (Promotion)",
        "family compatibility");
    add("movementTypes", "Movement Types", {"Movement types"}, findTypedWidget<MovementTypesEditor>(workspaces_),
        "navMovementTypes", "Classes → Movement Types", "terrain walk fly",
        [this](const EditLocation &where) {
            auto list = workspaces_->findChild<QListWidget *>("movementTypesList");
            for (int i = 0; list && where.id > 0 && i < list->count(); ++i)
                if (list->item(i)->data(Qt::UserRole).toInt() == where.id) {
                    list->item(i)->setHidden(false);
                    list->setCurrentRow(i);
                    break;
                }
            return true;
        });
    add("dayNightTransforms", "Day / Night Transforms", {"Day / Night Transforms"},
        named("dayNightEditor"), {}, "Classes → Day / Night Transforms", "day night");
    add("attacks", "Attacks & Effects", {"Attacks and Effects"}, attacks, "navAttacks",
        "Attacks and Effects", "spells skills damage", [this, attacks](const EditLocation &where) {
            if (where.id >= 0) attacks->selectAttack(where.id);
            if (where.key == "description" && !agentSession_)
                editDescription(this, project_.get(), undo_, where.editor, where.id, [this] { updateStatus(); });
            return true;
        });
    add("combatAnimation", "Combat Animations", {"Combat Animations", "Animation assignments"},
        findTypedWidget<CombatAnimationEditor>(workspaces_), "navCombatAnimations", "Combat Animations",
        "sequences keyframes", detail);
    add("items", "Equipment", {"Weapon types", "weaponTypes"}, named("itemsTable"), "navEquipment",
        "Items and Shops → Equipment", "weapons armor", detail);
    add("consumables", "Consumables", {}, named("consumablesTable"), "navConsumables",
        "Items and Shops → Consumables", "potions pedra", detail);
    add("consumableEffects", "Consumable effects", {"Consumable effects"}, named("consumableEffectEditor"),
        {}, "Items and Shops → Consumables → Effects", {});
    add("shops", "Shops", {}, named("shopList"), "navShops", "Items and Shops → Shops",
        "store inventory", detail);

    group = "Campaign & Story";
    add("campaignNode", "World Map", {"World Map"}, named("campaignMapCanvas"), "navWorldMap",
        "World and Scenarios → World Map", "nodes roads locations", [campaign](const EditLocation &where) {
            if (where.id >= 0) campaign->selectNode(where.id);
            return true;
        });
    add("scenarios", "Scenarios & Battlefields", {}, named("scenarioEditor"), "navScenarios",
        "World and Scenarios → Scenarios", "missions squads deployment routes", detail);
    for (const auto &id : {"map", "scenarioSettings", "town", "battlefield"})
        add(id, "Scenarios", {}, named("scenarioEditor"), {}, "World and Scenarios → Scenarios", {}, detail);
    add("encounters", "Neutral Encounters", {"Neutral encounters"}, named("encounterEditor"),
        "navEncounters", "World and Scenarios → Neutral encounters", "monsters random", detail);
    add("story-flow", "Storyline Flow", {"Flow"}, named("storylineFlow"), "navStoryFlow",
        "Story and Cutscenes → Flow", "chaos frame routes");
    add("story-branch", "World Entry Branches", {"Branches"}, named("storylineRules"),
        "navStoryBranches", "Story and Cutscenes → Branches", "entry conditions", detail);
    add("story-event", "Event Rows & Rules", {"Event rows"}, named("storylineEvents"),
        "navEventRows", "Story and Cutscenes → Event rows", "triggers flowchart logic",
        [campaign](const EditLocation &where) {
            if (where.id >= 0) campaign->selectEvent(where.id, where.child, where.key);
            return true;
        });
    add("scene", "Cutscenes & Stage", {"Cutscenes", "Cutscene events"}, cutscenes, "navCutscenes",
        "Story and Cutscenes → Cutscenes", "director actors stage timeline",
        [cutscenes](const EditLocation &where) { return cutscenes->openScene(where); });
    add("dialogue", "Dialogue (Raw Serifu)", {"Dialogue"}, dialogue, "navDialogue",
        "Story and Cutscenes → Dialogue", "text archives", [dialogue](const EditLocation &where) {
            if (where.id >= 0 && where.child >= 0)
                dialogue->selectEntry(where.id & 65535, where.child | ((where.id & 65536) ? 0x8000 : 0));
            return true;
        });
    add("story-flag", "Story Flags", {"Story flags", "Story Flags"}, flags, "navStoryFlags",
        "Story and Cutscenes → Story Flags", "variables switches 256", [flags](const EditLocation &where) {
            if (where.id >= 0) flags->selectFlag(where.id);
            return true;
        });
    add("names", "Names & Descriptions",
        {"Names and Descriptions", "Personal names", "personalNames", "Name tables", "nameTables"},
        findTypedWidget<NamesTextEditor>(workspaces_), "navNamesDescriptions",
        "Names and Descriptions", "personal names strings help text");
    add("descriptions", "Descriptions", {}, named("descriptionsWorkspace"), {},
        "Names and Descriptions → Descriptions", "text");

    group = "Art & Sprites";
    add("portrait", "Portraits", {}, findTypedWidget<PortraitEditor>(workspaces_), "navPortraits",
        "Sprites and Portraits → Portraits", "faces avatars", detail);
    add("army", "Army Sprites", {}, findTypedWidget<ArmyEditor>(workspaces_), "navArmySprites",
        "Sprites and Portraits → Army sprites", "map walkers", detail);
    add("icon", "Item Icons", {"Item icons"}, findTypedWidget<ArtEditor>(workspaces_), "navItemIcons",
        "Sprites and Portraits → Item icons", "equipment icons", detail);
    add("categoryIcon", "Class Category Icons", {"UI and Icons", "Class category icons"},
        findTypedWidget<CategoryIconEditor>(workspaces_), "navCategoryIcons",
        "Sprites and Portraits → Class category icons", "crests family icons", detail);
    add("attackCaptions", "Battle Name Banners", {"Battle name banners", "Attack names"},
        findTypedWidget<AttackCaptionEditor>(workspaces_), "navAttackNames",
        "Sprites and Portraits → Battle name banners", "attack names captions 90x15");
    add("combatSprite", "Shared Actor Sprites", {}, findTypedWidget<CombatEditor>(workspaces_),
        "navSharedActorSprites", "Sprites and Portraits → Shared actor sprites", "combat sheets", detail);
    add("sprites", "Sprite Library", {"Sprite library"}, findTypedWidget<SpriteEditor>(workspaces_),
        "navSpriteLibrary", rev0 ? "Sprites and Portraits → Sprite library" : "Sprites and Portraits",
        "project custom sprites", detail);
    add("effectLibrary", "Effect Library", {"Effect library"}, effects, "navEffectLibrary",
        "Sprites and Portraits → Effect library", "vfx particles", [effects](const EditLocation &where) {
            if (!where.key.isEmpty()) effects->selectSavedEffect(where.key);
            return true;
        });

    group = "Rules & Playtest";
    add("tools", "Rules & Balance", {"Optional tools", "Game rules", "Rules and Balance", "Leader affinity"},
        findTypedWidget<ToolsEditor>(workspaces_), "navRulesBalance", "Rules and Balance",
        "formulas damage affinity status clock");
    add("playtest", "Quick Playtest", {"Quick Playtest"}, findTypedWidget<TestingEditor>(workspaces_),
        "navQuickPlaytest", "Playtest and Saves → Quick Playtest", "project64 emulator test");
    add("saves", "Save & Army Editor", {"Save and Army Editor"}, findTypedWidget<SaveEditor>(workspaces_),
        "navSaveEditor", "Playtest and Saves → Save and Army Editor", "battery sra eep roster");

    // Container titles remain valid automation targets without duplicating menu entries.
    for (int i = 0; i < workspaces_->count(); ++i) {
        const auto title = workspaces_->tabText(i);
        if (!registry_.find(title))
            registry_.add({title, title, {}, "Project", title, workspaces_->widget(i)});
    }
}

void MainWindow::buildNavigateMenu() {
    if (!navigateMenu_)
        return;
    navigateMenu_->clear();
    if (quickNavigateAction_)
        navigateMenu_->addAction(quickNavigateAction_);
    navigateMenu_->addSeparator();
    const QMap<QString, QString> groups{{"Units & Combat", "navUnitsMenu"},
                                      {"Campaign & Story", "navCampaignMenu"},
                                      {"Art & Sprites", "navArtMenu"},
                                      {"Rules & Playtest", "navRulesMenu"}};
    QMenu *menu = nullptr;
    QString current;
    for (const auto &entry : registry_.entries()) {
        if (!entry.isAvailable() || entry.actionName.isEmpty())
            continue;
        if (current != entry.group) {
            current = entry.group;
            menu = navigateMenu_->addMenu("&" + QString(current).replace("&", "&&"));
            menu->setObjectName(groups.value(current));
        } else if (entry.id == "attacks" || entry.id == "items" || entry.id == "story-flow" ||
                   entry.id == "sprites" || entry.id == "playtest") {
            menu->addSeparator();
        }
        auto action = menu->addAction(QString(entry.title).replace("&", "&&"), this,
                                      [this, id = entry.id] { navigateTo({id}); });
        action->setObjectName(entry.actionName);
    }
}

void MainWindow::openQuickSwitcher() {
    if (!project_ || loading_)
        return;
    const bool rev0 = project_->rom().revision() == 0;

    enum class JumpScope { All = 0, Editors = 1, Units = 2, Campaign = 3, Art = 4 };
    struct QuickEntry {
        JumpScope scope;
        QString badge;
        QString title;
        QString breadcrumb;
        QString searchKey;
        bool pinned = false;
        std::function<void()> go;
    };

    QVector<QuickEntry> entries;
    entries.reserve(2200);
    auto addEntry = [&](JumpScope scope, const QString &badge, const QString &title,
                        const QString &breadcrumb, const QString &extraTerms, bool pinned,
                        std::function<void()> go) {
        const QString cleanTitle = title.simplified();
        if (cleanTitle.isEmpty())
            return;
        entries.push_back(
            {scope,
             badge,
             cleanTitle,
             breadcrumb,
             (badge + " " + cleanTitle + " " + breadcrumb + " " + extraTerms).toLower(),
             pinned,
             std::move(go)});
    };

    for (const auto &entry : registry_.entries()) {
        if (!entry.isAvailable() || entry.searchTerms.isEmpty())
            continue;
        addEntry(JumpScope::Editors, "Editor", entry.title, entry.breadcrumb,
                 entry.searchTerms + " " + entry.aliases.join(' '), true,
                 [this, id = entry.id] { navigateTo({id}); });
    }

    // These lists supply the switcher's asset names even while their tabs are hidden.
    for (const auto &id : {"attacks", "scene"})
        if (auto entry = registry_.find(id))
            flushPendingProjectRefresh(entry->widget);

    // 2. Classes, Items, Consumables, Attacks, Shops
    const auto &classes = project_->records(Table::Classes);
    const auto personalNames =
        project_->hasClassData() ? std::optional<PersonalNames>(project_->personalNames())
                                 : std::nullopt;
    for (int id = 1; id < classes.size(); ++id) {
        if (project_->contentDeleted("classes", id))
            continue;
        QString clsTitle = classes[id].name.simplified();
        QString extra = QString::number(id);
        if (personalNames) {
            const int pid = personalNames->assignment(id);
            if (pid >= 0 && pid < personalNames->names().size()) {
                const QString pname = decodeText(personalNames->names()[pid]).simplified();
                if (!pname.isEmpty() && !clsTitle.contains(pname, Qt::CaseInsensitive))
                    clsTitle += QString(" (%1)").arg(pname);
                extra += " " + pname;
            }
        }
        addEntry(JumpScope::Units, "Class", QString("%1 [%2]").arg(clsTitle).arg(id),
                 "Classes → Class Roster", extra, id >= 165,
                 [this, id] { navigateTo({"classes", id}); });
    }
    const auto &items = project_->records(Table::Items);
    for (int id = 1; id < items.size(); ++id) {
        if (project_->contentDeleted("items", id))
            continue;
        addEntry(JumpScope::Units, "Item",
                 QString("%1 [%2]").arg(items[id].name.simplified()).arg(id),
                 "Items and Shops → Equipment", QString::number(id), id >= 278,
                 [this, id] { navigateTo({"items", id}); });
    }
    const auto &consumables = project_->records(Table::Consumables);
    for (int id = 1; id < consumables.size(); ++id) {
        addEntry(JumpScope::Units, "Consumable",
                 QString("%1 [%2]").arg(consumables[id].name.simplified()).arg(id),
                 "Items and Shops → Consumables", QString::number(id), false,
                 [this, id] { navigateTo({"consumables", id}); });
    }
    if (rev0) {
        if (auto *attackList = findChild<QListWidget *>("attackList")) {
            for (int i = 0; i < attackList->count(); ++i) {
                auto *it = attackList->item(i);
                const int id = it->data(Qt::UserRole).toInt();
                addEntry(JumpScope::Units, "Attack", it->text(), "Attacks and Effects",
                         QString::number(id), false,
                         [this, id] { navigateTo({"attacks", id}); });
            }
        }
        if (auto *shopList = findChild<QListWidget *>("shopList")) {
            for (int i = 0; i < shopList->count(); ++i) {
                auto *it = shopList->item(i);
                const int id = it->data(Qt::UserRole).toInt();
                addEntry(JumpScope::Units, "Shop", it->text(), "Items and Shops → Shops",
                         QString::number(id), false,
                         [this, id] { navigateTo({"shops", id}); });
            }
        }
        // 3. World Locations, Scenarios, Event Rows, Cutscenes, Story Flags
        if (project_->campaignMap()) {
            const auto &map = *project_->campaignMap();
            for (int id = 1; id <= CampaignMap::nodeCount; ++id) {
                if (!map.position(id).x())
                    continue;
                addEntry(JumpScope::Campaign, "Location",
                         QString("%1 [%2]").arg(map.name(id)).arg(id),
                         "World and Scenarios → World Map", QString::number(id), false,
                         [this, id] { navigateTo({"campaignNode", id}); });
            }
        }
        if (project_->scenarios()) {
            for (const auto &s : project_->scenarios()->entries()) {
                addEntry(JumpScope::Campaign, "Scenario",
                         QString("%1 [%2]").arg(s.name).arg(s.key),
                         "World and Scenarios → Scenarios", QString::number(s.key), false,
                         [this, key = s.key] { navigateTo({"map", key}); });
            }
        }
        project_->loadSceneEvents();
        if (project_->sceneEvents()) {
            const auto &ev = *project_->sceneEvents();
            for (int r = 0; r < SceneEvents::rowCapacity; ++r) {
                const QString mName = ev.missionName(r);
                if (r >= SceneEvents::firstCustomRow && mName.isEmpty())
                    continue;
                const QString rawLabel = mName.isEmpty() ? EventScript::rowName(r) : mName;
                const QString cleanRowTitle =
                    rawLabel.startsWith(QString("%1 ").arg(r)) ? QString("Row %1").arg(rawLabel)
                                                               : QString("Row %1 · %2").arg(r).arg(rawLabel);
                addEntry(JumpScope::Campaign, "Event Row", cleanRowTitle,
                         "Story and Cutscenes → Event rows", QString("row %1").arg(r),
                         r >= SceneEvents::firstCustomRow,
                         [this, r] { navigateTo({"story-event", r}); });
            }
            for (const auto &cf : ev.customFlags()) {
                const auto o = cf.toObject();
                const int fid = o["id"].toInt(-1);
                if (fid < 256 || o["deleted"].toBool())
                    continue;
                addEntry(JumpScope::Campaign, "Story Flag", ev.flagName(fid, 0),
                         "Story and Cutscenes → Story Flags [Custom]", QString::number(fid), true,
                         [this, fid] { navigateTo({"story-flag", fid}); });
            }
            for (int fid = 0; fid < 256; ++fid) {
                const QString fname = ev.flagName(fid, 0);
                addEntry(JumpScope::Campaign, "Story Flag", fname,
                         "Story and Cutscenes → Story Flags", QString::number(fid), false,
                         [this, fid] { navigateTo({"story-flag", fid}); });
            }
        }
        if (auto *sceneRows = findChild<QListWidget *>("cutsceneScenes")) {
            for (int i = 0; i < sceneRows->count(); ++i) {
                auto *it = sceneRows->item(i);
                const quint32 nativeKey = it->data(Qt::UserRole).toUInt();
                const QString authoredId = it->data(Qt::UserRole + 1).toString();
                const bool modified = it->data(Qt::UserRole + 3).toBool();
                addEntry(JumpScope::Campaign, "Cutscene", it->text(),
                         modified ? "Story and Cutscenes → Cutscenes [Modified / New]"
                                  : "Story and Cutscenes → Cutscenes",
                         it->toolTip(), modified,
                         [this, nativeKey, authoredId] {
                             navigateTo(!authoredId.isEmpty()
                                            ? EditLocation{"scene", -1, -1, authoredId}
                                            : EditLocation{"scene", int(nativeKey)});
                         });
            }
        }
        if (auto *portraitList = findChild<QListWidget *>("portraitClasses")) {
            for (int i = 0; i < portraitList->count(); ++i) {
                auto *it = portraitList->item(i);
                const int pid = it->data(Qt::UserRole).toInt();
                addEntry(JumpScope::Art, "Portrait", it->text(),
                         "Sprites and Portraits → Portraits", QString::number(pid), false,
                         [this, pid] { navigateTo({"portrait", pid}); });
            }
        }
    }

    QDialog dialog(this);
    dialog.setObjectName("quickSwitcherDialog");
    dialog.setWindowTitle("Go to Editor or Asset");
    dialog.resize(680, 480);
    auto *outer = new QVBoxLayout(&dialog);

    auto *search = new QLineEdit;
    search->setObjectName("quickSwitcherSearch");
    search->setClearButtonEnabled(true);
    search->setPlaceholderText(
        "Type an editor tab, class, item, attack, shop, map location, scenario, cutscene, or flag…");
    outer->addWidget(search);

    auto *scopeRow = new QHBoxLayout;
    scopeRow->setSpacing(4);
    auto *scopeGroup = new QButtonGroup(&dialog);
    scopeGroup->setExclusive(true);
    auto addScopeBtn = [&](const QString &label, const QString &objName, JumpScope s) {
        auto *b = new QPushButton(label);
        b->setObjectName(objName);
        b->setCheckable(true);
        b->setChecked(s == JumpScope::All);
        scopeGroup->addButton(b, int(s));
        scopeRow->addWidget(b);
        return b;
    };
    addScopeBtn("All", "quickSwitcherScopeAll", JumpScope::All);
    addScopeBtn("Editors", "quickSwitcherScopeEditors", JumpScope::Editors);
    addScopeBtn("Units && Items", "quickSwitcherScopeUnits", JumpScope::Units);
    if (rev0) {
        addScopeBtn("Campaign && Story", "quickSwitcherScopeCampaign", JumpScope::Campaign);
        addScopeBtn("Art", "quickSwitcherScopeArt", JumpScope::Art);
    }
    scopeRow->addStretch();
    outer->addLayout(scopeRow);

    auto *results = new QListWidget;
    results->setObjectName("quickSwitcherResults");
    results->setAlternatingRowColors(true);
    outer->addWidget(results, 1);

    auto *statusLbl = new QLabel;
    statusLbl->setObjectName("quickSwitcherStatus");
    statusLbl->setStyleSheet("color: #5c4326; font-size: 11px;");
    outer->addWidget(statusLbl);

    auto *buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel);
    buttons->button(QDialogButtonBox::Ok)->setText("Go");
    outer->addWidget(buttons);

    auto refreshResults = [&] {
        const QString query = search->text().trimmed().toLower();
        const QStringList tokens = query.split(' ', Qt::SkipEmptyParts);
        const auto activeScope = JumpScope(scopeGroup->checkedId());

        struct Scored {
            int score;
            int idx;
        };
        QVector<Scored> matches;
        matches.reserve(256);

        for (int i = 0; i < entries.size(); ++i) {
            const auto &e = entries[i];
            if (activeScope != JumpScope::All && e.scope != activeScope)
                continue;
            if (tokens.isEmpty()) {
                if (activeScope == JumpScope::All && !e.pinned && e.scope != JumpScope::Editors)
                    continue;
                int base = (e.scope == JumpScope::Editors ? 200 : 100) + (e.pinned ? 50 : 0);
                matches.push_back({base, i});
                continue;
            }
            bool allMatch = true;
            for (const auto &tok : tokens) {
                if (!e.searchKey.contains(tok)) {
                    allMatch = false;
                    break;
                }
            }
            if (!allMatch)
                continue;
            const QString lowerTitle = e.title.toLower();
            int score = 10;
            if (lowerTitle == query)
                score += 500;
            else if (lowerTitle.startsWith(query))
                score += 250;
            else if (lowerTitle.contains(query))
                score += 120;
            if (e.scope == JumpScope::Editors)
                score += 90;
            if (e.pinned)
                score += 60;
            matches.push_back({score, i});
        }

        std::stable_sort(matches.begin(), matches.end(),
                         [](const Scored &a, const Scored &b) { return a.score > b.score; });

        results->clear();
        const int limit = qMin<int>(120, matches.size());
        for (int m = 0; m < limit; ++m) {
            const auto &e = entries[matches[m].idx];
            auto *item = new QListWidgetItem(
                QString("[%1]  %2   —   %3").arg(e.badge, e.title, e.breadcrumb), results);
            item->setData(Qt::UserRole, matches[m].idx);
        }
        if (results->count() > 0)
            results->setCurrentRow(0);
        buttons->button(QDialogButtonBox::Ok)->setEnabled(results->currentItem() != nullptr);

        if (tokens.isEmpty() && activeScope == JumpScope::All) {
            statusLbl->setText(
                QString("Showing %1 editors & modified items — type to search %2 total records.")
                    .arg(results->count())
                    .arg(entries.size()));
        } else if (matches.size() > limit) {
            statusLbl->setText(
                QString("Showing top %1 of %2 matches — keep typing to narrow.")
                    .arg(limit)
                    .arg(matches.size()));
        } else {
            statusLbl->setText(QString("%1 match%2.")
                                   .arg(matches.size())
                                   .arg(matches.size() == 1 ? "" : "es"));
        }
    };

    class SearchKeyFilter final : public QObject {
      public:
        QListWidget *list;
        explicit SearchKeyFilter(QListWidget *l, QObject *p) : QObject(p), list(l) {}
        bool eventFilter(QObject *, QEvent *ev) override {
            if (ev->type() == QEvent::KeyPress && list && list->count() > 0) {
                const int key = static_cast<QKeyEvent *>(ev)->key();
                if (key == Qt::Key_Down) {
                    list->setCurrentRow(qMin(list->count() - 1, list->currentRow() + 1));
                    return true;
                }
                if (key == Qt::Key_Up) {
                    list->setCurrentRow(qMax(0, list->currentRow() - 1));
                    return true;
                }
                if (key == Qt::Key_PageDown) {
                    list->setCurrentRow(qMin(list->count() - 1, list->currentRow() + 10));
                    return true;
                }
                if (key == Qt::Key_PageUp) {
                    list->setCurrentRow(qMax(0, list->currentRow() - 10));
                    return true;
                }
            }
            return false;
        }
    };
    search->installEventFilter(new SearchKeyFilter(results, &dialog));

    connect(search, &QLineEdit::textChanged, &dialog, refreshResults);
    connect(scopeGroup, &QButtonGroup::idClicked, &dialog, refreshResults);
    connect(results, &QListWidget::itemSelectionChanged, &dialog, [&] {
        buttons->button(QDialogButtonBox::Ok)->setEnabled(results->currentItem() != nullptr);
    });
    connect(results, &QListWidget::itemActivated, &dialog, [&](QListWidgetItem *) {
        dialog.accept();
    });
    connect(buttons, &QDialogButtonBox::accepted, &dialog, &QDialog::accept);
    connect(buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);

    refreshResults();
    search->setFocus();

    if (dialog.exec() != QDialog::Accepted || !results->currentItem())
        return;
    const int chosenIdx = results->currentItem()->data(Qt::UserRole).toInt();
    if (chosenIdx >= 0 && chosenIdx < entries.size() && entries[chosenIdx].go)
        entries[chosenIdx].go();
}
} // namespace lordly
