#pragma once
#include "app/agent_routine_check.h"
#include "rebuild/shiftable_linker.h"
#include <QSet>
#include <QJsonArray>
#include <QVector>

namespace lordly::agent_routine {
struct Region {
    quint32 address = 0, size = 0, offset = 0;
    bool writable = false, executable = false, stack = false, directBytes = false;
    QByteArray bytes;
    bool zeroFill = false;
};

enum class ObsKind { IntReg, FloatReg32, FloatReg64, MemU8, MemU16, MemU32, MemF32, MemF64 };
struct Observation {
    QString name;
    ObsKind kind = ObsKind::IntReg;
    int index = -1;
    quint32 address = 0, size = 0;
    bool isFloating() const;
};

struct Run {
    bool completed = false;
    QJsonObject report, values;
    QByteArray finalMemory;
    QJsonArray calls, watchpoints;
};

QString hex(quint32 n);
QJsonArray array(const QJsonObject &o, const QString &key, bool required = false);
QJsonObject object(const QJsonValue &v, const QString &label);
quint32 physical(quint32 address, quint32 size);
int reg(const QString &name);
int floatReg(const QString &name);
QByteArray bytes(const QJsonObject &o);
bool overlaps(const Region &a, const Region &b);
void append(QVector<Region> &regions, Region r);
void overlayMemoryRegion(QVector<Region> &regions, Region mem);
void coalesceReadOnlyRomRegion(QVector<Region> &regions, Region r);
QVector<Region> mapping(const QJsonObject &o, const QString &library, bool entry);
void requireOwnerLayout(const QJsonObject &mappingObj, const Rom &rom, const QString &image);
void mountPlacementForRom(const QString &placementName, const QString &library, const Rom &rom,
                          const QString &imageLabel, QVector<Region> &targetRegions);
struct ImageMappings {
    const LinkedLayout *layout;
    bool candidate;
    QVector<Region> regions;
    QSet<QString> mounted;

    quint32 add(const QJsonObject &o, const QString &library, bool entry);
    void place(const QString &name, const QString &library, const Rom &rom);
    quint32 address(quint32 retail, const QString &scope = {}) const;
    void mount(const QString &scope);
};
Run run(const Rom &rom, const ImageMappings &mappings, const QJsonObject &c,
        const QVector<Observation> &obs, const QJsonArray &stubs, const QJsonArray &watchpointsSpec,
        quint32 entry, quint32 stopAddress, quint32 budget, bool strictIntegerOnly);
} // namespace lordly::agent_routine
