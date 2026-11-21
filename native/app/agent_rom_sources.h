#pragma once
#include "engine/rom.h"
#include <QDir>
#include <QJsonArray>
#include <QJsonObject>

namespace lordly {
QJsonArray regionPlacements(const QJsonObject &region, const QJsonArray &placements);
QString regionAssembly(const Rom &rom, const QJsonObject &region, const QJsonArray &placements,
                       bool showOffsets);
QJsonArray namedRomAssets(const Rom &rom, const QString &query = {});
QJsonObject extractRomSources(const Rom &rom, const QDir &library, const QString &destination);
} // namespace lordly
