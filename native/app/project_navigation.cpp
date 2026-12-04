#include "app/main_window.h"
#include "app/campaign_editor.h"
#include "app/cutscene_editor.h"
#include "app/movement_types_editor.h"
#include "app/names_text_editor.h"
#include "app/story_flags_editor.h"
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
#include <QAction>
#include <QCheckBox>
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

namespace lordly {
namespace {
void reveal(QWidget *widget) {
    if (!widget) return;
    for (auto parent = widget->parentWidget(); parent; parent = parent->parentWidget()) {
        if (auto tabs = qobject_cast<QTabWidget *>(parent))
            for (int i = 0; i < tabs->count(); ++i)
                if (tabs->widget(i) == widget || tabs->widget(i)->isAncestorOf(widget))
                    tabs->setCurrentIndex(i);
        if (auto stack = qobject_cast<QStackedWidget *>(parent))
            for (int i = 0; i < stack->count(); ++i)
                if (stack->widget(i) == widget || stack->widget(i)->isAncestorOf(widget))
                    stack->setCurrentIndex(i);
    }
    widget->setFocus(Qt::OtherFocusReason);
}
}
void MainWindow::navigateTo(const EditLocation &location) {
    if (!project_ || loading_) return;
    try {
        auto clear = [this](const QString &name) {
            if (auto search = findChild<QLineEdit *>(name)) search->clear();
        };
        auto tryList = [this](const QString &name, const QVariant &value, int role,
                              bool *matchedOut) -> QWidget * {
            auto rows = findChild<QListWidget *>(name);
            if (matchedOut)
                *matchedOut = false;
            if (!rows)
                return nullptr;
            for (int i = 0; i < rows->count(); ++i)
                if (rows->item(i)->data(role) == value) {
                    rows->item(i)->setHidden(false);
                    rows->setCurrentRow(i);
                    rows->scrollToItem(rows->item(i));
                    if (matchedOut)
                        *matchedOut = true;
                    break;
                }
            return rows;
        };
        auto list = [&](const QString &name, const QVariant &value, int role = Qt::UserRole) -> QWidget * {
            bool matched = false;
            auto rows = tryList(name, value, role, &matched);
            if (agentSession_ && rows && !matched)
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
                reveal(page);
            else if (auto action = findChild<QAction *>("showAgentsDialog"))
                action->trigger();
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
        } else if (kind == "attacks") {
            if (auto editor = findChild<AttackEditor *>()) {
                editor->selectAttack(id);
                destination = editor;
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
        } else if (kind == "dialogue") {
            if (auto inspector=findChild<DialogueInspector *>()) {
                inspector->selectEntry(id&65535,location.child|((id&65536) ? 0x8000 : 0)); destination=inspector;
            }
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
            clear("scenarioSearch"); reveal(list("scenarioList", id));
            const auto &rows = project_->scenarios()->scenario(id).layout.deployments;
            int squad = -1;
            for (int i = 0; i < rows.size(); ++i) if ((u8(rows[i], 0) & 127) == location.child) squad = i;
            if (location.key == "mapSimpleOrders") {
                if (auto tabs = findChild<QTabBar *>("scenarioNavigation")) tabs->setCurrentIndex(0);
                if (auto objects = findChild<QListWidget *>("mapObjects"))
                    for (int row = 0; row < objects->count(); ++row) {
                        auto item = objects->item(row);
                        if (item->data(Qt::UserRole).toInt() == int(MapObject::Squad) && item->data(Qt::UserRole + 1).toInt() == squad)
                            objects->setCurrentRow(row);
                    }
            } else {
                if (auto tabs = findChild<QTabBar *>("scenarioNavigation")) tabs->setCurrentIndex(2);
                for (auto widget : findChildren<QWidget *>()) if (auto routes = dynamic_cast<ScenarioRouteEditor *>(widget)) routes->selectSquad(squad);
            }
            destination = findChild<QWidget *>(location.key);
        } else if (kind == "route-draft") {
            clear("scenarioSearch"); reveal(list("scenarioList", id));
            if (auto tabs = findChild<QTabBar *>("scenarioNavigation")) tabs->setCurrentIndex(2);
            for (auto widget : findChildren<QWidget *>()) if (auto routes = dynamic_cast<ScenarioRouteEditor *>(widget)) {
                routes->selectDraft(location.key, location.child); destination = routes; break;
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
                clear("scenarioSearch"); reveal(list("scenarioList", scenario));
                destination = findChild<QWidget *>("scenarioEvents"); reveal(destination);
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
            if (auto tabs = findChild<QTabBar *>("scenarioNavigation")) tabs->setCurrentIndex(kind == "scenarioSettings" ? 3 : kind == "scenarios" ? 1 : 0);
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
        } else if (kind == "story-flag" || kind == "Story flags" || kind == "Story Flags") {
            if (auto *flagsEditor = findChild<StoryFlagsEditor *>()) {
                if (id >= 0)
                    flagsEditor->selectFlag(id);
                destination = flagsEditor;
            }
        } else if (kind == "story-branch") {
            combo("storylineNode", id);
            destination = findChild<QWidget *>("storylineRules");
        } else if (kind == "story-event") {
            for(auto widget:findChildren<QWidget *>())if(auto campaign=dynamic_cast<CampaignEditor *>(widget)) {
                campaign->selectEvent(id,location.child);destination=findChild<QWidget *>("storylineEvents");break;
            }
        } else if (kind == "campaignNode") {
            for(auto widget:findChildren<QWidget *>())if(auto campaign=dynamic_cast<CampaignEditor *>(widget)) {
                campaign->selectNode(id);destination=findChild<QWidget *>("campaignMapCanvas");break;
            }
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
        } else if (kind == "scene") {
            clear("cutsceneScenesSearch");
            auto matchScene = [&](bool *outMatched) -> QWidget * {
                if (!location.key.isEmpty())
                    return tryList("cutsceneScenes", location.key, Qt::UserRole + 1, outMatched);
                if (id >= 0) {
                    auto w = tryList("cutsceneScenes", uint(id), Qt::UserRole, outMatched);
                    if (!*outMatched && project_->scenePrograms()) {
                        for (auto it = project_->scenePrograms()->authoredScenes().cbegin();
                             it != project_->scenePrograms()->authoredScenes().cend(); ++it) {
                            if (it.value().selector == id) {
                                w = tryList("cutsceneScenes", it.key(), Qt::UserRole + 1,
                                            outMatched);
                                break;
                            }
                        }
                        if (!*outMatched) {
                            const auto &sels =
                                project_->scenePrograms()->runtimeDirectors().selectors();
                            if (id < sels.size() && sels[id])
                                w = tryList("cutsceneScenes", uint(sels[id]), Qt::UserRole,
                                            outMatched);
                        }
                    }
                    return w;
                }
                auto w = findChild<QWidget *>("cutsceneScenes");
                *outMatched = w != nullptr;
                return w;
            };
            bool matched = false;
            destination = matchScene(&matched);
            auto sceneRows = findChild<QListWidget *>("cutsceneScenes");
            if (auto *rowFilter = findChild<QComboBox *>("cutsceneEventRow");
                rowFilter && rowFilter->currentIndex() != 0 &&
                (!matched || (sceneRows && sceneRows->currentItem() &&
                              sceneRows->currentItem()->isHidden()))) {
                rowFilter->setCurrentIndex(0);
                destination = matchScene(&matched);
            }
            if (matched && location.child >= 0) {
                if (auto *ce = findChild<CutsceneEditor *>())
                    ce->selectCommandWord(location.child);
            }
            if (agentSession_ && !matched)
                throw Error("Unknown scene selector, resourceKey, or authoredId for navigate");
        }
        else if (kind == "icon") {
            if (auto editor = findChild<ArtEditor *>()) {
                editor->selectIcon(quint16(id));
                destination = editor;
            }
        } else if (kind == "Dialogue") {
            if (auto inspector = findChild<DialogueInspector *>())
                destination = inspector;
            else
                destination = findChild<QWidget *>("dialogueEntries");
        } else if (kind == "Scenario events") {
            destination = findChild<QWidget *>("scenarioEvents");
            if (!destination)
                destination = findChild<QWidget *>("storylineEvents");
        } else if (kind == "Movement types" || kind == "movementTypes") {
            for (auto widget : findChildren<QWidget *>())
                if (auto mv = dynamic_cast<MovementTypesEditor *>(widget)) {
                    destination = mv;
                    break;
                }
        } else if (kind == "Weapon types" || kind == "weaponTypes") {
            destination = findChild<QWidget *>("itemsTable");
        } else if (kind == "Names and Descriptions" || kind == "Personal names" ||
                   kind == "personalNames" || kind == "Name tables" || kind == "nameTables") {
            for (auto widget : findChildren<QWidget *>())
                if (auto names = dynamic_cast<NamesTextEditor *>(widget)) {
                    destination = names;
                    break;
                }
        } else {
            const QMap<QString, QString> panels{
                {"Optional tools", "toolsEditor"},
                {"tools", "toolsEditor"},
                {"Game rules", "toolsEditor"},
                {"Rules and Balance", "toolsEditor"},
                {"Leader affinity", "toolsEditor"},
                {"UI and Icons", "categoryIconEditor"},
                {"Class category icons", "categoryIconEditor"},
                {"Class families", "promotionEditor"},
                {"Promotions", "promotionEditor"},
                {"Neutral encounters", "encounterEditor"},
                {"Consumable effects", "consumableEffectEditor"},
                {"Animation assignments", "combatAnimationEditor"},
                {"Cutscenes", "cutsceneScenes"},
                {"Cutscene events", "cutsceneScenes"}};
            if (panels.contains(kind)) destination = findChild<QWidget *>(panels.value(kind));
            else if (location.key == "description") {
                if (agentSession_) {
                    for (auto widget : findChildren<QWidget *>())
                        if (auto names = dynamic_cast<NamesTextEditor *>(widget)) {
                            reveal(names);
                            return;
                        }
                }
                editDescription(this, project_.get(), undo_, kind, id, [this] { updateStatus(); });
                return;
            }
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
        reveal(destination);
        for (auto parent=destination->parentWidget();parent;parent=parent->parentWidget())
            if (auto scroll=qobject_cast<QScrollArea *>(parent)) scroll->ensureWidgetVisible(destination);
        if (kind == "scenarios" && equipment.size() == 3 && equipment[0] == "equipment") {
            if (auto button = findChild<QPushButton *>("scenarioEditMembers"))
                if (auto panel = dynamic_cast<ScenarioSquadPanel *>(button->parentWidget()))
                    panel->editMembers(equipment[1].toInt(), equipment[2].toInt());
        }
        if (location.key == "description" && !agentSession_)
            editDescription(this, project_.get(), undo_, kind,
                            kind == "classes" ? project_->classDescriptionIndex(id) : id,
                            [this] { updateStatus(); });
    } catch (const std::exception &e) {
        if (agentSession_)
            throw;
        report(QString::fromUtf8(e.what()));
    }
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
} // namespace lordly
