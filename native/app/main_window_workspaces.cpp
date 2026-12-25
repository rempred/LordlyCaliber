#include "app/main_window.h"
#include "app/army_editor.h"
#include "app/art_editor.h"
#include "app/attack_caption_editor.h"
#include "app/attack_editor.h"
#include "app/audio_editor.h"
#include "app/campaign_editor.h"
#include "app/category_icon_editor.h"
#include "app/combat_animation_editor.h"
#include "app/combat_editor.h"
#include "app/cutscene_editor.h"
#include "app/day_night_editor.h"
#include "app/dialogue_inspector.h"
#include "app/effect_library_editor.h"
#include "app/encounter_editor.h"
#include "app/movement_types_editor.h"
#include "app/names_text_editor.h"
#include "app/pending_edits.h"
#include "app/portrait_editor.h"
#include "app/save_editor.h"
#include "app/scenario_editor.h"
#include "app/shop_editor.h"
#include "app/sprite_editor.h"
#include "app/story_flags_editor.h"
#include "app/testing_editor.h"
#include "app/tools_editor.h"
#include "app/workspace_editors.h"
#include <QAction>
#include <QByteArray>
#include <QElapsedTimer>
#include <QFileDialog>
#include <QFileInfo>
#include <QLabel>
#include <QLockFile>
#include <QPushButton>
#include <QSettings>
#include <QStandardPaths>
#include <QStatusBar>
#include <QTabWidget>
#include <QToolBar>
#include <QUndoGroup>
#include <QUndoStack>
#include <QtGlobal>
#include <cstdio>
#include <memory>
#include <utility>

namespace lordly {
void MainWindow::installProject(Project project) {
    const bool prof = qEnvironmentVariable("LORDLY_PROFILE_LOAD") == "1";
    QElapsedTimer totalTimer, stepTimer;
    if (prof) {
        totalTimer.start();
        stepTimer.start();
    }
    auto mark = [&](const char *label) {
        if (prof)
            std::fprintf(stderr, "[profile] installProject.%s=%lldms\n", label,
                         stepTimer.restart());
    };
    clearRecovery();
    beginRecoverySession();
    registry_.clear();
    history_.clear();
    records_.clear();
    WorkspaceEditors editors;
    if (auto back = findChild<QAction *>("returnToClassSetup"))
        back->setVisible(false);
    if (auto back = findChild<QPushButton *>("returnToClassSetupButton"))
        back->hide();
    undo_->clear();
    while (workspaces_->count()) {
        auto old = workspaces_->widget(0);
        workspaces_->removeTab(0);
        delete old;
    }
    project_ = std::make_unique<Project>(std::move(project));
    if (modifiedRomBanner_ && modifiedRomLabel_) {
        const auto runtimeBytes = project_->runtimeRom().bytes();
        const bool isExportedBuild = runtimeBytes != project_->rom().bytes();
        const bool isCleanRetail = !isExportedBuild && project_->runtimeRom().isVanillaRetail();
        if (isCleanRetail) {
            modifiedRomBanner_->hide();
        } else {
            modifiedRomLabel_->setText(
                isExportedBuild
                    ? "<b>Non-vanilla / exported ROM opened:</b> Opening modded ROMs is not "
                      "supported as an editing workflow — open a clean vanilla retail ROM plus "
                      "your saved <code>.lcproject</code> project file instead."
                    : "<b>Non-vanilla ROM detected:</b> Opening modded ROMs is not supported as "
                      "an editing workflow — open a clean vanilla retail ROM plus a "
                      "<code>.lcproject</code> project file instead.");
            modifiedRomBanner_->show();
        }
    }
    if (agentSession_)
        agentBaseline_ = std::make_unique<Project>(*project_);
    const auto caps = project_->capabilities();
    const bool rev0 = caps.fullRebuild;
    if (rev1Banner_)
        rev1Banner_->setVisible(!caps.fullRebuild);

    // 1. Classes (+ Movement Types)
    if (rev0) {
        auto classesWorkspace = new QTabWidget;
        classesWorkspace->setObjectName("classesWorkspace");
        classesWorkspace->addTab(createRecordWorkspace(Table::Classes), "Class Roster");
        classesWorkspace->addTab(
            editors.movement = new MovementTypesEditor(project_.get(), undo_, [this] { updateStatus(); }),
            "Movement Types");
        workspaces_->addTab(classesWorkspace, "Classes");
    } else {
        addRecordWorkspace(Table::Classes, "Classes");
    }
    mark("classes");

    // 2. Attacks & Effects (and pre-build Campaign/Scenarios on Rev 0 so Shops & Encounters can be placed cleanly)
    AttackEditor *attacks = nullptr;
    CombatAnimationEditor *combatAnimations = nullptr;
    CampaignEditor *campaign = nullptr;
    ShopEditor *shops = nullptr;
    EncounterEditor *encounters = nullptr;
    QTabWidget *storylineTabs = nullptr;
    if (rev0) {
        attacks = editors.attacks = new AttackEditor(project_.get(), undo_, [this] { updateStatus(); });
        workspaces_->addTab(attacks, "Attacks and Effects");
        mark("attacks");
        combatAnimations =
            editors.animations = new CombatAnimationEditor(project_.get(), undo_, [this] { updateStatus(); });
        mark("combatAnimations");
        connect(attacks, &AttackEditor::editAnimation, this,
                [this](int classId, int attackId) {
                    navigateTo({"combatAnimation", classId, attackId, "attack"});
                });
        campaign = editors.campaign = new CampaignEditor(project_.get(), undo_, [this] { updateStatus(); });
        campaign->openWorkspace = [this](const EditLocation &target) { return openLocation(target); };
        mark("campaign");
        if (auto scenarios = campaign->scenarioEditor()) {
            shops = editors.shops = scenarios->takeShops();
            encounters = editors.encounters = scenarios->takeEncounters();
            scenarios->detachGlobalClockRule();
        }
        storylineTabs = campaign->takeStorylineTabs();
    }

    // 3. Items & Shops (Equipment, Consumables, Shops)
    auto itemsWorkspace = new QTabWidget;
    itemsWorkspace->setObjectName("itemsWorkspace");
    itemsWorkspace->addTab(createRecordWorkspace(Table::Items), "Equipment");
    itemsWorkspace->addTab(createRecordWorkspace(Table::Consumables), "Consumables");
    if (shops)
        itemsWorkspace->addTab(shops, "Shops");
    workspaces_->addTab(itemsWorkspace, "Items and Shops");
    mark("items");

    // 4. Combat Animations
    if (combatAnimations)
        workspaces_->addTab(combatAnimations, "Combat Animations");

    // 5. Sprites & Portraits (flattened 2-level tabs: pixel editors + Sprite & Effect Libraries)
    auto libraryArtwork = editors.sprites = new SpriteEditor(project_.get(), undo_, [this] { updateStatus(); });
    if (rev0) {
        auto effects = editors.effects = new EffectLibraryEditor(project_.get(), undo_, [this] { updateStatus(); });
        auto artwork = new QTabWidget;
        artwork->setObjectName("artWorkspace");
        artwork->addTab(editors.portraits = new PortraitEditor(project_.get(), undo_, [this] { updateStatus(); }),
                        "Portraits");
        artwork->addTab(editors.army = new ArmyEditor(project_.get(), undo_, [this] { updateStatus(); }),
                        "Army sprites");
        artwork->addTab(editors.icons = new ArtEditor(project_.get(), undo_, [this] { updateStatus(); }),
                        "Item icons");
        artwork->addTab(editors.category = new CategoryIconEditor(project_.get(), undo_, [this] { updateStatus(); }),
                        "Class category icons");
        auto captions = editors.captions = new AttackCaptionEditor(project_.get(), undo_, [this] { updateStatus(); });
        artwork->addTab(captions, "Battle name banners");
        if (attacks) {
            connect(attacks, &AttackEditor::editCaption, this,
                    [this](int id) { navigateTo({"attackCaptions", id}); });
            connect(captions, &AttackCaptionEditor::openAttack, this,
                    [this](int id) { navigateTo({"attacks", id}); });
        }
        artwork->addTab(editors.combat = new CombatEditor(project_.get(), undo_, [this] { updateStatus(); }),
                        "Shared actor sprites");
        artwork->addTab(libraryArtwork, "Sprite library");
        artwork->addTab(effects, "Effect library");
        connect(effects, &EffectLibraryEditor::editArtwork, this,
                [this](const QString &id) { navigateTo({"sprites", -1, -1, id}); });
        workspaces_->addTab(artwork, "Sprites and Portraits");
    } else {
        workspaces_->addTab(libraryArtwork, "Sprites and Portraits");
    }
    mark("artwork");

    // 6. World and Scenarios (World Map, Scenarios, Neutral Encounters)
    if (campaign) {
        if (encounters)
            campaign->addWorkspaceTab(encounters, "Neutral encounters");
        workspaces_->addTab(campaign, "World and Scenarios");
    }

    // 7. Story and Cutscenes (Flow, Event rows, Cutscenes, Story Flags)
    DialogueInspector *dialogue = nullptr;
    if (storylineTabs) {
        if (auto cutscenes = editors.scenes = campaign->cutsceneEditor())
            dialogue = editors.dialogue = cutscenes->takeDialogueTab();
        mark("storyline.dialogue");
        storylineTabs->addTab(
            editors.flags = new StoryFlagsEditor(
                project_.get(), undo_, [this] { updateStatus(); },
                [this](const EditLocation &loc) { navigateTo(loc); }),
            "Story Flags");
        mark("storyline.flags");
        workspaces_->addTab(storylineTabs, "Story and Cutscenes");
    }
    mark("storyline");

    // 8. Names and Descriptions (Names, Descriptions, Town & System Dialogue)
    editors.names = new NamesTextEditor(
        project_.get(), undo_, [this] { updateStatus(); }, nullptr,
        [this](const EditLocation &loc) { navigateTo(loc); });
    if (dialogue)
        editors.names->addDialogueTab(dialogue, "Town & System Dialogue");
    workspaces_->addTab(editors.names, "Names and Descriptions");
    mark("namesText");

    // 9. Audio (top-level soundtrack library, lossless WAV export, situations, custom music)
    if (caps.toolsAndBalance) {
        workspaces_->addTab(
            editors.audio = new AudioEditor(
                project_.get(), undo_, [this] { updateStatus(); },
                [this](const EditLocation &loc) { navigateTo(loc); }),
            "Audio");
    }
    mark("audio");

    // 10. Rules and Balance
    if (caps.toolsAndBalance) {
        workspaces_->addTab(
            editors.tools = new ToolsEditor(project_.get(), undo_, [this] { updateStatus(); }, nullptr, false),
            "Rules and Balance");
    }
    mark("tools");

    // 10. Playtest and Saves
    if (caps.fullRebuild) {
        auto playtestWorkspace = new QTabWidget;
        playtestWorkspace->setObjectName("playtestWorkspace");
        auto testing = editors.testing = new TestingEditor(project_->rom().sourcePath(), nullptr, true);
        playtestWorkspace->addTab(testing, "Quick Playtest");
        auto save = editors.save = new SaveEditor(project_.get());
        undoGroup_->addStack(save->undoStack());
        connect(save, &SaveEditor::changed, this, &MainWindow::updateStatus);
        playtestWorkspace->addTab(save, "Save and Army Editor");
        connect(playtestWorkspace, &QTabWidget::currentChanged, this,
                &MainWindow::updateActiveUndoStack);
        workspaces_->addTab(playtestWorkspace, "Playtest and Saves");
        if (auto cutscenes = editors.scenes)
            cutscenes->setSaveProvider([save]() -> const SaveDocument * {
                return save->document() ? &*save->document() : nullptr;
            });
        testing->setProjectRevision(projectRevision_, false);
        testBuildLock_.reset();
        const auto sourceId = QString::fromLatin1(project_->runtimeRom().sha256Hex().left(16));
        testBuildSettingsKey_ = "testing/buildPath/" + sourceId;
        const auto defaultPath = QStandardPaths::writableLocation(QStandardPaths::AppLocalDataLocation) +
            "/Testing/ROMs/" + sourceId + "/" + QFileInfo(project_->rom().sourcePath()).fileName();
        testBuildPath_ = QSettings().value(testBuildSettingsKey_, defaultPath).toString();
        testing->setBuildPath(testBuildPath_);
        connect(testing, &TestingEditor::testProjectRequested, this, &MainWindow::buildForTesting);
        connect(testing, &TestingEditor::assignmentFinished, this, [this](const QString &message) {
            statusBar()->showMessage(message, 8000);
        });
        connect(testing, &TestingEditor::buildLocationRequested, this, [this, testing] {
            if (loading_)
                return;
            const auto path = QFileDialog::getSaveFileName(this, "Choose the reusable test ROM location",
                testBuildPath_, "N64 ROM (*.v64 *.z64 *.n64)");
            if (path.isEmpty())
                return;
            if (QFileInfo(path).canonicalFilePath() == QFileInfo(project_->rom().sourcePath()).canonicalFilePath()) {
                report("Choose a test output different from the source ROM.");
                return;
            }
            testBuildLock_.reset();
            testBuildPath_ = path;
            QSettings().setValue(testBuildSettingsKey_, path);
            testing->setBuildPath(path);
        });
        if (auto scenario = campaign->scenarioEditor())
            scenario->testScenario = [this](int key) { navigateTo({"playtest", key}); };
        connect(testing, &TestingEditor::editDefaultArmy, this,
                [this, playtestWorkspace, save, testing](const QByteArray &bytes) {
                    auto returnToTesting = [this, playtestWorkspace, testing] {
                        workspaces_->setCurrentWidget(playtestWorkspace);
                        playtestWorkspace->setCurrentWidget(testing);
                    };
                    if (save->editDefaultArmy(
                            bytes,
                            [testing, returnToTesting](const QByteArray &army) {
                                testing->setDefaultArmy(army);
                                returnToTesting();
                            },
                            returnToTesting)) {
                        workspaces_->setCurrentWidget(playtestWorkspace);
                        playtestWorkspace->setCurrentWidget(save);
                    }
                });
    } else if (caps.batterySaveEditing) {
        auto save = editors.save = new SaveEditor(project_.get());
        undoGroup_->addStack(save->undoStack());
        connect(save, &SaveEditor::changed, this, &MainWindow::updateStatus);
        workspaces_->addTab(save, "Save and Army Editor");
    }
    mark("playtest");
    for (auto drafts : workspaces_->findChildren<PendingEdits *>())
        connect(drafts, &PendingEdits::changed, this, &MainWindow::updateStatus);
    for (int i = 0; i < workspaces_->count(); ++i)
        workspaces_->setTabToolTip(i, workspaces_->tabText(i));
    registerWorkspaces(editors);
    recordWorkspace();
    buildNavigateMenu();
    updateStatus();
    mark("finalize");
    if (prof)
        std::fprintf(stderr, "[profile] installProject.TOTAL=%lldms\n", totalTimer.elapsed());
}
} // namespace lordly
