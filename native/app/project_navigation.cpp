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
            clear("scenarioSearch"); reveal(list("scenarioList", id));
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
                reveal(list("scenarioList", scenario));
                destination = findChild<QWidget *>("scenarioEvents");
                reveal(destination);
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
                campaign->selectEvent(id,location.child,location.key);destination=findChild<QWidget *>("storylineEvents");break;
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
                    if (id > 0)
                        tryList("movementTypesList", id, Qt::UserRole, nullptr);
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
                {"Item icons", "artIcons"},
                {"Sprite library", "spriteAssets"},
                {"Class families", "promotionEditor"},
                {"Promotions", "promotionEditor"},
                {"Day / Night Transforms", "dayNightEditor"},
                {"dayNightTransforms", "dayNightEditor"},
                {"Neutral encounters", "encounterEditor"},
                {"Consumable effects", "consumableEffectEditor"},
                {"Animation assignments", "combatAnimationEditor"},
                {"Cutscenes", "cutsceneScenes"},
                {"Cutscene events", "cutsceneScenes"}};
            if (panels.contains(kind)) destination = findChild<QWidget *>(panels.value(kind));
            else if (kind == "Battle name banners" || kind == "Attack names" || kind == "attackCaptions")
                destination = findTypedWidget<AttackCaptionEditor>(this);
            else if (kind == "Effect library" || kind == "effectLibrary") {
                if (auto *eff = findTypedWidget<EffectLibraryEditor>(this)) {
                    destination = eff;
                    if (!location.key.isEmpty())
                        eff->selectSavedEffect(location.key);
                }
            }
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

void MainWindow::buildNavigateMenu() {
    if (!navigateMenu_)
        return;
    navigateMenu_->clear();
    if (quickNavigateAction_)
        navigateMenu_->addAction(quickNavigateAction_);
    if (!project_)
        return;
    navigateMenu_->addSeparator();
    const bool rev0 = project_->rom().revision() == 0;

    auto addTarget = [this](QMenu *menu, const QString &label, const QString &objName,
                            std::function<void()> go) {
        auto *act = menu->addAction(label, this, [this, go = std::move(go)] {
            if (!project_ || loading_)
                return;
            go();
        });
        if (!objName.isEmpty())
            act->setObjectName(objName);
        return act;
    };

    auto *unitsMenu = navigateMenu_->addMenu("&Units && Combat");
    unitsMenu->setObjectName("navUnitsMenu");
    addTarget(unitsMenu, "Class Roster", "navClassRoster",
              [this] { reveal(findChild<QWidget *>("classesTable")); });
    if (rev0) {
        addTarget(unitsMenu, "Promotions && Class Families", "navPromotions",
                  [this] { navigateTo({"Promotions"}); });
        addTarget(unitsMenu, "Movement Types", "navMovementTypes",
                  [this] { navigateTo({"Movement types"}); });
        unitsMenu->addSeparator();
        addTarget(unitsMenu, "Attacks && Effects", "navAttacks",
                  [this] { reveal(findTypedWidget<AttackEditor>(this)); });
        addTarget(unitsMenu, "Combat Animations", "navCombatAnimations",
                  [this] { reveal(findTypedWidget<CombatAnimationEditor>(this)); });
    }
    unitsMenu->addSeparator();
    addTarget(unitsMenu, "Equipment", "navEquipment",
              [this] { reveal(findChild<QWidget *>("itemsTable")); });
    addTarget(unitsMenu, "Consumables", "navConsumables",
              [this] { reveal(findChild<QWidget *>("consumablesTable")); });
    if (rev0) {
        addTarget(unitsMenu, "Shops", "navShops",
                  [this] { reveal(findChild<QWidget *>("shopList")); });
    }

    if (rev0) {
        auto *campaignMenu = navigateMenu_->addMenu("&Campaign && Story");
        campaignMenu->setObjectName("navCampaignMenu");
        addTarget(campaignMenu, "World Map", "navWorldMap",
                  [this] { reveal(findChild<QWidget *>("campaignMapCanvas")); });
        addTarget(campaignMenu, "Scenarios && Battlefields", "navScenarios",
                  [this] { reveal(findChild<QWidget *>("scenarioEditor")); });
        addTarget(campaignMenu, "Neutral Encounters", "navEncounters",
                  [this] { reveal(findChild<QWidget *>("encounterEditor")); });
        campaignMenu->addSeparator();
        addTarget(campaignMenu, "Storyline Flow", "navStoryFlow",
                  [this] { reveal(findChild<QWidget *>("storylineFlow")); });
        addTarget(campaignMenu, "World Entry Branches", "navStoryBranches",
                  [this] { reveal(findChild<QWidget *>("storylineRules")); });
        addTarget(campaignMenu, "Event Rows && Rules", "navEventRows",
                  [this] { reveal(findChild<QWidget *>("storylineEvents")); });
        addTarget(campaignMenu, "Cutscenes && Stage", "navCutscenes",
                  [this] { reveal(findTypedWidget<CutsceneEditor>(this)); });
        addTarget(campaignMenu, "Dialogue (Raw Serifu)", "navDialogue",
                  [this] { reveal(findTypedWidget<DialogueInspector>(this)); });
        addTarget(campaignMenu, "Story Flags", "navStoryFlags",
                  [this] { reveal(findTypedWidget<StoryFlagsEditor>(this)); });
        addTarget(campaignMenu, "Names && Descriptions", "navNamesDescriptions",
                  [this] { reveal(findTypedWidget<NamesTextEditor>(this)); });
    }

    auto *artMenu = navigateMenu_->addMenu("&Art && Sprites");
    artMenu->setObjectName("navArtMenu");
    if (rev0) {
        addTarget(artMenu, "Portraits", "navPortraits",
                  [this] { reveal(findTypedWidget<PortraitEditor>(this)); });
        addTarget(artMenu, "Army Sprites", "navArmySprites",
                  [this] { reveal(findTypedWidget<ArmyEditor>(this)); });
        addTarget(artMenu, "Item Icons", "navItemIcons",
                  [this] { reveal(findTypedWidget<ArtEditor>(this)); });
        addTarget(artMenu, "Class Category Icons", "navCategoryIcons",
                  [this] { reveal(findTypedWidget<CategoryIconEditor>(this)); });
        addTarget(artMenu, "Battle Name Banners", "navAttackNames",
                  [this] { reveal(findTypedWidget<AttackCaptionEditor>(this)); });
        addTarget(artMenu, "Shared Actor Sprites", "navSharedActorSprites",
                  [this] { reveal(findTypedWidget<CombatEditor>(this)); });
        artMenu->addSeparator();
        addTarget(artMenu, "Sprite Library", "navSpriteLibrary",
                  [this] { reveal(findTypedWidget<SpriteEditor>(this)); });
        addTarget(artMenu, "Effect Library", "navEffectLibrary",
                  [this] { reveal(findTypedWidget<EffectLibraryEditor>(this)); });
    } else {
        addTarget(artMenu, "Sprite Library", "navSpriteLibrary",
                  [this] { reveal(findTypedWidget<SpriteEditor>(this)); });
    }

    auto *rulesMenu = navigateMenu_->addMenu("&Rules && Playtest");
    rulesMenu->setObjectName("navRulesMenu");
    addTarget(rulesMenu, "Rules && Balance", "navRulesBalance",
              [this] { reveal(findTypedWidget<ToolsEditor>(this)); });
    if (rev0) {
        rulesMenu->addSeparator();
        addTarget(rulesMenu, "Quick Playtest", "navQuickPlaytest",
                  [this] { reveal(findTypedWidget<TestingEditor>(this)); });
        addTarget(rulesMenu, "Save && Army Editor", "navSaveEditor",
                  [this] { reveal(findTypedWidget<SaveEditor>(this)); });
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

    // 1. All Editor Workspaces & Sub-tabs (shown immediately when query is empty)
    addEntry(JumpScope::Editors, "Editor", "Class Roster", "Classes → Class Roster",
             "units jobs stats", true, [this] { reveal(findChild<QWidget *>("classesTable")); });
    if (rev0) {
        addEntry(JumpScope::Editors, "Editor", "Promotions & Class Families",
                 "Classes → Class Roster (Promotion)", "family compatibility", true,
                 [this] { navigateTo({"Promotions"}); });
        addEntry(JumpScope::Editors, "Editor", "Movement Types", "Classes → Movement Types",
                 "terrain walk fly", true, [this] { navigateTo({"Movement types"}); });
        addEntry(JumpScope::Editors, "Editor", "Attacks & Effects", "Attacks and Effects",
                 "spells skills damage", true,
                 [this] { reveal(findTypedWidget<AttackEditor>(this)); });
        addEntry(JumpScope::Editors, "Editor", "Combat Animations", "Combat Animations",
                 "sequences keyframes", true,
                 [this] { reveal(findTypedWidget<CombatAnimationEditor>(this)); });
    }
    addEntry(JumpScope::Editors, "Editor", "Equipment", "Items and Shops → Equipment",
             "weapons armor", true, [this] { reveal(findChild<QWidget *>("itemsTable")); });
    addEntry(JumpScope::Editors, "Editor", "Consumables", "Items and Shops → Consumables",
             "potionspedra", true, [this] { reveal(findChild<QWidget *>("consumablesTable")); });
    if (rev0) {
        addEntry(JumpScope::Editors, "Editor", "Shops", "Items and Shops → Shops",
                 "store inventory", true, [this] { reveal(findChild<QWidget *>("shopList")); });
        addEntry(JumpScope::Editors, "Editor", "World Map", "World and Scenarios → World Map",
                 "nodes roads locations", true,
                 [this] { reveal(findChild<QWidget *>("campaignMapCanvas")); });
        addEntry(JumpScope::Editors, "Editor", "Scenarios & Battlefields",
                 "World and Scenarios → Scenarios", "missions squads deployment routes", true,
                 [this] { reveal(findChild<QWidget *>("scenarioEditor")); });
        addEntry(JumpScope::Editors, "Editor", "Neutral Encounters",
                 "World and Scenarios → Neutral encounters", "monsters random", true,
                 [this] { reveal(findChild<QWidget *>("encounterEditor")); });
        addEntry(JumpScope::Editors, "Editor", "Storyline Flow", "Story and Cutscenes → Flow",
                 "chaos frame routes", true,
                 [this] { reveal(findChild<QWidget *>("storylineFlow")); });
        addEntry(JumpScope::Editors, "Editor", "World Entry Branches",
                 "Story and Cutscenes → Branches", "entry conditions", true,
                 [this] { reveal(findChild<QWidget *>("storylineRules")); });
        addEntry(JumpScope::Editors, "Editor", "Event Rows & Rules",
                 "Story and Cutscenes → Event rows", "triggers flowchart logic", true,
                 [this] { reveal(findChild<QWidget *>("storylineEvents")); });
        addEntry(JumpScope::Editors, "Editor", "Cutscenes & Stage",
                 "Story and Cutscenes → Cutscenes", "director actors stage timeline", true,
                 [this] { reveal(findTypedWidget<CutsceneEditor>(this)); });
        addEntry(JumpScope::Editors, "Editor", "Dialogue (Raw Serifu)",
                 "Story and Cutscenes → Dialogue", "text archives", true,
                 [this] { reveal(findTypedWidget<DialogueInspector>(this)); });
        addEntry(JumpScope::Editors, "Editor", "Story Flags", "Story and Cutscenes → Story Flags",
                 "variables switches 256", true,
                 [this] { reveal(findTypedWidget<StoryFlagsEditor>(this)); });
        addEntry(JumpScope::Editors, "Editor", "Names & Descriptions",
                 "Names and Descriptions", "personal names strings help text", true,
                 [this] { reveal(findTypedWidget<NamesTextEditor>(this)); });
        addEntry(JumpScope::Editors, "Editor", "Portraits", "Sprites and Portraits → Portraits",
                 "faces avatars", true,
                 [this] { reveal(findTypedWidget<PortraitEditor>(this)); });
        addEntry(JumpScope::Editors, "Editor", "Army Sprites",
                 "Sprites and Portraits → Army sprites", "map walkers", true,
                 [this] { reveal(findTypedWidget<ArmyEditor>(this)); });
        addEntry(JumpScope::Editors, "Editor", "Item Icons", "Sprites and Portraits → Item icons",
                 "equipment icons", true, [this] { reveal(findTypedWidget<ArtEditor>(this)); });
        addEntry(JumpScope::Editors, "Editor", "Class Category Icons",
                 "Sprites and Portraits → Class category icons", "crests family icons", true,
                 [this] { reveal(findTypedWidget<CategoryIconEditor>(this)); });
        addEntry(JumpScope::Editors, "Editor", "Battle Name Banners",
                 "Sprites and Portraits → Battle name banners", "attack names captions 90x15", true,
                 [this] { reveal(findTypedWidget<AttackCaptionEditor>(this)); });
        addEntry(JumpScope::Editors, "Editor", "Shared Actor Sprites",
                 "Sprites and Portraits → Shared actor sprites", "combat sheets", true,
                 [this] { reveal(findTypedWidget<CombatEditor>(this)); });
    }
    addEntry(JumpScope::Editors, "Editor", "Sprite Library",
             rev0 ? "Sprites and Portraits → Sprite library" : "Sprites and Portraits",
             "project custom sprites", true,
             [this] { reveal(findTypedWidget<SpriteEditor>(this)); });
    if (rev0) {
        addEntry(JumpScope::Editors, "Editor", "Effect Library",
                 "Sprites and Portraits → Effect library", "vfx particles", true,
                 [this] { reveal(findTypedWidget<EffectLibraryEditor>(this)); });
    }
    addEntry(JumpScope::Editors, "Editor", "Rules & Balance", "Rules and Balance",
             "formulas damage affinity status clock", true,
             [this] { reveal(findTypedWidget<ToolsEditor>(this)); });
    if (rev0) {
        addEntry(JumpScope::Editors, "Editor", "Quick Playtest",
                 "Playtest and Saves → Quick Playtest", "project64 emulator test", true,
                 [this] { reveal(findTypedWidget<TestingEditor>(this)); });
        addEntry(JumpScope::Editors, "Editor", "Save & Army Editor",
                 "Playtest and Saves → Save and Army Editor", "battery sra eep roster", true,
                 [this] { reveal(findTypedWidget<SaveEditor>(this)); });
    }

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
