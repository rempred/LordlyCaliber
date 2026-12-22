#pragma once
#include "engine/project.h"
#include "engine/save_document.h"
#include <QUndoStack>
#include <QWidget>
#include <optional>
#include <functional>
class QLabel;
class QComboBox;
class QTabWidget;
class QPushButton;
namespace lordly {
class SaveEditor : public QWidget {
    Q_OBJECT
  public:
    explicit SaveEditor(Project *, QWidget *parent = nullptr);
    ~SaveEditor() override;
    void loadBytes(const QByteArray &, const QString &sourcePath = {});
    bool editDefaultArmy(const QByteArray &, std::function<void(const QByteArray &)>,
                         std::function<void()> onCancel = {});
    bool editStartingArmy(const QByteArray &, std::function<void(const QByteArray &)>);
    void exportFile(const QString &);
    const std::optional<SaveDocument> &document() const {
        return document_;
    }
    Project *project() const {
        return project_;
    }
    QUndoStack *undoStack() const {
        return undo_;
    }
    bool modified() const {
        return !undo_->isClean() || pendingUnitEdits_;
    }
    bool hasPendingUnitEdits() const {
        return pendingUnitEdits_;
    }
    void setUnitDraftPending(bool);
    bool edit(SaveTable, int row, const QString &key, const QVariant &);
    bool addInventoryItems(SaveTable, const QVector<quint16> &ids);
    bool editUnitSupplies(int index, const QVector<int> &);
    bool editUnit(int index, const QVector<int> &cells, int unity, int tactic);
    bool changeUnitLeader(int index, int member);
    bool createUnit(int leader, int cell);
    bool createCharacter(int classId, const QString &name, int level = 1, std::optional<quint32> seed = {});
    bool recruitUnit(int classId, const QString &name, int cell, int level = 1, std::optional<quint32> seed = {});
    int promptAddCharacter(bool formSquad = false);
    void selectCharacter(int id);
    void editCharacter(int id);
    bool removeCharacter(int id);
    bool disbandUnit(int index);
    bool disbandLegion(int index);
    bool detachLegionUnit(int index, int unit);
    bool joinLegion(int index, int unit);
    bool createLegion(int unit);
    bool swapUnitMembers(int fromUnit, int fromMember, int toUnit, int toMember);
    bool transferUnitMember(int fromUnit, int fromMember, int toUnit, int cell);
    bool moveToReserve(int fromUnit, int fromMember);
    bool addFromReserve(int member, int toUnit, int cell);
    bool addSoldierGroup(int toUnit, int cell);
    bool setReserveSoldiers(int count, int groupMaxHp = 0);
    bool setSoldierGroup(int member, int hp, int status);
    bool setEventFlag(int index, bool value);
    bool setClassUnlocked(int classId, bool value);
    bool setBuriedTreasure(int index, bool value);
    bool setWorldRoadUnlocked(int id, bool unlocked);
    bool setWorldNodeKind(int id, int kind);
    bool setWorldMarkerFlag(int id, bool set);
    bool setWorldActiveNode(int node);
    bool setOptionsHalf(int offset, quint16 value);
    bool setOptionsByte(int offset, quint8 value);
    bool setGlobalOptions(bool soundTest, int lastSavedSlot);
    bool clearSuspendSlot();
    void apply(const SaveChange &, bool forward);
  signals:
    void changed();
    void refreshed();

  private:
    void refresh();
    bool confirmDiscard();
    bool allowImmediateEdit();
    void updateActions();
    Project *project_;
    std::optional<SaveDocument> document_;
    QString sourcePath_;
    QUndoStack *undo_;
    QComboBox *slots_;
    QLabel *status_, *error_;
    QTabWidget *tables_;
    QPushButton *export_, *restore_, *undoButton_, *redoButton_;
    QWidget *testerBanner_ = nullptr;
    QLabel *testerBannerLabel_ = nullptr;
    QPushButton *defaultArmy_, *cancelDefaultArmy_ = nullptr;
    std::function<void(const QByteArray &)> defaultArmySink_;
    std::function<void()> defaultArmyCancel_;
    bool pendingUnitEdits_ = false;
};
} // namespace lordly
