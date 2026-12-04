#pragma once
#include "engine/director.h"
#include "engine/scene_actors.h"
#include <QSet>
namespace lordly {
class SaveDocument;
class SceneEvents;
struct SceneLaunchPlan;
// Declared preview participants, inferred from scene requests and portraits.
// This is editor launch data, not a reconstruction of a player's active battle.
struct SceneParty {
    struct EventHint {
        QVector<int> requiredClasses;
        QSet<int> excludedClasses;
        bool excludes(int cls) const;
    };
    struct SavedMember {
        int index, cell;
        QByteArray record;
    };
    QVector<int> classes, encounter;
    bool deployed = false, leaderOnly = false, preserved = false;
    QVector<SavedMember> savedMembers;
    static EventHint eventHint(const SceneEvents &, const Directors &, const SceneLaunchPlan &);
    static std::optional<SceneParty> infer(const DirectorProgram &, int classCount,
                                           const EventHint &hint = {});
    QString description() const;
    void useSavedUnit(const SaveDocument &, int unit);
    void supply(SceneActors &, const BodyAnimationData &, bool reset = false) const;
};
} // namespace lordly
