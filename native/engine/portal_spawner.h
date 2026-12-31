#pragma once
#include "engine/class_data.h"
#include "engine/rom.h"
#include <QByteArray>
#include <QJsonObject>
#include <QString>
#include <QVector>
#include <array>
#include <initializer_list>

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
    QByteArray squad;        // 35-byte CharacterTemplate record
    quint8 alignment = 80;   // SquadRecord field_0C (squad alignment seed)
    quint8 strategy = 2;     // SquadRecord field_17 (0..3 battle strategy)
    quint8 supplyPolicy = 4; // MapUnit bytes_bb[0]
    quint16 dropItemId = 0;  // s16 written to D_801936B8[unitIdx - 30] (bit 15 = equipment)
    quint8 esetNodeId = 4;   // Initial ESET node when routeMode == EsetNode
    bool operator==(const PortalWave &) const = default;
};

struct ScenarioPortal {
    static constexpr quint32 defaultHourMask =
        (1U << 3) | (1U << 9) | (1U << 15) | (1U << 21);

    int scenarioKey = 54;
    QString name;
    quint8 mapX = 128;
    quint8 mapZ = 128;
    quint8 facing = 8; // 1..8
    quint32 triggerHourMask = defaultHourMask; // 24-bit mask: bit h = h:00 (0..23)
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
    QVector<PortalWave> waves; // 1+ cycling waves (unlimited in ROM-streamed runtime)
    bool operator==(const ScenarioPortal &) const = default;

    bool triggersAtHour(int hour) const {
        return hour >= 0 && hour < 24 && ((triggerHourMask >> hour) & 1U) != 0U;
    }
    void setTriggerHour(int hour, bool enabled) {
        if (hour < 0 || hour >= 24)
            return;
        if (enabled)
            triggerHourMask |= (1U << hour);
        else
            triggerHourMask &= ~(1U << hour);
    }
    QVector<int> activeTriggerHours() const {
        QVector<int> out;
        for (int h = 0; h < 24; ++h)
            if (triggersAtHour(h))
                out.append(h);
        return out;
    }
    static quint32 hoursMask(std::initializer_list<int> hours) {
        quint32 mask = 0;
        for (int h : hours)
            if (h >= 0 && h < 24)
                mask |= (1U << h);
        return mask;
    }
};

class PortalSpawner {
  public:
    static constexpr int legacyWaveCount = 4;
    static constexpr int romDirectoryEntries = 133;
    static constexpr quint32 placementRomOffset = 0x13ccc0U;
    static constexpr quint32 templateRomOffset = 0x13cce0U;
    static constexpr std::array<int, legacyWaveCount> defaultHours{3, 9, 15, 21};

    static PortalSpawner load(const Rom &rom);
    static ScenarioPortal defaultPortal(int scenarioKey, quint8 x, quint8 z,
                                        const QString &name = {}, bool editable3d = true);

    // Generalized any-scenario portal API (v2, ROM-streamed per stage).
    const QVector<ScenarioPortal> &portals() const { return portals_; }
    QVector<int> portalIndicesForScenario(int scenarioKey) const;
    int portalCountForScenario(int scenarioKey) const;
    int addPortal(const ScenarioPortal &portal, const ClassData &classes);
    void setPortal(int index, const ScenarioPortal &portal, const ClassData &classes);
    void removePortal(int index);
    void restoreScenario(int scenarioKey);

    // Key 54 legacy compatibility API (used by existing tests and v1 in-place path).
    const std::array<PortalSpawnRow, legacyWaveCount> &rows() const { return rows_; }
    const std::array<int, legacyWaveCount> &hours() const { return hours_; }
    const std::array<PortalSpawnRow, legacyWaveCount> &originalRows() const { return originalRows_; }
    const std::array<int, legacyWaveCount> &originalHours() const { return originalHours_; }
    void setRow(int index, const PortalSpawnRow &row, const ClassData &classes);
    void setHours(const std::array<int, legacyWaveCount> &hours);
    void restore();

    bool modified() const;
    bool scenarioModified(int scenarioKey) const;
    bool isRetailDefault() const;
    bool isRetailKey54Only() const;
    bool needsGeneralizedRuntime() const;
    bool key54UsesGeneralizedRuntime() const;
    bool hasActiveGeneralizedPortals() const;
    int maxActivePortalsInAnyScenario() const;
    bool usesCustomStoryFlags() const;

    // Builds the 16-byte-aligned cartridge ROM table streamed on demand per stage.
    // Returns empty bytes when no generalized portals are active.
    QByteArray buildRomTable() const;

    QJsonObject json() const;
    void apply(const QJsonObject &value, const ClassData &classes);

    static void validatePortal(const ScenarioPortal &portal, const ClassData &classes);

  private:
    static void validateRow(const PortalSpawnRow &row, const ClassData &classes);
    static void validateHours(const std::array<int, legacyWaveCount> &hours);
    static QVector<ScenarioPortal> buildRetailKey54Portals(
        const std::array<PortalSpawnRow, legacyWaveCount> &rows,
        const std::array<int, legacyWaveCount> &hours);
    void syncKey54LegacyFromPortals();
    void syncPortalsFromKey54Legacy();

    std::array<PortalSpawnRow, legacyWaveCount> rows_{}, originalRows_{}, retailRows_{};
    std::array<int, legacyWaveCount> hours_ = defaultHours, originalHours_ = defaultHours;
    QVector<ScenarioPortal> portals_, originalPortals_, retailPortals_;
    bool forceGeneralizedKey54_ = false;
};

} // namespace lordly
