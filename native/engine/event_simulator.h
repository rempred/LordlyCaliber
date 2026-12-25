#pragma once
#include "engine/change_report.h"
#include "engine/rom.h"
#include "engine/scene_events.h"
#include <QJsonObject>
#include <QMap>
#include <QSet>
#include <QString>
#include <QVector>
#include <array>
#include <optional>

namespace lordly {

class ScenarioResources;

struct SimInventorySlot {
    quint16 itemId = 0;
    quint8 owned = 0;
    quint8 assigned = 0;
};

struct SimRosterCharacter {
    int slot = 0;
    quint16 primaryId = 0;
    quint16 secondaryClass = 0;
    quint16 hp = 100;
    quint8 status = 0;
    quint8 alignment = 50;
    quint8 nameCategory = 0;
};

struct EventSimulationState {
    QMap<int, bool> flags;
    QMap<int, bool> transientFlags;
    int chaosFrame = 50;
    quint32 goth = 10000;
    int calendarYear = 251;
    int calendarMonth = 3;
    int calendarDay = 3;
    quint32 rngSeed = 1;
    int targetTown = 1;       // 1-based for Groups 1 & 2
    int targetSquad = 0;      // 0-based for Groups 3 & 4
    int sourceSquad = 0;      // 0-based contacting squad (0xFE)
    int defaultAnswer = 1;
    QVector<int> answerQueue;
    QMap<int, int> sceneAnswers;
    QMap<int, int> squadStates; // bit0 present, bit7 hostile
    QMap<int, std::array<quint8, 5>> squadMembers; // squadIndex -> 5-slot member roster indices
    QMap<int, bool> worldRoads;
    QMap<int, int> worldLocations;
    QMap<int, bool> activeMissionMarkers;
    QMap<int, int> townOwners;  // bit1 (2)=player, bit2 (4)=enemy, 0=neutral
    int consumableBagCapacity = 40;
    std::array<SimInventorySlot, 254> consumables{};
    std::array<SimInventorySlot, 278> equipment{};
    QVector<SimRosterCharacter> armyRoster;
    QVector<SimRosterCharacter> opposingRoster;
    int maxSteps = 4096;

    void setConsumable(int itemId, int owned, int assigned = 0);
    void setEquipment(int itemId, int owned, int assigned = 0);
    int consumableOwned(int itemId) const;
    int equipmentOwned(int itemId) const;
    static EventSimulationState fromJson(const QJsonObject &obj);
};

struct SimulatedStep {
    int offset = 0;
    quint8 opcode = 0;
    quint8 operand = 0;
    QString summary;
    std::optional<bool> branchTaken;
    QString authoredId;
};

struct SimulatedHandler {
    int entry = 0;
    int group = -1;
    int ruleIndex = -1;
    QString authoredId;
    QString title;
    bool matched = false;
    bool stoppedDispatch = false;
    int stepsExecuted = 0;
    QSet<int> visitedOffsets;
    QString skipReason;
    bool unsupported = false;
    QString outcome() const;
};

struct SimulatedSceneLaunch {
    int selector = -1;
    int offset = -1;
    std::optional<quint16> rewardToken;
    QMap<int, quint16> translations;
};

struct SimulatedItemChange {
    QString inventory; // "consumable" or "equipment"
    int itemId = 0;
    int delta = 0;
    int newCount = 0;
};

struct SimulatedRecruit {
    int templateId = 0;
    int mode = 0;
};

struct EventSimulationResult {
    QString status; // "completed", "transitioned", "switchedRow", "stalledMaxSteps", "outOfBounds", "invalidTable"
    int row = -1;
    int group = -1;
    int location = -1;
    int totalSteps = 0;
    QVector<SimulatedHandler> handlers;
    QVector<int> notReached;
    int matchedArrivalRule = -1;
    QVector<SimulatedStep> trace;
    QVector<SimulatedSceneLaunch> scenesPlayed;
    QMap<int, bool> flagChanges;
    QMap<int, bool> transientFlagChanges;
    QVector<SimulatedItemChange> itemChanges;
    QVector<SimulatedRecruit> recruits;
    QVector<QPair<int, int>> charactersRemoved; // (slot, side)
    qint64 gothDelta = 0;
    int daysDelta = 0;
    int chaosBefore = 50;
    int chaosAfter = 50;
    QMap<int, bool> worldRoadChanges;
    QMap<int, int> worldLocationChanges;
    QMap<int, int> townOwnerChanges;
    QMap<int, int> squadStateChanges;
    QVector<int> historyEntriesAdded;
    QVector<QPair<int, bool>> reportSectionChanges;
    int transitionToken = -1;
    int deathSubject = -1;
    int switchedToRow = -1;
    int clearedFlagFrom = 0;
    int clearedFlagTo = 0;
    QSet<int> flagsRead;
    QSet<int> transientFlagsRead;
    QSet<int> answerScenesRead;
    EventSimulationState finalState;

    QJsonObject toJson() const;
};

struct EventDiagnostic {
    QString severity; // "error", "warning", "info"
    QString code;
    int row = -1;
    int group = -1;
    int entry = -1;
    int flag = -1;
    QString authoredId;
    QString message;
    EditLocation location;

    QJsonObject toJson() const;
};

class EventSimulator {
  public:
    static EventSimulationResult simulateProgram(const QByteArray &program, int row, int group,
                                                 const EventSimulationState &initial,
                                                 int singleEntry = -1,
                                                 const QMap<int, QString> &authoredIds = {},
                                                 const QMap<int, QString> &titles = {});
    static EventSimulationResult simulateGroup(const Rom &rom, const SceneEvents &events,
                                               int row, int group,
                                               const EventSimulationState &initial,
                                               int singleEntry = -1);
    static EventSimulationResult simulateWorldLocation(const Rom &rom, const SceneEvents &events,
                                                       int row, int location,
                                                       const EventSimulationState &initial);
    // Discover all flags / inputs referenced in a row or group so the UI can
    // pre-populate relevant toggles in the Rule Tester drawer.
    static QSet<int> referencedFlags(const QByteArray &program, int row, int group = -1);
    static QVector<EventDiagnostic> diagnostics(const Rom &rom, const SceneEvents &events,
                                                const ScenePrograms &scenes,
                                                int templateCount = 556,
                                                int onlyRow = -1);
};

} // namespace lordly
