#include "engine/project.h"
#include "engine/battlefield_clone.h"
#include "engine/body_selection.h"
#include "engine/body_visual_policy.h"
#include "engine/effect_resources.h"
#include "engine/mission_battlefield.h"
#include "engine/new_campaign.h"
#include "engine/pose_runtime.h"
#include "engine/scenario_battlefields.h"
#include <QJsonArray>
#include <QJsonObject>
#include <QSet>
#include <QtConcurrent>
#include <exception>
#include <functional>
#include <mutex>
#include <utility>
#include <vector>

namespace lordly {
bool Project::isAuthoredScenario(int key) const {
    for (const auto &value : scenarioBattlefields_)
        if (value.toObject()["key"].toInt() == key)
            return true;
    return false;
}
void Project::preloadAllDomains() {
    if (rom_.revision() != 0) {
        loadTexts();
        return;
    }
    const Rom &baseRom = rom_;
    const Rom &activeRom = rom();
    (void)baseRom.sha256Hex();
    if (&activeRom != &baseRom)
        (void)activeRom.sha256Hex();
    const bool hasBattlefieldRom = battlefieldRom_.has_value();
    const int classCount = int(records(Table::Classes).size());
    const ClassData origClasses = originalClasses_.value_or(ClassData{});

    QMap<QString, TextBank> loadedTexts;
    std::optional<Promotion> loadedPromotion;
    std::optional<Shops> loadedShops;
    std::optional<ConsumableEffects> loadedConsumableEffects;
    std::optional<Encounters> loadedEncounters;
    std::optional<Scenarios> loadedScenarios;
    std::optional<ScenarioWorld> loadedWorld;
    std::optional<MapEdits> loadedMapEdits;
    std::optional<AttackData> loadedAttacks;
    std::shared_ptr<const StoryRoutes> loadedStoryRoutes;
    std::optional<CampaignMap> loadedCampaignMap;
    std::optional<Training> loadedTraining;
    std::optional<ScenePrograms> loadedScenePrograms;
    std::optional<SceneEvents> loadedSceneEvents;
    std::optional<Dialogues> loadedDialogues;
    std::optional<NameTables> loadedNameTables;
    std::optional<ToolSettings> loadedTools;
    std::optional<AvatarArtwork> loadedAvatars;
    std::optional<IconArtwork> loadedIcons;
    std::optional<CategoryIcons> loadedCategoryIcons;
    std::optional<ArmyArtwork> loadedArmy;
    std::optional<CombatArtwork> loadedCombat;
    std::optional<AnimationSequences> loadedAnimSeqs;
    std::optional<AnimationRoutes> loadedAnimRoutes;
    std::optional<AnimationOverrides> loadedAnimOverrides;

    std::exception_ptr requiredError;
    std::mutex errorMutex;
    auto recordRequiredError = [&] {
        std::lock_guard<std::mutex> lock(errorMutex);
        if (!requiredError)
            requiredError = std::current_exception();
    };
    auto tryOptional = [](const auto &fn) {
        try {
            fn();
        } catch (const std::exception &) {
        }
    };

    std::vector<std::function<void()>> tasks;
    if (texts_.isEmpty())
        tasks.emplace_back([&] {
            try {
                loadedTexts = TextBank::load(baseRom);
            } catch (...) {
                recordRequiredError();
            }
        });
    if (!promotion_)
        tasks.emplace_back([&] {
            try {
                loadedPromotion = Promotion::load(baseRom);
            } catch (...) {
                recordRequiredError();
            }
        });
    if (!shops_)
        tasks.emplace_back([&] {
            try {
                loadedShops = Shops::load(baseRom);
            } catch (...) {
                recordRequiredError();
            }
        });
    if (!consumableEffects_)
        tasks.emplace_back([&] {
            try {
                loadedConsumableEffects = ConsumableEffects::load(baseRom);
            } catch (...) {
                recordRequiredError();
            }
        });
    if (!encounters_)
        tasks.emplace_back([&] {
            try {
                loadedEncounters = Encounters::load(baseRom, classCount);
            } catch (...) {
                recordRequiredError();
            }
        });
    if (!scenarios_)
        tasks.emplace_back([&] {
            try {
                loadedScenarios = Scenarios::load(activeRom, hasBattlefieldRom);
            } catch (...) {
                recordRequiredError();
            }
        });
    if (!world_)
        tasks.emplace_back([&] {
            try {
                loadedWorld = ScenarioWorld::load(activeRom);
            } catch (...) {
                recordRequiredError();
            }
        });
    if (!scenePrograms_)
        tasks.emplace_back([&] {
            tryOptional([&] { loadedScenePrograms = ScenePrograms::load(baseRom); });
        });
    if (!sceneEvents_)
        tasks.emplace_back([&] {
            tryOptional([&] { loadedSceneEvents = SceneEvents::load(baseRom); });
        });
    if (!dialogues_)
        tasks.emplace_back([&] {
            tryOptional([&] { loadedDialogues = Dialogues::load(baseRom); });
        });
    if (!storyRoutes_ || !campaignMap_ || !training_)
        tasks.emplace_back([&] {
            tryOptional([&] {
                auto routes = storyRoutes_ ? storyRoutes_ : std::make_shared<const StoryRoutes>(baseRom);
                loadedStoryRoutes = routes;
                if (!campaignMap_)
                    loadedCampaignMap.emplace(baseRom, routes.get());
                if (!training_)
                    loadedTraining = Training::load(baseRom, routes.get());
            });
        });
    if (!animationSequences_ || !animationRoutes_ || !animationOverrides_)
        tasks.emplace_back([&] {
            tryOptional([&] {
                auto seqs = animationSequences_ ? *animationSequences_
                                                : AnimationSequences::load(baseRom);
                const auto rawRoutes = AnimationRoutes::load(baseRom);
                BodyVisualPolicyImage::validate(baseRom, rawRoutes);
                BodySelectionImage::validate(baseRom, rawRoutes.privatePoses());
                PoseRuntimeImage::validate(baseRom, rawRoutes.privatePoses(),
                                           seqs.sourceRequiresWideStates(),
                                           rawRoutes.hasBodyPolicies());
                auto routes = seqs.baseRoutes(rawRoutes);
                auto overrides = AnimationOverrides::load(baseRom, origClasses, rawRoutes);
                loadedAnimSeqs = std::move(seqs);
                loadedAnimRoutes = std::move(routes);
                loadedAnimOverrides = std::move(overrides);
            });
        });
    if (!attacks_)
        tasks.emplace_back([&] {
            tryOptional([&] {
                auto data = AttackData::load(baseRom);
                for (const auto &attack : data.entries())
                    validateEffectArtwork(baseRom, attack.visual);
                loadedAttacks = std::move(data);
            });
        });
    if (!combat_)
        tasks.emplace_back([&] {
            tryOptional([&] { loadedCombat = CombatArtwork::load(baseRom); });
        });
    if (!army_)
        tasks.emplace_back([&] {
            tryOptional([&] { loadedArmy = ArmyArtwork::load(baseRom); });
        });
    if (!avatars_)
        tasks.emplace_back([&] {
            tryOptional([&] { loadedAvatars = AvatarArtwork::load(baseRom); });
        });
    if (!icons_)
        tasks.emplace_back([&] {
            tryOptional([&] { loadedIcons = IconArtwork::load(baseRom); });
        });
    if (!categoryIcons_)
        tasks.emplace_back([&] {
            tryOptional([&] { loadedCategoryIcons = CategoryIcons::load(baseRom); });
        });
    if (!mapEdits_)
        tasks.emplace_back([&] {
            tryOptional([&] { loadedMapEdits = MapEdits::load(activeRom); });
        });
    if (!nameTables_)
        tasks.emplace_back([&] {
            tryOptional([&] { loadedNameTables.emplace(baseRom); });
        });
    if (!tools_)
        tasks.emplace_back([&] {
            tryOptional([&] { loadedTools = ToolSettings::load(baseRom); });
        });

    QtConcurrent::blockingMap(tasks, [](const std::function<void()> &fn) { fn(); });
    if (requiredError)
        std::rethrow_exception(requiredError);

    if (texts_.isEmpty() && !loadedTexts.isEmpty())
        texts_ = std::move(loadedTexts);
    if (!promotion_ && loadedPromotion)
        promotion_ = std::move(loadedPromotion);
    if (!shops_ && loadedShops)
        shops_ = std::move(loadedShops);
    if (!consumableEffects_ && loadedConsumableEffects)
        consumableEffects_ = std::move(loadedConsumableEffects);
    if (!encounters_ && loadedEncounters)
        encounters_ = std::move(loadedEncounters);
    if (!scenePrograms_ && loadedScenePrograms)
        scenePrograms_ = std::move(loadedScenePrograms);
    if (!sceneEvents_ && loadedSceneEvents)
        sceneEvents_ = std::move(loadedSceneEvents);
    if (!scenarios_ && loadedScenarios) {
        for (const auto &value : scenarioBattlefields_) {
            const auto row = value.toObject();
            loadedScenarios->setAuthoredScenario(row["key"].toInt(), row["name"].toString());
        }
        scenarios_ = std::move(loadedScenarios);
    }
    if (scenarios_ && sceneEvents_)
        scenarios_->setNewCampaign(!NewCampaign::settings(*sceneEvents_).isEmpty());
    if (!world_ && loadedWorld) {
        QSet<int> editableKeys;
        if (rom().revision() == 0) {
            for (int key = 1; key < MissionTables::keyCount; ++key) {
                if (key == 54 || !MissionTables::hasScenario(rom(), key))
                    continue;
                const int model = u8(MissionTables::row(rom(), MissionTables::Scenario, key), 3);
                if (model >= 4)
                    editableKeys.insert(key);
            }
        }
        for (const auto &value : scenarioBattlefields_)
            editableKeys.insert(value.toObject()["key"].toInt());
        loadedWorld->setEditableSiteKeys(editableKeys);
        world_ = std::move(loadedWorld);
    }
    if (!storyRoutes_ && loadedStoryRoutes)
        storyRoutes_ = std::move(loadedStoryRoutes);
    if (!campaignMap_ && loadedCampaignMap)
        campaignMap_ = std::move(loadedCampaignMap);
    if (!training_ && loadedTraining)
        training_ = std::move(loadedTraining);
    if (!dialogues_ && loadedDialogues)
        dialogues_ = std::move(loadedDialogues);
    if (!animationSequences_ && loadedAnimSeqs)
        animationSequences_ = std::move(loadedAnimSeqs);
    if (!animationRoutes_ && loadedAnimRoutes)
        animationRoutes_ = std::move(loadedAnimRoutes);
    if (!animationOverrides_ && loadedAnimOverrides)
        animationOverrides_ = std::move(loadedAnimOverrides);
    if (!attacks_ && loadedAttacks) {
        QJsonObject names;
        names["0"] = "None";
        for (int id = 1; id < loadedAttacks->entries().size(); ++id)
            if (!contentDeleted("attacks", id))
                names[QString::number(id)] = AttackData::displayName(loadedAttacks->entry(id));
        catalog_["ACTION_NAMES"] = names;
        attacks_ = std::move(loadedAttacks);
    }
    if (!combat_ && loadedCombat)
        combat_ = std::move(loadedCombat);
    if (!army_ && loadedArmy)
        army_ = std::move(loadedArmy);
    if (!avatars_ && loadedAvatars)
        avatars_ = std::move(loadedAvatars);
    if (!icons_ && loadedIcons)
        icons_ = std::move(loadedIcons);
    if (!categoryIcons_ && loadedCategoryIcons)
        categoryIcons_ = std::move(loadedCategoryIcons);
    if (!mapEdits_ && loadedMapEdits)
        mapEdits_ = std::move(loadedMapEdits);
    if (!nameTables_ && loadedNameTables)
        nameTables_ = std::move(loadedNameTables);
    if (!tools_ && loadedTools)
        tools_ = std::move(loadedTools);
}
QVector<int> Project::availableScenarioBattlefields() const {
    QVector<int> available;
    if (rom_.revision()) return available;
    QSet<int> assigned;
    for (const auto &value : scenarioBattlefields_)
        assigned.insert(value.toObject()["key"].toInt());
    for (int key = 1; key < ScenarioResources::keyCount; ++key)
        if (ScenarioResources::isNewKey(key) && !assigned.contains(key) &&
            !ScenarioResources::hasScenario(rom(),key)) available.append(key);
    for (int key : {10, 22, 35, 62}) {
        if (assigned.contains(key)) continue;
        if (ScenarioResources::row(rom(),key) == QByteArray::fromHex("000000000000ff0000") &&
            WorldResources::row(rom(),key) == QByteArray(12, 0)) available.append(key);
    }
    return available;
}
QString Project::scenarioName(int key) const {
    for (const auto &value : scenarioBattlefields_) {
        const auto row = value.toObject();
        if (row["key"].toInt() == key) return row["name"].toString();
    }
    return scenarios_ && scenarios_->entries().contains(key)
               ? scenarios_->scenario(key).name : QString("Scenario %1").arg(key);
}
void Project::setScenarioBattlefields(const QJsonArray &entries) {
    validateScenarioBattlefieldMetadata(entries);
    if (entries == scenarioBattlefields_) return;
    const auto oldScenarios = scenarios_ ? scenarios_->json() : QJsonObject{};
    const auto oldWorld = world_ ? world_->json() : QJsonObject{};
    const auto oldMap = mapEdits_ ? mapEdits_->json() : QJsonObject{};
    const auto originalWorld = world_ ? ScenarioWorld::load(rom()).json() : QJsonObject{};
    bool appendOnly=entries.size()>scenarioBattlefields_.size();
    for(int i=0;appendOnly&&i<scenarioBattlefields_.size();++i)
        appendOnly=entries[i]==scenarioBattlefields_[i];
    auto image = appendOnly ? rom().bytes() : rom_.bytes();
    for (int index=appendOnly?int(scenarioBattlefields_.size()):0;index<entries.size();++index) {
        const auto value=entries[index];
        const auto row = value.toObject(), snapshot = row["snapshot"].toObject();
        const int key = row["key"].toInt();
        // A snapshot in the opened ROM already owns its native resources.
        // Later edits baked into that ROM are its current starting point.
        if (originalScenarioBattlefields_.contains(value)) continue;
        auto working = Rom::fromBytes(image);
        image = MissionBattlefield::prepare(working, key, snapshot["units"].toObject());
        image = BattlefieldClone::apply(Rom::fromBytes(image), key, snapshot["art"].toObject());
    }
    auto next = *this;
    next.scenarioBattlefields_ = entries;
    next.battlefieldRom_ = Rom::fromBytes(rom_.serialize(image), rom_.sourcePath());
    next.scenarios_.reset(); next.world_.reset(); next.mapEdits_.reset();
    if (!oldScenarios.isEmpty()) {
        next.loadScenarios();
        auto rows = oldScenarios["scenarios"].toObject();
        const auto initial = next.scenarios_->json()["scenarios"].toObject();
        for (const auto &value : entries) {
            const auto row = value.toObject();
            const auto key = QString::number(row["key"].toInt());
            bool previouslyAssigned = false;
            for (const auto &prior : scenarioBattlefields_)
                previouslyAssigned |= prior.toObject()["key"] == row["key"];
            if (!previouslyAssigned) rows[key] = initial[key];
        }
        auto state = oldScenarios; state["scenarios"] = rows;
        next.scenarios_->apply(state, next.classData());
    }
    if (!oldWorld.isEmpty()) {
        next.loadWorld();
        auto rows = oldWorld["scenarios"].toObject();
        const auto initial = next.world_->json();
        const auto initialRows = initial["scenarios"].toObject();
        for (const auto &value : entries) {
            const auto row = value.toObject();
            const auto key = QString::number(row["key"].toInt());
            bool previouslyAssigned = false;
            for (const auto &prior : scenarioBattlefields_)
                previouslyAssigned |= prior.toObject()["key"] == row["key"];
            if (!previouslyAssigned) rows[key] = initialRows[key];
        }
        auto state = oldWorld; state["scenarios"] = rows;
        // Keep pre-existing edits to global town definitions while allowing
        // the clone materializer to establish any new baseline records.
        auto towns = QByteArray::fromHex(initial["towns"].toString().toLatin1());
        const auto before = QByteArray::fromHex(originalWorld["towns"].toString().toLatin1());
        const auto after = QByteArray::fromHex(oldWorld["towns"].toString().toLatin1());
        for (int at = 0; at < after.size(); at += 28)
            if (before.mid(at, 28) != after.mid(at, 28)) towns.replace(at, 28, after.mid(at, 28));
        state["towns"] = QString::fromLatin1(towns.toHex());
        next.world_->apply(state);
    }
    if (!oldMap.isEmpty()) { next.loadMapEdits(); next.mapEdits_->apply(oldMap); }
    *this = std::move(next);
}
void Project::createScenarioBattlefield(int targetKey, int sourceKey, const QString &mode,
                                        const QString &value) {
    if (!availableScenarioBattlefields().contains(targetKey))
        throw Error("Choose an unused battlefield slot");
    const auto name = value.trimmed();
    if (name.isEmpty() || name.size() > 120) throw Error("Enter a scenario name of 1–120 characters");
    if (mode != "exact" && mode != "mapOnly" && mode != "blank")
        throw Error("Choose how to create the battlefield");
    auto next = *this;
    next.loadScenarios(); next.loadWorld(); next.loadMapEdits();
    const auto rendered = next.mapEdits_->modified() ? next.mapEdits_->rebuild(next.rom()) : next.rom().bytes();
    auto sourceScenarios=*next.scenarios_;
    // New Campaign clears active deployments but retains their templates for
    // an explicit "Copy map and squads" operation, including after ROM reopen.
    if(mode=="exact"&&next.sceneEvents_) {
        const auto templates=NewCampaign::settings(*next.sceneEvents_)["templates"].toObject()["scenarios"].toObject();
        if(templates.contains(QString::number(sourceKey))) {
            auto json=sourceScenarios.json();auto rows=json["scenarios"].toObject();
            rows[QString::number(sourceKey)]=templates[QString::number(sourceKey)];json["scenarios"]=rows;
            sourceScenarios.apply(json,next.classData());
        }
    }
    const auto units = MissionBattlefield::capture(next.rom(), sourceScenarios, *next.world_, sourceKey, mode);
    QVector<int> pointRows;
    for (const auto &row : units["pointRows"].toArray()) pointRows.append(row.toInt());
    const auto art = BattlefieldClone::capture(Rom::fromBytes(rendered), sourceKey, mode == "blank", pointRows);
    auto entries = next.scenarioBattlefields_;
    entries.append(QJsonObject{{"key", targetKey}, {"source", sourceKey}, {"mode", mode}, {"name", name},
                              {"snapshot", QJsonObject{{"art", art}, {"units", units}}}});
    next.setScenarioBattlefields(entries);
    *this = std::move(next);
}
} // namespace lordly
