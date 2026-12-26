#pragma once
#include "app/scene_preview_session.h"
#include "engine/scenarios.h"
#include "engine/scene_story_cast.h"

namespace lordly {
struct SceneLaunchOptions {
    int visitingUnit, missionScenario, missionNumber, chapter, reward, imageRow;
    std::array<StoryCastMember, 5> cast;
    std::array<QString, 4> names;
};

// Resolves a launch from value inputs so neither inherited playback nor the
// native scene initializer needs to access controls during a seek.
class SceneLaunchSession {
  public:
    explicit SceneLaunchSession(ScenePreviewSession &session) : session_(session) {}
    void select(const ScenePrograms &, SceneId, int mode, std::optional<Dialogues>,
                std::optional<SceneEvents>);
    int eventIndex(int row, int requestOffset);
    SceneLaunchPlan planFor(int index) const;
    QVector<QPair<int, QString>> visitingUnits() const;
    std::array<StoryCastMember, 5> roster(const SaveDocument &, bool army) const;
    QString initialize(const SceneLaunchPlan &, const SceneLaunchOptions &,
                       const DialogueDrawing::PortraitProvider &);

    std::optional<ItemData> items;
    std::optional<IconArtwork> itemIcons;
    std::optional<GraduationOath> graduationOath;
    std::function<const SaveDocument *()> saveProvider;
    std::function<const Scenarios *()> scenariosProvider;
    int classCount = 0;
    bool storyCastEnabled = false;
    bool classDefaultsEnabled = false;
    QVector<SceneLaunchPlan> launchPlans;
    QMap<int, bool> sampleFlags;
    std::function<void()> refreshAnswers;
    QMap<int, QString> flagNames;

  private:
    ScenePreviewSession &session_;
    QByteArray originalReportScript;
    std::optional<SceneEvents> events;
    mutable std::optional<Scenarios> fallbackScenarios_;
};
} // namespace lordly
