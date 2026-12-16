#pragma once
#include "engine/director.h"
#include "engine/scene_actors.h"
#include <QSet>
#include <array>
namespace lordly {
class ItemData;
class SaveDocument;
class Scenarios;
class SceneEvents;
struct SceneLaunchPlan;
// Declared preview participants, inferred from scene requests and portraits.
// This is editor launch data, not a reconstruction of a player's active battle.
struct SceneParty {
    struct EncounterMember {
        int classId = 0, cell = 4;
        std::array<int, 2> equipment{0, 0};
    };
    struct EventHint {
        QVector<int> requiredClasses;
        QSet<int> excludedClasses;
        QVector<EncounterMember> encounterSquad;
        QString encounterSource;
        bool excludes(int cls) const;
    };
    struct SavedMember {
        int index, cell;
        QByteArray record;
    };
    QVector<int> classes, encounter;
    bool deployed = false, leaderOnly = false, preserved = false;
    QVector<SavedMember> savedMembers;
    QVector<EncounterMember> encounterSquad;
    QString encounterSource;
    static EventHint eventHint(const SceneEvents &, const Directors &, const SceneLaunchPlan &,
                               const Scenarios *scenarios = nullptr);
    static std::optional<SceneParty> infer(const DirectorProgram &, int classCount,
                                           const EventHint &hint = {});
    QString description() const;
    void useSavedUnit(const SaveDocument &, int unit);
    void supply(SceneActors &, const BodyAnimationData &, bool reset = false,
                const ItemData *items = nullptr) const;
};
} // namespace lordly
