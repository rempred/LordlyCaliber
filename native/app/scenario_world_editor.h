#pragma once
#include "engine/project.h"
#include <QJsonObject>
#include <QMultiMap>
#include <QWidget>
#include <functional>
class QUndoStack;
class QLineEdit;
class QSpinBox;
class QComboBox;
class QCheckBox;
class QLabel;
class QListWidget;
class QPushButton;
namespace lordly {
class ScenarioWorldEditor : public QWidget {
  public:
    ScenarioWorldEditor(Project *project, QUndoStack *undo, std::function<void()> changed,
                        QWidget *parent = nullptr, const QString &prefix = "world");
    void refresh(int key);
    void selectObject(bool treasure, int row);
    std::function<void(int, int)> editShop;
    std::function<void(int, const QString &)> addTownEvent;
    std::function<void(int, const QString &, int)> openTownEvent;

  protected:
    void showEvent(QShowEvent *event) override;

  private:
    struct TownEventEntry {
        int evRow = -1;
        QString authoredId;
        int entryOffset = -1;
        QString label;
    };
    void showSite();
    void refreshTownEvents();
    void showTreasure();
    void fillItems();
    int siteId() const;
    void editSite(const QString &, const std::function<void(QByteArray &)> &);
    void editTreasure(const QString &, const std::function<void(QByteArray &)> &);
    void setFacility(int bit, bool enabled);
    void setShop(int id);
    void change(const QString &label, const std::function<void(ScenarioWorld &)> &edit);
    Project *project_;
    QUndoStack *undo_;
    std::function<void()> changed_;
    QString prefix_;
    int key_ = -1;
    bool loading_ = false;
    int siteRow_ = -1, treasureRow_ = -1;
    QWidget *siteFields_, *treasureFields_;
    QLineEdit *name_;
    QSpinBox *population_, *morale_, *shop_, *x_, *z_;
    QComboBox *type_, *buildingVisual_ = nullptr, *allegiance_, *table_, *item_;
    QLabel *buildingVisualLabel_ = nullptr;
    QCheckBox *objective_, *takeoverPenalty_;
    QPushButton *editShopButton_ = nullptr;
    QVector<QCheckBox *> facilities_;
    QMap<int, int> rememberedShops_;
    QMap<int, int> rememberedMorale_;
    QLabel *notice_, *siteHelp_, *flag_, *townEventsEmpty_ = nullptr;
    QListWidget *townEventsList_ = nullptr;
    QPushButton *addTownEventButton_ = nullptr;
    int cachedEventsKey_ = -1;
    QJsonObject cachedEventsEdits_;
    QMultiMap<int, TownEventEntry> cachedTownEvents_;
    bool townEventsDirty_ = false;
};
} // namespace lordly
