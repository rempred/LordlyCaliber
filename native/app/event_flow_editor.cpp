#include "app/event_flow_editor.h"
#include "app/event_trigger_board.h"
#include "app/world_arrival_board.h"
#include "app/event_simulator_panel.h"
#include "app/event_tree_dialog.h"
#include "app/scenario_flowchart_model.h"
#include "app/event_flag_links.h"
#include "engine/event_authoring.h"
#include "engine/event_lifter.h"
#include "engine/event_tree.h"
#include "engine/retail_event_gate.h"
#include "engine/scenario_resources.h"
#include <QStackedWidget>
#include <QComboBox>
#include <QCheckBox>
#include <QApplication>
#include <QDialog>
#include <QDialogButtonBox>
#include <QInputDialog>
#include <QCompleter>
#include <QFormLayout>
#include <QGridLayout>
#include <QGroupBox>
#include <QHeaderView>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QPushButton>
#include <QScrollArea>
#include <QScopedValueRollback>
#include <QSignalBlocker>
#include <QStringList>
#include <QSpinBox>
#include <QSplitter>
#include <QTimer>
#include <QTreeWidget>
#include <QMessageBox>
#include <QUndoStack>
#include <QVBoxLayout>
#include <algorithm>
namespace lordly {
namespace {
class EventEdit final:public QUndoCommand {
    Project *project_;QJsonObject before_,after_;
    std::optional<QJsonObject> beforeScenes_,afterScenes_;
    std::optional<QJsonObject> beforeDialogues_,afterDialogues_;
  public:
    EventEdit(Project *p,QJsonObject after,std::optional<QJsonObject> beforeScenes={},std::optional<QJsonObject> afterScenes={},std::optional<QJsonObject> beforeDialogues={},std::optional<QJsonObject> afterDialogues={})
        :QUndoCommand("Edit story event"),project_(p),before_(p->sceneEvents()->json()),after_(std::move(after)),
         beforeScenes_(std::move(beforeScenes)),afterScenes_(std::move(afterScenes)),
         beforeDialogues_(std::move(beforeDialogues)),afterDialogues_(std::move(afterDialogues)){}
    void undo()override{if(beforeDialogues_)project_->setDialogues(*beforeDialogues_);if(beforeScenes_)project_->setScenePrograms(*beforeScenes_);project_->setSceneEvents(before_);}
    void redo()override{if(afterDialogues_)project_->setDialogues(*afterDialogues_);if(afterScenes_)project_->setScenePrograms(*afterScenes_);project_->setSceneEvents(after_);}
};
QLabel *label(const QString &text,QWidget *parent=nullptr){auto result=new QLabel(text,parent);result->setWordWrap(true);return result;}
bool canChangeTrigger(int row,const StoryEvent &event){
    return EventAuthoring::supported(row)&&row!=0&&row!=70&&event.group>=0&&event.group<=5&&event.authoredId.isEmpty();
}
}
EventFlowEditor::EventFlowEditor(Project *p,QUndoStack *undo,std::function<void()> changed,QWidget *parent)
    :QWidget(parent),project_(p),undo_(undo),changed_(std::move(changed)) {
    setObjectName("storyEventsView");auto layout=new QVBoxLayout(this);layout->setContentsMargins(0,0,0,0);
    auto split=new QSplitter;layout->addWidget(split,1);
    auto left=new QWidget;auto leftLayout=new QVBoxLayout(left);leftLayout->setContentsMargins(0,0,0,0);
    triggerFilter_=new QComboBox;triggerFilter_->setObjectName("storyTriggerFilter");triggerFilter_->setAccessibleName("Trigger");leftLayout->addWidget(triggerFilter_);
    sharedRuleBar_=new QWidget;sharedRuleBar_->setObjectName("storySharedPreRules");
    auto sharedLayout=new QHBoxLayout(sharedRuleBar_);sharedLayout->setContentsMargins(2,2,2,2);
    sharedRuleLabel_=label({});sharedLayout->addWidget(sharedRuleLabel_,1);
    sharedRuleButton_=new QPushButton("Shared rule…");sharedRuleButton_->setObjectName("storyOpenSharedPreRule");
    sharedLayout->addWidget(sharedRuleButton_);sharedRuleBar_->hide();leftLayout->addWidget(sharedRuleBar_);
    connect(sharedRuleButton_,&QPushButton::clicked,this,[this]{
        if(row_==65 && returnMissionRow_>=0){
            const int back=returnMissionRow_;returnMissionRow_=-1;
            if(openEventProgram)openEventProgram(back);else setRow(back);
        }else if((row_>=4 && row_<=61) || EventAuthoring::newMissionSlot(row_)){
            returnMissionRow_=row_;
            if(openEventProgram)openEventProgram(65);else setRow(65);
        }
    });
    auto choices=new QPushButton("Player decisions…");choices->setObjectName("storyPlayerDecisions");leftLayout->addWidget(choices);
    choices->hide();connect(choices,&QPushButton::clicked,this,&EventFlowEditor::showDecisions);
    search_=new QLineEdit;search_->setObjectName("storyEventSearch");search_->setPlaceholderText("Find a rule, place or character…");
    list_=new QListWidget;list_->setObjectName("storyEventList");list_->setWordWrap(true);list_->setTextElideMode(Qt::ElideNone);
    auto *compactPage=new QWidget;auto *compactLay=new QVBoxLayout(compactPage);compactLay->setContentsMargins(0,0,0,0);compactLay->setSpacing(4);
    compactLay->addWidget(triggerFilter_);compactLay->addWidget(search_);compactLay->addWidget(list_,1);

    triggerBoard_=new EventTriggerBoard(this);
    worldBoard_=new WorldArrivalBoard(project_,this);

    auto *modeBar=new QHBoxLayout;modeBar->setContentsMargins(0,0,0,0);modeBar->setSpacing(4);
    boardModeBtn_=new QPushButton("Compact list",this);boardModeBtn_->setObjectName("storyToggleBoardList");boardModeBtn_->setCheckable(true);
    modeBar->addWidget(boardModeBtn_);
    simToggleBtn_=new QPushButton("Simulate…",this);simToggleBtn_->setObjectName("storyToggleSimulator");simToggleBtn_->setCheckable(true);
    modeBar->addWidget(simToggleBtn_);
    modeBar->addStretch(1);
    leftLayout->addLayout(modeBar);

    leftStack_=new QStackedWidget(this);
    leftStack_->addWidget(triggerBoard_); // 0: 6-swimlane Trigger Board
    leftStack_->addWidget(worldBoard_);   // 1: World Arrival Priority Stack
    leftStack_->addWidget(compactPage);   // 2: Compact flat list
    leftLayout->addWidget(leftStack_,1);
    split->addWidget(left);

    connect(boardModeBtn_,&QPushButton::toggled,this,[this](bool checked){
        listMode_=checked;
        boardModeBtn_->setText(checked?"Trigger board":"Compact list");
        if(listMode_)leftStack_->setCurrentIndex(2);
        else leftStack_->setCurrentIndex(EventAuthoring::isWorldMapRow(row_)&&worldLocation_>0?1:0);
    });
    connect(triggerBoard_,&EventTriggerBoard::ruleSelected,this,[this](int idx){
        if(idx>=0&&idx<list_->count())list_->setCurrentRow(idx);
    });
    connect(triggerBoard_,&EventTriggerBoard::addRuleRequested,this,[this](int grp){
        QJsonObject draft{{"name","New rule"},{"group",grp},{"nodes",QJsonArray{}}};
        editTree({},{},-1,draft);
    });
    connect(triggerBoard_,&EventTriggerBoard::editRuleRequested,this,[this](int idx){
        if(idx>=0&&idx<events_.size()&&!events_[idx].authoredId.isEmpty())
            editTree(events_[idx].authoredId);
    });
    connect(triggerBoard_,&EventTriggerBoard::convertRuleRequested,this,[this](int idx){
        if(idx>=0&&idx<events_.size())convertRetailRule(events_[idx]);
    });
    connect(triggerBoard_,&EventTriggerBoard::toggleDisabledRequested,this,[this](int idx){
        if(idx>=0&&idx<events_.size())toggleRetailRule(events_[idx]);
    });
    connect(triggerBoard_,&EventTriggerBoard::moveRuleRequested,this,[this](int idx,int delta){
        if(idx>=0&&idx<events_.size())moveCustomRule(events_[idx],delta);
    });
    connect(triggerBoard_,&EventTriggerBoard::testRuleRequested,this,[this](int idx){
        if(idx>=0&&idx<events_.size())
            openSimulatorFor(events_[idx].group,events_[idx].entry,-1);
    });
    connect(triggerBoard_,&EventTriggerBoard::flagClicked,this,[this](int flagId){
        QDialog dlg(this);
        dlg.setWindowTitle(QString("Flag %1 References").arg(flagId));
        dlg.resize(560, 420);
        auto *lay = new QVBoxLayout(&dlg);
        auto *w = eventFlagLinks(project_, row_, flagId, [this, &dlg](int r, int off){
            dlg.accept();
            if(openEventInstruction)openEventInstruction(r,off);
        }, &dlg);
        if(w) lay->addWidget(w, 1);
        auto *bb = new QDialogButtonBox(QDialogButtonBox::Close, &dlg);
        connect(bb, &QDialogButtonBox::rejected, &dlg, &QDialog::reject);
        lay->addWidget(bb);
        dlg.exec();
    });
    connect(triggerBoard_,&EventTriggerBoard::sceneClicked,this,[this](int sel,int off){
        if(editCutscene)editCutscene(sel,row_,off);
    });
    connect(worldBoard_,&WorldArrivalBoard::rulesChanged,this,[this](int loc,const QJsonArray &rules){
        try{
            auto next=*project_->sceneEvents();
            next.setWorldRules(loc,rules);
            undo_->push(new EventEdit(project_,next.json()));
            changed_();
            worldBoard_->setLocation(row_,loc);
        }catch(const std::exception &e){notice_->setText(QString::fromUtf8(e.what()));}
    });
    connect(worldBoard_,&WorldArrivalBoard::openTargetMission,this,[this](int targetRow){
        if(openEventProgram)openEventProgram(targetRow);
    });
    connect(worldBoard_,&WorldArrivalBoard::testLocationRequested,this,[this](int r,int loc){
        openSimulatorFor(-1,-1,loc);
        Q_UNUSED(r);
    });
    auto addRow=new QHBoxLayout;addRow->setContentsMargins(0,0,0,0);addRow->setSpacing(4);
    auto add=new QPushButton("Add rule…");add->setObjectName("storyCreateEvent");add->setEnabled(false);addRow->addWidget(add);connect(add,&QPushButton::clicked,this,[this]{editTree();});
    auto addCutscene=new QPushButton("+ Cutscene rule…");addCutscene->setObjectName("storyQuickCutsceneRule");addCutscene->setEnabled(false);
    addCutscene->setToolTip("Add a rule that plays an existing or newly created cutscene at this trigger.");
    addRow->addWidget(addCutscene);
    connect(addCutscene,&QPushButton::clicked,this,[this]{
        QJsonObject draft;
        int grp=row_==1?0:5;
        if(list_->currentRow()>=0&&list_->currentRow()<events_.size()){
            const auto &sel=events_[list_->currentRow()];
            grp=sel.group;
            if(sel.ruleIndex>=0){
                draft["relativeTo"]=sel.authoredId.isEmpty()?QJsonValue(sel.entry):QJsonValue(sel.authoredId);
                draft["after"]=true;
            }
            draft["target"]=sel.triggerFields.isEmpty()?-1:sel.triggerFields.first().value;
        }
        draft["name"]="New cutscene rule";
        draft["group"]=grp;
        const int selScene=preferredEventSceneSelector(project_,row_,grp);
        draft["nodes"]=QJsonArray{QJsonObject{{"type","scene"},{"scene",selScene}}};
        editTree({},{0},-1,draft);
    });
    leftLayout->addLayout(addRow);
    auto flags=new QPushButton("Flags…");flags->setObjectName("storyFlags");leftLayout->addWidget(flags);connect(flags,&QPushButton::clicked,this,[this]{editFlags();});
    auto *rightSplit=new QSplitter(Qt::Vertical);
    scroll_=new QScrollArea;scroll_->setObjectName("storyEventDetails");scroll_->setWidgetResizable(true);
    rightSplit->addWidget(scroll_);
    simPanel_=new EventSimulatorPanel(project_,this);
    simPanel_->hide();
    rightSplit->addWidget(simPanel_);
    rightSplit->setStretchFactor(0,2);rightSplit->setStretchFactor(1,1);
    split->addWidget(rightSplit);split->setStretchFactor(0,1);split->setStretchFactor(1,1);split->setSizes({460,680});
    connect(simToggleBtn_,&QPushButton::toggled,this,[this](bool checked){
        simPanel_->setVisible(checked);
        if(checked){
            int g=0,e=-1;
            if(list_->currentRow()>=0&&list_->currentRow()<events_.size()){
                g=events_[list_->currentRow()].group;
                e=events_[list_->currentRow()].entry;
            }
            simPanel_->setContext(row_,g,e,worldLocation_);
        }else{
            triggerBoard_->clearSimulation();
        }
    });
    connect(simPanel_,&EventSimulatorPanel::simulationCompleted,this,[this](const EventSimulationResult &res){
        triggerBoard_->applySimulation(res);
        if(EventAuthoring::isWorldMapRow(row_)&&worldLocation_>0)worldBoard_->applySimulation(res);
        if(simulationFinished)simulationFinished(res);
    });
    connect(simPanel_,&EventSimulatorPanel::openSceneRequested,this,[this](int sel,int off){
        if(editCutscene)editCutscene(sel,row_,off);
    });
    notice_=label({});notice_->setObjectName("storyEventNotice");layout->addWidget(notice_);
    connect(search_,&QLineEdit::textChanged,this,[this]{filter();});
    connect(triggerFilter_,&QComboBox::currentIndexChanged,this,[this]{filter();});
    connect(list_,&QListWidget::currentRowChanged,this,[this]{page_=0;focusOffset_=-1;
        revealedEntry_=list_->currentRow()>=0&&list_->currentRow()<events_.size()?events_[list_->currentRow()].entry:-1;
        selectedAuthoredId_=list_->currentRow()>=0&&list_->currentRow()<events_.size()?events_[list_->currentRow()].authoredId:QString{};
        triggerBoard_->selectEventIndex(list_->currentRow());
        if(simPanel_->isVisible()&&list_->currentRow()>=0&&list_->currentRow()<events_.size())
            simPanel_->setContext(row_,events_[list_->currentRow()].group,events_[list_->currentRow()].entry,worldLocation_);
        showEvent();});
}
void EventFlowEditor::openSimulatorFor(int group, int entry, int worldLocation) {
    if(!simToggleBtn_->isChecked())simToggleBtn_->setChecked(true);
    simPanel_->setContext(row_,group,entry,worldLocation>0?worldLocation:worldLocation_);
    simPanel_->runSimulation();
}
void EventFlowEditor::setRow(int row,int entryFilter,int worldLocation) {
    worldLocation_=worldLocation;
    const QString previousTrigger=row==row_?triggerFilter_->currentData().toString():QString{};
    const QSignalBlocker blockTrigger(triggerFilter_);
    triggerFilter_->clear();triggerFilter_->addItem("All triggers");
    const int entry=row_==row&&list_->currentRow()>=0&&list_->currentRow()<events_.size()?events_[list_->currentRow()].entry:-1;
    if(row_!=row||entryFilter_!=entryFilter){focusOffset_=-1;revealedEntry_=-1;if(row_!=row)selectedAuthoredId_.clear();}
    entryFilter_=entryFilter;
    if(row_!=row)page_=0;row_=row;events_.clear();program_.clear();notice_->clear();const QSignalBlocker block(list_);list_->clear();
    findChild<QPushButton *>("storyCreateEvent")->setEnabled(EventAuthoring::supported(row));
    if(auto quickCut=findChild<QPushButton *>("storyQuickCutsceneRule"))quickCut->setEnabled(EventAuthoring::supported(row));
    decisions_.clear();findChild<QPushButton *>("storyPlayerDecisions")->hide();
    try {
        if(row>=0) {
            if(row!=65 && !((row>=4 && row<=61) || EventAuthoring::newMissionSlot(row)))returnMissionRow_=-1;
            program_=project_->sceneEvents()->program(row);
            originalSceneText_=project_->runtimeRom().isVanillaRetail();
            project_->loadCampaignMap();
            project_->loadDialogues();
            project_->loadScenarios();
            EventNameContext nameCtx;
            QByteArray enemyBytes;
            if(project_->scenarios() && project_->hasClassData()){
                enemyBytes = project_->scenarios()->plan(project_->classData()).enemies;
            }else{
                enemyBytes = ScenarioResources::load(project_->rom()).enemyData();
            }
            const auto &classes = project_->records(Table::Classes);
            for(int id=0;id*35+35<=enemyBytes.size();++id){
                const int cid=u8(enemyBytes,id*35);
                const QString cname=(cid>0&&cid<classes.size())?classes[cid].name:QString("Class %1").arg(cid);
                nameCtx.templates.insert(id,QString("%1 (Template %2)").arg(cname).arg(id));
            }
            for(const auto &r:project_->records(Table::Consumables))nameCtx.consumables.insert(r.id,r.name);
            for(const auto &r:project_->records(Table::Items))nameCtx.equipment.insert(r.id,r.name);
            for(const auto &r:classes)nameCtx.characters.insert(r.id,r.name);
            events_=EventFlow::read(project_->rom(),*project_->sceneEvents(),*project_->scenePrograms(),row,originalSceneText_,true,&*project_->campaignMap(),&*project_->dialogues(),&nameCtx);
            if(std::any_of(events_.cbegin(),events_.cend(),[](const auto &e){
                return std::any_of(e.actions.cbegin(),e.actions.cend(),[](const auto &a){return a.answerScene>=0;});})){
                decisions_=EventFlow::playerDecisions(events_,program_,*project_->scenePrograms(),*project_->dialogues(),
                    project_->sceneEvents()->flagEdits()[QString::number(row)].toObject()["gates"].toObject(),row);
                findChild<QPushButton *>("storyPlayerDecisions")->setVisible(!decisions_.isEmpty());
            }
        }
        QMap<QString,int> authoredTargets;
        if(row>=0)for(const auto &v:project_->sceneEvents()->flagEdits()[QString::number(row)].toObject()["trees"].toArray()){
            const auto tree=v.toObject();authoredTargets[tree["id"].toString()]=tree["target"].toInt(-1);
        }
        QMap<int,QMap<int,QString>> targetNames;
        int selected=0;for(int n=0;n<events_.size();++n){const auto &event=events_[n];
            if(triggerFilter_->findData(event.trigger)<0)triggerFilter_->addItem(event.trigger,event.trigger);
            QString title=event.title;
            if(!event.authoredId.isEmpty() && event.group>=1 && event.group<=4){
                if(!targetNames.contains(event.group))targetNames[event.group]=eventTargets(project_,row,event.group);
                const int target=authoredTargets.value(event.authoredId,-1);
                title=targetNames[event.group].value(target,QString::number(target))+" · "+title;
            }
            if(event.simpleVisit && !event.actions.isEmpty())title+="\n"+event.actions.first().title;
            auto item=new QListWidgetItem(list_);item->setData(Qt::UserRole,event.entry);
            item->setData(Qt::UserRole+2,title);
            QString search=title+" "+event.trigger;for(const auto &action:event.actions)search+=" "+action.title+" "+action.detail+" "+storyConditionText(action.condition);
            for(const auto &condition:event.requirements)search+=" "+condition.title+" "+storyConditionText(condition.condition);
            item->setData(Qt::UserRole+1,search);const int preferred=revealedEntry_>=0?revealedEntry_:entryFilter_>=0?entryFilter_:entry;
            if(event.entry==preferred)selected=n;}
        if(!selectedAuthoredId_.isEmpty())for(int n=0;n<events_.size();++n)if(events_[n].authoredId==selectedAuthoredId_){selected=n;revealedEntry_=events_[n].entry;break;}
        const int restore=triggerFilter_->findData(previousTrigger);
        if(restore>0 && entryFilter_<0)triggerFilter_->setCurrentIndex(restore);
        list_->setCurrentRow(events_.isEmpty()?-1:selected);filter();rebuildBoard();showEvent();
    }catch(const std::exception &e){notice_->setText(QString::fromUtf8(e.what()));}
}
void EventFlowEditor::rebuildBoard() {
    if(EventAuthoring::isWorldMapRow(row_)&&worldLocation_>0){
        worldBoard_->setLocation(row_,worldLocation_);
        if(!listMode_)leftStack_->setCurrentIndex(1);
        return;
    }
    if(!listMode_)leftStack_->setCurrentIndex(0);
    QVector<EventRuleCard::Info> cards;
    QMap<QString,QJsonObject> authoredById;
    if(row_>=0){
        for(const auto &v:project_->sceneEvents()->flagEdits()[QString::number(row_)].toObject()["trees"].toArray()){
            const auto t=v.toObject();
            authoredById.insert(t["id"].toString(),t);
        }
    }
    QMap<int,QMap<int,QString>> targetMaps;
    const bool singleGroup=(program_.size()>=2&&u16(program_,0)==2);
    for(int n=0;n<events_.size();++n){
        const auto &ev=events_[n];
        if(entryFilter_>=0&&ev.entry!=entryFilter_&&ev.entry!=revealedEntry_)continue;
        EventRuleCard::Info info;
        info.eventIndex=n;
        info.entry=ev.entry;
        info.group=ev.group;
        info.ruleIndex=ev.ruleIndex;
        info.authoredId=ev.authoredId;
        info.isRetail=ev.authoredId.isEmpty();
        info.disabled=ev.disabled;
        info.title=ev.title;
        if(ev.group>=1&&ev.group<=4){
            if(!targetMaps.contains(ev.group))targetMaps[ev.group]=eventTargets(project_,row_,ev.group);
            int target=-1;
            if(!ev.authoredId.isEmpty())target=authoredById.value(ev.authoredId)["target"].toInt(-1);
            else if(!ev.triggerFields.isEmpty())target=ev.triggerFields.first().value;
            if(target>=0)info.targetLabel=targetMaps[ev.group].value(target,QString("%1 %2").arg(ev.group<=2?"Town":"Squad").arg(target));
        }
        QStringList whenParts,doParts;
        for(const auto &req:ev.requirements)whenParts<<req.title;
        for(const auto &act:ev.actions){
            if(act.kind=="condition")whenParts<<act.title;
            else if(act.kind=="action"||act.kind=="program")doParts<<act.title;
            if(act.scene>=0)info.scenes.append({act.scene,act.requestOffset});
            for(const auto &f:act.fields){
                if(f.kind=="flag"&&f.value>=0&&f.value<768)
                    info.flagsWritten.append({f.value,project_->sceneEvents()->flagName(f.value,row_)});
            }
            for(const auto &f:act.condition.fields){
                if(f.kind=="flag"&&f.value>=0&&f.value<768)
                    info.flagsRead.append({f.value,project_->sceneEvents()->flagName(f.value,row_)});
            }
        }
        if(!ev.authoredId.isEmpty()){
            const auto tree=authoredById.value(ev.authoredId);
            std::function<void(const QJsonArray &)> summarizeNodes=[&](const QJsonArray &nodes){
                for(const auto &nv:nodes){
                    const auto no=nv.toObject();
                    const auto t=no["type"].toString();
                    if(t=="scene"){
                        const int s=no["scene"].toInt(-1);
                        doParts<<QString("Play Scene %1").arg(s);
                        if(s>=0)info.scenes.append({s,-1});
                    }else if(t=="choice"){
                        const int s=no["scene"].toInt(-1);
                        doParts<<QString("Choice Scene %1").arg(s);
                        if(s>=0)info.scenes.append({s,-1});
                    }else if(t=="flag"){
                        const int f=no["flag"].toInt(-1);
                        doParts<<QString("%1 F%2").arg(no["value"].toInt(1)?"Set":"Clear").arg(f);
                        if(f>=0)info.flagsWritten.append({f,project_->sceneEvents()->flagName(f,row_)});
                    }else if(t=="giveItem"){
                        doParts<<QString("Give %1 #%2 x%3").arg(no["inventory"].toString("consumable")).arg(no["item"].toInt()).arg(no["count"].toInt(1));
                    }else if(t=="recruit"){
                        doParts<<QString("Recruit #%1").arg(no["template"].toInt());
                    }else if(t=="if"){
                        const auto co=no["condition"].toObject();
                        if(co["type"]=="flag"){
                            const int f=co["flag"].toInt(-1);
                            whenParts<<QString("F%1=%2").arg(f).arg(co["value"].toInt()?"ON":"OFF");
                            if(f>=0)info.flagsRead.append({f,project_->sceneEvents()->flagName(f,row_)});
                        }else{
                            whenParts<<EventAuthoring::conditions().value(co["type"].toString(),co["type"].toString());
                        }
                        summarizeNodes(no["then"].toArray());
                    }else{
                        doParts<<EventAuthoring::actions().value(t,t);
                    }
                }
            };
            summarizeNodes(tree["nodes"].toArray());
        }
        if(whenParts.size()>3)whenParts=whenParts.mid(0,3)+QStringList{"..."};
        if(doParts.size()>4)doParts=doParts.mid(0,4)+QStringList{"..."};
        info.whenSummary=whenParts.join(" & ");
        info.doSummary=doParts.join(", ");
        if(info.isRetail&&!info.disabled&&EventAuthoring::supported(row_)&&ev.group>=0&&ev.group<=5){
            info.liftable=EventLifter::lift(program_,row_,ev.group,ev.entry).ok;
        }
        cards<<info;
    }
    triggerBoard_->setRules(row_,EventAuthoring::supported(row_),singleGroup,cards);
    triggerBoard_->selectEventIndex(list_->currentRow());
}
void EventFlowEditor::convertRetailRule(const StoryEvent &event){
    if(!canChangeTrigger(row_,event))return;
    try{
        const auto lifted=EventLifter::lift(program_,row_,event.group,event.entry,event.title);
        if(!lifted.ok){
            QMessageBox::information(this,"Convert to Editable Rule",
                QString("This retail rule uses specialized VM logic (%1). Opening Replacement Builder instead.").arg(lifted.reason));
            replaceRetailRule(event);
            return;
        }
        auto next=*project_->sceneEvents();
        auto trigger=next.flagEdits()[QString::number(row_)].toObject()["triggers"].toObject()[QString::number(event.entry)].toObject();
        trigger["disabled"]=true;
        next.setTrigger(row_,event.entry,trigger,*project_->scenePrograms());
        auto trees=next.flagEdits()[QString::number(row_)].toObject()["trees"].toArray();
        QJsonObject tree=lifted.tree;
        QSet<QString> usedIds;
        for(const auto &v:trees)usedIds.insert(v.toObject()["id"].toString());
        QString id=tree["id"].toString();
        for(int suffix=2;usedIds.contains(id);++suffix)id=QString("%1-%2").arg(tree["id"].toString()).arg(suffix);
        tree["id"]=id;
        trees.append(tree);
        next.setTrees(row_,trees,*project_->scenePrograms());
        selectedAuthoredId_=id;
        undo_->push(new EventEdit(project_,next.json()));
        changed_();
        selectAuthoredRule(id);
    }catch(const std::exception &e){notice_->setText(QString::fromUtf8(e.what()));}
}
void EventFlowEditor::moveCustomRule(const StoryEvent &event, int delta){
    if(event.authoredId.isEmpty()||delta==0)return;
    try{
        QVector<const StoryEvent *> lane;
        for(const auto &e:events_)if(e.group==event.group&&!e.disabled)lane<<&e;
        int idx=-1;
        for(int i=0;i<lane.size();++i)if(lane[i]->authoredId==event.authoredId){idx=i;break;}
        const int dst=idx+delta;
        if(idx<0||dst<0||dst>=lane.size())return;
        const auto *anchor=lane[dst];
        auto next=*project_->sceneEvents();
        auto trees=next.flagEdits()[QString::number(row_)].toObject()["trees"].toArray();
        for(int i=0;i<trees.size();++i){
            auto t=trees[i].toObject();
            if(t["id"].toString()!=event.authoredId)continue;
            t["relativeTo"]=anchor->authoredId.isEmpty()?QJsonValue(anchor->entry):QJsonValue(anchor->authoredId);
            t["after"]=(delta>0);
            trees[i]=t;
            break;
        }
        next.setTrees(row_,trees,*project_->scenePrograms());
        selectedAuthoredId_=event.authoredId;
        undo_->push(new EventEdit(project_,next.json()));
        changed_();
        selectAuthoredRule(event.authoredId);
    }catch(const std::exception &e){notice_->setText(QString::fromUtf8(e.what()));}
}
void EventFlowEditor::updateSharedRuleBar(){
    const bool isMission=(row_>=4 && row_<=61) || EventAuthoring::newMissionSlot(row_);
    if(row_==65 && returnMissionRow_>=0){
        sharedRuleLabel_->setText("Shared pre-mission rules (Program 65 · runs before every mission)");
        sharedRuleButton_->setText("Back to mission");
        sharedRuleBar_->setVisible(true);
    }else if(isMission){
        const QString trigger=triggerFilter_->currentData().toString();
        sharedRuleLabel_->setText("Phase 0: Shared defeat rule (Program 65) runs before Mission rules");
        sharedRuleButton_->setText("Shared rule…");
        sharedRuleBar_->setVisible(trigger.isEmpty() || trigger=="Character defeated");
    }else{
        sharedRuleBar_->setVisible(false);
    }
}
void EventFlowEditor::filter(){
    updateSharedRuleBar();
    int first=-1;
    const QString trigger=triggerFilter_->currentData().toString();
    for(int n=0;n<list_->count();++n){
        const auto &event=events_[n];
        auto item=list_->item(n);
        const bool hidden=(entryFilter_>=0 && event.entry!=entryFilter_ && event.entry!=revealedEntry_)
            || (!trigger.isEmpty() && event.trigger!=trigger)
            || !item->data(Qt::UserRole+1).toString().contains(search_->text(),Qt::CaseInsensitive);
        item->setHidden(hidden);
        QString title=item->data(Qt::UserRole+2).toString();
        if(event.disabled)title="[Disabled] "+title;
        else if(event.ruleIndex>=0)title=QString("%1. %2").arg(event.ruleIndex+1).arg(title);
        auto font=item->font();font.setItalic(event.disabled);item->setFont(font);
        item->setText(trigger.isEmpty()?event.trigger+"\n"+title:title);
        if(!hidden && first<0)first=n;
    }
    if(!list_->currentItem()||list_->currentItem()->isHidden())list_->setCurrentRow(first);
}
int EventFlowEditor::selectedOffset()const{return focusOffset_>=0?focusOffset_:list_->currentRow()>=0&&list_->currentRow()<events_.size()?events_[list_->currentRow()].entry:-1;}
QString EventFlowEditor::destination(int offset)const{
    QSet<int> seen;QString fallback;
    while(!seen.contains(offset)){
        seen.insert(offset);const StoryAction *matched=nullptr;
        for(const auto &event:events_){
            if(event.triggerInstructions.contains(offset))return event.title;
            for(const auto &condition:event.requirements)if(condition.instructions.contains(offset))
                return condition.condition.operation.isEmpty()?condition.title:storyConditionText(condition.condition);
            for(const auto &action:event.actions)if(action.instructions.contains(offset)){matched=&action;break;}
            if(matched)break;
            if(event.entry==offset)return event.title;
        }
        if(!matched)break;
        fallback=matched->title;
        // Skip only proven unconditional local jumps. Calls keep their own
        // semantic title; named shared routes retain their helper summary too.
        const int last=matched->instructions.isEmpty()?-1:matched->instructions.last();
        const bool genericRoute=matched->title=="Continue at another step"||matched->title=="Continue in shared event logic";
        if(matched->kind=="route"&&genericRoute&&matched->target>=0&&last>=0&&last<program_.size()&&
            (u8(program_,last)==1||u8(program_,last)==2)&&!seen.contains(matched->target)){
            offset=matched->target;continue;
        }
        return matched->condition.operation.isEmpty()?matched->title:storyConditionText(matched->condition);
    }
    return fallback.isEmpty()?QString("Event step (see raw instructions)"):fallback;
}
void EventFlowEditor::selectOffset(int offset){
    for(int n=0;n<events_.size();++n){const auto &event=events_[n];bool found=event.entry==offset||event.triggerInstructions.contains(offset);
        if(!event.authoredId.isEmpty()&&offset>=event.entry){
            int end=program_.size();for(const auto &other:events_)if(other.entry>event.entry)end=qMin(end,other.entry);
            found|=offset<end;
        }
        int selectedPage=0,anchor=offset;
        for(int a=0;a<event.actions.size();++a)if(event.actions[a].instructions.contains(offset)){found=true;selectedPage=a/40;anchor=event.actions[a].instructions.first();}
        for(const auto &condition:event.requirements)found|=condition.instructions.contains(offset);
        if(!found)continue;const QSignalBlocker block(list_);revealedEntry_=event.entry;selectedAuthoredId_=event.authoredId;focusOffset_=offset;if(triggerFilter_->currentIndex()>0)triggerFilter_->setCurrentIndex(triggerFilter_->findData(event.trigger));search_->clear();filter();list_->setCurrentRow(n);page_=selectedPage;showEvent();
        if(auto widget=scroll_->widget()->findChild<QWidget *>(QString("storyAction_%1").arg(anchor)))scroll_->ensureWidgetVisible(widget);
        return;}
}
void EventFlowEditor::selectAuthoredRule(const QString &id){
    if(id.isEmpty())return;
    for(int n=0;n<events_.size();++n){
        const auto &event=events_[n];
        if(event.authoredId!=id)continue;
        const QSignalBlocker block(list_);
        revealedEntry_=event.entry;
        selectedAuthoredId_=id;
        focusOffset_=event.entry;
        if(triggerFilter_->currentIndex()>0 && triggerFilter_->currentData().toString()!=event.trigger)
            triggerFilter_->setCurrentIndex(0);
        search_->clear();
        filter();
        list_->setCurrentRow(n);
        page_=0;
        showEvent();
        return;
    }
}
void EventFlowEditor::addField(QFormLayout *form,StoryField field){
    if(field.kind=="scenario-site"||field.kind=="scenario-squad"){field.choices=eventTargets(project_,row_,field.kind=="scenario-site"?2:3);field.choices.remove(-1);}
    if(field.key=="comparison"&&field.kind!="named-state"){
        field.kind="named-state";field.choices={{10,"Equals"},{11,"Does not equal"},{12,"Greater than"},{13,"Less than"},{14,"At least"},{15,"At most"}};
    }
    if(field.kind=="identity-class"||field.kind=="equipment"||field.kind=="consumable"){
        const auto table=field.kind=="identity-class"?Table::Classes:field.kind=="equipment"?Table::Items:Table::Consumables;
        field.choices.clear();for(const auto &r:project_->records(table))if(r.id>=field.minimum&&r.id<=field.maximum)field.choices[r.id]=r.name;
    }
    if(field.key=="destination"){
        QMap<int,QString> starts;
        for(const auto &event:events_){
            starts[event.entry]=event.title;
            for(const auto &requirement:event.requirements)if(!requirement.instructions.isEmpty())starts[requirement.instructions.first()]=event.title;
            for(const auto &action:event.actions)if(!action.instructions.isEmpty())starts[action.instructions.first()]=event.title;
        }
        // Normal editing addresses complete semantic steps. The current native
        // target is retained even when it enters the middle of a grouped step.
        for(auto i=field.choices.begin();i!=field.choices.end();){
            if(!starts.contains(i.key()))i=field.choices.erase(i);
            else{i.value()=destination(i.key());++i;}
        }
        if(!starts.contains(field.value))field.choices[field.value]=QString("Inside %1 (existing target)").arg(destination(field.value));
        else if(!field.choices.contains(field.value))field.choices[field.value]=destination(field.value);
        QMap<QString,int> counts;for(const auto &name:field.choices)++counts[name];
        for(auto i=field.choices.begin();i!=field.choices.end();++i)
            if(counts[i.value()]>1&&starts.value(i.key())!=i.value())i.value()+=" · "+starts.value(i.key());
        counts.clear();for(const auto &name:field.choices)++counts[name];
        for(auto i=field.choices.begin();i!=field.choices.end();++i)
            if(counts[i.value()]>1)i.value()+=QString(" [raw offset %1]").arg(i.key());
    }
    const auto object=QString("storyValue_%1_%2").arg(field.offset).arg(field.key.isEmpty()?"state":field.key)+(field.mode==StoryField::SquadState?QString("_bit%1").arg(field.mask):QString{});
    if(field.choices.isEmpty()){
        auto spin=new QSpinBox;spin->setObjectName(object);spin->setRange(field.minimum,field.maximum);spin->setValue(field.value);spin->setKeyboardTracking(false);form->addRow(field.label,spin);
        connect(spin,&QSpinBox::valueChanged,this,[this,field](int value){change(field,value);});
    }else{
        auto combo=new QComboBox;combo->setObjectName(object);combo->setEditable(true);combo->setInsertPolicy(QComboBox::NoInsert);
        combo->setMinimumContentsLength(25);combo->setSizeAdjustPolicy(QComboBox::AdjustToMinimumContentsLengthWithIcon);
        const bool namedOnly=field.kind=="named-state"||field.kind=="dialogue-answer"||field.key=="destination";
        for(auto i=field.choices.begin();i!=field.choices.end();++i)if(i.key()>=field.minimum&&i.key()<=field.maximum)combo->addItem(i.value()+(namedOnly?QString{}:QString(" [%1]").arg(i.key())),i.key());
        if(combo->findData(field.value)<0)combo->addItem(field.key=="destination"?field.choices.value(field.value,destination(field.value)):QString("Existing ID %1").arg(field.value),field.value);
        combo->setCurrentIndex(combo->findData(field.value));combo->lineEdit()->setCursorPosition(0);
        combo->completer()->setFilterMode(Qt::MatchContains);combo->completer()->setCaseSensitivity(Qt::CaseInsensitive);
        form->addRow(field.label,combo);connect(combo,&QComboBox::activated,this,[this,field,combo](int index){change(field,combo->itemData(index).toInt());});
    }
}
void EventFlowEditor::addCondition(QFormLayout *form,const StoryCondition &condition){
    if(condition.operation=="all"||condition.operation=="any"||condition.operation=="not"){
        const auto title=condition.operation=="all"?"ALL OF (AND)":condition.operation=="any"?"ANY OF (OR)":"NOT";
        auto group=new QGroupBox(title);auto nested=new QFormLayout(group);
        group->setSizePolicy(QSizePolicy::Expanding,QSizePolicy::Minimum);
        for(const auto &child:condition.children){
            if(child.operation==condition.operation&&condition.operation!="not")for(const auto &part:child.children)addCondition(nested,part);
            else addCondition(nested,child);
        }
        form->addRow(group);
    }else{
        form->addRow(label(condition.title));
        for(const auto &field:condition.fields){
            addField(form,field);
            if(field.key=="destination"){
                auto open=new QPushButton("Open shared check");open->setObjectName(QString("storyOpenCheck_%1").arg(field.value));form->addRow(open);
                connect(open,&QPushButton::clicked,this,[this,at=field.value]{selectOffset(at);});
            }
        }
        for(const auto &field:condition.fields)if(field.kind=="flag"||field.label=="Flag")
            form->addRow(eventFlagLinks(project_,row_,field.value,[this](int row,int at){if(openEventInstruction)openEventInstruction(row,at);else if(row==row_)selectOffset(at);}));
    }
}
void EventFlowEditor::showEvent(){
    if(auto old=scroll_->takeWidget()){old->hide();old->deleteLater();}
    auto content=new QWidget;auto layout=new QVBoxLayout(content);layout->setSizeConstraint(QLayout::SetMinAndMaxSize);scroll_->setWidget(content);
    if(list_->currentRow()<0||list_->currentRow()>=events_.size()){layout->addWidget(label("Select an event."));layout->addStretch();return;}
    const auto &event=events_[list_->currentRow()];
    auto heading=label(event.simpleVisit?event.trigger+" · "+event.title:event.title);auto font=heading->font();font.setBold(true);font.setPointSize(font.pointSize()+2);heading->setFont(font);layout->addWidget(heading);
    if(event.group==5) {
        auto common=new QGroupBox("Standard scenario closing logic · game-run");
        auto box=new QVBoxLayout(common);
        auto outline=new QTreeWidget;outline->setObjectName("storyMissionEndTree");
        outline->setHeaderHidden(true);outline->setWordWrap(true);outline->setTextElideMode(Qt::ElideNone);outline->setIndentation(16);
        outline->setMinimumHeight(320);outline->setMaximumHeight(420);box->addWidget(outline);
        auto detail=label({});detail->setObjectName("storyMissionEndDetail");box->addWidget(detail);
        const auto graph=missionEndFlow(*project_);QMap<int,QTreeWidgetItem *> first;
        int firstStep=0,lastStep=graph.steps.size();
        std::function<void(int,QTreeWidgetItem *)> show=[&](int at,QTreeWidgetItem *parent) {
            const auto &step=graph.steps[at];const bool again=first.contains(at)||at<firstStep||at>=lastStep;
            auto item=new QTreeWidgetItem(parent,{(again?"Continue → ":step.decision?"IF  ":"")+step.title});
            item->setData(0,Qt::UserRole,at);item->setData(0,Qt::UserRole+1,again);item->setToolTip(0,step.detail);
            if(again)return;first[at]=item;
            for(const auto &edge:graph.edges)if(edge.from==at) {
                auto branch=edge.label.isEmpty()?parent:new QTreeWidgetItem(item,{edge.label=="Yes"?"THEN":edge.label=="No"?"ELSE":edge.label});
                show(edge.to,branch);
            }
        };
        if(graph.sections.isEmpty()){if(!graph.steps.isEmpty())show(0,outline->invisibleRootItem());}
        else for(int part=0;part<graph.sections.size();++part) {
            firstStep=graph.sections[part].second;
            lastStep=part+1<graph.sections.size()?graph.sections[part+1].second:graph.steps.size();
            auto heading=new QTreeWidgetItem(outline,{graph.sections[part].first});
            auto font=heading->font(0);font.setBold(true);heading->setFont(0,font);show(firstStep,heading);
        }
        outline->expandAll();
        connect(outline,&QTreeWidget::currentItemChanged,common,[detail,graph](QTreeWidgetItem *item) {
            if(!item||!item->data(0,Qt::UserRole).isValid()){detail->clear();return;}
            const int at=item->data(0,Qt::UserRole).toInt();detail->setText(graph.steps[at].detail);
        });
        connect(outline,&QTreeWidget::itemDoubleClicked,common,[outline,first](QTreeWidgetItem *item) {
            if(!item||!item->data(0,Qt::UserRole+1).toBool())return;
            auto destination=first.value(item->data(0,Qt::UserRole).toInt());
            if(!destination)return;
            for(auto parent=destination->parent();parent;parent=parent->parent())parent->setExpanded(true);
            outline->setCurrentItem(destination);outline->scrollToItem(destination);
        });
        common->setCheckable(true);common->setChecked(false);
        outline->hide();detail->hide();
        connect(common,&QGroupBox::toggled,outline,&QWidget::setVisible);
        connect(common,&QGroupBox::toggled,detail,&QWidget::setVisible);
        layout->addWidget(common);
    }
    const auto gates=project_->sceneEvents()->flagEdits()[QString::number(row_)].toObject()["gates"].toObject();
    bool gated=false;
    for(auto gate=gates.begin();gate!=gates.end();++gate){
        const int pc=gate.key().toInt();gated|=event.triggerInstructions.contains(pc);
        for(const auto &action:event.requirements+event.actions)gated|=action.instructions.contains(pc);
    }
    if(gated){
        addRetailRuleControls(layout,event);
        // Both views use the same edited graph, including bypassed native guards.
        const auto charts=scenarioChart(*project_,{{"Mission",{row_,event.entry,{}}}});
        const auto graph=std::find_if(charts.cbegin(),charts.cend(),[&](const auto &g){return g.address.offset==event.entry;});
        if(graph!=charts.cend()){
            layout->addWidget(label("WHEN · "+graph->trigger));
            auto outline=new QTreeWidget;outline->setHeaderHidden(true);outline->setObjectName("storyCompactTree");
            outline->setWordWrap(true);layout->addWidget(outline);
            QSet<int> visited;
            std::function<void(int,QTreeWidgetItem *)> show=[&](int step,QTreeWidgetItem *parent){
                if(step<0||step>=graph->steps.size())return;
                const auto &s=graph->steps[step];auto item=new QTreeWidgetItem(parent,{(visited.contains(step)?"Continue → ":s.decision?"IF ":"")+s.title});
                item->setData(0,Qt::UserRole,step);if(visited.contains(step))return;visited.insert(step);
                for(const auto &edge:graph->edges)if(edge.from==step){
                    auto branch=edge.label.isEmpty()?parent:new QTreeWidgetItem(item,{edge.label=="Yes"?"THEN":edge.label=="No"?"ELSE":edge.label});
                    show(edge.to,branch);
                }
            };
            if(!graph->steps.isEmpty())show(0,outline->invisibleRootItem());
            outline->expandAll();outline->setMinimumHeight(200);
            auto details=new QWidget;auto form=new QFormLayout(details);layout->addWidget(details);
            const auto native=EventFlow::read(project_->rom(),*project_->sceneEvents(),*project_->scenePrograms(),row_,originalSceneText_,false,&*project_->campaignMap(),&*project_->dialogues());
            auto inspect=[this,form,graph=*graph,native,group=event.group](QTreeWidgetItem *item){
                while(form->rowCount())form->removeRow(0);
                if(!item||!item->data(0,Qt::UserRole).isValid())return;
                const auto &step=graph.steps[item->data(0,Qt::UserRole).toInt()];const auto address=step.address;
                if(address.gateControl){
                    const auto old=project_->sceneEvents()->flagEdits()[QString::number(row_)].toObject()["gates"].toObject()[QString::number(address.gate)].toObject();
                    auto edit=new QPushButton(old["mode"]=="keep"?"Restore condition":"Edit condition…");form->addRow(edit);
                    connect(edit,&QPushButton::clicked,this,[this,address,old,group]{
                        try{
                            auto next=*project_->sceneEvents();QJsonObject gate,flags;
                            auto translate=[&](QJsonObject value){if(address.gateReversed)for(const QString key:{"yes","no"}){if(value[key]=="yes")value[key]="no";else if(value[key]=="no")value[key]="yes";}return value;};
                            if(old["mode"]=="if"){auto result=editRetailCondition(project_,row_,group,translate(old),this,&flags);if(!result)return;gate=translate(*result);next.apply(flags,*project_->scenePrograms());}
                            next.setRetailGate(row_,address.gate,gate,*project_->scenePrograms());undo_->push(new EventEdit(project_,next.json()));changed_();
                        }catch(const std::exception &e){notice_->setText(QString::fromUtf8(e.what()));}
                    });
                }else for(const auto &e:native){
                    if(e.triggerInstructions.contains(address.offset)){for(const auto &f:e.triggerFields)addField(form,f);break;}
                    bool found=false;
                    for(const auto &a:e.requirements+e.actions)if(a.instructions.contains(address.offset)){
                        if(!a.condition.operation.isEmpty())addCondition(form,a.condition);
                        for(const auto &f:a.fields)addField(form,f);
                        if(a.scene>=0&&editCutscene){auto edit=new QPushButton("Edit cutscene…");form->addRow(edit);connect(edit,&QPushButton::clicked,this,[this,id=a.scene,at=a.requestOffset]{editCutscene(id,row_,at);});}
                        found=true;break;
                    }if(found)break;
                }
                for(const auto &flag:step.flags)form->addRow(eventFlagLinks(project_,row_,flag.id,[this](int row,int at){if(openEventInstruction)openEventInstruction(row,at);}));
            };
            connect(outline,&QTreeWidget::currentItemChanged,details,inspect);
            outline->setCurrentItem(outline->topLevelItem(0));layout->addStretch();return;
        }
    }
    auto when=new QGroupBox("Trigger");auto triggerForm=new QFormLayout(when);
    triggerForm->addRow(label(event.disabled?event.trigger+" · Disabled (skipped during gameplay)"
        :event.ruleIndex<0?event.trigger:QString("%1 · Rule %2 of %3").arg(event.trigger).arg(event.ruleIndex+1)
        .arg(std::count_if(events_.cbegin(),events_.cend(),[&](const auto &other){return other.group==event.group && other.ruleIndex>=0;}))));
    if(event.group==4 && ((row_>=4 && row_<=61) || EventAuthoring::newMissionSlot(row_)))
        triggerForm->addRow(label("Runs after shared Program 65 (Magnus or Deneb defeat reaction)."));
    if(!event.authoredId.isEmpty()){
        const auto trees=project_->sceneEvents()->flagEdits()[QString::number(row_)].toObject()["trees"].toArray();QJsonObject tree;
        for(const auto &v:trees)if(v.toObject()["id"]==event.authoredId)tree=v.toObject();
        if(event.group>=1&&event.group<=4)triggerForm->addRow(label(eventTargets(project_,row_,event.group).value(tree["target"].toInt(-1),QString("Target ID %1").arg(tree["target"].toInt(-1)))));layout->addWidget(when);
        auto controls=new QHBoxLayout;auto edit=new QPushButton("Edit rule…"),copy=new QPushButton("Duplicate rule…"),remove=new QPushButton("Delete rule");controls->addWidget(edit);controls->addWidget(copy);controls->addWidget(remove);layout->addLayout(controls);
        connect(edit,&QPushButton::clicked,this,[this,id=event.authoredId]{editTree(id);});
        connect(copy,&QPushButton::clicked,this,[this,tree]{try{auto draft=tree;draft.remove("id");draft["name"]=tree["name"].toString()+" copy";QJsonObject flags;
            if(auto result=editEventTree(project_,row_,draft,this,&flags)){auto events=*project_->sceneEvents();events.apply(flags,*project_->scenePrograms());auto trees=events.flagEdits()[QString::number(row_)].toObject()["trees"].toArray();trees<<*result;events.setTrees(row_,trees,*project_->scenePrograms());selectedAuthoredId_=(*result)["id"].toString();search_->clear();undo_->push(new EventEdit(project_,events.json()));changed_();}}catch(const std::exception &e){notice_->setText(QString::fromUtf8(e.what()));}});
        connect(remove,&QPushButton::clicked,this,[this,id=event.authoredId]{try{auto events=*project_->sceneEvents();auto trees=events.flagEdits()[QString::number(row_)].toObject()["trees"].toArray();for(int i=0;i<trees.size();++i)if(trees[i].toObject()["id"]==id){trees.removeAt(i);break;}events.setTrees(row_,trees,*project_->scenePrograms());undo_->push(new EventEdit(project_,events.json()));changed_();}catch(const std::exception &e){notice_->setText(QString::fromUtf8(e.what()));}});
        auto preview=new QTreeWidget;preview->setObjectName("storyAuthoredTree");preview->setColumnCount(2);preview->setHeaderHidden(true);preview->setWordWrap(true);layout->addWidget(preview);
        preview->header()->setSectionResizeMode(0,QHeaderView::Stretch);preview->header()->setSectionResizeMode(1,QHeaderView::ResizeToContents);
        std::function<void(QTreeWidgetItem *,const QJsonObject &)> showCondition=[&](QTreeWidgetItem *parent,const QJsonObject &condition){
            const auto type=condition["type"].toString();auto item=new QTreeWidgetItem(parent,{type=="all"?"ALL OF (AND)":type=="any"?"ANY OF (OR)":type=="not"?"NOT":eventConditionSummary(condition,row_,&*project_->sceneEvents())});
            if(type=="all"||type=="any")for(const auto &v:condition["conditions"].toArray())showCondition(item,v.toObject());
            else if(type=="not")showCondition(item,condition["condition"].toObject());
            else if(type=="flag")preview->setItemWidget(item,1,eventFlagLinks(project_,row_,condition["flag"].toInt(),[this](int row,int at){if(openEventInstruction)openEventInstruction(row,at);else if(row==row_)selectOffset(at);}));
        };
        const auto sceneRequests = EventAuthoring::sceneRequests(tree);
        std::function<void(QTreeWidgetItem *,QJsonArray,QVector<int>)> show=[&](QTreeWidgetItem *parent,QJsonArray nodes,QVector<int> path){
            bool reachable=true;
            QJsonObject previous;
            for(int index=0;index<nodes.size();++index) {
                const auto n=nodes[index].toObject();
                const auto stepPath = path + QVector<int>{index};
                const auto title=eventTreeSummary(n,row_,&*project_->sceneEvents(),project_);
                auto item=new QTreeWidgetItem(parent,{reachable?title:"Unreachable · "+title});
                if(!reachable)continue;
                if(n["type"]=="if"){
                    showCondition(item,n["condition"].toObject());
                    const auto labels=eventAnswerBranches(*project_,previous,n["condition"].toObject());
                    show(new QTreeWidgetItem(item,{labels.value(0,"THEN")}),n["then"].toArray(),stepPath + QVector<int>{1});
                    show(new QTreeWidgetItem(item,{labels.value(1,"ELSE")}),n["else"].toArray(),stepPath + QVector<int>{2});
                }else if(n["type"]=="scene" && editCutscene && sceneRequests.contains(stepPath)){
                    const int request = event.entry + sceneRequests.value(stepPath);
                    auto open = new QPushButton("Edit cutscene…");
                    preview->setItemWidget(item,1,open);
                    connect(open,&QPushButton::clicked,this,[this,selector=n["scene"].toInt(),request]{editCutscene(selector,row_,request);});
                }else if(n["type"]=="flag"){
                    preview->setItemWidget(item,1,eventFlagLinks(project_,row_,n["flag"].toInt(),[this](int row,int at){if(openEventInstruction)openEventInstruction(row,at);}));
                }
                reachable=EventAuthoring::fallsThrough({n});
                previous=n;
            }
        };
        show(preview->invisibleRootItem(),tree["nodes"].toArray(),{});preview->expandAll();
        if(EventAuthoring::fallsThrough(tree["nodes"].toArray()))layout->addWidget(label("When the steps finish, try the next rule for this trigger."));
        connect(preview,&QTreeWidget::itemDoubleClicked,this,[this,preview,id=event.authoredId](QTreeWidgetItem *item){
            QVector<int> path;
            while(item){auto parent=item->parent();path.prepend(parent?parent->indexOfChild(item):preview->indexOfTopLevelItem(item));item=parent;}
            editTree(id,path);
        });
        layout->addStretch();return;
    }
    if(canChangeTrigger(row_,event)){auto change=new QPushButton("Change WHEN…");change->setObjectName("storyChangeWhen");triggerForm->addRow(change);connect(change,&QPushButton::clicked,this,[this]{editWhen();});}
    for(const auto &f:event.triggerFields)addField(triggerForm,f);
    when->setSizePolicy(QSizePolicy::Expanding,QSizePolicy::Minimum);layout->addWidget(when);
    addRetailRuleControls(layout,event);
    if(event.simpleVisit)layout->addWidget(label("After the cutscene, return to gameplay."));
    auto outline=new QTreeWidget;outline->setObjectName("storyCompactTree");outline->setHeaderHidden(true);
    outline->setWordWrap(true);outline->setTextElideMode(Qt::ElideNone);outline->setIndentation(16);layout->addWidget(outline);
    auto details=new QWidget;auto detailLayout=new QVBoxLayout(details);detailLayout->setContentsMargins(0,0,0,0);layout->addWidget(details);
    struct Step {StoryAction action;StoryCondition predicate;int offset;bool reference=false;};
    QVector<Step> steps;
    QTreeWidgetItem *selected=nullptr;
    auto add=[&](QTreeWidgetItem *parent,QString text,Step step){
        auto item=new QTreeWidgetItem(parent,{text});item->setData(0,Qt::UserRole,steps.size());
        if(!selected||step.action.instructions.contains(focusOffset_))selected=item;
        steps<<std::move(step);return item;
    };
    auto root=outline->invisibleRootItem();
    auto bodyRoot=root;
    for(const auto &a:event.requirements)
    {
        auto predicate=add(bodyRoot,"IF  "+storyConditionText(a.condition),{a,a.condition,a.instructions.first()});
        bodyRoot=new QTreeWidgetItem(predicate,{"THEN"});bodyRoot->setFlags(bodyRoot->flags()&~Qt::ItemIsSelectable);
        auto skip=new QTreeWidgetItem(predicate,{"ELSE  Skip this event"});skip->setFlags(skip->flags()&~Qt::ItemIsSelectable);
    }
    auto tree=storyTree(event,program_);
    auto containsFocus=[&](auto &&self,const QVector<StoryTreeNode> &nodes)->bool{
        for(const auto &n:nodes)if(n.kind!=StoryTreeNode::Reference&&
            (event.actions[n.action].instructions.contains(focusOffset_)||self(self,n.thenBranch)||self(self,n.elseBranch)))return true;
        return false;
    };
    if(focusOffset_>=0&&!containsFocus(containsFocus,tree.nodes)){
        for(int i=0;i<event.actions.size();++i)if(event.actions[i].instructions.contains(focusOffset_)){
            tree=storyTree(event,program_,focusOffset_);
            if(!containsFocus(containsFocus,tree.nodes)){
                StoryTreeNode omitted;omitted.action=i;omitted.offset=event.actions[i].instructions.first();tree.nodes.prepend(omitted);
            }
            break;
        }
    }
    std::function<void(QTreeWidgetItem *,const QVector<StoryTreeNode>&)> render;
    render=[&](QTreeWidgetItem *parent,const QVector<StoryTreeNode>&nodes){
        for(const auto &n:nodes){
            if(n.kind==StoryTreeNode::Reference){
                add(parent,n.referenceLabel+" → "+destination(n.offset),{{},{},n.offset,true});continue;
            }
            const auto &a=event.actions[n.action];const bool decision=n.kind==StoryTreeNode::Decision;
            auto condition=decision?n.condition:a.condition;
            auto item=add(parent,(decision||a.kind=="requirement"?"IF  ":"")+ (condition.operation.isEmpty()?a.title:storyConditionText(condition)),{a,condition,n.offset});
            if(decision){
                for(auto branch:{qMakePair(QString("THEN"),&n.thenBranch),qMakePair(QString("ELSE"),&n.elseBranch)}){
                    if(branch.second->isEmpty())continue;
                    auto group=new QTreeWidgetItem(item,{branch.first});group->setFlags(group->flags()&~Qt::ItemIsSelectable);render(group,*branch.second);
                }
            }
        }
    };
    render(bodyRoot,tree.nodes);outline->expandAll();outline->setVisible(!steps.isEmpty());outline->setFixedHeight(qBound(65,static_cast<int>(steps.size()+2*event.requirements.size())*27+12,300));
    auto inspect=[this,steps,detailLayout,details,group=event.group,authoredId=event.authoredId](QTreeWidgetItem *item){
        while(auto cell=detailLayout->takeAt(0)){if(auto w=cell->widget()){w->hide();w->deleteLater();}delete cell;}
        if(!item||!item->data(0,Qt::UserRole).isValid())return;
        const auto &step=steps[item->data(0,Qt::UserRole).toInt()];const auto &a=step.action;
        auto box=new QWidget(details);box->setObjectName(QString("storyAction_%1").arg(step.offset));
        detailLayout->addWidget(box);auto form=new QFormLayout(box);form->setContentsMargins(0,2,0,2);
        if(step.reference){auto open=new QPushButton("Open linked step");form->addRow(open);
            connect(open,&QPushButton::clicked,this,[this,at=step.offset]{selectOffset(at);});return;}
        if(!step.predicate.operation.isEmpty())addCondition(form,step.predicate);
        for(const auto &f:a.fields){addField(form,f);
            if(f.kind=="flag"||f.label=="Flag")form->addRow(eventFlagLinks(project_,row_,f.value,[this](int row,int at){if(openEventInstruction)openEventInstruction(row,at);else if(row==row_)selectOffset(at);}));
        }
        if(!a.detail.isEmpty())form->addRow(label(a.detail));
        QVector<QPushButton *> controlButtons;
        const auto retailBytes=row_>=4 && !EventAuthoring::newMissionSlot(row_)?SceneEvents::retailRow(project_->rom(),row_):QByteArray{};
        for(int pc:a.instructions){
            const auto gate=project_->sceneEvents()->flagEdits()[QString::number(row_)].toObject()["gates"].toObject()[QString::number(pc)].toObject();
            if(!gate.isEmpty()){
                if(gate["mode"]=="if"){
                    auto edit=new QPushButton("Edit condition…");edit->setObjectName("storyEditRetailCondition");controlButtons<<edit;
                    connect(edit,&QPushButton::clicked,this,[this,pc,gate,group]{
                        try{
                            auto next=*project_->sceneEvents();QJsonObject flags;
                            auto result=editRetailCondition(project_,row_,group,gate,this,&flags);if(!result)return;
                            next.apply(flags,*project_->scenePrograms());
                            next.setRetailGate(row_,pc,*result,*project_->scenePrograms());undo_->push(new EventEdit(project_,next.json()));changed_();
                        }catch(const std::exception &e){notice_->setText(QString::fromUtf8(e.what()));}
                    });
                }
                auto restore=new QPushButton("Restore original condition");restore->setObjectName("storyRestoreRetailCondition");controlButtons<<restore;
                connect(restore,&QPushButton::clicked,this,[this,pc]{
                    try{
                        auto next=*project_->sceneEvents();
                        next.setRetailGate(row_,pc,{},*project_->scenePrograms());undo_->push(new EventEdit(project_,next.json()));changed_();
                    }catch(const std::exception &e){notice_->setText(QString::fromUtf8(e.what()));}
                });
            }else if(!retailBytes.isEmpty() && RetailEventGate::supports(retailBytes,row_,pc)){
                auto addCond=new QPushButton("Add / override condition…");addCond->setObjectName("storyAddRetailCondition");controlButtons<<addCond;
                connect(addCond,&QPushButton::clicked,this,[this,pc,group]{
                    try{
                        auto next=*project_->sceneEvents();QJsonObject flags;
                        auto result=editRetailCondition(project_,row_,group,{},this,&flags);if(!result)return;
                        next.apply(flags,*project_->scenePrograms());
                        next.setRetailGate(row_,pc,*result,*project_->scenePrograms());undo_->push(new EventEdit(project_,next.json()));changed_();
                    }catch(const std::exception &e){notice_->setText(QString::fromUtf8(e.what()));}
                });
                auto bypass=new QPushButton("Keep one branch…");bypass->setObjectName("storyBypassRetailCondition");controlButtons<<bypass;
                connect(bypass,&QPushButton::clicked,this,[this,pc]{
                    QMessageBox dialog(QMessageBox::Question,"Bypass condition","Which branch should always run?",QMessageBox::Cancel,this);
                    auto yes=dialog.addButton("Keep Yes",QMessageBox::ActionRole),no=dialog.addButton("Keep No",QMessageBox::ActionRole);
                    dialog.exec();if(dialog.clickedButton()!=yes&&dialog.clickedButton()!=no)return;
                    try{
                        auto next=*project_->sceneEvents();
                        next.setRetailGate(row_,pc,{{"mode","keep"},{"outcome",dialog.clickedButton()==yes?"yes":"no"}},*project_->scenePrograms());
                        undo_->push(new EventEdit(project_,next.json()));changed_();
                    }catch(const std::exception &e){notice_->setText(QString::fromUtf8(e.what()));}
                });
            }
        }
        if(a.answerScene>=0 && !decisions_.isEmpty()){
            auto decide=new QPushButton("Swap / inspect answers…");decide->setObjectName("storyInspectDecision");controlButtons<<decide;
            connect(decide,&QPushButton::clicked,this,&EventFlowEditor::showDecisions);
        }
        if(a.kind=="program"&&!a.fields.isEmpty()&&openEventProgram){auto open=new QPushButton("Open related events");open->setObjectName(QString("storyOpenProgram_%1").arg(a.fields.first().offset));controlButtons<<open;
            connect(open,&QPushButton::clicked,this,[this,row=a.fields.first().value]{openEventProgram(row);});}
        if(a.scene>=0&&(editCutscene||editCutsceneWithRule)){auto open=new QPushButton("Edit cutscene…");open->setObjectName("storyEditCutscene");controlButtons<<open;connect(open,&QPushButton::clicked,this,[this,id=a.scene,at=a.requestOffset,authoredId]{if(editCutsceneWithRule)editCutsceneWithRule(id,row_,at,authoredId);else if(editCutscene)editCutscene(id,row_,at);});}
        if(a.target>=0&&step.predicate.operation.isEmpty()){
            auto link=[&](QString prefix,int at){auto open=new QPushButton(prefix+destination(at));controlButtons<<open;connect(open,&QPushButton::clicked,this,[this,at]{selectOffset(at);});};
            link(a.otherwise>=0?"Yes → ":"Go to → ",a.target);if(a.otherwise>=0)link("No → ",a.otherwise);
        }
        if(a.advanced||!a.detail.isEmpty()){auto raw=new QPushButton("Raw instructions…");controlButtons<<raw;
            connect(raw,&QPushButton::clicked,this,[this,at=step.offset]{if(rawInstructions)rawInstructions(at);});}
        if(!controlButtons.isEmpty()){
            auto controlsGrid=new QGridLayout;
            controlsGrid->setContentsMargins(0,0,0,0);
            controlsGrid->setHorizontalSpacing(6);
            controlsGrid->setVerticalSpacing(4);
            for(int bi=0;bi<controlButtons.size();++bi)
                controlsGrid->addWidget(controlButtons[bi],bi/3,bi%3);
            form->addRow(controlsGrid);
        }
    };
    outline->setCurrentItem(selected);if(selected)outline->scrollToItem(selected);inspect(selected);
    connect(outline,&QTreeWidget::currentItemChanged,details,[this,inspect,steps](QTreeWidgetItem *item){
        if(item&&item->data(0,Qt::UserRole).isValid())focusOffset_=steps[item->data(0,Qt::UserRole).toInt()].offset;
        inspect(item);
    });
    connect(outline,&QTreeWidget::itemActivated,details,[this,steps](QTreeWidgetItem *item){
        if(!item->data(0,Qt::UserRole).isValid())return;
        const auto &s=steps[item->data(0,Qt::UserRole).toInt()];if(s.reference)selectOffset(s.offset);
    });
    if(focusOffset_>=0&&focusOffset_!=event.entry){auto back=new QPushButton("Back to event start");layout->addWidget(back);
        connect(back,&QPushButton::clicked,this,[this]{focusOffset_=-1;showEvent();});}
    if(!tree.otherEntries.isEmpty()){
        auto other=new QHBoxLayout;auto choices=new QComboBox;choices->setObjectName("storyOtherPaths");
        choices->setMinimumContentsLength(25);choices->setSizeAdjustPolicy(QComboBox::AdjustToMinimumContentsLengthWithIcon);
        for(int at:tree.otherEntries)choices->addItem(destination(at),at);
        auto open=new QPushButton("Open path");other->addWidget(new QLabel("Other event paths"));other->addWidget(choices,1);other->addWidget(open);
        connect(open,&QPushButton::clicked,this,[this,choices]{selectOffset(choices->currentData().toInt());});layout->addLayout(other);
    }
    auto raw=new QPushButton("View this event’s raw instructions");layout->addWidget(raw);connect(raw,&QPushButton::clicked,this,[this,at=event.entry]{if(rawInstructions)rawInstructions(at);});layout->addStretch();
}
void EventFlowEditor::change(StoryField field,int value){
    if(chartDraft_){
        try{EventFlow::set(*chartDraft_,*project_->scenePrograms(),row_,field,value);}
        catch(const std::exception &e){QMessageBox::warning(QApplication::activeModalWidget(),"Edit event step",QString::fromUtf8(e.what()));}
        return;
    }
    const int row=row_;QTimer::singleShot(0,this,[this,row,field,value]{
        try{auto next=*project_->sceneEvents();EventFlow::set(next,*project_->scenePrograms(),row,field,value);
            if(next.json()!=project_->sceneEvents()->json())undo_->push(new EventEdit(project_,next.json()));
            changed_();
        }catch(const std::exception &e){notice_->setText(QString::fromUtf8(e.what()));}
    });
}
void EventFlowEditor::showDecisions(){
    if(decisions_.isEmpty())return;
    QDialog dialog(this);dialog.setWindowTitle("Player decisions");dialog.resize(900,650);
    auto layout=new QVBoxLayout(&dialog);auto form=new QFormLayout;layout->addLayout(form);
    auto question=new QComboBox;question->setObjectName("decisionQuestion");form->addRow("Question",question);
    auto variant=new QComboBox;variant->setObjectName("decisionVersion");form->addRow("Scene / rule",variant);
    QMap<QString,QVector<int>> groups;
    QString initialGroup;int initial=-1;
    const int entry=list_->currentItem()?list_->currentItem()->data(Qt::UserRole).toInt():-1;
    for(int i=0;i<decisions_.size();++i){
        const auto &d=decisions_[i];
        const auto key=QString("%1/%2/%3").arg(d.group).arg(d.archive).arg(d.dialogue);
        if(!groups.contains(key))question->addItem(d.answers[0].text+" / "+d.answers[1].text,key);
        groups[key]<<i;
        if(d.entry==entry){initial=i;initialGroup=key;}
    }
    auto scope=new QComboBox;scope->setObjectName("decisionScope");form->addRow("Apply edit to",scope);
    auto swap=new QCheckBox("Swap the outcomes of these answers");swap->setObjectName("decisionSwap");layout->addWidget(swap);
    auto common=label({});common->setTextFormat(Qt::PlainText);common->setObjectName("decisionCommonEffects");layout->addWidget(common);
    auto scroll=new QScrollArea;scroll->setWidgetResizable(true);layout->addWidget(scroll,1);
    auto body=new QWidget;auto columns=new QHBoxLayout(body);scroll->setWidget(body);
    std::array<QGroupBox *,2> cards;
    std::array<QLabel *,2> descriptions;
    std::array<QPushButton *,2> inspectButtons;
    int inspect=-1;bool create=false,play=false;
    for(int i=0;i<2;++i){
        cards[i]=new QGroupBox;auto col=new QVBoxLayout(cards[i]);descriptions[i]=label({});
        descriptions[i]->setTextFormat(Qt::PlainText);descriptions[i]->setTextInteractionFlags(Qt::TextSelectableByMouse);
        descriptions[i]->setObjectName(QString("decisionEffects%1").arg(i));
        col->addWidget(descriptions[i]);col->addStretch();
        auto steps=new QPushButton("Edit outcome steps…");col->addWidget(steps);
        inspectButtons[i]=steps;
        connect(swap,&QCheckBox::toggled,steps,&QPushButton::setDisabled);
        connect(steps,&QPushButton::clicked,&dialog,[&,i]{
            inspect=decisions_[variant->currentData().toInt()].answers[i].destination;dialog.reject();});
        columns->addWidget(cards[i],1);
    }
    auto buttons=new QDialogButtonBox(QDialogButtonBox::Save|QDialogButtonBox::Cancel);layout->addWidget(buttons);
    auto save=buttons->button(QDialogButtonBox::Save);save->setEnabled(false);
    auto playQuestion=buttons->addButton("Preview decision…",QDialogButtonBox::ActionRole);
    playQuestion->setObjectName("previewStoryDecision");playQuestion->setVisible(bool(editCutscene));
    connect(swap,&QCheckBox::toggled,playQuestion,&QPushButton::setDisabled);
    connect(playQuestion,&QPushButton::clicked,&dialog,[&]{play=true;dialog.reject();});
    auto newRule=buttons->addButton("Create rule using this question…",QDialogButtonBox::ActionRole);
    newRule->setObjectName("createDecisionRule");
    newRule->setVisible(EventAuthoring::supported(row_));
    connect(swap,&QCheckBox::toggled,newRule,&QPushButton::setDisabled);
    connect(newRule,&QPushButton::clicked,&dialog,[&]{create=true;dialog.reject();});
    auto preview=[&]{
        if(variant->currentIndex()<0)return;
        const auto &d=decisions_[variant->currentData().toInt()];
        const auto members=groups.value(question->currentData().toString());
        const bool editable=!d.keptOutcome && !d.addedCondition && (!scope->currentData().toBool() ||
            std::none_of(members.cbegin(),members.cend(),[&](int i){return decisions_[i].keptOutcome || decisions_[i].addedCondition;}));
        swap->setEnabled(editable);
        if(!editable)swap->setChecked(false);
        QStringList details=d.commonEffects;
        if(d.keptOutcome)details.prepend("Both answers use the retained branch. Restore the condition in Logic to separate them.");
        else if(d.addedCondition)details.prepend("An added condition controls these outcomes.");
        else if(!editable)details.prepend("Another use has an edited condition. Select this use only to swap its outcomes.");
        common->setVisible(!details.isEmpty());
        common->setText(details.join("\n"));
        for(int i=0;i<2;++i){
            cards[i]->setTitle(d.answers[i].text);
            inspectButtons[i]->setText(d.addedCondition?"Edit condition…":"Edit outcome steps…");
            const auto &effects=d.answers[swap->isChecked()?1-i:i].effects;
            descriptions[i]->setText(effects.join("\n\n"));
        }
    };
    auto selectQuestion=[&]{
        const auto members=groups.value(question->currentData().toString());
        const QSignalBlocker block(variant);variant->clear();scope->clear();swap->setChecked(false);
        QMap<QString,int> nameCounts;
        for(int i:members)++nameCounts[decisions_[i].scene];
        for(int i:members){
            const auto &d=decisions_[i];
            QString name=d.scene;
            if(name.isEmpty() || nameCounts.value(name)>1){
                const auto event=std::find_if(events_.cbegin(),events_.cend(),[&](const auto &e){return e.entry==d.entry;});
                const auto rule=event!=events_.cend() && event->ruleIndex>=0?QString("Rule %1").arg(event->ruleIndex+1):QString("Rule at %1").arg(d.entry);
                name=name.isEmpty()?rule:rule+" · "+name;
            }
            variant->addItem(name,i);
        }
        scope->addItem("This use only",false);
        if(members.size()>1)scope->addItem(QString("All %1 uses of this question in this trigger").arg(members.size()),true);
        if(members.contains(initial))variant->setCurrentIndex(variant->findData(initial));
        preview();
    };
    connect(question,&QComboBox::currentIndexChanged,&dialog,selectQuestion);
    connect(variant,&QComboBox::currentIndexChanged,&dialog,preview);
    connect(scope,&QComboBox::currentIndexChanged,&dialog,preview);
    connect(swap,&QCheckBox::toggled,save,&QPushButton::setEnabled);
    connect(swap,&QCheckBox::toggled,&dialog,preview);
    connect(buttons,&QDialogButtonBox::accepted,&dialog,&QDialog::accept);
    connect(buttons,&QDialogButtonBox::rejected,&dialog,&QDialog::reject);
    if(!initialGroup.isEmpty())question->setCurrentIndex(question->findData(initialGroup));
    selectQuestion();
    if(dialog.exec()!=QDialog::Accepted){
        if(play && editCutscene){
            const auto d=decisions_[variant->currentData().toInt()];
            editCutscene(d.selector,row_,d.questionOffset);return;
        }
        if(inspect>=0)selectOffset(inspect);
        if(create){
            const auto &d=decisions_[variant->currentData().toInt()];
            QJsonObject draft{{"name","New player decision"},{"group",d.group},{"relativeTo",d.entry},
                {"nodes",eventQuestionSteps(d.selector,d.answers[0].value)}};
            for(const auto &e:events_)if(e.entry==d.entry && e.group>=1 && e.group<=4 && !e.triggerFields.isEmpty())draft["target"]=e.triggerFields.first().value;
            editTree({}, {},-1,draft);
        }
        return;
    }
    if(!swap->isChecked())return;
    const auto members=scope->currentData().toBool()?groups.value(question->currentData().toString()):QVector<int>{variant->currentData().toInt()};
    try{
        auto next=*project_->sceneEvents();
        for(int i:members){
            const auto &d=decisions_[i];
            const int newValue=d.answers[d.answerField.value==d.answers[0].value?1:0].value;
            EventFlow::set(next,*project_->scenePrograms(),row_,d.answerField,newValue);
        }
        undo_->push(new EventEdit(project_,next.json()));changed_();
    }catch(const std::exception &e){notice_->setText(QString::fromUtf8(e.what()));}
}
void EventFlowEditor::editChartStep(int row,int offset,QWidget *owner){
    setRow(row);
    const auto native=EventFlow::read(project_->rom(),*project_->sceneEvents(),*project_->scenePrograms(),row,originalSceneText_,false,&*project_->campaignMap(),&*project_->dialogues());
    QDialog dialog(owner);dialog.setWindowTitle("Edit event step");dialog.setMinimumWidth(560);
    auto layout=new QFormLayout(&dialog);bool found=false;
    for(const auto &event:native){
        if(event.triggerInstructions.contains(offset)){
            layout->addRow(label(event.trigger));for(const auto &f:event.triggerFields)addField(layout,f);
            found=true;break;
        }
        for(const auto &step:event.requirements+event.actions){
            if(!step.instructions.contains(offset))continue;
            if(!step.condition.operation.isEmpty())addCondition(layout,step.condition);
            else layout->addRow(label(step.title));
            for(const auto &field:step.fields)addField(layout,field);
            if(!step.detail.isEmpty())layout->addRow(label(step.detail));
            found=true;break;
        }
        if(found)break;
    }
    if(!found)return;
    auto draft=*project_->sceneEvents();
    auto buttons=new QDialogButtonBox(QDialogButtonBox::Ok|QDialogButtonBox::Cancel);
    layout->addRow(buttons);connect(buttons,&QDialogButtonBox::accepted,&dialog,&QDialog::accept);
    connect(buttons,&QDialogButtonBox::rejected,&dialog,&QDialog::reject);
    const QScopedValueRollback<SceneEvents *> guard(chartDraft_,&draft);
    if(dialog.exec()==QDialog::Accepted&&draft.json()!=project_->sceneEvents()->json()){
        undo_->push(new EventEdit(project_,draft.json()));changed_();
    }
}
void EventFlowEditor::editTree(QString id,QVector<int> path,int offset,QJsonObject draft){
    try{const auto trees=project_->sceneEvents()->flagEdits()[QString::number(row_)].toObject()["trees"].toArray();for(const auto &v:trees)if(v.toObject()["id"]==id)draft=v.toObject();
        if(draft.isEmpty()&&id.isEmpty()&&list_->currentRow()>=0&&list_->currentRow()<events_.size()){
            const auto &selected=events_[list_->currentRow()];
            if(selected.ruleIndex>=0){
                draft["group"]=selected.group;
                draft["relativeTo"]=selected.authoredId.isEmpty()?QJsonValue(selected.entry):QJsonValue(selected.authoredId);
                draft["target"]=selected.triggerFields.isEmpty()?-1:selected.triggerFields.first().value;
                for(const auto &v:trees)if(v.toObject()["id"]==selected.authoredId)draft["target"]=v.toObject()["target"];
            }
        }
        QJsonObject flags;
        project_->loadScenePrograms();
        project_->loadDialogues();
        const QJsonObject beforeScenes=project_->scenePrograms()->json();
        const QJsonObject beforeDialogues=project_->dialogues()->json();
        int openScene=-1;
        if(path.isEmpty()&&offset>=0&&!id.isEmpty())for(const auto &event:events_)if(event.authoredId==id&&offset>event.entry)
            path=EventAuthoring::stepPath(draft,offset-event.entry);
        if(auto result=editEventTree(project_,row_,draft,this,&flags,path,ChartTreeEdit::Edit,false,(editCutscene||editCutsceneWithRule)?&openScene:nullptr)){
            const QJsonObject afterScenes=project_->scenePrograms()->json();
            const QJsonObject afterDialogues=project_->dialogues()->json();
            const bool scenesChanged=(beforeScenes!=afterScenes);
            const bool dialoguesChanged=(beforeDialogues!=afterDialogues);
            auto next=*project_->sceneEvents();next.apply(flags,*project_->scenePrograms());auto edited=trees;bool replaced=false;for(int n=0;n<edited.size();++n)if(edited[n].toObject()["id"]==id&&!id.isEmpty()){edited[n]=*result;replaced=true;}if(!replaced)edited<<*result;next.setTrees(row_,edited,*project_->scenePrograms());selectedAuthoredId_=(*result)["id"].toString();search_->clear();
            undo_->push(new EventEdit(project_,next.json(),
                                      scenesChanged?std::optional<QJsonObject>(beforeScenes):std::nullopt,
                                      scenesChanged?std::optional<QJsonObject>(afterScenes):std::nullopt,
                                      dialoguesChanged?std::optional<QJsonObject>(beforeDialogues):std::nullopt,
                                      dialoguesChanged?std::optional<QJsonObject>(afterDialogues):std::nullopt));
            changed_();
            selectAuthoredRule((*result)["id"].toString());
            if(openScene>=0){
                if(editCutsceneWithRule)editCutsceneWithRule(openScene,row_,-1,(*result)["id"].toString());
                else if(editCutscene)editCutscene(openScene,row_,-1);
            }
        }
    }catch(const std::exception &e){notice_->setText(QString::fromUtf8(e.what()));}
}
void EventFlowEditor::addRetailRuleControls(QVBoxLayout *layout,const StoryEvent &event){
    if(!canChangeTrigger(row_,event))return;
    if(!EventAuthoring::newMissionSlot(row_) && row_>=2 &&
       event.entry>=SceneEvents::retailRow(project_->rom(),row_).size())
        return;
    if(event.disabled)layout->addWidget(label("This game rule is disabled and will be skipped during gameplay."));
    auto controlsGrid=new QGridLayout;
    controlsGrid->setContentsMargins(0,0,0,0);
    controlsGrid->setHorizontalSpacing(6);
    controlsGrid->setVerticalSpacing(4);
    int colIdx=0;
    auto addRuleBtn=[&](QPushButton *btn){controlsGrid->addWidget(btn,colIdx/3,colIdx%3);++colIdx;};
    if(row_!=1){
        auto replace=new QPushButton("Replace with custom rule…");replace->setObjectName("storyReplaceRetailRule");addRuleBtn(replace);
        connect(replace,&QPushButton::clicked,this,[this,event]{replaceRetailRule(event);});
    }
    auto toggle=new QPushButton(event.disabled?"Enable rule":"Disable rule");toggle->setObjectName("storyToggleRetailRule");addRuleBtn(toggle);
    connect(toggle,&QPushButton::clicked,this,[this,event]{toggleRetailRule(event);});
    if(row_!=1){
        const int target=event.triggerFields.isEmpty()?-1:event.triggerFields.first().value;
        auto gateBtn=new QPushButton("Gate rule with condition…");gateBtn->setObjectName("storyGateRetailRule");addRuleBtn(gateBtn);
        connect(gateBtn,&QPushButton::clicked,this,[this,event,target]{
            try{
                const auto retailBytes=row_>=4 && !EventAuthoring::newMissionSlot(row_)?SceneEvents::retailRow(project_->rom(),row_):QByteArray{};
                int gatePc=-1;
                for(const auto &req:event.requirements)
                    for(int pc:req.instructions)
                        if(!retailBytes.isEmpty()&&RetailEventGate::supports(retailBytes,row_,pc)){gatePc=pc;break;}
                if(gatePc<0){
                    for(const auto &act:event.actions)
                        for(int pc:act.instructions)
                            if(!retailBytes.isEmpty()&&RetailEventGate::supports(retailBytes,row_,pc)){gatePc=pc;break;}
                }
                if(gatePc>=0){
                    auto next=*project_->sceneEvents();QJsonObject flags;
                    const auto old=next.flagEdits()[QString::number(row_)].toObject()["gates"].toObject()[QString::number(gatePc)].toObject();
                    auto result=editRetailCondition(project_,row_,event.group,old,this,&flags);if(!result)return;
                    next.apply(flags,*project_->scenePrograms());
                    next.setRetailGate(row_,gatePc,*result,*project_->scenePrograms());
                    undo_->push(new EventEdit(project_,next.json()));changed_();
                    return;
                }
                QJsonObject guardNode{{"type","if"},
                    {"condition",QJsonObject{{"type","not"},{"condition",QJsonObject{{"type","flag"},{"flag",200},{"value",1},{"comparison",10}}}}},
                    {"then",QJsonArray{QJsonObject{{"type","return"}}}},
                    {"else",QJsonArray{}}};
                editTree({},{},-1,{{"name","Guard: "+event.title.left(90)},{"group",event.group},{"relativeTo",event.entry},{"after",false},{"target",target},{"nodes",QJsonArray{guardNode}}});
            }catch(const std::exception &e){notice_->setText(QString::fromUtf8(e.what()));}
        });
        auto before=new QPushButton("Add rule before…");before->setObjectName("storyAddBeforeRule");addRuleBtn(before);
        connect(before,&QPushButton::clicked,this,[this,event,target]{
            editTree({},{},-1,{{"group",event.group},{"relativeTo",event.entry},{"after",false},{"target",target}});
        });
        auto after=new QPushButton("Add rule after…");after->setObjectName("storyAddAfterRule");addRuleBtn(after);
        connect(after,&QPushButton::clicked,this,[this,event,target]{
            editTree({},{},-1,{{"group",event.group},{"relativeTo",event.entry},{"after",true},{"target",target}});
        });
    }
    controlsGrid->setColumnStretch(3,1);
    layout->addLayout(controlsGrid);
}
void EventFlowEditor::toggleRetailRule(const StoryEvent &event){
    if(!canChangeTrigger(row_,event))return;
    try{
        auto events=*project_->sceneEvents();
        auto current=events.flagEdits()[QString::number(row_)].toObject()["triggers"].toObject()[QString::number(event.entry)].toObject();
        if(event.disabled)current.remove("disabled");
        else current["disabled"]=true;
        events.setTrigger(row_,event.entry,current,*project_->scenePrograms());
        revealedEntry_=event.entry;
        undo_->push(new EventEdit(project_,events.json()));changed_();selectOffset(event.entry);
    }catch(const std::exception &e){notice_->setText(QString::fromUtf8(e.what()));}
}
void EventFlowEditor::replaceRetailRule(const StoryEvent &event){
    if(!canChangeTrigger(row_,event)||row_==1)return;
    try{
        QString baseName=event.title;
        if(baseName.endsWith(" (edited)"))baseName.chop(9);
        if(baseName.trimmed().isEmpty())baseName="Replacement rule";
        QJsonArray initialNodes;
        if(event.simpleVisit && !event.actions.isEmpty() && event.actions.first().scene>=0){
            initialNodes.append(QJsonObject{{"type","scene"},{"scene",event.actions.first().scene}});
            initialNodes.append(QJsonObject{{"type","return"}});
        }else if(event.requirements.isEmpty() && std::all_of(event.actions.cbegin(),event.actions.cend(),[](const auto &a){return a.target<0 && a.otherwise<0;})){
            for(const auto &a:event.actions){
                if(a.scene>=0)initialNodes.append(QJsonObject{{"type","scene"},{"scene",a.scene}});
                else if(a.title=="Return to gameplay")initialNodes.append(QJsonObject{{"type","return"}});
                else if(a.kind=="end")initialNodes.append(QJsonObject{{"type","continue"}});
            }
        }
        const int target=event.triggerFields.isEmpty()?-1:event.triggerFields.first().value;
        QJsonObject draft{{"name",baseName},{"group",event.group},{"target",target},
                          {"relativeTo",event.entry},{"after",false},{"nodes",initialNodes}};
        QJsonObject flags;
        if(auto result=editEventTree(project_,row_,draft,this,&flags)){
            auto next=*project_->sceneEvents();
            next.apply(flags,*project_->scenePrograms());
            auto trigger=next.flagEdits()[QString::number(row_)].toObject()["triggers"].toObject()[QString::number(event.entry)].toObject();
            trigger["disabled"]=true;
            next.setTrigger(row_,event.entry,trigger,*project_->scenePrograms());
            auto edited=next.flagEdits()[QString::number(row_)].toObject()["trees"].toArray();
            edited<<*result;
            next.setTrees(row_,edited,*project_->scenePrograms());
            selectedAuthoredId_=(*result)["id"].toString();
            search_->clear();
            undo_->push(new EventEdit(project_,next.json()));
            changed_();
            for(const auto &e:events_)if(e.authoredId==(*result)["id"].toString()){selectOffset(e.entry);break;}
        }
    }catch(const std::exception &e){notice_->setText(QString::fromUtf8(e.what()));}
}
void EventFlowEditor::editWhen(){
    if(list_->currentRow()<0||list_->currentRow()>=events_.size())return;const auto event=events_[list_->currentRow()];
    if(!canChangeTrigger(row_,event))return;
    try{auto events=*project_->sceneEvents();const auto bytes=events.program(row_);auto current=events.flagEdits()[QString::number(row_)].toObject()["triggers"].toObject()[QString::number(event.entry)].toObject();
        const bool wasDisabled=current["disabled"].toBool();
        if(!current.contains("group")){int guard=-1;const auto test=[&](int at){return at>=0&&at+8<=bytes.size()&&u8(bytes,at)==0x61&&(u8(bytes,at+1)==0xfd||u8(bytes,at+1)==0xf8)&&u8(bytes,at+2)==0x6a&&u16(bytes,at+4)==0xa601&&u16(bytes,at+6)==0x2f00;};
            if(test(event.entry))guard=event.entry;else if(!event.triggerInstructions.isEmpty()&&test(event.triggerInstructions.first()))guard=event.triggerInstructions.first();current={{"group",event.group},{"guard",guard},{"target",guard>=0?u8(bytes,guard+3):-1}};
            if(wasDisabled)current["disabled"]=true;}
        if(auto selected=editEventTrigger(project_,row_,current,this)){events.setTrigger(row_,event.entry,*selected,*project_->scenePrograms());undo_->push(new EventEdit(project_,events.json()));changed_();selectOffset(event.entry);}
    }catch(const std::exception &e){notice_->setText(QString::fromUtf8(e.what()));}
}
void EventFlowEditor::editFlags(){
    auto state=*project_->sceneEvents();QDialog dialog(this);dialog.setWindowTitle("Custom flags");dialog.resize(620,450);
    auto layout=new QVBoxLayout(&dialog);auto list=new QListWidget;list->setObjectName("customFlagsList");layout->addWidget(list,1);
    auto buttons=new QHBoxLayout;layout->addLayout(buttons);auto create=new QPushButton("Create flag…"),rename=new QPushButton("Rename…"),remove=new QPushButton("Delete");
    create->setObjectName("customFlagCreate");rename->setObjectName("customFlagRename");remove->setObjectName("customFlagDelete");buttons->addWidget(create);buttons->addWidget(rename);buttons->addWidget(remove);
    auto error=label({});layout->addWidget(error);
    auto refresh=[&](int selected=-1){list->clear();for(const auto &v:state.customFlags()){const auto flag=v.toObject();if(flag["deleted"].toBool())continue;const int id=flag["id"].toInt();auto item=new QListWidgetItem(state.flagName(id),list);item->setData(Qt::UserRole,id);if(id==selected)list->setCurrentItem(item);}rename->setEnabled(list->currentItem());remove->setEnabled(list->currentItem());};
    refresh();connect(list,&QListWidget::currentRowChanged,&dialog,[&]{rename->setEnabled(list->currentItem());remove->setEnabled(list->currentItem());});
    auto editName=[&](bool existing){try{const int id=existing?list->currentItem()->data(Qt::UserRole).toInt():-1;QString initial;
        for(const auto &v:state.customFlags())if(v.toObject()["id"].toInt()==id)initial=v.toObject()["name"].toString();
        bool ok=false;const auto name=QInputDialog::getText(&dialog,existing?"Rename flag":"Create flag","Name",QLineEdit::Normal,initial,&ok);if(!ok)return;
        int selected=id;if(existing)state.renameFlag(id,name);else selected=state.createFlag(name);error->clear();refresh(selected);
    }catch(const std::exception &e){error->setText(QString::fromUtf8(e.what()));}};
    connect(create,&QPushButton::clicked,&dialog,[&]{editName(false);});connect(rename,&QPushButton::clicked,&dialog,[&]{if(list->currentItem())editName(true);});
    connect(remove,&QPushButton::clicked,&dialog,[&]{if(!list->currentItem())return;try{state.removeFlag(list->currentItem()->data(Qt::UserRole).toInt(), project_->scenePrograms() ? &*project_->scenePrograms() : nullptr);error->clear();refresh();}catch(const std::exception &e){error->setText(QString::fromUtf8(e.what()));}});
    auto done=new QDialogButtonBox(QDialogButtonBox::Ok|QDialogButtonBox::Cancel);layout->addWidget(done);connect(done,&QDialogButtonBox::accepted,&dialog,&QDialog::accept);connect(done,&QDialogButtonBox::rejected,&dialog,&QDialog::reject);
    if(dialog.exec()==QDialog::Accepted&&state.json()!=project_->sceneEvents()->json()){undo_->push(new EventEdit(project_,state.json()));changed_();}
}
}
