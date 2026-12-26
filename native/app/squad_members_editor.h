#pragma once
#include "engine/project.h"
#include "engine/squad_members.h"
#include <QWidget>
class QComboBox;
class QSpinBox;
class QTableWidget;
class QLabel;
class QPushButton;
namespace lordly {
class FormationBoard;
class SquadMembersEditor : public QWidget {
    Q_OBJECT
  public:
    SquadMembersEditor(Project *, const QString &prefix, int minimumMembers, int minimumClass,
                       QWidget *parent = nullptr, bool playerFormation = false);
    void setBoardScale(int scale);
    QVector<CustomMember> members() const;
    void setMembers(const QVector<CustomMember> &members);
    void setLevelEditable(int member, bool enabled);
    void setBaseLevel(int baseLevel);
    void setExternalBoard(FormationBoard *board);
    void selectMemberRow(int member);
    QWidget *selectEquipment(const QString &field);
    int selectedMemberRow() const;
    int memberCount() const;
    int cellForMember(int member) const;
    void moveSelectedMemberToCell(int cell);
  signals:
    void edited();
    void validationError(const QString &message);
  private:
    void preview();
    void updateLevelAffixes();
    void equipmentChoices(int member, const std::array<int, 2> &values);
    void moveMember(int member, int cell);
    void changeCount();
    Project *project_;
    int minimumMembers_ = 1;
    int minimumClass_, shownCount_ = 0, baseLevel_ = 0;
    bool loading_ = true;
    QSpinBox *count_;
    QPushButton *addBtn_ = nullptr, *removeBtn_ = nullptr;
    QTableWidget *table_;
    FormationBoard *board_;
    FormationBoard *externalBoard_ = nullptr;
    QLabel *notice_;
    QVector<QComboBox *> classes_, equipment_;
    QVector<QSpinBox *> levels_;
    QVector<int> positions_;
    QVector<QPair<int, QString>> classChoices_;
    std::array<QVector<QPair<int, QString>>, 5> equipChoices_;
    std::array<int, 10> equipExtra_{-1, -1, -1, -1, -1, -1, -1, -1, -1, -1};
};
}
