#pragma once
#include "engine/rom.h"
#include "engine/attack_visual.h"
#include <QJsonObject>
#include <QMap>
#include <QVector>
#include <optional>

namespace lordly {
struct AttackPlacement {
    static constexpr quint32 descriptorOffset = 0x27c5300, descriptorSize = 96;
    static constexpr quint32 codeCapacity = 0x19000;
    bool waveA = false;
    quint32 waveAFlags = 0;
    quint32 romOffset = 0, address = 0, size = 0;
    quint32 records = 0, settings = 0, code = 0, codeSize = 0;
    quint32 captionRomOffset = 0, captionRomSize = 0;
    quint32 captionState = 0, strikeState = 0, effectState = 0, audioState = 0;
    quint32 spellIndexEntry = 0, amountEntry = 0, amountOriginal = 0;
    quint32 hooks = 0, hookCount = 0;
    quint32 audioInstallEntry = 0, audioSubmitEntry = 0;
    int count = 0;
    static std::optional<AttackPlacement> read(const Rom &);
    QByteArray descriptor(const QByteArray &) const;
    // Restore authenticated entry words when another feature checks a shared owner.
    QByteArray canonicalOwner(const Rom &, const QByteArray &, qsizetype start) const;
};
struct Attack {
    QByteArray data, name; // Twelve D bytes, and encoded game text without its terminator.
    QByteArray caption; // Optional independent 90x15 battle-name pixels (indices 0..3).
    int nameGroup = 0, behavior = 0, animation = 0;
    bool dynamicName = false;
    // Zero retains the retail targeting; custom masks address nine formation cells.
    int targetPattern = 0, targetSide = 0, targetMask = 0;
    int strikeCount = 6; // Repeated-strike pattern: 1–18 entries, with replacement.
    int playback = 0; // 0: native sequence per target; 1: shared physical strike/impact.
    int powerPercent = 100;
    int scaling = 0; // 0: default for D0, 1: Physical STR vs PDef, 2: Magic INT vs MDef, 3: Special DEX+VIT vs PDef
    // -1 retains the retail secondary-effect rules. Chance is an explicit percentage.
    int status = -1, condition = 1, chance = 100;
    int afterEffect = -1, afterBasis = 0, afterPercent = 100;
    QMap<int, int> spellLinks; // Original resolved spell ID -> independent replacement.
    AttackVisual visual;
    bool operator==(const Attack &) const = default;
};
class AttackData {
  public:
    static constexpr int retailCount = 159, maximumCount = 255;
    static constexpr int maximumStrikes = 18;
    static constexpr quint32 retailBase = 0x8018aa7c, retailOffset = 0x6097c;
    static AttackData loadRetail(const Rom &);
    static AttackData load(const Rom &);
    QByteArray build(quint32 address, quint32 romOffset = 0, quint32 captionRomOffset = 0) const;
    QByteArray captionRom(QByteArray *indices = nullptr) const;
    static constexpr quint32 recordOffset = 64, settingsOffset = recordOffset + 256 * 16;
    static constexpr quint32 scratchOffset = settingsOffset + 256 * 32;
    static constexpr quint32 namesOffset = scratchOffset + 128;
    const QVector<Attack> &entries() const {
        return entries_;
    }
    const Attack &entry(int id) const;
    void set(int id, const Attack &);
    void rename(int id, const QString &, bool shared);
    QByteArray captionPixels(int id) const;
    QByteArray generateCaption(const QByteArray &name) const;
    void restoreCaption(int id);
    int duplicate(int source, const QString &name);
    int create(const QString &name);
    QVector<int> sharingName(int id) const;
    bool modified() const {
        return entries_ != original_;
    }
    bool hasCustomVisuals() const;
    bool hasVisualEdits() const;
    bool hasCustomAudio() const;
    bool hasSharedPhysical() const;
    quint32 waveAStorageEstimate() const;
    QJsonObject json() const;
    void apply(const QJsonObject &);
    static bool isTemplate(int id);
    static QMap<int, int> templateTargets(int id);
    QMap<int, int> resolvedTargets(int id) const;
    static QString displayName(const Attack &);
    static QMap<int, QString> elements();
    static QMap<int, QString> executionFamilies();
    static QMap<int, QString> scalings();
    static void setExecutionFamily(Attack &, int family);
    static QMap<int, QString> effects();
    static QMap<int, QString> calculations();
    static QMap<int, QString> statuses();

  private:
    static void validate(const Attack &);
    int nextNameGroup() const;
    QVector<Attack> entries_, original_;
    QVector<QByteArray> nativeCaptions_, nativeNames_;
    QByteArray captionFont_, captionWidths_;
    QMap<char, QByteArray> battleGlyphs_; // Native foreground columns, 15 pixels high.
};
} // namespace lordly
