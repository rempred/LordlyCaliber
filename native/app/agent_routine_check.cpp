#include "app/agent_routine_check.h"
#include "engine/class_data.h"
#include "engine/effect_machine.h"
#include "engine/user_extension.h"
#include "app/agent_targets.h"
#include <QDir>
#include <QJsonObject>
#include <QVector>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QRegularExpression>
#include <QSet>
#include <algorithm>
#include <bit>
#include <cmath>
#include <limits>

namespace lordly {
namespace {
constexpr quint32 memorySize = 8 * 1024 * 1024;
constexpr quint32 stackAddress = 0x807e0000, stackSize = 0x10000;
const QStringList registerNames = {"zero", "at", "v0", "v1", "a0", "a1", "a2", "a3",
                                   "t0",   "t1", "t2", "t3", "t4", "t5", "t6", "t7",
                                   "s0",   "s1", "s2", "s3", "s4", "s5", "s6", "s7",
                                   "t8",   "t9", "k0", "k1", "gp", "sp", "fp", "ra"};
QString hex(quint32 n) {
    return QString("0x%1").arg(n, 8, 16, QChar('0'));
}
quint32 integer(const QJsonValue &v, const QString &label) {
    bool ok = false;
    quint64 n = 0;
    if (v.isString()) {
        const auto s = v.toString().trimmed();
        n = s.toULongLong(&ok, s.startsWith("0x", Qt::CaseInsensitive) ? 16 : 10);
    } else if (v.isDouble()) {
        const auto d = v.toDouble();
        ok = std::isfinite(d) && d >= 0 && d <= std::numeric_limits<quint32>::max() &&
             std::floor(d) == d;
        if (ok)
            n = quint64(d);
    }
    if (!ok || n > std::numeric_limits<quint32>::max())
        throw Error(label + " must be a uint32 number or decimal/0x string");
    return quint32(n);
}
QJsonArray array(const QJsonObject &o, const QString &key, bool required = false) {
    if (!o.contains(key) && !required)
        return {};
    if (!o.value(key).isArray())
        throw Error(key + " must be an array");
    return o.value(key).toArray();
}
QJsonObject object(const QJsonValue &v, const QString &label) {
    if (!v.isObject())
        throw Error(label + " must be an object");
    return v.toObject();
}
quint32 physical(quint32 address, quint32 size) {
    const auto p = address & 0x1fffffff;
    if (!((address < memorySize) || (address >= 0x80000000 && address < 0x80800000) ||
          (address >= 0xa0000000 && address < 0xa0800000)) ||
        p < 0x400 || !size || quint64(p) + size > memorySize)
        throw Error("Fixture range is outside supported RDRAM: " + hex(address));
    return p;
}
int reg(const QString &name) {
    const int r = registerNames.indexOf(name);
    if (r < 0)
        throw Error("Unknown integer register: " + name + "; use o32 names (v0, a0, sp, ...)");
    return r;
}
int floatReg(const QString &name) {
    static const QRegularExpression fprRe(QStringLiteral("^\\$?f([0-9]|[12][0-9]|3[01])$"),
                                          QRegularExpression::CaseInsensitiveOption);
    const auto m = fprRe.match(name.trimmed());
    if (!m.hasMatch())
        return -1;
    return m.captured(1).toInt();
}
void setFloatRegisterValue(EffectMachine &machine, int fpr, const QJsonValue &val,
                           const QString &label) {
    if (val.isString()) {
        const QString s = val.toString().trimmed();
        if (s.startsWith("0x", Qt::CaseInsensitive)) {
            bool ok = false;
            const qulonglong raw = s.toULongLong(&ok, 16);
            if (!ok)
                throw Error("Invalid hex float register bits in " + label);
            if (s.size() > 10) {
                if ((fpr & 1) || fpr > 30)
                    throw Error("64-bit double hex requires an even FPR pair (f0, f2, ...): " +
                                label);
                machine.floating[fpr] = quint32(raw);
                machine.floating[fpr + 1] = quint32(raw >> 32);
            } else {
                machine.floating[fpr] = quint32(raw);
            }
            return;
        }
        bool ok = false;
        const double d = s.toDouble(&ok);
        if (!ok || !std::isfinite(d))
            throw Error("Invalid float register number in " + label);
        machine.single(fpr, float(d));
        return;
    }
    if (!val.isDouble() || !std::isfinite(val.toDouble()))
        throw Error(label + " must be a finite number or 0x... raw IEEE-754 hex string");
    machine.single(fpr, float(val.toDouble()));
}

struct Region {
    quint32 address = 0, size = 0, offset = 0;
    bool writable = false, executable = false, stack = false, directBytes = false;
    QByteArray bytes;
};
bool overlaps(const Region &a, const Region &b) {
    const auto p = a.address & 0x1fffffff, q = b.address & 0x1fffffff;
    return quint64(p) < quint64(q) + b.size && quint64(q) < quint64(p) + a.size;
}
void append(QVector<Region> &regions, Region r) {
    physical(r.address, r.size);
    for (const auto &other : regions)
        if (overlaps(r, other))
            throw Error("Overlapping fixture regions at " + hex(r.address) + " and " +
                        hex(other.address));
    regions.push_back(std::move(r));
}
void overlayMemoryRegion(QVector<Region> &regions, Region mem) {
    physical(mem.address, mem.size);
    const quint32 mP = mem.address & 0x1fffffff, mEnd = mP + mem.size;
    QVector<Region> updated;
    updated.reserve(regions.size() + 2);
    for (const auto &other : regions) {
        if (!overlaps(mem, other)) {
            updated.push_back(other);
            continue;
        }
        // Reject overlaps against other explicit memory/stack regions,
        // but split read-only ROM placements so explicit memory overrides take precedence.
        if (other.directBytes || other.writable || other.stack)
            throw Error("Overlapping fixture regions at " + hex(mem.address) + " and " +
                        hex(other.address));
        const quint32 eP = other.address & 0x1fffffff, eEnd = eP + other.size;
        if (eP < mP) {
            Region left = other;
            left.size = mP - eP;
            left.bytes = other.bytes.left(left.size);
            updated.push_back(std::move(left));
        }
        if (eEnd > mEnd) {
            const quint32 delta = mEnd - eP;
            Region right = other;
            right.address = other.address + delta;
            right.offset = other.offset + delta;
            right.size = eEnd - mEnd;
            right.bytes = other.bytes.mid(delta, right.size);
            updated.push_back(std::move(right));
        }
    }
    updated.push_back(std::move(mem));
    regions = std::move(updated);
}
void coalesceReadOnlyRomRegion(QVector<Region> &regions, Region r) {
    physical(r.address, r.size);
    QVector<Region> pending{r};
    for (auto &existing : regions) {
        if (existing.writable || existing.directBytes)
            continue;
        QVector<Region> nextPending;
        for (const auto &seg : pending) {
            if (!overlaps(seg, existing)) {
                nextPending.push_back(seg);
                continue;
            }
            const quint32 sP = seg.address & 0x1fffffff, sEnd = sP + seg.size;
            const quint32 eP = existing.address & 0x1fffffff, eEnd = eP + existing.size;
            if (seg.executable && !existing.executable && sP >= eP && sEnd <= eEnd)
                existing.executable = true;
            if (sP < eP) {
                const quint32 leftLen = eP - sP;
                Region left = seg;
                left.size = leftLen;
                nextPending.push_back(left);
            }
            if (sEnd > eEnd) {
                const quint32 delta = eEnd - sP;
                Region right = seg;
                right.address = seg.address + delta;
                right.offset = seg.offset + delta;
                right.size = sEnd - eEnd;
                nextPending.push_back(right);
            }
        }
        pending = std::move(nextPending);
    }
    for (const auto &seg : pending)
        if (seg.size > 0)
            append(regions, seg);
}

QByteArray bytes(const QJsonObject &o) {
    if (o.contains("hex")) {
        if (!o.value("hex").isString() || o.contains("size"))
            throw Error("Memory requires either hex bytes or an explicit zero-filled size");
        const auto s = o.value("hex").toString().toLatin1();
        if (s.isEmpty() || s.size() % 2 || s.size() > 2 * 1024 * 1024)
            throw Error("Memory hex must contain 1..1048576 complete bytes without separators");
        for (const char c : s)
            if (!((c >= '0' && c <= '9') || (c >= 'a' && c <= 'f') || (c >= 'A' && c <= 'F')))
                throw Error("Memory hex contains a non-hexadecimal character");
        return QByteArray::fromHex(s);
    }
    const auto size = integer(o.value("size"), "memory.size");
    if (!size || size > 1024 * 1024)
        throw Error("Explicit zero-filled memory size must be 1..1048576");
    return QByteArray(size, 0);
}

QJsonObject loadJsonCatalog(const QString &library, const QString &relPath, const QString &label) {
    QFile f(QDir(library).filePath(relPath));
    if (!f.open(QIODevice::ReadOnly))
        throw Error("Cannot read bundled " + label + ": " + f.fileName());
    const auto doc = QJsonDocument::fromJson(f.readAll());
    if (!doc.isObject())
        throw Error("Invalid bundled " + label);
    return doc.object();
}

QVector<Region> resolveNamedMapping(const QString &symName, const QString &library, bool entry) {
    const auto ownersDoc = loadJsonCatalog(library, "game/accepted/rom-owners.json",
                                           "accepted ROM owner catalog");
    QJsonObject found;
    QString target;
    for (const auto &v : agent_targets::sources(ownersDoc)) {
        const auto s = v.toObject();
        const auto match = agent_targets::resolve(s, symName);
        if (match.isEmpty() && s["name"].toString().compare(symName, Qt::CaseInsensitive)) continue;
        if (!found.isEmpty()) throw Error("Owner lookup is ambiguous: " + symName);
        found = s;
        target = match;
    }
    if (!found.isEmpty()) {
        const auto ranges = found["targetRanges"].toObject()[target].toArray();
        if (entry && ranges.isEmpty() && found["targets"].toArray().size() != 1)
            throw Error("Entry requires an exact target range: " + symName);
        QVector<Region> rawParts;
        auto append = [&](const QJsonObject &part, bool executable) {
            Region r;
            r.address = integer(part.value("address"), "owner.address");
            r.offset = integer(part.value("start"), "owner.start");
            r.size = integer(part.value("size"), "owner.size");
            r.executable = executable;
            rawParts.push_back(r);
        };
        for (const auto &v : ranges) append(v.toObject(), true);
        for (const auto &v : found["parts"].toArray()) {
            const auto part = v.toObject();
            const bool code = part["code"].toInt() != 0;
            if (!ranges.isEmpty() && (code || (part.contains("symbol") && part["symbol"] != target)))
                continue;
            append(part, code);
        }
        // Coalesce contiguous code parts and keep executable code first for entry.first().address.
        QVector<Region> codeRegions, dataRegions;
        for (const auto &p : rawParts) {
            auto &bucket = p.executable ? codeRegions : dataRegions;
            if (!bucket.isEmpty() && bucket.last().address + bucket.last().size == p.address &&
                bucket.last().offset + bucket.last().size == p.offset) {
                bucket.last().size += p.size;
            } else {
                bucket.push_back(p);
            }
        }
        if (entry && codeRegions.size() != 1)
            throw Error("Entry owner has disjoint code ranges; specify explicit entry mapping");
        QVector<Region> out = codeRegions;
        out += dataRegions;
        return out;
    }

    // Fallback: check US Rev 0 rom-index.json regions (unmatched ASM functions & data symbols).
    if (QFile::exists(QDir(library).filePath("game/accepted/rom-index.json"))) {
        const auto indexDoc =
            loadJsonCatalog(library, "game/accepted/rom-index.json", "ROM index");
        QJsonObject matchedReg;
        for (const auto &rv : indexDoc.value("regions").toArray()) {
            const auto r = rv.toObject();
            if (r.value("name").toString().compare(symName, Qt::CaseInsensitive) == 0 ||
                r.value("assembly").toString().compare(symName, Qt::CaseInsensitive) == 0) {
                if (!matchedReg.isEmpty())
                    throw Error("Symbol lookup is ambiguous in rom-index.json: " + symName);
                matchedReg = r;
            }
        }
        if (!matchedReg.isEmpty()) {
            const quint32 rOff = integer(matchedReg.value("offset"), "region.offset");
            const quint32 rSize = integer(matchedReg.value("size"), "region.size");
            const bool isCode = matchedReg.value("kind").toString() == "code" &&
                                matchedReg.value("processor").toString().isEmpty();
            QVector<quint32> candAddrs;
            for (const auto &pv : indexDoc.value("placements").toArray()) {
                const auto p = pv.toObject();
                const quint32 pStart = integer(p.value("start"), "placement.start");
                const quint32 pEnd = integer(p.value("end"), "placement.end");
                const quint32 pAddr = integer(p.value("address"), "placement.address");
                if (rOff >= pStart && quint64(rOff) + rSize <= pEnd)
                    candAddrs.push_back(pAddr + (rOff - pStart));
            }
            if (candAddrs.size() == 1) {
                Region reg;
                reg.address = candAddrs.first();
                reg.offset = rOff;
                reg.size = rSize;
                reg.executable = entry || isCode;
                return {reg};
            }
            if (candAddrs.size() > 1)
                throw Error("Symbol " + symName +
                            " has multiple overlay placements; specify explicit offset/address/size");
        }
    }

    throw Error("Unknown accepted owner or indexed symbol: " + symName);
}

QVector<Region> mapping(const QJsonObject &o, const QString &library, bool entry) {
    if (o.contains("owner") || o.contains("symbol")) {
        const QString name =
            o.contains("owner") ? o.value("owner").toString() : o.value("symbol").toString();
        return resolveNamedMapping(name, library, entry);
    }
    Region r;
    r.address = integer(o.value("address"), "mapping.address");
    r.offset = integer(o.value("offset"), "mapping.offset (normalized z64 ROM)");
    r.size = integer(o.value("size"), "mapping.size");
    r.executable = entry || o.value("executable").toBool(false);
    if (!r.size || r.size > 4 * 1024 * 1024)
        throw Error("ROM mapping size must be 1..4194304");
    if (r.executable && ((r.address | r.offset | r.size) & 3))
        throw Error("Executable mappings must be word aligned");
    return {r};
}

void requireOwnerLayout(const QJsonObject &mappingObj, const Rom &rom, const QString &image) {
    if (!mappingObj.contains("owner") && !mappingObj.contains("symbol"))
        return;
    try {
        rom.requireSupported();
        if (rom.revision() != 0)
            throw Error("Bundled owner mappings describe US revision 0 only");
    } catch (const Error &e) {
        throw Error(QString("Implicit owner mapping is unavailable for the %1 ROM: %2. "
                            "Use verified explicit offset/address/size mappings for other layouts.")
                        .arg(image, QString::fromUtf8(e.what())));
    }
}

void mountPlacementForRom(const QString &placementName, const QString &library, const Rom &rom,
                          const QString &imageLabel, QVector<Region> &targetRegions) {
    if (placementName.compare("expansionPak", Qt::CaseInsensitive) == 0) {
        if (const auto ext = UserExtensionPlacement::read(rom)) {
            Region codeReg;
            codeReg.address = ext->ramAddress;
            codeReg.size = ext->loadBytes;
            codeReg.executable = true;
            codeReg.writable = true; // Expansion Pak .data globals inside payload may be mutated!
            codeReg.directBytes = true;
            codeReg.bytes = ext->payload;
            append(targetRegions, std::move(codeReg));
            if (ext->bssBytes > 0) {
                Region bssReg;
                bssReg.address = ext->ramAddress + ext->loadBytes;
                bssReg.size = ext->bssBytes;
                bssReg.writable = true;
                bssReg.directBytes = true;
                bssReg.bytes = QByteArray(qsizetype(ext->bssBytes), 0);
                append(targetRegions, std::move(bssReg));
            }
        }
        return;
    }
    if (placementName.compare("classRuntime", Qt::CaseInsensitive) == 0) {
        if (const auto cls = ClassPlacement::read(rom)) {
            const quint32 dataLen = cls->layout.end - cls->layout.indexBase;
            Region dataReg;
            dataReg.address = cls->layout.indexBase;
            dataReg.offset = cls->dataRomOffset;
            dataReg.size = dataLen;
            dataReg.executable = true;
            coalesceReadOnlyRomRegion(targetRegions, dataReg);
        }
        return;
    }
    try {
        rom.requireSupported();
        if (rom.revision() != 0)
            throw Error("Bundled placements describe US revision 0 only");
    } catch (const Error &e) {
        throw Error(QString("Named placement \"%1\" is unavailable for the %2 ROM: %3")
                        .arg(placementName, imageLabel, QString::fromUtf8(e.what())));
    }
    const auto indexDoc = loadJsonCatalog(library, "game/accepted/rom-index.json", "ROM index");
    for (const auto &pv : indexDoc.value("placements").toArray()) {
        const auto p = pv.toObject();
        if (p.value("name").toString().compare(placementName, Qt::CaseInsensitive) != 0)
            continue;
        const quint32 start = integer(p.value("start"), "placement.start");
        const quint32 end = integer(p.value("end"), "placement.end");
        const quint32 addr = integer(p.value("address"), "placement.address");
        if (end <= start)
            throw Error("Invalid placement bounds for " + placementName);
        Region r;
        r.address = addr;
        r.offset = start;
        r.size = end - start;
        r.executable = true;
        coalesceReadOnlyRomRegion(targetRegions, r);
        return;
    }
    throw Error("Unknown ROM placement: " + placementName);
}

enum class ObsKind { IntReg, FloatReg32, FloatReg64, MemU8, MemU16, MemU32, MemF32, MemF64 };
struct Observation {
    QString name;
    ObsKind kind = ObsKind::IntReg;
    int index = -1;
    quint32 address = 0, size = 0;
    bool isFloating() const {
        return kind == ObsKind::FloatReg32 || kind == ObsKind::FloatReg64 ||
               kind == ObsKind::MemF32 || kind == ObsKind::MemF64;
    }
};

QVector<Observation> observations(const QJsonObject &c) {
    QVector<Observation> explicitObs;
    QSet<QString> names;
    bool observesV0 = false;
    const auto obs = array(c, "observe");
    if (obs.size() > 256)
        throw Error("At most 256 observations are supported");
    for (const auto &v : obs) {
        const auto o = object(v, "observation");
        Observation x;
        x.name = o.value("name").toString();
        if (x.name == "v0")
            throw Error("v0 is built-in. Reference v0 in allowDifferences, expectOriginal or "
                        "expectCandidate without redeclaring it in observe.");
        if (x.name.isEmpty() || names.contains(x.name))
            throw Error("Observation names must be nonempty and unique");
        names.insert(x.name);
        if (o.contains("register")) {
            if (o.contains("address"))
                throw Error("Observation must select a register OR typed memory");
            const QString regStr = o.value("register").toString();
            const int fpr = floatReg(regStr);
            if (fpr >= 0) {
                const QString t = o.value("type").toString("f32");
                if (t == "f64" || t == "double") {
                    if ((fpr & 1) || fpr > 30)
                        throw Error("Double register observation requires an even FPR pair");
                    x.kind = ObsKind::FloatReg64;
                } else if (t == "u32") {
                    x.kind = ObsKind::FloatReg32; // Raw bits handled via type flag if desired, keep f32 numeric
                    x.size = 4;                   // sentinel for raw u32 FPR bits
                } else if (t == "f32" || t == "float") {
                    x.kind = ObsKind::FloatReg32;
                } else {
                    throw Error("Float register observation type must be f32, f64, or u32");
                }
                x.index = fpr;
            } else {
                if (o.contains("type"))
                    throw Error("Integer register observations do not take a memory type");
                x.kind = ObsKind::IntReg;
                x.index = reg(regStr);
                if (x.index == 2)
                    observesV0 = true;
            }
        } else {
            x.address = integer(o.value("address"), "observation.address");
            const auto type = o.value("type").toString();
            if (type == "u8") {
                x.kind = ObsKind::MemU8;
                x.size = 1;
            } else if (type == "u16") {
                x.kind = ObsKind::MemU16;
                x.size = 2;
            } else if (type == "u32") {
                x.kind = ObsKind::MemU32;
                x.size = 4;
            } else if (type == "f32" || type == "float") {
                x.kind = ObsKind::MemF32;
                x.size = 4;
            } else if (type == "f64" || type == "double") {
                x.kind = ObsKind::MemF64;
                x.size = 8;
            } else {
                throw Error(
                    "Memory observations require type u8, u16, u32, f32/float, or f64/double");
            }
            physical(x.address, x.size);
            if (x.address % std::min<quint32>(4, x.size))
                throw Error("Memory observations must be naturally aligned");
        }
        explicitObs.push_back(x);
    }
    QVector<Observation> result;
    result.reserve(explicitObs.size() + 1);
    if (!observesV0)
        result.push_back({"v0", ObsKind::IntReg, 2, 0, 0});
    for (const auto &item : explicitObs)
        result.push_back(item);
    return result;
}

QJsonObject expectations(const QJsonObject &c, const QString &key,
                         const QVector<Observation> &obs) {
    if (!c.contains(key))
        return {};
    const auto values = object(c.value(key), key);
    QJsonObject result;
    for (auto it = values.begin(); it != values.end(); ++it) {
        bool known = false;
        for (const auto &o : obs) {
            if (o.name != it.key())
                continue;
            known = true;
            if (o.isFloating() && !(o.kind == ObsKind::FloatReg32 && o.size == 4)) {
                bool ok = false;
                double d = 0;
                if (it.value().isDouble()) {
                    d = it.value().toDouble();
                    ok = std::isfinite(d);
                } else if (it.value().isString()) {
                    d = it.value().toString().trimmed().toDouble(&ok);
                    ok = ok && std::isfinite(d);
                }
                if (!ok)
                    throw Error("Expected float value must be a finite number: " + o.name);
                result.insert(it.key(), d);
            } else {
                const auto value = integer(it.value(), key + "." + it.key());
                if (o.size && o.size < 4 && quint64(value) >= (quint64(1) << (8 * o.size)))
                    throw Error("Expected value exceeds observation width: " + o.name);
                result.insert(it.key(), double(value));
            }
        }
        if (!known)
            throw Error("Expectation names an unknown observation: " + it.key());
    }
    return result;
}

bool observationValuesEqual(const Observation &o, const QJsonValue &a, const QJsonValue &b) {
    if (o.isFloating() && !(o.kind == ObsKind::FloatReg32 && o.size == 4)) {
        const double x = a.toDouble(), y = b.toDouble();
        const double scale = std::max({1.0, std::abs(x), std::abs(y)});
        return std::abs(x - y) <= 1e-5 * scale;
    }
    return a == b;
}

struct Run {
    bool completed = false;
    QJsonObject report, values;
    QByteArray finalMemory;
    QJsonArray calls, watchpoints;
};

Run run(const Rom &rom, const QVector<Region> &romRegions, const QJsonObject &c,
        const QVector<Observation> &obs, const QJsonArray &stubs, const QJsonArray &watchpointsSpec,
        quint32 entry, quint32 stopAddress, quint32 budget, bool strictIntegerOnly) {
    EffectMachine machine;
    Run result;
    quint32 instructionAttempts = 0;
    QVector<Region> regions;
    try {
        for (auto r : romRegions) {
            if (!r.directBytes) {
                if (quint64(r.offset) + r.size > quint64(rom.bytes().size()))
                    throw Error("ROM mapping extends beyond this image at " + hex(r.offset));
                r.bytes = rom.bytes().mid(r.offset, r.size);
            }
            append(regions, r);
        }
        for (const auto &v : array(c, "memory")) {
            const auto o = object(v, "memory region");
            Region r;
            r.address = integer(o.value("address"), "memory.address");
            r.bytes = bytes(o);
            r.size = quint32(r.bytes.size());
            r.writable = o.value("writable").toBool(false);
            r.directBytes = true;
            overlayMemoryRegion(regions, std::move(r));
        }
        Region stack;
        stack.address = stackAddress;
        stack.size = stackSize;
        stack.bytes = QByteArray(stackSize, 0);
        stack.writable = stack.stack = stack.directBytes = true;
        const auto stackArguments = array(c, "stackArguments");
        if (stackArguments.size() > 32)
            throw Error("At most 32 integer stack arguments are supported");
        for (qsizetype i = 0; i < stackArguments.size(); ++i)
            put32(stack.bytes, stackSize - 0x100 + 16 + 4 * i,
                  integer(stackArguments[i], "stackArguments"));
        append(regions, std::move(stack));
        for (const auto &r : regions)
            machine.mount(r.address, r.bytes, r.executable);
        machine.registers[29] = stackAddress + stackSize - 0x100;
        const auto initialRegisters =
            c.contains("registers") ? object(c.value("registers"), "registers") : QJsonObject{};
        for (auto it = initialRegisters.begin(); it != initialRegisters.end(); ++it) {
            const auto r = reg(it.key());
            if (r == 0 || r == 31 || r == 29)
                throw Error("zero, ra and sp are controlled by the fixture runner");
            machine.registers[r] = integer(it.value(), "registers." + it.key());
        }
        if (c.contains("floatRegisters")) {
            const auto fprs = object(c.value("floatRegisters"), "floatRegisters");
            for (auto it = fprs.begin(); it != fprs.end(); ++it) {
                const int fpr = floatReg(it.key());
                if (fpr < 0)
                    throw Error("Unknown float register: " + it.key() + " (use f0..f31)");
                setFloatRegisterValue(machine, fpr, it.value(), "floatRegisters." + it.key());
            }
        }
        const auto before = machine.registers;
        const auto beforeFloat = machine.floating;
        machine.memoryGuard([&](quint32 address, quint32 size, bool write) {
            const auto p = physical(address, size);
            if (size > 1 && address % size)
                throw Error("Unaligned memory access: " + hex(address));
            for (const auto &r : regions) {
                const auto q = r.address & 0x1fffffff;
                if (p >= q && quint64(p) + size <= quint64(q) + r.size) {
                    if (!write || r.writable)
                        return;
                    throw Error("Write to read-only fixture memory: " + hex(address));
                }
            }
            throw Error(QString("Undeclared %1 context at %2 (%3 bytes)")
                            .arg(write ? "write" : "read", hex(address))
                            .arg(size));
        });
        quint32 delaySlot = 0;
        machine.instructionGuard([&](quint32 pc, quint32 instruction) {
            ++instructionAttempts;
            const int op = instruction >> 26, fn = instruction & 63;
            const int rs = (instruction >> 21) & 31, rt = (instruction >> 16) & 31;
            const bool control = op == 1 || (op >= 2 && op <= 7) || (op >= 20 && op <= 23) ||
                                 (op == 0 && (fn == 8 || fn == 9)) || (op == 17 && rs == 8);
            if (pc == delaySlot && control)
                throw Error("Unsupported branch in a delay slot");
            delaySlot = control ? pc + 4 : 0;
            if (strictIntegerOnly && (op == 17 || op == 49 || op == 53 || op == 57 || op == 61))
                throw Error("FPU instructions require console validation; unsupported in strict "
                            "integer-only routine checks");
            if (op == 0 && (fn == 26 || fn == 27) && machine.registers[rt] == 0)
                throw Error("Division by zero is unsupported in strict routine checks");
            if (op == 8 || (op == 0 && (fn == 32 || fn == 34))) {
                const auto left = qint64(std::bit_cast<qint32>(machine.registers[rs]));
                const auto right = op == 8 ? qint64(qint16(instruction & 65535))
                                           : qint64(std::bit_cast<qint32>(machine.registers[rt]));
                const auto value = op == 0 && fn == 34 ? left - right : left + right;
                if (value < std::numeric_limits<qint32>::min() ||
                    value > std::numeric_limits<qint32>::max())
                    throw Error("Signed arithmetic overflow trap requires console context");
            }
        });

        QSet<quint32> watchAddresses;
        for (const auto &wv : watchpointsSpec) {
            const auto w = object(wv, "watchpoint");
            const auto wpAddr = integer(w.value("address"), "watchpoint.address");
            physical(wpAddr, 4);
            if ((wpAddr & 3U) || watchAddresses.contains(wpAddr))
                throw Error("Watchpoint addresses must be word-aligned and unique");
            watchAddresses.insert(wpAddr);
            const QString wpName = w.value("name").toString(hex(wpAddr));
            const QJsonArray wpRegs = array(w, "registers");
            machine.observe(wpAddr, [&, wpAddr, wpName, wpRegs]() {
                if (result.watchpoints.size() >= 1024)
                    return;
                QJsonObject snap;
                for (const auto &rv : wpRegs) {
                    const QString rName = rv.toString();
                    const int fpr = floatReg(rName);
                    if (fpr >= 0)
                        snap.insert(rName, double(machine.single(fpr)));
                    else
                        snap.insert(rName, double(machine.registers[reg(rName)]));
                }
                result.watchpoints.append(
                    QJsonObject{{"name", wpName}, {"address", hex(wpAddr)}, {"registers", snap}});
            });
        }

        QSet<quint32> serviceAddresses;
        QJsonArray stubbedMounted;
        for (const auto &v : stubs) {
            const auto s = object(v, "stub");
            const auto address = integer(s.value("address"), "stub.address");
            physical(address, 4);
            if (address % 4 || serviceAddresses.contains(address))
                throw Error("Stub addresses must be aligned and unique");
            serviceAddresses.insert(address);
            for (const auto &r : regions) {
                if (overlaps(r, Region{address, 4})) {
                    if (r.writable)
                        throw Error("Stub overlaps writable memory at " + hex(address));
                    stubbedMounted.append(hex(address));
                    break;
                }
            }
            const auto returns = s.contains("registers")
                                     ? object(s.value("registers"), "stub.registers")
                                     : QJsonObject{};
            const auto floatReturns = s.contains("floatRegisters")
                                          ? object(s.value("floatRegisters"), "stub.floatRegisters")
                                          : QJsonObject{};
            const auto writes = array(s, "writes");
            if (writes.size() > 128)
                throw Error("At most 128 writes are supported per stub");
            qsizetype stubBytes = 0;
            for (const auto &w : writes)
                stubBytes += bytes(object(w, "stub write")).size();
            if (stubBytes > 4096)
                throw Error("At most 4096 fixed bytes may be written per stub invocation");
            machine.service(address, [&, s, address, returns, floatReturns, writes]() {
                if (result.calls.size() >= 4096)
                    throw Error("Stub-call trace limit (4096) exceeded");
                QJsonArray args;
                for (int r = 4; r <= 7; ++r)
                    args.append(double(machine.registers[r]));
                result.calls.append(QJsonObject{{"name", s.value("name").toString(hex(address))},
                                                {"address", hex(address)},
                                                {"arguments", args}});
                for (auto it = returns.begin(); it != returns.end(); ++it) {
                    const int r = reg(it.key());
                    if (r != 2 && r != 3)
                        throw Error("Stubs may supply integer v0/v1 only");
                    machine.registers[r] = integer(it.value(), "stub.registers." + it.key());
                }
                for (auto it = floatReturns.begin(); it != floatReturns.end(); ++it) {
                    const int fpr = floatReg(it.key());
                    if (fpr != 0 && fpr != 1)
                        throw Error("Stubs may supply float f0/f1 only");
                    setFloatRegisterValue(machine, fpr, it.value(),
                                          "stub.floatRegisters." + it.key());
                }
                for (const auto &w : writes) {
                    const auto o = object(w, "stub write");
                    const auto a = integer(o.value("address"), "stub.write.address");
                    const auto data = bytes(o);
                    for (qsizetype i = 0; i < data.size(); ++i)
                        machine.byte(a + quint32(i), quint8(data[i]));
                }
            });
        }
        if (!stubbedMounted.isEmpty())
            result.report.insert("stubbedMountedAddresses", stubbedMounted);

        const bool stoppedEarly =
            stopAddress ? machine.callUntil(entry, stopAddress, budget)
                        : (machine.call(entry, budget), false);
        if (stopAddress)
            result.report.insert("stoppedAtAddress", stoppedEarly);

        QJsonArray abiErrors;
        if (!stoppedEarly) {
            for (int r = 16; r <= 23; ++r)
                if (machine.registers[r] != before[r])
                    abiErrors.append(registerNames[r]);
            for (int r : {28, 29, 30})
                if (machine.registers[r] != before[r])
                    abiErrors.append(registerNames[r]);
            for (int f = 20; f <= 31; ++f)
                if (machine.floating[f] != beforeFloat[f])
                    abiErrors.append(QString("f%1").arg(f));
        }
        result.report.insert("clobberedPreservedRegisters", abiErrors);
        if (!abiErrors.isEmpty())
            throw Error("Routine did not preserve its o32 callee-saved registers");
        for (const auto &o : obs) {
            switch (o.kind) {
            case ObsKind::IntReg:
                result.values.insert(o.name, double(machine.registers[o.index]));
                break;
            case ObsKind::FloatReg32:
                result.values.insert(o.name, o.size == 4 ? double(machine.floating[o.index])
                                                         : double(machine.single(o.index)));
                break;
            case ObsKind::FloatReg64:
                result.values.insert(o.name, machine.real(o.index));
                break;
            case ObsKind::MemU8:
                result.values.insert(o.name, double(machine.byte(o.address)));
                break;
            case ObsKind::MemU16:
                result.values.insert(o.name, double(machine.half(o.address)));
                break;
            case ObsKind::MemU32:
                result.values.insert(o.name, double(machine.word(o.address)));
                break;
            case ObsKind::MemF32:
                result.values.insert(o.name, double(machine.number(o.address)));
                break;
            case ObsKind::MemF64: {
                const quint64 bits =
                    (quint64(machine.word(o.address)) << 32) | machine.word(o.address + 4);
                result.values.insert(o.name, std::bit_cast<double>(bits));
                break;
            }
            }
        }
        result.completed = true;
    } catch (const Error &e) {
        result.report.insert("error", QString::fromUtf8(e.what()));
        result.report.insert("lastInstruction", hex(machine.lastInstruction()));
    }
    result.finalMemory = machine.memory;
    result.report.insert("completed", result.completed);
    result.report.insert("guestInstructionAttempts", double(instructionAttempts));
    result.report.insert("lastAttemptedPc", hex(machine.lastInstruction()));
    result.report.insert("observations", result.values);
    result.report.insert("stubCalls", result.calls);
    if (!result.watchpoints.isEmpty())
        result.report.insert("watchpointHits", result.watchpoints);
    return result;
}
} // namespace

QJsonObject agentRoutineCheck(const Rom &original, const QString &library,
                              const QJsonObject &request, const Rom *builtCandidate) {
    const auto path = request.value("candidateRom").toString();
    const bool useBuild = request.value("useProjectBuild").toBool(false);
    if (path.isEmpty() && (!builtCandidate || (request.contains("useProjectBuild") && !useBuild)))
        throw Error("routine.check requires candidateRom (exported ROM path) or useProjectBuild:true");
    if (!path.isEmpty() && useBuild)
        throw Error("routine.check accepts candidateRom or useProjectBuild:true, not both");
    const Rom candidate = builtCandidate ? *builtCandidate : Rom::open(path);
    const auto entryObject = object(request.value("entry"), "entry");
    requireOwnerLayout(entryObject, original, "original");
    requireOwnerLayout(entryObject, candidate, "candidate");
    const auto entry = mapping(entryObject, library, true);
    QVector<Region> originalRegions, candidateRegions;
    for (const auto &r : entry) {
        append(originalRegions, r);
        append(candidateRegions, r);
    }
    const auto maps = array(request, "mappings");
    if (maps.size() > 128)
        throw Error("At most 128 additional mappings are supported");
    for (const auto &v : maps) {
        const auto o = object(v, "mapping");
        const auto image = o.value("image").toString("both");
        if (image != "both" && image != "original" && image != "candidate")
            throw Error("mapping.image must be both, original or candidate");
        if (image != "candidate")
            requireOwnerLayout(o, original, "original");
        if (image != "original")
            requireOwnerLayout(o, candidate, "candidate");
        for (const auto &r : mapping(o, library, false)) {
            if (image != "candidate")
                coalesceReadOnlyRomRegion(originalRegions, r);
            if (image != "original")
                coalesceReadOnlyRomRegion(candidateRegions, r);
        }
    }
    const auto placements = array(request, "placements");
    if (placements.size() > 32)
        throw Error("At most 32 named placements are supported");
    for (const auto &pv : placements) {
        if (!pv.isString() || pv.toString().trimmed().isEmpty())
            throw Error("Each entry in placements must be a non-empty placement name");
        const QString pName = pv.toString().trimmed();
        mountPlacementForRom(pName, library, original, "original", originalRegions);
        mountPlacementForRom(pName, library, candidate, "candidate", candidateRegions);
    }

    const auto cases = array(request, "cases", true);
    if (cases.isEmpty() || cases.size() > 64)
        throw Error("routine.check requires 1..64 named cases");
    const auto budget =
        request.contains("budget") ? integer(request.value("budget"), "budget") : 100000;
    if (!budget || budget > 1000000)
        throw Error("Instruction budget must be 1..1000000 per image and case");
    const quint32 globalStop =
        request.contains("stopAddress") ? integer(request.value("stopAddress"), "stopAddress") : 0;
    if (request.contains("stopAddress") && !globalStop)
        throw Error("stopAddress must be nonzero");
    if (globalStop & 3U)
        throw Error("stopAddress must be word-aligned");
    const bool strictIntegerOnly = request.value("strictIntegerOnly").toBool(false);
    const auto stubs = array(request, "stubs");
    if (stubs.size() > 128)
        throw Error("At most 128 explicit stubs are supported");
    const auto watchpointsSpec = array(request, "watchpoints");
    if (watchpointsSpec.size() > 64)
        throw Error("At most 64 watchpoints are supported");

    QJsonArray results;
    QSet<QString> caseNames;
    bool passed = true, conclusive = true;
    for (const auto &v : cases) {
        const auto c = object(v, "case");
        const auto name = c.value("name").toString();
        if (name.isEmpty() || caseNames.contains(name))
            throw Error("Cases require unique nonempty names");
        caseNames.insert(name);
        if (array(c, "memory").size() > 256)
            throw Error("At most 256 explicit memory regions are supported per case");
        const quint32 caseStop =
            c.contains("stopAddress") ? integer(c.value("stopAddress"), "case.stopAddress")
                                      : globalStop;
        if (c.contains("stopAddress") && !caseStop)
            throw Error("case.stopAddress must be nonzero");
        if (caseStop & 3U)
            throw Error("case.stopAddress must be word-aligned");
        const auto obs = observations(c);
        const auto expectOriginal = expectations(c, "expectOriginal", obs);
        const auto expectCandidate = expectations(c, "expectCandidate", obs);
        QSet<QString> allow;
        for (const auto &a : array(c, "allowDifferences")) {
            const auto key = a.toString();
            if (!expectOriginal.contains(key) || !expectCandidate.contains(key))
                throw Error("Allowed differences require original AND candidate expectations: " +
                            key);
            allow.insert(key);
        }
        QVector<Region> allowMemory;
        for (const auto &a : array(c, "allowMemoryDifferences")) {
            const auto o = object(a, "allowMemoryDifferences range");
            Region r;
            r.address = integer(o.value("address"), "allowed.address");
            r.size = integer(o.value("size"), "allowed.size");
            append(allowMemory, r);
        }
        const auto a = run(original, originalRegions, c, obs, stubs, watchpointsSpec,
                           entry.first().address, caseStop, budget, strictIntegerOnly);
        const auto b = run(candidate, candidateRegions, c, obs, stubs, watchpointsSpec,
                           entry.first().address, caseStop, budget, strictIntegerOnly);
        QJsonArray failures, differences;
        if (caseStop) {
            if (!a.report.value("stoppedAtAddress").toBool())
                failures.append("Original stopAddress was not reached: " + hex(caseStop));
            if (!b.report.value("stoppedAtAddress").toBool())
                failures.append("Candidate stopAddress was not reached: " + hex(caseStop));
            if (!failures.isEmpty())
                conclusive = false;
        }
        bool ok = a.completed && b.completed;
        if (!ok) {
            conclusive = false;
            failures.append(
                "Execution incomplete: inspect each image's error; add real context or mappings");
        } else {
            for (const auto &o : obs) {
                const auto left = a.values.value(o.name), right = b.values.value(o.name);
                if (expectOriginal.contains(o.name) &&
                    !observationValuesEqual(o, left, expectOriginal.value(o.name)))
                    failures.append("Original expectation failed: " + o.name);
                if (expectCandidate.contains(o.name) &&
                    !observationValuesEqual(o, right, expectCandidate.value(o.name)))
                    failures.append("Candidate expectation failed: " + o.name);
                if (!observationValuesEqual(o, left, right)) {
                    const bool allowed = allow.contains(o.name);
                    differences.append(QJsonObject{{"name", o.name},
                                                   {"original", left},
                                                   {"candidate", right},
                                                   {"allowed", allowed}});
                    if (!allowed) {
                        if (o.name == "v0")
                            failures.append(
                                "Unexpected observation difference: v0 (v0 is auto-observed by "
                                "default; add \"v0\" to allowDifferences with expectOriginal and "
                                "expectCandidate)");
                        else
                            failures.append("Unexpected observation difference: " + o.name);
                    }
                }
            }
            if (a.calls != b.calls && !c.value("allowStubDifferences").toBool(false))
                failures.append("Explicit stub call sequence or arguments differ");
            quint32 totalDifferences = 0, unallowedBytes = 0, unobservedAllowedBytes = 0;
            QStringList unobservedAddresses;
            for (const auto &m : array(c, "memory")) {
                const auto o = m.toObject();
                if (!o.value("writable").toBool(false))
                    continue;
                const auto address = integer(o.value("address"), "memory.address");
                const auto data = bytes(o);
                const auto p = physical(address, quint32(data.size()));
                for (qsizetype i = 0; i < data.size(); ++i) {
                    if (a.finalMemory[p + i] == b.finalMemory[p + i])
                        continue;
                    ++totalDifferences;
                    const auto at = p + quint32(i);
                    bool inAllowRange = false, expected = false;
                    for (const auto &r : allowMemory) {
                        const auto q = r.address & 0x1fffffff;
                        inAllowRange |= at >= q && quint64(at) < quint64(q) + r.size;
                    }
                    for (const auto &ob : obs) {
                        if (ob.kind == ObsKind::IntReg || ob.kind == ObsKind::FloatReg32 ||
                            ob.kind == ObsKind::FloatReg64)
                            continue;
                        const auto q = ob.address & 0x1fffffff;
                        expected |= ob.size && at >= q && quint64(at) < quint64(q) + ob.size &&
                                    allow.contains(ob.name) && expectOriginal.contains(ob.name) &&
                                    expectCandidate.contains(ob.name);
                    }
                    const bool allowed = inAllowRange && expected;
                    if (!inAllowRange) {
                        ++unallowedBytes;
                    } else if (!expected) {
                        ++unobservedAllowedBytes;
                        if (unobservedAddresses.size() < 8)
                            unobservedAddresses.append(hex(address + quint32(i)));
                    }
                    if (totalDifferences <= 128)
                        differences.append(QJsonObject{{"address", hex(address + quint32(i))},
                                                       {"original", quint8(a.finalMemory[p + i])},
                                                       {"candidate", quint8(b.finalMemory[p + i])},
                                                       {"allowed", allowed}});
                }
            }
            if (totalDifferences > 128)
                differences.append(
                    QJsonObject{{"omittedMemoryDifferences", double(totalDifferences - 128)}});
            if (unallowedBytes)
                failures.append(
                    QString("Unexpected differences in %1 declared writable memory bytes")
                        .arg(unallowedBytes));
            if (unobservedAllowedBytes)
                failures.append(
                    QString("Writable memory differences in %1 bytes inside allowMemoryDifferences "
                            "(%2) also require a covering typed memory entry in observe listed in "
                            "allowDifferences, expectOriginal, and expectCandidate")
                        .arg(unobservedAllowedBytes)
                        .arg(unobservedAddresses.join(", ")));
            ok = failures.isEmpty();
        }
        passed &= ok;
        results.append(QJsonObject{{"name", name},
                                   {"passed", ok},
                                   {"original", a.report},
                                   {"candidate", b.report},
                                   {"differences", differences},
                                   {"failures", failures}});
    }
    return {{"operation", "routine.check"},
            {"passed", passed},
            {"conclusive", conclusive},
            {"originalRom", original.sourcePath()},
            {"candidateRom", candidate.sourcePath()},
            {"originalNormalizedSha256", QString::fromLatin1(original.sha256Hex())},
            {"candidateNormalizedSha256", QString::fromLatin1(candidate.sha256Hex())},
            {"entryAddress", hex(entry.first().address)},
            {"budgetPerCall", double(budget)},
            {"cases", results},
            {"scope",
             "Controlled routine fixtures only; not console/gameplay verification. "
             "Unspecified integer/FP registers and HI/LO start at zero. Single and double "
             "COP1/FPU instructions are supported (callee-saved f20..f31 checked on full return). "
             "A zero-filled 64 KiB stack is at 0x807e0000; sp=0x807eff00; stackArguments initialize "
             "the fifth and following integer arguments at sp+16. Other RAM must be declared or "
             "mounted via mappings/placements (including \"expansionPak\" and \"classRuntime\"). "
             "Stubs intercept calls (including inside mounted read-only placements) and their calls "
             "must agree unless allowStubDifferences:true."}};
}

QJsonObject agentRoutineCheckSchema() {
    const auto request = QJsonDocument::fromJson(R"json({
      "$schema":"https://json-schema.org/draft/2020-12/schema", "type":"object",
      "required":["op","entry","cases"],
      "oneOf":[{"required":["candidateRom"]},
               {"required":["useProjectBuild"],"properties":{"useProjectBuild":{"const":true}}}],
      "$defs":{
        "uint32":{"oneOf":[{"type":"integer","minimum":0,"maximum":4294967295},
          {"type":"string","pattern":"^(0[xX][0-9a-fA-F]+|[0-9]+)$"}]},
        "numOrHex":{"oneOf":[{"type":"number"},
          {"type":"string","pattern":"^-?(0[xX][0-9a-fA-F]+|[0-9]+(\\.[0-9]+)?)$"}]},
        "range":{"type":"object","required":["address","size"],"properties":{
          "address":{"$ref":"#/$defs/uint32"},"size":{"$ref":"#/$defs/uint32"}}},
        "mapping":{"type":"object","oneOf":[{"required":["owner"]},{"required":["symbol"]},
          {"required":["offset","address","size"]}],"properties":{
          "owner":{"type":"string","minLength":1},"symbol":{"type":"string","minLength":1},
          "offset":{"$ref":"#/$defs/uint32"},"address":{"$ref":"#/$defs/uint32"},
          "size":{"$ref":"#/$defs/uint32"},"executable":{"type":"boolean"},
          "image":{"enum":["both","original","candidate"]}}},
        "memory":{"type":"object","required":["address"],"oneOf":[{"required":["hex"]},
          {"required":["size"]}],"properties":{"address":{"$ref":"#/$defs/uint32"},
          "hex":{"type":"string","minLength":2,"maxLength":2097152,"pattern":"^([0-9a-fA-F]{2})+$"},
          "size":{"$ref":"#/$defs/uint32"},"writable":{"type":"boolean"}}},
        "values":{"type":"object","additionalProperties":{"$ref":"#/$defs/uint32"}},
        "floatValues":{"type":"object","additionalProperties":{"$ref":"#/$defs/numOrHex"}},
        "observation":{"type":"object","required":["name"],"oneOf":[{"required":["register"]},
          {"required":["address","type"]}],"properties":{"name":{"type":"string","minLength":1,"not":{"const":"v0"}},
          "register":{"type":"string"},"address":{"$ref":"#/$defs/uint32"},
          "type":{"enum":["u8","u16","u32","f32","f64","float","double"]}}},
        "case":{"type":"object","required":["name"],"properties":{
          "name":{"type":"string","minLength":1},"registers":{"$ref":"#/$defs/values"},
          "floatRegisters":{"$ref":"#/$defs/floatValues"},
          "stackArguments":{"type":"array","maxItems":32,"items":{"$ref":"#/$defs/uint32"}},
          "stopAddress":{"$ref":"#/$defs/uint32"},
          "allowStubDifferences":{"type":"boolean"},
          "memory":{"type":"array","maxItems":256,"items":{"$ref":"#/$defs/memory"}},
          "observe":{"type":"array","maxItems":256,"items":{"$ref":"#/$defs/observation"}},
          "expectOriginal":{"$ref":"#/$defs/floatValues"},
          "expectCandidate":{"$ref":"#/$defs/floatValues"},
          "allowDifferences":{"type":"array","items":{"type":"string"}},
          "allowMemoryDifferences":{"type":"array","items":{"$ref":"#/$defs/range"}}}},
        "stub":{"type":"object","required":["address"],"properties":{
          "address":{"$ref":"#/$defs/uint32"},"name":{"type":"string"},
          "registers":{"$ref":"#/$defs/values"},
          "floatRegisters":{"$ref":"#/$defs/floatValues"},
          "writes":{"type":"array","maxItems":128,"items":{"$ref":"#/$defs/memory"}}}},
        "watchpoint":{"type":"object","required":["address"],"properties":{
          "address":{"$ref":"#/$defs/uint32"},"name":{"type":"string"},
          "registers":{"type":"array","items":{"type":"string"}}}}
      },
      "properties":{"op":{"const":"routine.check"},"candidateRom":{"type":"string","minLength":1},
        "useProjectBuild":{"type":"boolean"},"strictIntegerOnly":{"type":"boolean"},
        "stopAddress":{"$ref":"#/$defs/uint32"},
        "placements":{"type":"array","maxItems":32,"items":{"type":"string"}},
        "entry":{"$ref":"#/$defs/mapping"},"mappings":{"type":"array","maxItems":128,
          "items":{"$ref":"#/$defs/mapping"}},"budget":{"type":"integer","minimum":1,"maximum":1000000},
        "cases":{"type":"array","minItems":1,"maxItems":64,"items":{"$ref":"#/$defs/case"}},
        "stubs":{"type":"array","maxItems":128,"items":{"$ref":"#/$defs/stub"}},
        "watchpoints":{"type":"array","maxItems":64,"items":{"$ref":"#/$defs/watchpoint"}}}
    })json")
                             .object();
    const auto response = QJsonDocument::fromJson(R"json({
      "type":"object","required":["operation","passed","conclusive","cases","scope"],
      "$defs":{"run":{"type":"object","required":["completed","guestInstructionAttempts",
        "lastAttemptedPc","observations","stubCalls"],"properties":{
        "completed":{"type":"boolean"},"stoppedAtAddress":{"type":"boolean"},
        "guestInstructionAttempts":{"type":"integer","minimum":0},
        "lastAttemptedPc":{"type":"string"},"error":{"type":"string"},
        "lastInstruction":{"type":"string"},"observations":{"type":"object"},
        "clobberedPreservedRegisters":{"type":"array","items":{"type":"string"}},
        "stubbedMountedAddresses":{"type":"array","items":{"type":"string"}},
        "watchpointHits":{"type":"array","items":{"type":"object"}},
        "stubCalls":{"type":"array","items":{"type":"object"}}}}},
      "properties":{"operation":{"const":"routine.check"},"passed":{"type":"boolean"},
        "conclusive":{"type":"boolean"},"originalRom":{"type":"string"},
        "candidateRom":{"type":"string"},"originalNormalizedSha256":{"type":"string"},
        "candidateNormalizedSha256":{"type":"string"},"entryAddress":{"type":"string"},
        "budgetPerCall":{"type":"integer"},"scope":{"type":"string"},
        "cases":{"type":"array","items":{"type":"object","required":["name","passed",
          "original","candidate","differences","failures"],"properties":{
          "name":{"type":"string"},"passed":{"type":"boolean"},
          "original":{"$ref":"#/$defs/run"},"candidate":{"$ref":"#/$defs/run"},
          "differences":{"type":"array"},"failures":{"type":"array","items":{"type":"string"}}}}}}
    })json")
                              .object();
    const auto sample = QJsonDocument::fromJson(R"json({
      "op":"routine.check", "useProjectBuild":true,
      "entry":{"symbol":"battle_set_result_phase"},
      "placements":["resource-loader-00213b10","expansionPak"],
      "budget":100000,
      "cases":[{"name":"centurion-count", "registers":{"a0":"0x80020000"},
        "memory":[{"address":"0x80020000","hex":"00000019","writable":true}],
        "observe":[{"name":"counter","address":"0x80020000","type":"u32"}]}]
    })json")
                            .object();
    return {
        {"operation", "routine.check"},
        {"readOnly", true},
        {"request", request},
        {"response", response},
        {"example", sample},
        {"notes",
         QJsonObject{
             {"entry",
              "{owner|symbol: accepted C function (including multi-part .rodata owners) or "
              "indexed US Rev 0 ASM function} OR {offset,address,size}."},
             {"placements",
              "Optional array of named ROM placements from rom-index.json (e.g. "
              "\"cold-boot-loader-00040e80\", \"descriptor 10\", \"resource-loader-00213b10\") "
              "plus \"expansionPak\" (mounts 0x80500000+ User Expansion Pak payload + .bss) and "
              "\"classRuntime\". Automatically coalesces overlaps with entry/mappings."},
             {"fpu",
              "MIPS III COP1 single/double FPU instructions are enabled by default (pass "
              "strictIntegerOnly:true to reject FPU). Supply floatRegisters:{f12:1.5} and "
              "observe {name,register:\"f0\"} or {name,address,type:\"f32\"|\"f64\"}."},
             {"stubs",
              "Optional [{address,name,registers:{v0,v1},floatRegisters:{f0,f1},writes:[...]}]. "
              "Can intercept callees inside mounted read-only placements without overlap errors."},
             {"stopAddress",
              "Both images must reach the requested nonzero, word-aligned address before return."},
             {"candidate", "Supply candidateRom or useProjectBuild:true. False alone supplies no candidate."},
             {"observations",
              "v0 is built-in. Use it in allowDifferences, expectOriginal and expectCandidate "
              "without redeclaring it in observe. An explicit alias for register v0 uses that name. "
              "Allowing differing writable memory "
              "bytes requires BOTH an allowMemoryDifferences [{address,size}] range AND a covering "
              "typed memory entry in observe listed in allowDifferences, expectOriginal, and "
              "expectCandidate."}}}};
}
} // namespace lordly
