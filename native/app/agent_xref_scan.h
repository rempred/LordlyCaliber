#pragma once
#include "app/agent_symbol_index.h"
#include <QSet>

namespace lordly::agent_xrefs {
struct XrefTargetSpec {
    QString label;
    QSet<QString> symbolNamesLower;
    QVector<PlacedCodeRange> targetRanges;
    QSet<quint32> exactTargetRams;
};

struct ScannedXrefs {
    QJsonArray incomingCalls;
    int incomingCallTotal = 0;
    QJsonArray incomingData;
    int incomingDataTotal = 0;
    QJsonArray incomingPointers;
    int incomingPointerTotal = 0;
    int unplacedCodeRegions = 0;
};

QString hex32(qint64 value);
QString hexOffset(qint64 value);
bool isRdramAddress(quint32 addr);
quint32 normalizeKseg0(quint32 addr);
ScannedXrefs scanRomXrefs(const AgentSymbolIndex &idx, const QByteArray &romBytes,
                          const XrefTargetSpec &spec, bool wantCalls, bool wantData,
                          bool wantPointers, int limit);
void collectOutgoingFromRange(const AgentSymbolIndex &idx, const QByteArray &romBytes,
                              const PlacedCodeRange &range, QJsonArray &outgoingCalls,
                              QJsonArray &outgoingData, int limit, const QString &kind = "all");
} // namespace lordly::agent_xrefs
