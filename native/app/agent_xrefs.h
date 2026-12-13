#pragma once
#include <QByteArray>
#include <QDir>
#include <QHash>
#include <QJsonArray>
#include <QJsonObject>
#include <QMap>
#include <QMultiHash>
#include <QSet>
#include <QString>
#include <QVector>
#include <memory>

namespace lordly {

struct PlacedCodeRange {
    qint64 romOffset = 0;
    quint32 ramAddress = 0;
    qint64 size = 0;
    QString placement;
    bool code = true;
};

struct PlacementSpan {
    QString name;
    qint64 romStart = 0;
    qint64 romEnd = 0;
    quint32 ramStart = 0;
    quint32 ramEnd = 0;
};

struct IndexedTarget {
    QString canonicalName;
    int ownerIndex = -1;
    QString entryScope; // "exact" or "enclosing-owner"
    QString enclosingSymbol;
    QVector<PlacedCodeRange> ranges;
};

struct IndexedRegion {
    QString name;
    QString kind;
    QString processor;
    QString assembly;
    qint64 romOffset = 0;
    qint64 size = 0;
    bool ambiguous = false;
    int ownerIndex = -1;
    QString ownerSymbol;
    QVector<PlacedCodeRange> placements;
};

struct IndexedAlias {
    QString name;
    QString path;
    QString jsonPointer;
    quint32 ramAddress = 0;
};

class AgentSymbolIndex {
  public:
    static std::shared_ptr<const AgentSymbolIndex> load(const QDir &root);

    const QJsonObject &ownersCatalog() const { return ownersDoc_; }
    const QJsonObject &romIndexDoc() const { return indexDoc_; }
    const QJsonArray &owners() const { return owners_; }
    const QVector<PlacementSpan> &placements() const { return placements_; }
    const QVector<IndexedRegion> &regions() const { return regions_; }
    const QVector<IndexedAlias> &aliases() const { return aliases_; }

    QString classifyCoexistence(const QString &callerPlacement,
                                const QString &targetPlacement) const;
    QVector<PlacedCodeRange> placementsForRomRange(qint64 romOffset, qint64 size,
                                                   bool code = true) const;
    QString placementForRange(qint64 romOffset, qint64 size, quint32 ramAddress) const;

    const IndexedTarget *findTarget(const QString &name) const;
    const PlacementSpan *findPlacement(const QString &name) const;
    QVector<int> findRegionsByName(const QString &name) const;
    int findRegionByRomOffset(qint64 romOffset) const;
    QVector<int> findAliasesByName(const QString &name) const;

    QString resolveRamSymbol(quint32 address, const QString &contextPlacement = {},
                             bool codeTarget = false, QString *primarySymbol = nullptr) const;
    QString resolveCallerSymbol(qint64 romOffset, quint32 ramAddress,
                                const QString &placement) const;

  private:
    struct RamCandidate {
        QString name;
        QString placement;
        qint64 romOffset = -1;
        quint32 ramStart = 0;
        quint32 ramEnd = 0;
        bool isC = false;
        bool isAlias = false;
        bool isCode = false;
    };

    QJsonObject ownersDoc_;
    QJsonObject indexDoc_;
    QJsonArray owners_;
    QVector<PlacementSpan> placements_;
    QHash<QString, int> placementByName_;
    QHash<QString, IndexedTarget> targetsByLower_;
    QVector<IndexedRegion> regions_;
    QMultiHash<QString, int> regionsByLower_;
    QHash<QString, int> regionByAssembly_;
    QMap<qint64, int> regionByRomStart_;
    QVector<IndexedAlias> aliases_;
    QMultiHash<QString, int> aliasesByLower_;
    QMultiHash<quint32, RamCandidate> exactRam_;
    QVector<RamCandidate> spanRam_;
};

QJsonObject lookupAgentSymbol(const QDir &root, const QByteArray &romBytes, const QString &name,
                              const QString &placement = {});
QJsonObject lookupAgentSymbolRequest(const QDir &root, const QByteArray &romBytes,
                                     const QJsonObject &request);
QJsonObject queryAgentXrefs(const QDir &root, const QByteArray &romBytes,
                            const QJsonObject &request);

} // namespace lordly
