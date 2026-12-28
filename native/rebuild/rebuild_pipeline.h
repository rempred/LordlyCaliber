#pragma once
#include "rebuild/shiftable_linker.h"
#include <optional>
#include <QByteArray>
#include <QJsonArray>
#include <QString>
#include <QStringList>
#include <functional>

namespace lordly {
class Project;

// Delivered on the build's calling thread. Consumers must marshal UI updates.
// Stages measure completed work, not an estimate of remaining time.
struct BuildProgress {
    static constexpr int stageCount = 8;
    int stage = 0;
    QString title;
    QString activity;
    QStringList messages;
    int completed = 0;
    int total = 0; // Zero means the current operation has no measurable total.
};
using BuildProgressCallback = std::function<void(const BuildProgress &)>;
struct BuildTelemetry {
    quint32 overflowRamBase = 0;
    quint32 overflowBytes = 0;
    quint32 overflowBssBytes = 0;
    quint32 permanentRamBase = 0;
    quint32 permanentRamBytes = 0;
    quint32 free4mbHeapKiB = 0;
    int shiftedScopeCount = 0;
    QStringList skippedSymbols;
    QJsonObject toJson() const;
};
struct BuildResult {
    QByteArray image;
    QStringList report;
    std::optional<LinkedLayout> linkedLayout;
    QJsonArray shiftedScopes;
    QVector<ExportRange> invalidatedRetailSpans;
    BuildTelemetry telemetry;
};
BuildResult rebuild(const Project &project, const QString &toolsRoot, const QString &workDirectory,
                    const BuildProgressCallback &progress = {}, QJsonArray *moduleInventory = nullptr,
                    QJsonArray *stepInventory = nullptr,
                    ShiftableFeatureConstraints *activeFeatures = nullptr);
void exportRom(const Project &project, const BuildResult &build, const QString &path,
               const BuildProgressCallback &progress = {});
} // namespace lordly
