#pragma once
#include "engine/class_data.h"
#include "engine/rom.h"
#include <QByteArray>
#include <QJsonObject>
#include <QString>
#include <QVector>
#include <array>

namespace lordly {

// Legacy Key 54 (Mount Keryoleth Phase 2: Danika Portals) in-place table row.
//   - D_801E8580[4] (z64 0x13CCC0): 4 x 8-byte StageMapSpawn placement/order rows
//   - D_801E85A0[4][35] (z64 0x13CCE0): 4 x 35-byte CharacterTemplate squad records
//   - func_00105A6C (z64 0x105B68): 4 spawn trigger hours (default 3, 9, 15, 21)
struct PortalSpawnRow {
    std::array<quint8, 8> placement{};
    QByteArray squad; // 35-byte CharacterTemplate record
    bool operator==(const PortalSpawnRow &) const = default;
};

enum class PortalStartCondition : quint8 {
    None = 0,
    StoryFlagSet = 1,
};

enum class PortalStopCondition : quint8 {
    None = 0,
    StoryFlagSet = 1,
    SiteLiberated = 2,
    UnitDefeated = 3,
};

enum class PortalRouteMode : quint8 {
    PlayerHq = 0,
    Site = 1,
    Coordinates = 2,
    EsetNode = 3,
};

struct PortalWave {
    QByteArray squad; // 35-byte CharacterTemplate record
    quint8 alignment = 80;    // SquadRecord field_0C (squad alignment seed)
    quint8 strategy = 2;      // SquadRecord field_17 (0..3 battle strategy)
    quint8 supplyPolicy = 4;  // MapUnit bytes_bb[0]
    quint16 dropItemId = 0;   // s16 written to D_801936B8[unitIdx - 30] (bit 15 = equipment)
    quint8 esetNodeId = 4;    // Initial ESET node when routeMode == EsetNode
    bool operator==(const PortalWave &) const = default;
};

struct ScenarioPortal {
    int scenarioKey = 54;
    QString name;
    quint8 mapX = 128;
    quint8 mapZ = 128;
    quint8 facing = 8; // 1..8
    std::array<int, 4> triggerHours{3, 9, 15, 21}; // -1 = unused, 0..23 = clock hour
    quint8 maxActiveEnemies = 15; // 1..30
    quint8 maxTotalSpawns = 0;    // 0 = unlimited, 1..255
    bool warpEffect = true;       // sets MAP_UNIT_FLAG 0x80000 warp-in flash
    bool place3dPortal = true;    // syncs linked "danika-portal" CityPlacement on editable maps
    PortalStartCondition startCondition = PortalStartCondition::None;
    quint16 startParam = 0;
    PortalStopCondition stopCondition = PortalStopCondition::None;
    quint16 stopParam = 0;
    PortalRouteMode routeMode = PortalRouteMode::PlayerHq;
    quint8 moveMode = 0; // 0 = Move, 1 = Pursuit, 2 = Avoid
    quint8 idleMode = 0; // 0 = Guard/wait, 1 = Intercept nearby, 2 = Hold destination
    quint8 targetSite = 0;
    quint8 targetX = 128;
    quint8 targetZ = 128;
    quint8 routeEsetNode = 4;
    QVector<PortalWave> waves; // 1..4 cycling waves
    bool operator==(const ScenarioPortal &) const = default;
};

class PortalSpawner {
  public:
    static constexpr int waveCount = 4;
    static constexpr int maxPortalsPerScenario = 4;
    static constexpr int maxTotalPortals = 16;
    static constexpr quint32 placementRomOffset = 0x13ccc0U;
    static constexpr quint32 templateRomOffset = 0x13cce0U;
    static constexpr std::array<int, 4> defaultHours{3, 9, 15, 21};

    static PortalSpawner load(const Rom &rom);
    static ScenarioPortal defaultPortal(int scenarioKey, quint8 x, quint8 z,
                                        const QString &name = {}, bool editable3d = true);

    // Generalized any-scenario portal API (v2).
    const QVector<ScenarioPortal> &portals() const { return portals_; }
    QVector<int> portalIndicesForScenario(int scenarioKey) const;
    int portalCountForScenario(int scenarioKey) const;
    int addPortal(const ScenarioPortal &portal, const ClassData &classes);
    void setPortal(int index, const ScenarioPortal &portal, const ClassData &classes);
    void removePortal(int index);
    void restoreScenario(int scenarioKey);

    // Key 54 legacy compatibility API (used by existing tests and v1 in-place path).
    const std::array<PortalSpawnRow, waveCount> &rows() const { return rows_; }
    const std::array<int, waveCount> &hours() const { return hours_; }
    const std::array<PortalSpawnRow, waveCount> &originalRows() const { return originalRows_; }
    const std::array<int, waveCount> &originalHours() const { return originalHours_; }
    void setRow(int index, const PortalSpawnRow &row, const ClassData &classes);
    void setHours(const std::array<int, waveCount> &hours);
    void restore();

    bool modified() const;
    bool scenarioModified(int scenarioKey) const;
    bool isRetailDefault() const;
    bool isRetailKey54Only() const;
    bool needsGeneralizedRuntime() const;
    bool key54UsesGeneralizedRuntime() const;
    bool usesCustomStoryFlags() const;

    QJsonObject json() const;
    void apply(const QJsonObject &value, const ClassData &classes);

    static void validatePortal(const ScenarioPortal &portal, const ClassData &classes);

  private:
    static void validateRow(const PortalSpawnRow &row, const ClassData &classes);
    static void validateHours(const std::array<int, waveCount> &hours);
    static QVector<ScenarioPortal> buildRetailKey54Portals(
        const std::array<PortalSpawnRow, waveCount> &rows,
        const std::array<int, waveCount> &hours);
    void syncKey54LegacyFromPortals();
    void syncPortalsFromKey54Legacy();

    std::array<PortalSpawnRow, waveCount> rows_{}, originalRows_{}, retailRows_{};
    std::array<int, waveCount> hours_ = defaultHours, originalHours_ = defaultHours;
    QVector<ScenarioPortal> portals_, originalPortals_, retailPortals_;
    bool forceGeneralizedKey54_ = false;
};

} // namespace lordly
