#pragma once
#include "engine/project.h"
#include <QWidget>
#include <functional>
class QLabel;
class QComboBox;
class QPushButton;
class QSpinBox;
namespace lordly {
class FormationBoard;
class SquadMembersEditor;
class ScenarioSquadPanel : public QWidget {
  public:
    ScenarioSquadPanel(Project *, std::function<void(const Scenarios &, const QString &)>,
                       const QString &prefix, QWidget *parent = nullptr);
    void refresh(int key, int row);
    void editMembers(int member = -1, int equipment = -1);
  private:
    void changeDeployment();
    void moveMember(int from, int to);
    void applyInlineMembers();
    Project *project_;
    std::function<void(const Scenarios &, const QString &)> commit_;
    QString prefix_;
    FormationBoard *board_;
    SquadMembersEditor *inlineMembers_ = nullptr;
    QLabel *summary_, *notice_, *strategyHelp_, *retreatHelp_ = nullptr, *bugfixNote_ = nullptr;
    QComboBox *side_, *strategy_, *retreatPolicy_ = nullptr, *facing_, *healing_, *fruit_, *revival_, *drop_;
    QSpinBox *unity_ = nullptr;
    QPushButton *edit_, *restore_;
    int key_ = -1, row_ = -1;
    bool loading_ = false;
    QVector<QPair<int, QString>> dropChoices_;
};
}
