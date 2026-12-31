#pragma once
#include "engine/rom.h"
#include "engine/personal_names.h"
#include "engine/save_runtime.h"
#include <QJsonArray>
#include <QJsonObject>
#include <QMap>
#include <QVector>
#include <optional>

namespace lordly {
// Source-built owners may use different instruction locations for the same
// class data. Select their references only after authenticating the full owner.
QJsonObject classRelocationCatalog();
QJsonArray classOwnerReferences(const QJsonObject &owner, const QByteArray &bytes,
                                const QMap<QString, quint32> &bases,
                                const QJsonObject &originalBases);
struct ClassAsset {
    QByteArray record, appearance, name;
    quint8 namedAlias = 0;
    quint8 fieldSpriteSlot = 0;
    quint8 classFlags = 0x30;
};
struct ClassDataLayout {
    quint32 indexBase = 0, records = 0, appearances = 0, aliases = 0, names = 0;
    quint32 discovery = 0, customFlags = 0, nativeServices = 0, end = 0;
    int count = 0;
    quint32 items = 0;
    int itemCount = 0;
    quint32 consumables = 0;
    int consumableCount = 0;
    quint32 itemInventory = 0;
    int itemInventoryCapacity = 0;
    quint32 equipmentInventory = 0;
    int equipmentInventoryCapacity = 0;
    quint32 sortNamesKey = 0;
    // New allocations reserve a byte-indexed dialogue table before aliases.
    // Older exports used the class table for both consumers.
    quint32 dialogueAppearances() const {
        const quint32 start = (appearances + count * 6 + 15U) & ~15U;
        return aliases >= start + 256 * 6 ? start : appearances;
    }
    static constexpr quint32 retailFieldSprites = 0x801fce94;
    bool hasClassDialoguePortraits() const {
        return aliases >= dialogueAppearances() + 512 * 6 + 256;
    }
    quint32 fieldSprites() const {
        const auto start = dialogueAppearances() + (hasClassDialoguePortraits() ? 512 : 256) * 6;
        return aliases >= start + 256 ? start : retailFieldSprites;
    }
};
struct ClassDataImage {
    ClassDataLayout layout;
    QByteArray bytes;
};
struct ClassPlacement {
    ClassDataLayout layout;
    quint32 dataRomOffset = 0, codeBytes = 0;
    quint32 bootEntry = 0, heapEntry = 0, secondaryEntry = 0;
    quint32 descriptionEntry = 0;
    quint32 customFlagsGetter = 0, customFlagsSetter = 0;
    static constexpr quint32 flagGetterSlot = 0x650e0, flagSetterSlot = 0x65150;
    quint32 directory = 0;
    int directoryCapacity = 0;
    SavePlacement saves;
    quint32 residentAddress = 0, residentBytes = 0, residentChecksum = 0;
    static constexpr quint32 residentBegin = 0x80187f00, residentEnd = 0x8018aa70;
    // Proven permanent DMA segment ROM40E80..66E10 -> RAM8016AF80..80190F10.
    static constexpr quint32 residentDelta = 0x8012a100;
    quint32 instructionEnd() const {
        if (residentBytes)
            return residentAddress + residentBytes;
        return saves.installed() ? SavePlacement::ramAddress + saves.codeBytes
                                 : codeRamAddress + codeBytes;
    }
    // Validated V2 promotion metadata, loaded from its separate ROM container.
    // Not part of the resident class descriptor or game RAM.
    QByteArray runtimeInventory;
    bool waveA = false;
    bool waveAPromotion = false;
    static constexpr quint32 descriptorRomOffset = 0x5dc80, descriptorSize = 128;
    static constexpr quint32 codeRomOffset = 0x5db14, codeRamAddress = 0x80187c14;
    static constexpr quint32 codeCapacity = descriptorRomOffset - codeRomOffset;
    static std::optional<ClassPlacement> read(const Rom &rom);
    // Lightweight authenticated header-only read of {indexBase, end} for layout validation
    // before LCBF0001 manifest finalization.
    static std::optional<QPair<quint32, quint32>> readRamRange(const QByteArray &image);
    QByteArray descriptor(const QByteArray &data, const QByteArray &code) const;
    QByteArray canonicalReferences(const QByteArray &owner, qsizetype romStart) const;
    QByteArray placedReferences(const QByteArray &owner, qsizetype romStart) const;
};
// Authored class data is independent of ROM/RAM placement. Runtime references,
// loader code, menu capacity and save migration are separate export owners.
class ClassData {
  public:
    // Native records include the twelve-byte header. Modder B59 names the
    // final body byte, at full-record offset 71, not full-record offset 59.
    static constexpr int maximumCount = 255; // IDs 0..254 (0xFF is ARMY_ORG_EMPTY_SLOT)
    static constexpr quint32 retailClassFlagsKey = 0x3188AEU;
    static constexpr quint32 resourceBase = 0x594280U;
    static constexpr int unitSizeOffset = 4, commandTypeOffset = 6, movementTypeOffset = 44,
                         itemCapacityOffset = 71;
    static ClassData load(const Rom &rom);
    static ClassData loadRetail(const Rom &rom);
    static ClassData fromRecords(const QVector<QByteArray> &records,
                                 const QByteArray &movementPriority = {});
    const QVector<ClassAsset> &entries() const {
        return entries_;
    }
    const QByteArray &prefix() const {
        return prefix_;
    }
    const PersonalNames &personalNames() const { return personalNames_; }
    void setPersonalNames(const PersonalNames &names) { personalNames_ = names; }
    int append(int templateId, const QByteArray &encodedName);
    void set(int id, const ClassAsset &asset);
    quint16 dialoguePortraitToken(int identity, int selector) const;
    int dialogueClass(int identity) const;
    // Menu class for a newly created character using this class's default.
    // Existing characters can have a different current class.
    int defaultPromotionClass(int id) const;
    int initialCurrentClass(int identity) const;
    int defaultEquipment(int identity, int current, int slot) const;
    int attack(int identity, int current, int row) const;
    int attackCount(int identity, int current, int row) const;
    int unitSize(int primary, int secondary) const;
    int carryingCapacity(int primary, int secondary) const;
    int movementType(int primary, int secondary) const;
    int commandType(int primary, int secondary) const;
    int unitMovementType(const QVector<QPair<int, int>> &members, const QByteArray &priority) const;
    void setMovementPriority(const QByteArray &priority) { movementPriority_=priority; }
    ClassDataImage build(quint32 ramBase, quint32 ramEnd = 0x80800000U) const;
    QByteArray buildClassFlags(const Rom &rom) const;

  private:
    // Resident equipment and attack getters share this exact pair test.
    // Portraits, model selection and growth have their own contracts.
    const QByteArray &linkedRecord(int identity, int current) const;
    static void validate(const ClassAsset &asset);
    QByteArray movementPriority_;
    PersonalNames personalNames_;
    QByteArray prefix_;
    QByteArray dialogueTail_;
    QVector<ClassAsset> entries_;
};
} // namespace lordly
