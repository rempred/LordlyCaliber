#pragma once
#include "engine/rom.h"
#include <QVariant>
#include <QVector>
namespace lordly {
class ClassData;
class ItemData;
class Project;
class NameTables;
enum class SaveTable { Characters, Equipment, Consumables, Game };
struct SaveField {
    QString key, label;
    int offset = 0, bytes = 1;
    quint32 minimum = 0, maximum = 255;
};
struct SaveSlot {
    int id;
    QString name;
    bool valid = false;
    QString reason;
};
struct SaveSpan {
    int offset;
    QByteArray before, after;
};
struct SaveChange {
    int slot = -1;
    QVector<SaveSpan> spans;
};
struct SaveUnit {
    int index = 0, label = 0, unity = 0, tactic = 0;
    QVector<int> members, cells, supplies;
};
struct SaveLegion {
    int index = 0, label = 0;
    QVector<int> units;
};
class SaveDocument {
  public:
    static SaveDocument open(const Rom &, const QByteArray &, int classCount = 165);
    static SaveDocument newArmy(const Project &);
    QVector<SaveSlot> saveSlots() const;
    void selectSlot(int);
    int selectedSlot() const {
        return slot_;
    }
    bool battery() const {
        return format_ == Format::Battery;
    }
    bool expanded() const {
        return expanded_;
    }
    QString formatName() const;
    QString defaultExtension() const;
    QVector<int> rows(SaveTable) const;
    QVector<SaveField> fields(SaveTable) const;
    QVariant value(SaveTable, int row, const QString &key) const;
    SaveChange planEdit(SaveTable, int row, const QString &key, const QVariant &) const;
    SaveChange planCharacterClassEdit(int row, const QString &key, const QVariant &,
                                      const ClassData &) const;
    QVector<SaveUnit> units() const;
    QVector<SaveLegion> legions() const;
    SaveChange planDisbandLegion(int index) const;
    SaveChange planDetachLegionUnit(int index, int unit) const;
    int legionCapacity(int index) const;
    QVector<int> newLegionCommanders(const ClassData &) const;
    SaveChange planCreateLegion(int unit, const ClassData &) const;
    SaveChange planJoinLegion(int index, int unit, const ClassData &) const;
    QVector<int> reserveMembers() const;
    int freeCharacterSlot() const;
    QString randomCharacterName(const Rom &, const ClassData &, int classId, quint32 seed,
                                 const QString &previous = {}, const NameTables *names = nullptr) const;
    SaveChange planCreateCharacter(int classId, const QString &name, const ClassData &,
                                   quint32 randomSeed, int level = 1, const ItemData *items = nullptr) const;
    SaveChange planRemoveCharacter(int id) const;
    QVector<int> newUnitLeaders(const ClassData &) const;
    SaveChange planCreateUnit(int leader, int cell, const ClassData &) const;
    SaveChange planRecruitUnit(int classId, const QString &name, int cell,
                               const ClassData &, quint32 randomSeed, int level = 1,
                               const ItemData *items = nullptr) const;
    SaveChange planDisbandUnit(int index) const;
    int reserveSoldiers() const;
    int soldiersInGroup(int member) const;
    SaveChange planSetReserveSoldiers(int count, int groupMaxHp = 0) const;
    SaveChange planSoldierGroup(int toUnit, int cell, const ClassData &) const;
    bool canEditUnits() const;
    static QVector<int> carryableItems(const Project &);
    int maximumUnitSupply(int index, int slot) const;
    int unitCarryingCapacity(int index, const ClassData &) const;
    int consumableAvailable(int id) const;
    SaveChange planUnitSupplies(int index, const QVector<int> &, const Project &) const;
    SaveChange planUnitEdit(int index, const QVector<int> &cells, int unity, int tactic,
                            const ClassData &) const;
    SaveChange planUnitLeader(int index, int member, const ClassData &) const;
    SaveChange planUnitSwap(int fromUnit, int fromMember, int toUnit, int toMember,
                            const ClassData &) const;
    SaveChange planUnitTransfer(int fromUnit, int fromMember, int toUnit, int cell,
                                const ClassData &) const;
    SaveChange planToReserve(int fromUnit, int fromMember, const ClassData &) const;
    SaveChange planFromReserve(int member, int toUnit, int cell, const ClassData &) const;
    void apply(const SaveChange &, bool forward);
    QByteArray serialize() const;
    QByteArray serializeStartingArmy() const;
    void setClassCount(int);
    void setMovementPriority(const QByteArray &priority) { movementOrder_=priority; }
    void setMovementRules(const Project &);
    void validateClassEdits(int classCount) const;
    void validateEquipmentEdits(int itemCount) const;
    void validateUnitSupplyEdits(const Project &) const;
    SaveChange planArmyRefresh(const Project &) const;
    const QByteArray &memory() const {
        return ram_;
    }

  private:
    friend class ScenarioSeeder;
    enum class Format { Battery, Ram, State, Rzip };
    struct Cell {
        int address, bytes, bits, bit;
        bool sign;
    };
    void readCodec(const Rom &);
    QByteArray decode(int slot) const;
    bool validSlot(int slot) const;
    int slotSize(int slot) const;
    int slotFormat(int slot) const;
    void clearSuspend();
    int address(SaveTable, int row) const;
    Format format_ = Format::Ram;
    QByteArray original_, data_, originalData_, ram_, blob_;
    QByteArray movementRecords_;
    bool derivedMovement_ = false;
    void restoreMovementCache(QByteArray &) const;
    bool movementCacheAddress(int address) const;
    QByteArray monthLengths_, movementOrder_;
    QVector<Cell> codec_;
    int classCount_ = 165, slot_ = -1, chunkSize_ = 0x20000;
    bool swapped_ = false, expanded_ = false;
    bool compressed_ = false;
    int batteryFormat_ = 0;
    int compressedSuspendSize_ = 0;
    int sourceBase_ = 0x1971f0, activeSourceBase_ = 0x1977d8;
    int daysInMonth(unsigned year, unsigned month) const;
    SaveChange planBytes(int address, const QByteArray &replacement) const;
    SaveChange difference(const QByteArray &next, int first, int size) const;
    SaveLegion editableLegion(int index) const;
    SaveChange planLegionMembers(const SaveLegion &) const;
    void updateLegionsForUnits(const QVector<int> &, const ClassData &);
    QPair<int, int> memberClasses(int id) const;
    QPair<int, int> memberRuntimeClasses(int id) const;
    void validateFormation(const SaveUnit &, const ClassData &) const;
    void validateTransferMember(int, const QVector<SaveUnit> &) const;
    int unitMovementType(const SaveUnit &, const ClassData &) const;
    int consumableOwned(int id) const;
    int consumableAssigned(int id) const;
    SaveChange planMembershipChange(const QVector<SaveUnit> &, const ClassData &,
                                    bool resetUnity = true) const;
};
} // namespace lordly
