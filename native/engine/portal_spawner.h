#pragma once
#include "engine/class_data.h"
#include "engine/rom.h"
#include <QByteArray>
#include <QJsonObject>
#include <array>

namespace lordly {

// Scenario Key 54 (Mount Keryoleth Phase 2: Danika Portals) bypasses standard ESET squad
// deployments and spawns four cycling portal waves defined directly inside ovl_07:
//   - D_801E8580[4] (z64 0x13CCC0): 4 x 8-byte StageMapSpawn placement/order rows
//   - D_801E85A0[4][35] (z64 0x13CCE0): 4 x 35-byte CharacterTemplate squad records
//   - func_00105A6C (z64 0x105B68): 4 spawn trigger hours (default 3, 9, 15, 21)
struct PortalSpawnRow {
    std::array<quint8, 8> placement{};
    QByteArray squad; // 35-byte CharacterTemplate record
    bool operator==(const PortalSpawnRow &) const = default;
};

class PortalSpawner {
  public:
    static constexpr int waveCount = 4;
    static constexpr quint32 placementRomOffset = 0x13ccc0U;
    static constexpr quint32 templateRomOffset = 0x13cce0U;
    static constexpr std::array<int, 4> defaultHours{3, 9, 15, 21};

    static PortalSpawner load(const Rom &rom);
    const std::array<PortalSpawnRow, waveCount> &rows() const { return rows_; }
    const std::array<int, waveCount> &hours() const { return hours_; }
    const std::array<PortalSpawnRow, waveCount> &originalRows() const { return originalRows_; }
    const std::array<int, waveCount> &originalHours() const { return originalHours_; }

    void setRow(int index, const PortalSpawnRow &row, const ClassData &classes);
    void setHours(const std::array<int, waveCount> &hours);
    void restore();

    bool modified() const { return rows_ != originalRows_ || hours_ != originalHours_; }
    bool isRetailDefault() const { return rows_ == retailRows_ && hours_ == defaultHours; }
    QJsonObject json() const;
    void apply(const QJsonObject &value, const ClassData &classes);

  private:
    static void validateRow(const PortalSpawnRow &row, const ClassData &classes);
    static void validateHours(const std::array<int, waveCount> &hours);
    std::array<PortalSpawnRow, waveCount> rows_{}, originalRows_{}, retailRows_{};
    std::array<int, waveCount> hours_ = defaultHours, originalHours_ = defaultHours;
};

} // namespace lordly
