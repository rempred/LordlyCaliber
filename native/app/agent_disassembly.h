#pragma once
#include <QByteArray>
#include <QJsonObject>
#include <QString>
#include <QVector>

namespace lordly {
class AgentSymbolIndex;

struct DisassembledInstruction {
    qint64 offset = 0;
    quint32 address = 0;
    quint32 word = 0;
    QString instruction;
    QString comment;
    QString access;
    quint32 targetAddress = 0;
    bool hasTargetAddress = false;
    QString targetSymbol;
    quint32 effectiveAddress = 0;
    bool hasEffectiveAddress = false;
    QString effectiveSymbol;

    QJsonObject json(bool hexWord = false) const;
};

QString disassembleGameWord(quint32 pc, quint32 word, bool knownAddress = true);
QVector<DisassembledInstruction> disassembleGameBlock(const QByteArray &bytes, qsizetype startOffset,
                                                      qsizetype size, quint32 baseAddress,
                                                      bool knownAddress = true,
                                                      const AgentSymbolIndex *symbols = nullptr,
                                                      const QString &contextPlacement = {});
} // namespace lordly
