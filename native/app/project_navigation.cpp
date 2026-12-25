#include "app/content_refresh.h"
#include "app/main_window.h"
#include "app/pending_edits.h"
#include "app/workspace_editors.h"
#include "app/encounter_editor.h"
#include "app/custom_squad_editor.h"
#include "app/squad_members_editor.h"
#include "app/training_editor.h"
#include <QScopedValueRollback>
#include "app/attack_caption_editor.h"
#include "app/campaign_editor.h"
#include "app/category_icon_editor.h"
#include "app/combat_animation_editor.h"
#include "app/combat_editor.h"
#include "app/cutscene_editor.h"
#include "app/scene_selection_controller.h"
#include "app/event_selection_controller.h"
#include "app/effect_library_editor.h"
#include "app/movement_types_editor.h"
#include "app/names_text_editor.h"
#include "app/portrait_editor.h"
#include "app/save_editor.h"
#include "app/shop_editor.h"
#include "app/sprite_editor.h"
#include "app/story_flags_editor.h"
#include "app/testing_editor.h"
#include "app/audio_editor.h"
#include "app/bugfix_editor.h"
#include "app/tools_editor.h"
#include "app/scenario_editor.h"
#include "app/scenario_event_editor.h"
#include "app/text_workspace.h"
#include "app/dialogue_inspector.h"
#include "app/army_editor.h"
#include "app/art_editor.h"
#include "app/attack_editor.h"
#include "engine/event_script.h"
#include <QAction>
#include <QButtonGroup>
#include <QDialog>
#include <QDialogButtonBox>
#include <QHBoxLayout>
#include <QKeyEvent>
#include <QLabel>
#include <QMenu>
#include <QMenuBar>
#include "app/project_review_dialog.h"
#include <QComboBox>
#include <QLineEdit>
#include <QJsonArray>
#include <QListWidget>
#include <QTabWidget>
#include <QTableView>
#include <QTableWidget>
#include <QPushButton>
#include <QTimer>
#include <QVBoxLayout>
#include <algorithm>

namespace lordly {
namespace {
EditLocation selectedRow(QListWidget *list, const QString &kind) {
    auto item = list->currentItem();
    if (!item || item->isHidden())
        return {};
    const auto value = item->data(Qt::UserRole);
    if (kind == "sprites" || kind == "combatSprite")
        return {kind, -1, -1, value.toString()};
    if (kind == "scene") {
        const auto authored = item->data(Qt::UserRole + 1).toString();
        return {kind, authored.isEmpty() ? value.toInt() : -1, -1, authored};
    }
    return {kind, value.toInt()};
}
}

QJsonObject MainWindow::workspaceSelection() const {
    return registry_.selectionState(workspaces_);
}

void MainWindow::navigateTo(const EditLocation &location) {
    if (!project_ || loading_)
        return;
    try {
        if (!openLocation(location))
            throw Error(location.editor == "scene"
                            ? "Unknown scene selector, resourceKey, or authoredId for navigate"
                            : "This workspace is unavailable for the current ROM.");
    } catch (const std::exception &error) {
        if (agentSession_)
            throw;
        report(QString::fromUtf8(error.what()));
    }
}

bool MainWindow::openLocation(const EditLocation &location) {
    const QScopedValueRollback guard(navigating_, true);
    const auto entry = registry_.find(location.editor);
    if (entry) {
        if (!registry_.open(location))
            return false;
        if (entry->id != "agents" && entry->id != "Code patches") {
            auto visit = location;
            visit.editor = entry->id;
            if (visit.id < 0 && visit.key.isEmpty() && entry->currentSelection) {
                const auto actual = entry->currentSelection();
                if (!actual.editor.isEmpty())
                    visit = actual;
            }
            if (visit.key == "description")
                visit.key.clear();
            if (visit.editor == "categoryIcon" && visit.key == "create")
                visit.key = "family";
            history_.visit(visit);
        }
    } else if (location.key == "description") {
        if (agentSession_)
            return registry_.open({"names"});
    } else {
        return false;
    }
    updateNavigation();
    if (location.key == "description" && !agentSession_)
        editDescription(this, project_.get(), undo_, location.editor,
                        location.editor == "classes" ? project_->classDescriptionIndex(location.id)
                                                     : location.id,
                        [this] { updateStatus(); });
    return true;
}

void MainWindow::recordWorkspace() {
    if (navigating_ || loading_ || registry_.entries().isEmpty())
        return;
    if (const auto entry = registry_.active(workspaces_)) {
        auto where = entry->currentSelection ? entry->currentSelection() : EditLocation{};
        history_.visit(where.editor.isEmpty() ? EditLocation{entry->id} : where);
    }
    updateNavigation();
}

void MainWindow::traverseHistory(int delta) {
    if (loading_ || !history_.canMove(delta))
        return;
    const QScopedValueRollback guard(navigating_, true);
    try {
        if (registry_.open(history_.destination(delta)))
            history_.advance(delta);
    } catch (const std::exception &error) {
        report(QString::fromUtf8(error.what()));
    }
    updateNavigation();
}

void MainWindow::updateNavigation() {
    backAction_->setEnabled(!loading_ && history_.canMove(-1));
    forwardAction_->setEnabled(!loading_ && history_.canMove(1));
    if (pendingAction_->isVisible()) {
        const auto entries = EditStatusRegistry(workspaces_).entries;
        const auto entry = registry_.active(workspaces_);
        const auto current = entry && entry->currentSelection ? entry->currentSelection() : EditLocation{};
        auto first = std::find_if(entries.cbegin(), entries.cend(), [&](const PendingEdit &edit) {
            return edit.location.editor == current.editor && edit.location.id == current.id;
        });
        pendingAction_->setToolTip(first == entries.cend() ? "Review pending project edits."
                                                           : "Pending here: " + first->label);
    }
    const bool available = !loading_ && registry_.findUses(workspaces_, false);
    usesAction_->setEnabled(available);
    usesAction_->setToolTip(available ? "Find references to the current selection."
                                      : "No reference target is selected in this workspace.");
}

void MainWindow::showUses() {
    if (project_ && !loading_)
        registry_.findUses(workspaces_, true);
}

void MainWindow::reviewUses(const EditLocation &query) {
    ProjectReviewDialog dialog(*project_, query, this);
    connect(&dialog, &ProjectReviewDialog::editRequested, this, &MainWindow::navigateTo);
    dialog.exec();
}

void MainWindow::registerWorkspaces(const WorkspaceEditors &e) {
    const bool rev0 = project_->rom().revision() == 0;
    auto campaign = e.campaign;
    auto scenarios = campaign ? campaign->scenarioEditor() : nullptr;
    auto story = campaign ? campaign->eventEditor() : nullptr;
    auto attacks = e.attacks;
    auto cutscenes = e.scenes;
    auto dialogue = e.dialogue;
    auto flags = e.flags;
    auto effects = e.effects;
    QString group = "Units & Combat";
    auto uses = [this](const EditLocation &where) { reviewUses(where); };
    auto add = [&](QString id, QString title, QStringList aliases, QWidget *widget,
                   QString action, QString breadcrumb, QString terms,
                   std::function<bool(const EditLocation &)> open = {}) -> WorkspaceEntry & {
        return registry_.add({id, title, aliases, group, breadcrumb, widget, {}, std::move(open),
                              {}, {}, action, terms});
    };
    auto target = [&](const QString &id, QWidget *widget, std::function<bool(const EditLocation &)> open) {
        add(id, id, {}, widget, {}, {}, {}, std::move(open));
    };
    auto record = [this](const EditLocation &where) {
        const auto page = records_.value(where.editor);
        if (where.id >= 0) {
            page.search->clear();
            auto grid = page.table;
            bool found = false;
            for (int row = 0; row < grid->model()->rowCount(); ++row) {
                if (grid->model()->index(row, 0).data(Qt::EditRole).toInt() != where.id)
                    continue;
                grid->selectionModel()->setCurrentIndex(grid->model()->index(row, 1),
                                                        QItemSelectionModel::ClearAndSelect);
                grid->scrollTo(grid->currentIndex());
                found = true;
                break;
            }
            if (!found)
                throw Error(QString("Unknown %1 ID: %2").arg(where.editor).arg(where.id));
        }
        if (page.section && (where.key.startsWith("section:") || where.key == "promotionEditor")) {
            const auto label = where.key == "promotionEditor" ? QString("Promotion") : where.key.mid(8);
            const int index = page.section->findText(label);
            if (index >= 0)
                page.section->setCurrentIndex(index);
            WorkspaceRegistry::reveal(where.key == "promotionEditor" ? page.promotion : page.section);
        }
        return true;
    };
    auto selectionChanged = [this](QWidget *control) {
        if (control->hasFocus() && !navigating_) {
            const auto entry = registry_.active(workspaces_);
            if (entry && entry->currentSelection)
                history_.visit(entry->currentSelection());
        }
        updateNavigation();
    };
    auto bindRecord = [&](WorkspaceEntry &entry) {
        auto grid = records_.value(entry.id).table;
        entry.currentSelection = [grid, id = entry.id] {
            auto index = grid->currentIndex();
            return index.isValid() ? EditLocation{id, index.siblingAtColumn(0).data(Qt::EditRole).toInt()}
                                   : EditLocation{};
        };
        entry.findUses = uses;
        connect(grid->selectionModel(), &QItemSelectionModel::currentChanged, this,
                [selectionChanged, grid] { selectionChanged(grid); });
    };
    auto bindList = [&](WorkspaceEntry &entry, QListWidget *list) {
        if (!list)
            return;
        entry.catalog = list;
        entry.currentSelection = [list, id = entry.id, cutscenes] {
            if (id == "scene" && cutscenes->catalogTabs()->currentIndex() != 0)
                return EditLocation{};
            return selectedRow(list, id);
        };
        entry.findUses = uses;
        connect(list, &QListWidget::currentRowChanged, this,
                [selectionChanged, list] { selectionChanged(list); });
    };

    bindRecord(add("classes", "Class Roster", {}, records_.value("classes").table, "navClassRoster",
        "Classes → Class Roster", "units jobs stats", record));
    add("promotion", "Promotions & Class Families", {"Class families", "Promotions"},
        records_.value("classes").promotion, "navPromotions", "Classes → Class Roster (Promotion)",
        "family compatibility");
    add("movementTypes", "Movement Types", {"Movement types"}, e.movement,
        "navMovementTypes", "Classes → Movement Types", "terrain walk fly",
        [editor = e.movement](const EditLocation &where) {
            auto list = editor->catalog();
            for (int i = 0; where.id > 0 && i < list->count(); ++i)
                if (list->item(i)->data(Qt::UserRole).toInt() == where.id) {
                    list->item(i)->setHidden(false);
                    list->setCurrentRow(i);
                    break;
                }
            return true;
        });
    add("dayNightTransforms", "Day / Night Transforms", {"Day / Night Transforms"},
        records_.value("classes").dayNight, {}, "Classes → Class Roster (Identity)", "day night",
        [record, page = records_.value("classes")](const EditLocation &where) {
            if (where.id >= 0)
                record(EditLocation{"classes", where.id, where.child, "section:Identity"});
            if (page.section) {
                const int idx = page.section->findText("Identity");
                if (idx >= 0)
                    page.section->setCurrentIndex(idx);
            }
            return true;
        });
    bindList(add("attacks", "Attacks & Effects", {"Attacks and Effects"}, attacks, "navAttacks",
        "Attacks and Effects", "spells skills damage", [attacks](const EditLocation &where) {
            if (where.id >= 0)
                attacks->selectAttack(where.id);
            return true;
        }), attacks ? attacks->catalog() : nullptr);
    if (attacks) {
        connect(attacks->searchField(), &QLineEdit::textChanged, this, &MainWindow::updateNavigation);
        connect(attacks->categoryFilter(), &QComboBox::currentIndexChanged, this, &MainWindow::updateNavigation);
    }
    auto &animation = add("combatAnimation", "Combat Animations",
        {"Combat Animations", "Animation assignments", "animation"}, e.animations, "navCombatAnimations",
        "Combat Animations", "sequences keyframes", [editor = e.animations](const EditLocation &where) {
            if (where.key == "attack")
                editor->selectAttack(where.id, where.child);
            else if (where.id >= 0)
                editor->selectClassVariant(where.id, where.child);
            return true;
        });
    if (e.animations) {
        auto picker = e.animations->classPicker();
        animation.currentSelection = [picker] {
            return picker->currentIndex() >= 0 ? EditLocation{"combatAnimation", picker->currentData().toInt()}
                                               : EditLocation{};
        };
        animation.findUses = [uses](const EditLocation &where) { uses({"classes", where.id}); };
        connect(picker, &QComboBox::currentIndexChanged, this,
                [selectionChanged, picker] { selectionChanged(picker); });
    }
    bindRecord(add("items", "Equipment", {"Weapon types", "weaponTypes"}, records_.value("items").table, "navEquipment",
        "Items and Shops → Equipment", "weapons armor", record));
    bindRecord(add("consumables", "Consumables", {}, records_.value("consumables").table, "navConsumables",
        "Items and Shops → Consumables", "potions pedra", record));
    auto &consumableEffects = add("consumableEffects", "Consumable effects", {"Consumable effects"}, records_.value("consumables").effects,
        {}, "Items and Shops → Consumables → Effects", {}, [record](const EditLocation &where) {
            return record({"consumables", where.id});
        });
    consumableEffects.selectionState = [grid = records_.value("consumables").table] {
        const auto index = grid->currentIndex();
        return QJsonObject{{"id", index.isValid() ? index.siblingAtColumn(0).data(Qt::EditRole).toInt() : -1}};
    };
    bindList(add("shops", "Shops", {}, e.shops, "navShops", "Items and Shops → Shops",
        "store inventory", [shops = e.shops](const EditLocation &where) {
            if (where.id >= 0) {
                shops->showAllShops();
                shops->selectShop(where.id);
            }
            return true;
        }), e.shops ? e.shops->catalog() : nullptr);

    group = "Campaign & Story";
    add("campaignNode", "World Map", {"World Map"}, campaign ? campaign->mapPage() : nullptr, "navWorldMap",
        "World and Scenarios → World Map", "nodes roads locations", [campaign](const EditLocation &where) {
            if (where.id >= 0) campaign->selectNode(where.id);
            return true;
        });
    auto scenario = [this, scenarios](EditLocation where) {
        if (where.id < 0)
            return true;
        if (where.editor == "battlefield") {
            project_->loadMapEdits();
            where.id = project_->mapEdits()->scenarioForModel(where.id);
        } else if (where.editor == "town") {
            project_->loadWorld();
            const int town = where.id;
            where.id = -1;
            for (int key = 1; key < ScenarioResources::keyCount && where.id < 0; ++key)
                for (int row = 0; row < project_->world()->siteCount(key); ++row)
                    if (u16(project_->world()->scenario(key).sites, 1 + row * 4) == town) {
                        where = {"map", key, row, "site"};
                        break;
                    }
        }
        scenarios->openLocation(where);
        return true;
    };
    add("scenarios", "Scenarios & Battlefields", {}, scenarios, "navScenarios",
        "World and Scenarios → Scenarios", "missions squads deployment routes", scenario);
    for (auto id : {"map", "scenarioSettings", "town", "battlefield", "route-draft", "squad-order-draft"})
        target(id, scenarios, scenario);
    auto encounter = [editor = e.encounters](const EditLocation &where) {
        if (where.id < 0 || !editor)
            return true;
        const int key = where.editor == "encounterMap" ? where.child : -1;
        WorkspaceRegistry::reveal(editor->selectPool(where.id, key));
        return true;
    };
    add("encounters", "Neutral Encounters", {"Neutral encounters"}, e.encounters,
        "navEncounters", "World and Scenarios → Neutral encounters", "monsters random", encounter);
    target("encounterMap", e.encounters, encounter);
    target("encounterReward", e.encounters, [editor = e.encounters](const EditLocation &where) {
        auto reward = editor->selectReward(where.id);
        WorkspaceRegistry::reveal(reward);
        return reward != nullptr;
    });
    if (e.encounters) {
        auto custom = e.encounters->customSquads();
        target("customEncounter", custom, [custom](const EditLocation &where) {
            custom->editAssignment(where.id, where.child);
            WorkspaceRegistry::reveal(custom->members()->selectEquipment(where.key));
            return true;
        });
    }
    add("story-flow", "Storyline Flow", {"Flow"}, campaign ? campaign->flowPage() : nullptr, "navStoryFlow",
        "Story and Cutscenes → Flow", "chaos frame routes");
    add("story-branch", "World Map Entry Rules", {"Entry rules", "Branches"}, campaign ? campaign->branchPage() : nullptr,
        "navStoryBranches", "World and Scenarios → World Map → Entry rules", "entry conditions", [campaign](const EditLocation &where) {
            if (where.id >= 0)
                campaign->selectBranch(where.id);
            return true;
        });
    auto checkEvent = [this](ScenarioEventEditor *editor, const EditLocation &where) {
        if (!agentSession_)
            return true;
        const auto &selected = editor->eventSelection();
        if (selected.row != where.id || (!where.key.isEmpty() && selected.authoredId != where.key) ||
            (where.child >= 0 && selected.instruction != where.child))
            throw Error("Event editor did not select the requested row, rule or instruction.");
        return true;
    };
    auto &events = add("story-event", "Event Rows & Rules", {"Event rows"}, story,
        "navEventRows", "Story and Cutscenes → Event rows", "triggers flowchart logic",
        [campaign, story, checkEvent](const EditLocation &where) {
            if (where.id < 0)
                return true;
            campaign->selectEvent(where.id, where.child, where.key);
            return checkEvent(story, where);
        });
    auto eventState = [](ScenarioEventEditor *editor) {
        const auto &s = editor->eventSelection();
        QJsonArray path;
        for (int node : s.nodePath)
            path.append(node);
        return QJsonObject{{"row", s.row}, {"triggerIndex", editor->selectedEventIndex()},
                           {"triggerGroup", s.triggerGroup}, {"entryOffset", s.entryOffset},
                           {"authoredId", s.authoredId}, {"rulePath", path},
                           {"instruction", s.instruction}, {"worldLocation", s.worldLocation}};
    };
    if (story) {
        events.selectionState = [story, eventState] { return eventState(story); };
        auto picker = story->programPicker();
        events.currentSelection = [picker] {
            return picker->currentIndex() >= 0 ? EditLocation{"story-event", picker->currentData().toInt()}
                                               : EditLocation{};
        };
        events.findUses = uses;
        connect(picker, &QComboBox::currentIndexChanged, this,
                [selectionChanged, picker] { selectionChanged(picker); });
    }
    auto &stage = add("scene", "Cutscenes & Stage", {"Cutscenes", "Cutscene events"}, cutscenes, "navCutscenes",
        "Story and Cutscenes → Cutscenes", "director actors stage timeline",
        [this, cutscenes](const EditLocation &where) {
            const bool opened = cutscenes->openScene(where);
            if (!opened && agentSession_ && !cutscenes->canChangeSelection())
                throw Error("Stage rejected the selection. Correct or discard the active edit.");
            if (opened && agentSession_ && where.child >= 0 &&
                cutscenes->selection().commandWord != where.child)
                throw Error("Stage did not select the requested command word.");
            return opened;
        });
    bindList(stage, cutscenes ? cutscenes->sceneCatalog() : nullptr);
    stage.selectionState = [cutscenes] {
        const auto &s = cutscenes->selection();
        return QJsonObject{{"scene", qint64(s.sceneId.nativeKey)}, {"authoredId", s.sceneId.authoredId},
                           {"action", s.selectedAction}, {"command", s.command},
                           {"commandWord", s.commandWord}, {"position", s.playhead},
                           {"branch", s.branch}, {"canChange", cutscenes->canChangeSelection()}};
    };
    if (cutscenes)
        connect(cutscenes->catalogTabs(), &QTabWidget::currentChanged, this, &MainWindow::updateNavigation);
    add("dialogue", "Town & System Dialogue", {"Dialogue", "Town & System Dialogue", "Town dialogue"},
        dialogue, "navDialogue", "Names and Descriptions → Town & System Dialogue",
        "town info witch den system messages text archives", [dialogue](const EditLocation &where) {
            if (where.id >= 0 && where.child >= 0)
                dialogue->selectEntry(where.id & 65535, where.child | ((where.id & 65536) ? 0x8000 : 0));
            return true;
        });
    auto &flag = add("story-flag", "Story Flags", {"Story flags", "Story Flags"}, flags, "navStoryFlags",
        "Story and Cutscenes → Story Flags", "variables switches 256", [flags](const EditLocation &where) {
            if (where.id >= 0) flags->selectFlag(where.id);
            return true;
        });
    if (flags) {
        flag.currentSelection = [flags] {
            const int id = flags->selectedFlag();
            return id >= 0 && !flags->catalog()->isRowHidden(flags->catalog()->currentRow())
                       ? EditLocation{"story-flag", id} : EditLocation{};
        };
        flag.findUses = uses;
        connect(flags->catalog(), &QTableWidget::currentCellChanged, this,
                [selectionChanged, flags] { selectionChanged(flags->catalog()); });
    }
    add("names", "Names & Descriptions",
        {"Names and Descriptions", "Personal names", "personalNames", "Name tables", "nameTables"},
        e.names, "navNamesDescriptions",
        "Names and Descriptions", "personal names strings help text");
    add("descriptions", "Descriptions", {}, e.names ? e.names->descriptions() : nullptr, {},
        "Names and Descriptions → Descriptions", "text");

    group = "Art & Sprites";
    auto &portrait = add("portrait", "Portraits", {}, e.portraits, "navPortraits",
        "Sprites and Portraits → Portraits", "faces avatars", [editor = e.portraits](const EditLocation &where) {
            if (where.id >= 0)
                editor->selectPortrait(where.id, std::max(0, where.child));
            return true;
        });
    bindList(portrait, e.portraits ? e.portraits->catalog() : nullptr);
    portrait.findUses = [uses](const EditLocation &where) { uses({"classes", where.id}); };
    auto &army = add("army", "Army Sprites", {}, e.army, "navArmySprites",
        "Sprites and Portraits → Army sprites", "map walkers", [editor = e.army](const EditLocation &where) {
            if (where.id >= 0)
                editor->selectModel(where.id, std::max(0, where.child));
            return true;
        });
    bindList(army, e.army ? e.army->catalog() : nullptr);
    if (auto editor = e.army) {
        army.currentSelection = [editor] {
            const auto model = selectedRow(editor->catalog(), "army");
            return model.id < 0 ? EditLocation{} : EditLocation{"army", editor->selectedAtlas(), model.id};
        };
        army.findUses = [uses](const EditLocation &where) {
            uses({"armySprite", where.id, -1, QString::number(where.child)});
        };
    }
    auto &icon = add("icon", "Item Icons", {"Item icons"}, e.icons, "navItemIcons",
        "Sprites and Portraits → Item icons", "equipment icons", [editor = e.icons](const EditLocation &where) {
            if (where.id >= 0)
                editor->selectIcon(quint16(where.id));
            return true;
        });
    bindList(icon, e.icons ? e.icons->catalog() : nullptr);
    icon.findUses = [uses](const EditLocation &where) {
        uses({where.id & 0x200 ? "consumables" : "items", where.id & 0x1ff});
    };
    add("categoryIcon", "Class Category Icons", {"UI and Icons", "Class category icons"},
        e.category, "navCategoryIcons",
        "Sprites and Portraits → Class category icons", "crests family icons", [editor = e.category](const EditLocation &where) {
            if (where.child >= 0)
                editor->selectFamily(where.child);
            if (where.id > 0 || (where.id == 0 && where.child < 0))
                editor->selectCategory(where.id);
            if (where.key == "create")
                editor->createIcon(where.child);
            return true;
        });
    add("attackCaptions", "Battle Name Banners", {"Battle name banners", "Attack names"},
        e.captions, "navAttackNames",
        "Sprites and Portraits → Battle name banners", "attack names captions 90x15", [editor = e.captions](const EditLocation &where) {
            if (where.id >= 0)
                editor->selectAttack(where.id);
            return true;
        });
    auto &combatSprite = add("combatSprite", "Shared Actor Sprites", {}, e.combat,
        "navSharedActorSprites", "Sprites and Portraits → Shared actor sprites", "combat sheets", [editor = e.combat](const EditLocation &where) {
            if (!where.key.isEmpty())
                editor->selectBinding(where.key, std::max(0, where.child));
            return true;
        });
    bindList(combatSprite, e.combat ? e.combat->catalog() : nullptr);
    auto &sprites = add("sprites", "Sprite Library", {"Sprite library"}, e.sprites,
        "navSpriteLibrary", rev0 ? "Sprites and Portraits → Sprite library" : "Sprites and Portraits",
        "project custom sprites", [editor = e.sprites](const EditLocation &where) {
            if (!where.key.isEmpty())
                editor->selectAsset(where.key);
            return true;
        });
    bindList(sprites, e.sprites ? e.sprites->catalog() : nullptr);
    auto &library = add("effectLibrary", "Effect Library", {"Effect library"}, effects, "navEffectLibrary",
        "Sprites and Portraits → Effect library", "vfx particles", [effects](const EditLocation &where) {
            if (!where.key.isEmpty())
                effects->selectSavedEffect(where.key);
            else if (where.id >= 0)
                effects->selectEffect(where.id);
            return true;
        });
    library.selectionState = [effects] {
        const auto item = effects->catalog()->currentItem();
        return QJsonObject{{"id", item ? item->data(Qt::UserRole).toInt() : -1},
                           {"key", item ? item->data(Qt::UserRole + 1).toString() : QString{}}};
    };

    group = "Rules & Playtest";
    add("audio", "Audio & Music", {"Audio", "Music", "Soundtrack", "BGM"},
        e.audio, "navAudio", "Audio",
        "music bgm soundtrack wav export midi custom audio volume",
        [editor = e.audio](const EditLocation &where) {
            if (where.id >= 0)
                editor->selectTrack(where.id);
            return true;
        });
    add("tools", "Rules & Balance", {"Optional tools", "Game rules", "Rules and Balance", "Leader affinity"},
        e.tools, "navRulesBalance", "Rules and Balance",
        "formulas damage affinity status clock",
        [tools = e.tools](const EditLocation &where) {
            if (tools && !where.key.isEmpty())
                if (auto *w = tools->settingWidget(where.key))
                    WorkspaceRegistry::reveal(w);
            return true;
        });
    if (e.tools && e.tools->bugfixes()) {
        add("bugfix", "Bug Fixes", {"Bug Fixes", "Bugfixes", "bugfixes"},
            e.tools->bugfixes(), {}, "Rules and Balance → Bug Fixes",
            "bugfixes vanilla patches fixes",
            [bugfixes = e.tools->bugfixes()](const EditLocation &where) {
                WorkspaceRegistry::reveal(bugfixes);
                if (!where.key.isEmpty())
                    bugfixes->focusBugfix(where.key);
                return true;
            });
    }
    add("playtest", "Quick Playtest", {"Quick Playtest"}, e.testing,
        "navQuickPlaytest", "Playtest and Saves → Quick Playtest", "project64 emulator test",
        [testing = e.testing](const EditLocation &where) {
            if (where.key == "existingRom")
                testing->useExistingRom();
            if (where.id >= 0)
                testing->selectScenario(where.id);
            return true;
        });
    add("saves", "Save & Army Editor", {"Save and Army Editor"}, e.save,
        "navSaveEditor", rev0 ? "Playtest and Saves → Save and Army Editor" : "Save and Army Editor",
        "battery sra mpk pak roster");

    target("family", records_.value("classes").promotion, [this, record](const EditLocation &where) {
        project_->loadPromotion();
        const auto assignments = project_->promotion()->families["assignments"].toArray();
        for (int member = 1; member < assignments.size(); ++member)
            if (assignments[member].toInt() == where.id)
                return record({"classes", member, -1, "promotionEditor"});
        return true;
    });
    target("armyClass", e.army, [editor = e.army](const EditLocation &where) {
        editor->selectClass(where.id);
        return true;
    });
    target("rule", e.tools ? static_cast<QWidget *>(e.tools) : static_cast<QWidget *>(e.audio),
           [tools = e.tools, audio = e.audio](const EditLocation &where) {
               QWidget *field = tools ? tools->ruleField(where.key) : nullptr;
               if (!field && audio)
                   field = audio->ruleField(where.key);
               WorkspaceRegistry::reveal(field);
               return field != nullptr;
           });
    if (e.tools)
        if (auto training = e.tools->training())
            target("training", training, [training](const EditLocation &where) {
                WorkspaceRegistry::reveal(training->selectOpponent(where.id, where.child, where.key));
                return true;
            });
    if (scenarios) {
        auto eventsPage = scenarios->eventEditor();
        auto &scenarioEvents = add("Scenario events", "Scenario events", {}, eventsPage, {}, {}, {});
        scenarioEvents.selectionState = [eventsPage, eventState] { return eventState(eventsPage); };
        for (auto id : {"scenario-event", "scenario-event-rule"})
            target(id, scenarios, [this, campaign, story, scenarios, eventsPage, checkEvent](const EditLocation &where) {
                project_->loadSceneEvents();
                const auto bytes = SceneEvents::retailRow(project_->rom(), where.id);
                int scenario = -1;
                for (int at = 0; at + 5 < bytes.size(); at += 2)
                    if (u8(bytes, at) == 0x68 && bytes.mid(at + 2, 4) == QByteArray::fromHex("70e970e7")) {
                        scenario = u8(bytes, at + 1);
                        break;
                    }
                const bool rule = where.editor == "scenario-event-rule";
                if (scenario < 0 && rule)
                    for (const auto &entry : project_->scenarios()->entries())
                        if (project_->sceneEvents()->scenarioRows(entry.key).contains(where.id)) {
                            scenario = entry.key;
                            break;
                        }
                if (scenario < 0) {
                    campaign->selectEvent(where.id, where.child, where.key);
                    return checkEvent(story, where);
                }
                scenarios->selectScenario(scenario);
                WorkspaceRegistry::reveal(eventsPage);
                if (rule)
                    eventsPage->selectEventRule(where.id, where.child, where.key);
                else {
                    if (where.child >= 0)
                        eventsPage->setRawInstructions(true);
                    eventsPage->selectEventRow(where.id, where.child);
                }
                return checkEvent(eventsPage, where);
            });
    }

    // Container titles remain valid automation targets without duplicating menu entries.
    for (int i = 0; i < workspaces_->count(); ++i) {
        const auto title = workspaces_->tabText(i);
        if (!registry_.find(title))
            registry_.add({title, title, {}, "Project", title, workspaces_->widget(i)});
    }
    if (e.tools && e.tools->agentsPage())
        target("agents", e.tools->agentsPage(), {});
    else
        target("agents", workspaces_, [this](const EditLocation &) {
            QTimer::singleShot(0, agentAction_, &QAction::trigger);
            return true;
        });
    target("Code patches", workspaces_, [this](const EditLocation &) {
        patchAction_->trigger();
        return true;
    });
    for (int i = 0; i < workspaces_->count(); ++i)
        if (auto tabs = qobject_cast<QTabWidget *>(workspaces_->widget(i)))
            connect(tabs, &QTabWidget::currentChanged, this, &MainWindow::recordWorkspace);
    if (campaign)
        connect(campaign->campaignTabs(), &QTabWidget::currentChanged, this, &MainWindow::recordWorkspace);
}

void MainWindow::buildNavigateMenu() {
    if (!navigateMenu_)
        return;
    navigateMenu_->clear();
    if (quickNavigateAction_)
        navigateMenu_->addAction(quickNavigateAction_);
    navigateMenu_->addAction(backAction_);
    navigateMenu_->addAction(forwardAction_);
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
        if (auto *attackList = registry_.catalog("attacks")) {
            for (int i = 0; i < attackList->count(); ++i) {
                auto *it = attackList->item(i);
                const int id = it->data(Qt::UserRole).toInt();
                addEntry(JumpScope::Units, "Attack", it->text(), "Attacks and Effects",
                         QString::number(id), false,
                         [this, id] { navigateTo({"attacks", id}); });
            }
        }
        if (auto *shopList = registry_.catalog("shops")) {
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
        if (auto *sceneRows = registry_.catalog("scene")) {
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
        if (auto *portraitList = registry_.catalog("portrait")) {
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
                QString("[%1]  %2   ·   %3").arg(e.badge, e.title, e.breadcrumb), results);
            item->setData(Qt::UserRole, matches[m].idx);
        }
        if (results->count() > 0)
            results->setCurrentRow(0);
        buttons->button(QDialogButtonBox::Ok)->setEnabled(results->currentItem() != nullptr);

        if (tokens.isEmpty() && activeScope == JumpScope::All) {
            statusLbl->setText(
                QString("Showing %1 editors & modified items. Type to search %2 total records.")
                    .arg(results->count())
                    .arg(entries.size()));
        } else if (matches.size() > limit) {
            statusLbl->setText(
                QString("Showing top %1 of %2 matches. Keep typing to narrow.")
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
