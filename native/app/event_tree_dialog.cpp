#include "app/event_tree_dialog.h"
#include "engine/mission_tables.h"
#include "app/cutscene_editor.h"
#include "engine/event_authoring.h"
#include "engine/event_flow.h"
#include "engine/event_simulator.h"
#include "engine/new_campaign.h"
#include "engine/event_script.h"
#include "engine/squad_members.h"
#include <QCheckBox>
#include <QComboBox>
#include <QCompleter>
#include <QDialog>
#include <QDialogButtonBox>
#include <QFile>
#include <QFormLayout>
#include <QHeaderView>
#include <QInputDialog>
#include <QJsonDocument>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QMessageBox>
#include <QPushButton>
#include <QScrollArea>
#include <QSpinBox>
#include <QSplitter>
#include <QTableWidget>
#include <QTimer>
#include <QTreeWidget>
#include <QUuid>
#include <QVBoxLayout>
#include <algorithm>
namespace lordly {
namespace {
const QJsonObject &catalog(){static const auto c=[] {QFile f(":/game/director/event-semantics.json");f.open(QIODevice::ReadOnly);return QJsonDocument::fromJson(f.readAll()).object();}();return c;}
QMap<int,QString> named(const QString &kind,int row){
    QString scope="global";const auto keys=catalog()["rows"].toObject()[QString::number(row)].toObject()["scenarioKeys"].toArray();
    if(kind.startsWith("scenario-")){if(keys.size()!=1)return {};scope=QString("scenario:%1").arg(keys.first().toInt());}
    QMap<int,QString> out;for(const auto &v:catalog()["names"].toArray()){const auto a=v.toArray();if(a[0]==kind&&a[1]==scope)out[a[2].toInt()]=a[3].toString();}return out;
}
QMap<int,QString> scenes(Project *p){QMap<int,QString> out;for(const auto &id:p->scenePrograms()->scenes())for(int n:p->scenePrograms()->resource(id).selectors)out[n]=p->scenePrograms()->displayName(id);return out;}
SceneId inferTemplateSceneForEvent(Project *p, int row, int group) {
    if (!p)
        return {};
    p->loadScenePrograms();
    const auto &progs = *p->scenePrograms();
    if (row >= 0) {
        try {
            p->loadSceneEvents();
            p->loadCampaignMap();
            p->loadDialogues();
            const auto evs = EventFlow::read(p->rom(), *p->sceneEvents(), progs, row, false, false,
                                             &*p->campaignMap(), &*p->dialogues());
            SceneId groupMatch, rowMatch;
            for (const auto &e : evs) {
                for (const auto &a : e.actions) {
                    if (a.scene < 0 || a.scene >= progs.original().selectors().size())
                        continue;
                    const quint32 key = progs.original().selectors()[a.scene];
                    if (!key)
                        continue;
                    const SceneId cand = progs.canonical(SceneId(key));
                    if (!progs.canCreateBlank(cand))
                        continue;
                    if (e.group == group)
                        groupMatch = cand;
                    if (!rowMatch)
                        rowMatch = cand;
                }
            }
            if (groupMatch)
                return groupMatch;
            if (rowMatch)
                return rowMatch;
        } catch (const std::exception &) {
        }
    }
    return {};
}
}
int preferredEventSceneSelector(Project *p, int row, int group) {
    if (!p)
        return 0;
    p->loadScenePrograms();
    const auto &progs = *p->scenePrograms();
    if (!progs.authoredScenes().isEmpty()) {
        int bestSelector = -1;
        for (const auto &scene : progs.authoredScenes())
            if (scene.selector > bestSelector)
                bestSelector = scene.selector;
        if (bestSelector >= 0)
            return bestSelector;
    }
    if (row >= 0) {
        try {
            p->loadSceneEvents();
            const auto evs = EventFlow::read(p->rom(), *p->sceneEvents(), progs, row);
            int modifiedMatch = -1, groupMatch = -1, rowMatch = -1;
            for (const auto &e : evs) {
                for (const auto &a : e.actions) {
                    if (a.scene < 0)
                        continue;
                    const quint32 key = a.scene < progs.original().selectors().size()
                                            ? progs.original().selectors()[a.scene]
                                            : 0U;
                    if (key && progs.plan().contains(key) && modifiedMatch < 0)
                        modifiedMatch = a.scene;
                    if (e.group == group && groupMatch < 0)
                        groupMatch = a.scene;
                    if (rowMatch < 0)
                        rowMatch = a.scene;
                }
            }
            if (modifiedMatch >= 0)
                return modifiedMatch;
            if (groupMatch >= 0)
                return groupMatch;
            if (rowMatch >= 0)
                return rowMatch;
        } catch (const std::exception &) {
        }
    }
    const auto all = scenes(p);
    return all.isEmpty() ? 0 : all.firstKey();
}
namespace {
QMap<int,QString> targets(int row,int group){auto out=named(group<=2?"scenario-site":"scenario-squad",row);out[-1]="Any";return out;}
QString chooseAction(QWidget *parent, int eventRow, int triggerGroup) {
    QDialog dialog(parent);
    dialog.setObjectName("eventActionPicker");
    dialog.setWindowTitle("Add action");
    dialog.resize(680, 480);
    auto layout = new QVBoxLayout(&dialog);
    auto filters = new QHBoxLayout;
    auto search = new QLineEdit;
    search->setObjectName("eventActionSearch");
    search->setPlaceholderText("Find an action…");
    auto groups = new QComboBox;
    groups->setObjectName("eventActionGroup");
    groups->addItem("All groups", QString{});
    filters->addWidget(search, 1);
    filters->addWidget(groups);
    layout->addLayout(filters);
    auto table = new QTableWidget;
    table->setObjectName("eventActionList");
    table->setColumnCount(2);
    table->setHorizontalHeaderLabels({"Action", "Group"});
    table->verticalHeader()->hide();
    table->horizontalHeader()->setSectionResizeMode(0, QHeaderView::Stretch);
    table->horizontalHeader()->setSectionResizeMode(1, QHeaderView::ResizeToContents);
    table->setSelectionBehavior(QAbstractItemView::SelectRows);
    table->setSelectionMode(QAbstractItemView::SingleSelection);
    table->setEditTriggers(QAbstractItemView::NoEditTriggers);
    auto types = EventAuthoring::actionTypesFor(eventRow, triggerGroup);
    std::sort(types.begin(), types.end(), [](const auto &a, const auto &b) {
        return a.group == b.group ? a.name.localeAwareCompare(b.name) < 0
                                 : a.group.localeAwareCompare(b.group) < 0;
    });
    for (const auto &action : types) {
        const int row = table->rowCount();
        table->insertRow(row);
        auto item = new QTableWidgetItem(action.name);
        item->setData(Qt::UserRole, action.type);
        table->setItem(row, 0, item);
        table->setItem(row, 1, new QTableWidgetItem(action.group));
        if (groups->findData(action.group) < 0) groups->addItem(action.group, action.group);
    }
    table->setSortingEnabled(true);
    table->sortItems(1, Qt::AscendingOrder);
    layout->addWidget(table, 1);
    auto buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel);
    buttons->button(QDialogButtonBox::Ok)->setText("Add action");
    layout->addWidget(buttons);
    auto updateSelection = [&] {
        buttons->button(QDialogButtonBox::Ok)->setEnabled(
            table->currentRow() >= 0 && !table->isRowHidden(table->currentRow()));
    };
    auto filter = [&] {
        const auto query = search->text().trimmed();
        const auto group = groups->currentData().toString();
        int first = -1;
        for (int row = 0; row < table->rowCount(); ++row) {
            const auto name = table->item(row, 0)->text();
            const auto category = table->item(row, 1)->text();
            const auto type = table->item(row, 0)->data(Qt::UserRole).toString();
            const bool visible = (group.isEmpty() || group == category) &&
                (name.contains(query, Qt::CaseInsensitive) || category.contains(query, Qt::CaseInsensitive) ||
                 type.contains(query, Qt::CaseInsensitive));
            table->setRowHidden(row, !visible);
            if (visible && first < 0) first = row;
        }
        if (table->currentRow() < 0 || table->isRowHidden(table->currentRow())) table->setCurrentCell(first, 0);
        updateSelection();
    };
    QObject::connect(search, &QLineEdit::textChanged, &dialog, filter);
    QObject::connect(groups, &QComboBox::currentIndexChanged, &dialog, filter);
    QObject::connect(table, &QTableWidget::itemSelectionChanged, &dialog, updateSelection);
    QObject::connect(table->horizontalHeader(), &QHeaderView::sortIndicatorChanged, &dialog, filter);
    QObject::connect(table, &QTableWidget::cellDoubleClicked, &dialog, [&](int row, int) {
        if (!table->isRowHidden(row)) dialog.accept();
    });
    QObject::connect(buttons, &QDialogButtonBox::accepted, &dialog, &QDialog::accept);
    QObject::connect(buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
    filter();
    if (dialog.exec() != QDialog::Accepted || table->currentRow() < 0) return {};
    return table->item(table->currentRow(), 0)->data(Qt::UserRole).toString();
}
QJsonObject conditionDefault(QString type="flag"){
    if(type=="all"||type=="any")return {{"type",type},{"conditions",QJsonArray{conditionDefault()}}};
    if(type=="not")return {{"type",type},{"condition",conditionDefault()}};
    if(type=="itemCount")return {{"type",type},{"inventory","consumable"},{"item",1},{"comparison",14},{"value",1}};
    if(type=="characterInArmy")return {{"type",type},{"character",1},{"requireAlive",true},{"comparison",10},{"value",1}};
    if(type=="characterAlignment")return {{"type",type},{"character",1},{"comparison",14},{"value",50}};
    if(type=="worldRoad")return {{"type",type},{"road",1},{"comparison",10},{"value",1}};
    if(type=="townOwner")return {{"type",type},{"town",1},{"owner","player"},{"comparison",10},{"value",1}};
    if(type=="calendar")return {{"type",type},{"field","month"},{"comparison",10},{"value",1}};
    if(type=="goth")return {{"type",type},{"amount",1000},{"comparison",14}};
    if(type=="random")return {{"type",type},{"chance",50}};
    if(type=="transientFlag")return {{"type",type},{"flag",0},{"comparison",10},{"value",1}};
    if(type=="visitingLeaderReady")return {{"type",type},{"comparison",10},{"value",1}};
    if(type=="targetLeaderDefeated")return {{"type",type},{"comparison",10},{"value",1}};
    return {{"type",type},{"flag",200},{"value",type=="answer"?255:type=="chaos"?50:1},{"comparison",10}};
}
QJsonObject actionDefault(QString type){
    if(type=="if")return {{"type",type},{"condition",conditionDefault()},{"then",QJsonArray{}},{"else",QJsonArray{}}};
    if(type=="choice")return {{"type",type},{"scene",0},{"branches",QJsonArray{
        QJsonObject{{"answer",1},{"label","Option 1"},{"nodes",QJsonArray{}}},
        QJsonObject{{"answer",255},{"label","Option 2"},{"nodes",QJsonArray{}}}}},{"otherwise",QJsonArray{}}};
    if(type=="giveItem"||type=="takeItem")return {{"type",type},{"inventory","consumable"},{"item",1},{"count",1}};
    if(type=="chaosDelta")return {{"type",type},{"delta",5}};
    if(type=="worldRoad")return {{"type",type},{"road",1},{"open",true}};
    if(type=="worldLocationState")return {{"type",type},{"location",6},{"state",1}};
    if(type=="townOwner")return {{"type",type},{"town",1},{"owner","player"}};
    if(type=="sceneSubstitution")return {{"type",type},{"slot","rewardText"},{"index",255},{"value",1}};
    if(type=="removeCharacter")return {{"type",type},{"character",1},{"side",0}};
    if(type=="historyEntry")return {{"type",type},{"entry",0}};
    if(type=="reportSection")return {{"type",type},{"section",0},{"include",true}};
    if(type=="reportVariant")return {{"type",type},{"subject",0},{"variant",1}};
    if(type=="reportScene")return {{"type",type},{"scene",0}};
    if(type=="promoteClass")return {{"type",type},{"matchClass",1},{"newPrimary",1},{"newSecondary",0}};
    if(type=="transitionRequest")return {{"type",type},{"token",3}};
    if(type=="transientFlag")return {{"type",type},{"flag",0},{"value",1}};
    if(type=="squadState")return {{"type",type},{"squad",1},{"present",true},{"hostile",true}};
    if(type=="deathSubject")return {{"type",type},{"subject",255}};
    if(type=="startingArmy")return {{"type",type},{"army",0}};
    if(type=="prepareBattlefield")return {{"type",type},{"battlefield",1}};
    if(type=="recruit")return {{"type",type},{"solo",true},{"classId",119},{"levelOffset",0},{"gear1",0},{"gear2",0},{"mode",1}};
    if(type=="completeMission"||type=="battleResults"||type=="returnToMap")return {{"type",type},{"location",6}};
    return {{"type",type},{"flag",200},{"value",type=="chaos"?50:1},{"scene",0},{"template",527},{"mode",1},{"amount",1},{"program",4},{"clearFrom",200},{"clearTo",255}};
}
QString conditionText(const QJsonObject &n,int row,const SceneEvents *flags=nullptr){const auto type=n["type"].toString();const auto rel=QMap<int,QString>{{10,"="},{11,"≠"},{12,">"},{13,"<"},{14,"≥"},{15,"≤"}}.value(n["comparison"].toInt(10));
    if(type=="flag")return (flags?flags->flagName(n["flag"].toInt(),row):EventScript::flagName(n["flag"].toInt(),row))+" "+rel+" "+(n["value"].toInt()?"ON":"OFF");
    if(type=="transientFlag")return QString("Transient Flag %1 %2 %3").arg(n["flag"].toInt()).arg(rel,n["value"].toInt(1)?"ON":"OFF");
    if(type=="all"||type=="any"||type=="not")return EventAuthoring::conditions().value(type);
    if(type=="squadState")return "Contacting squad "+rel+" "+QMap<int,QString>{{0,"absent, friendly"},{1,"present, friendly"},{128,"absent, hostile"},{129,"present, hostile"}}.value(n["value"].toInt(1));
    if(type=="visitingLeaderReady"){
        const bool want=(n["value"].isBool()?n["value"].toBool():n["value"].toInt(1)!=0)==(n["comparison"].toInt(10)==10);
        return want?"Visiting squad leader is alive & unpetrified":"Visiting squad leader is dead, petrified, or non-friendly";
    }
    if(type=="targetLeaderDefeated"){
        const bool want=(n["value"].isBool()?n["value"].toBool():n["value"].toInt(1)!=0)==(n["comparison"].toInt(10)==10);
        return want?"Target squad leader is defeated or petrified":"Target squad leader is still alive & unpetrified";
    }
    if(type=="itemCount")return QString("%1 item #%2 count %3 %4").arg(n["inventory"].toString("consumable")).arg(n["item"].toInt()).arg(rel).arg(n["value"].toInt(1));
    if(type=="characterInArmy")return QString("Character #%1 in army%2 %3 %4").arg(n["character"].toInt()).arg(n["requireAlive"].toBool(true)?" (alive)":"",rel,n["value"].toInt(1)?"Yes":"No");
    if(type=="characterAlignment")return QString("Character #%1 alignment %2 %3").arg(n["character"].toInt()).arg(rel).arg(n["value"].toInt(50));
    if(type=="worldRoad")return QString("World road %1 %2 %3").arg(n["road"].toInt()).arg(rel,n["value"].toInt(1)?"Open":"Closed");
    if(type=="townOwner")return QString("Town %1 owner %2 %3").arg(n["town"].toInt()).arg(n["value"].toInt(1)?"is":"is not",n["owner"].toString("player"));
    if(type=="calendar")return QString("Calendar %1 %2 %3").arg(n["field"].toString("month"),rel).arg(n["value"].toInt(1));
    if(type=="goth")return QString("Army Goth %1 %2").arg(n["comparison"].toInt(14)==13?"<":"≥").arg(n["amount"].toInt(n["value"].toInt(1000)));
    if(type=="random")return n.contains("chance")?QString("Random %1% chance").arg(n["chance"].toInt(50)):QString("Random (0..%1) %2 %3").arg(n["max"].toInt(100)-1).arg(rel).arg(n["value"].toInt(0));
    return EventAuthoring::conditions().value(type)+" "+rel+" "+QString::number(n["value"].toInt());
}
class TreeDialog:public QDialog {
  public:
    enum class Mode { Rule, ChartStep, RetailCondition };
    Project *project;
    int row;
    QJsonObject original;
    SceneEvents flagState;
    QJsonObject initialScenePrograms,initialDialogues;
    QByteArray recruitmentTemplates;
    QLineEdit *name;
    QComboBox *trigger,*target,*position,*relative;
    QWidget *placementWidget=nullptr;
    QLabel *placementLabel=nullptr,*placementHint=nullptr;
    QPushButton *liberationPresetBtn=nullptr;
    QTreeWidget *tree;
    QScrollArea *details;
    QLabel *error,*sizeBadge=nullptr;
    int requestedOpenScene=-1;
    bool allowOpenInStage=false;
    int lastCreatedFlag_=-1;
    Mode mode;
    QWidget *heading;
    QVector<QPushButton *> ruleTools;
    QPushButton *addCondition, *remove, *testDraftBtn;
    QFormLayout *outcomes;
    TreeDialog(Project *p,int r,QJsonObject value,QWidget *parent,bool canOpenStage=false,Mode initialMode=Mode::Rule):QDialog(parent),project(p),row(r),original(value),flagState(*p->sceneEvents()),allowOpenInStage(canOpenStage),mode(initialMode){
        p->loadScenePrograms();initialScenePrograms=p->scenePrograms()->json();
        p->loadDialogues();initialDialogues=p->dialogues()->json();
        const auto baseRowBytes=flagState.authoredBase(row);
        const bool singleGroupRow=(row==1)||(baseRowBytes.size()>=2&&u16(baseRowBytes,0)==2);
        setWindowTitle("Edit event logic");resize(1080,760);auto outer=new QVBoxLayout(this);heading=new QWidget;
        auto when=new QFormLayout(heading);
        when->setContentsMargins(0,0,0,0);
        outer->addWidget(heading);
        name=new QLineEdit(value["name"].toString("New event"));name->setMaxLength(120);name->setObjectName("eventTreeName");when->addRow("Name",name);
        trigger=new QComboBox;trigger->setObjectName("eventTreeWhen");for(auto [id,label]:EventAuthoring::triggers().asKeyValueRange())if(!singleGroupRow||id==0){
            QString friendly=label;
            if(id==1)friendly+=" (automatic on capture / arrival)";
            else if(id==2)friendly+=" (manual 'Enter' menu command)";
            trigger->addItem(row==1?QString("New Game"):singleGroupRow?QString("Program Entry (Group 0)"):friendly,id);
        }
        trigger->setCurrentIndex(trigger->findData(singleGroupRow?0:value["group"].toInt(3)));when->addRow("Trigger",trigger);target=new QComboBox;target->setObjectName("eventTreeTarget");when->addRow("Target",target);
        auto refreshTarget=[this](int wanted){target->clear();const int group=trigger->currentData().toInt();for(auto [id,label]:eventTargets(project,row,group).asKeyValueRange())target->addItem(label+(id<0?QString{}:QString(" [%1]").arg(id)),id);
            if(target->findData(wanted)<0)target->addItem(QString("Target ID %1").arg(wanted),wanted);target->setCurrentIndex(target->findData(wanted));target->setEnabled(group>=1&&group<=4);};
        refreshTarget(value["target"].toInt(-1));connect(trigger,&QComboBox::activated,this,[refreshTarget](int){refreshTarget(-1);});
        position=new QComboBox;position->setObjectName("rulePosition");position->addItems({"Before","After"});
        position->setCurrentIndex(value["after"].toBool()?1:0);
        relative=new QComboBox;relative->setObjectName("ruleRelativeTo");
        placementWidget=new QWidget;auto choices=new QHBoxLayout(placementWidget);choices->setContentsMargins(0,0,0,0);
        choices->addWidget(position);choices->addWidget(relative,1);
        placementLabel=new QLabel("Run");
        when->addRow(placementLabel,placementWidget);
        placementHint=new QLabel;placementHint->setObjectName("eventTreePlacementHint");placementHint->setWordWrap(true);
        placementHint->setStyleSheet("color: #5c4326; font-size: 11px;");
        when->addRow(QString(),placementHint);
        liberationPresetBtn=new QPushButton("Preset: First friendly liberation (once)");
        liberationPresetBtn->setObjectName("eventTreeLiberationPreset");
        liberationPresetBtn->setToolTip(
            "Automatically creates a custom story flag and wraps the cutscene in IF (Flag == OFF AND Contacting squad == Present · friendly) → Set Flag = ON → Play cutscene.");
        when->addRow(QString(),liberationPresetBtn);
        QMap<int,QVector<QPair<QString,QVariant>>> anchors;
        if(mode!=Mode::RetailCondition) {
            project->loadCampaignMap();
            project->loadDialogues();
            const bool origText=project->runtimeRom().isVanillaRetail();
            for(const auto &e:EventFlow::read(project->rom(),flagState,*project->scenePrograms(),row,origText,false,&*project->campaignMap(),&*project->dialogues())) {
                if((e.ruleIndex<0 && !e.disabled) || (!e.authoredId.isEmpty() && e.authoredId==value["id"].toString()))continue;
                QVariant key=e.authoredId.isEmpty()?QVariant(e.entry):QVariant(e.authoredId);
                const QString prefix=e.disabled?QString("[Disabled] "):QString("%1. ").arg(e.ruleIndex+1);
                anchors[e.group].append({prefix+e.title,key});
            }
        }
        auto updatePlacementHint=[this]{
            const int grp=trigger->currentData().toInt();
            const bool hasOtherRules=relative && relative->count()>1;
            if(placementWidget)placementWidget->setVisible(hasOtherRules);
            if(placementLabel)placementLabel->setVisible(hasOtherRules);
            if(liberationPresetBtn)liberationPresetBtn->setVisible(grp==1 && mode!=Mode::RetailCondition);
            if(grp==5){
                placementHint->setText(position->currentIndex()==1
                    ? "Runs at the end of the scenario after the selected ending rule (before the post-mission save screen)."
                    : "Runs when scenario completion triggers, before the selected ending rule.");
                placementHint->show();
            }else if(grp==1){
                placementHint->setText("Runs automatically when any squad arrives at or liberates the target stronghold. Click 'Preset: First friendly liberation (once)' below to gate it to a player squad once per campaign.");
                placementHint->show();
            }else if(grp==2){
                placementHint->setText("Runs only when the player manually selects the 'Enter' command on an occupied stronghold.");
                placementHint->show();
            }else{
                placementHint->clear();
                placementHint->hide();
            }
        };
        auto refreshPlacement=[this,anchors,updatePlacementHint](QVariant selected){
            relative->clear();relative->addItem("the original rules");
            for(const auto &choice:anchors.value(trigger->currentData().toInt()))relative->addItem(choice.first,choice.second);
            const int index=relative->findData(selected);
            relative->setCurrentIndex(qMax(0,index));
            updatePlacementHint();
        };
        refreshPlacement(value.value("relativeTo").toVariant());
        connect(trigger,&QComboBox::currentIndexChanged,this,[refreshPlacement]{refreshPlacement({});});
        connect(position,&QComboBox::currentIndexChanged,this,[updatePlacementHint]{updatePlacementHint();});
        connect(liberationPresetBtn,&QPushButton::clicked,this,[this]{applyLiberationPreset();});
        auto bar=new QHBoxLayout;outer->addLayout(bar);
        auto addIf=new QPushButton("Add IF / ELSE");addIf->setObjectName("eventTreeAddIf");bar->addWidget(addIf);
        auto wrapIf=new QPushButton("Wrap in IF");wrapIf->setObjectName("eventTreeWrapIf");
        wrapIf->setToolTip("Wrap the selected step (or all top-level steps) inside a new IF / THEN block without deleting them.");
        bar->addWidget(wrapIf);
        auto quickScene=new QPushButton("+ Play Cutscene");quickScene->setObjectName("eventTreeQuickScene");bar->addWidget(quickScene);
        auto quickFlag=new QPushButton("+ Set Flag");quickFlag->setObjectName("eventTreeQuickFlag");bar->addWidget(quickFlag);
        auto ask=new QPushButton("Ask a question…");ask->setObjectName("eventTreeAsk");bar->addWidget(ask);
        connect(ask,&QPushButton::clicked,this,[this]{addQuestion();});
        auto addAction=new QPushButton("Add action…");addAction->setObjectName("eventTreeAddAction");bar->addWidget(addAction);
        addCondition=new QPushButton("Add condition");bar->addWidget(addCondition);
        remove=new QPushButton("Remove");remove->setObjectName("eventTreeRemove");bar->addWidget(remove);auto up=new QPushButton("Move up"),down=new QPushButton("Move down");bar->addWidget(up);bar->addWidget(down);
        ruleTools={addIf,wrapIf,quickScene,quickFlag,ask,addAction,up,down};
        auto split=new QSplitter;outer->addWidget(split,1);tree=new QTreeWidget;tree->setObjectName("eventTreeSteps");tree->setHeaderHidden(true);tree->setWordWrap(true);tree->setMinimumWidth(300);
        tree->setDragEnabled(true);tree->setAcceptDrops(true);tree->setDropIndicatorShown(true);tree->setDragDropMode(QAbstractItemView::InternalMove);
        tree->invisibleRootItem()->setFlags(tree->invisibleRootItem()->flags()|Qt::ItemIsDropEnabled);
        split->addWidget(tree);
        details=new QScrollArea;details->setWidgetResizable(true);split->addWidget(details);split->setSizes({480,500});
        for(const auto &v:value["nodes"].toArray())append(tree->invisibleRootItem(),v.toObject(),"node");tree->expandAll();
        connect(tree,&QTreeWidget::currentItemChanged,this,[this]{showFields();});
        connect(addIf,&QPushButton::clicked,this,[this]{addNode(actionDefault("if"));});
        connect(wrapIf,&QPushButton::clicked,this,[this]{wrapSelectedInIf();});
        connect(quickScene,&QPushButton::clicked,this,[this]{auto v=actionDefault("scene");v["scene"]=preferredEventSceneSelector(project,row,trigger->currentData().toInt());addNode(v);});
        connect(quickFlag,&QPushButton::clicked,this,[this]{auto v=actionDefault("flag");if(lastCreatedFlag_>=0)v["flag"]=lastCreatedFlag_;addNode(v);});
        connect(addAction,&QPushButton::clicked,this,[this]{const auto type=chooseAction(this,row,trigger->currentData().toInt());if(!type.isEmpty()){auto v=actionDefault(type);if(type=="scene")v["scene"]=preferredEventSceneSelector(project,row,trigger->currentData().toInt());if(type=="flag"&&lastCreatedFlag_>=0)v["flag"]=lastCreatedFlag_;addNode(v);}});
        connect(addCondition,&QPushButton::clicked,this,[this]{auto item=tree->currentItem();if(!item)return;
            if(item->data(0,Qt::UserRole).toJsonObject()["type"]=="if")item=item->child(0);
            if(item->data(0,Qt::UserRole+1)!="condition"){error->setText("Select the IF condition to add another test.");return;}
            const auto n=serialize(item);const auto type=n["type"].toString();
            if(type=="all"||type=="any"){append(item,conditionDefault(),"condition");item->setExpanded(true);tree->setCurrentItem(item->child(item->childCount()-1));}
            else {auto parent=item->parent();const int index=parent->indexOfChild(item);append(parent,{{"type","all"},{"conditions",QJsonArray{n,conditionDefault()}}},"condition");auto replacement=parent->takeChild(parent->childCount()-1);parent->insertChild(index,replacement);delete item;replacement->setExpanded(true);tree->setCurrentItem(replacement);}});
        connect(remove,&QPushButton::clicked,this,[this]{
            auto *item=tree->currentItem();
            if(!item)return;
            auto *parent=item->parent();
            const auto role=item->data(0,Qt::UserRole+1).toString();
            const auto obj=item->data(0,Qt::UserRole).toJsonObject();
            if(role=="branch"){
                if(parent && parent->data(0,Qt::UserRole).toJsonObject()["type"]=="choice" &&
                   !obj["isOtherwise"].toBool()){
                    int nonOther=0;
                    for(int i=0;i<parent->childCount();++i)
                        if(!parent->child(i)->data(0,Qt::UserRole).toJsonObject()["isOtherwise"].toBool())++nonOther;
                    if(nonOther<=1){
                        error->setText("A dialogue choice needs at least one answer branch.");
                        return;
                    }
                    delete item;
                    title(parent);
                    error->clear();
                    return;
                }
                error->setText("Select a step or choice answer branch to remove.");
                return;
            }
            if(role=="condition"){
                if(obj["type"]=="not" && item->childCount()==1 && parent){
                    const int idx=parent->indexOfChild(item);
                    auto *inner=item->takeChild(0);
                    parent->insertChild(idx,inner);
                    delete item;
                    tree->setCurrentItem(inner);
                    error->clear();
                    return;
                }
                if(parent && (parent->data(0,Qt::UserRole+1)=="node"||parent->data(0,Qt::UserRole).toJsonObject()["type"]=="not")){
                    error->setText("Change this condition using its selector, or remove the enclosing IF / NOT.");
                    return;
                }
                if(parent && (parent->data(0,Qt::UserRole).toJsonObject()["type"]=="all"||parent->data(0,Qt::UserRole).toJsonObject()["type"]=="any")){
                    delete item;
                    if(parent->childCount()==1){
                        auto *grand=parent->parent();
                        if(grand){
                            const int idx=grand->indexOfChild(parent);
                            auto *sole=parent->takeChild(0);
                            grand->insertChild(idx,sole);
                            delete parent;
                            tree->setCurrentItem(sole);
                        }
                    }else if(parent->childCount()==0){
                        append(parent,conditionDefault(),"condition");
                        tree->setCurrentItem(parent->child(0));
                    }
                    error->clear();
                    return;
                }
                delete item;
                error->clear();
                return;
            }
            if(role=="node" && obj["type"]=="if" && item->childCount()>=3){
                auto *thenBranch=item->child(1);
                auto *elseBranch=item->child(2);
                if(thenBranch->childCount()>0 || elseBranch->childCount()>0){
                    QMessageBox confirm(QMessageBox::Question,"Remove IF condition","Which branch should run in its place?",QMessageBox::Cancel,this);
                    auto *yes=confirm.addButton("Keep THEN",QMessageBox::ActionRole);
                    auto *no=confirm.addButton("Keep ELSE",QMessageBox::ActionRole);
                    auto *both=confirm.addButton("Remove both branches",QMessageBox::DestructiveRole);
                    confirm.exec();
                    auto *answer=confirm.clickedButton();
                    if(answer!=yes && answer!=no && answer!=both)return;
                    if(answer!=both){
                        auto *list=parent?parent:tree->invisibleRootItem();
                        const int idx=list->indexOfChild(item);
                        list->insertChildren(idx,(answer==yes?thenBranch:elseBranch)->takeChildren());
                    }
                }
            }
            delete item;
            error->clear();
        });
        auto move=[this](int d){auto item=tree->currentItem();if(!item||item->data(0,Qt::UserRole+1)!="node")return;auto parent=item->parent();if(!parent)parent=tree->invisibleRootItem();const int at=parent->indexOfChild(item),to=at+d;if(to<0||to>=parent->childCount())return;parent->takeChild(at);parent->insertChild(to,item);tree->setCurrentItem(item);};
        connect(up,&QPushButton::clicked,this,[move]{move(-1);});connect(down,&QPushButton::clicked,this,[move]{move(1);});
        outcomes=new QFormLayout;
        outer->addLayout(outcomes);
        error=new QLabel;error->setWordWrap(true);outer->addWidget(error);
        auto *footer=new QHBoxLayout;
        sizeBadge=new QLabel("Ready",this);sizeBadge->setObjectName("eventTreeSizeBadge");sizeBadge->setStyleSheet("QLabel { color:#94a3b8; font-size:11px; }");
        footer->addWidget(sizeBadge,1);
        testDraftBtn=new QPushButton("Test isolated draft…",this);testDraftBtn->setObjectName("eventTreeTestDraft");
        connect(testDraftBtn,&QPushButton::clicked,this,[this]{testDraft();});
        footer->addWidget(testDraftBtn);
        auto buttons=new QDialogButtonBox(QDialogButtonBox::Ok|QDialogButtonBox::Cancel);footer->addWidget(buttons);outer->addLayout(footer);connect(buttons,&QDialogButtonBox::rejected,this,&QDialog::reject);
        connect(buttons,&QDialogButtonBox::accepted,this,[this]{
            try {
                if(mode!=Mode::RetailCondition)candidateRow();
                accept();
            }catch(const std::exception &e){error->setText(QString::fromUtf8(e.what()));}
        });
        connect(tree,&QTreeWidget::currentItemChanged,this,[this]{updateMode();});
        updateMode();
        if(tree->topLevelItemCount())tree->setCurrentItem(tree->topLevelItem(0));else showFields();
        auto refresh=new QTimer(this);refresh->setSingleShot(true);
        auto schedule=[refresh]{refresh->start(0);};
        for(auto combo:{trigger,target,position,relative})
            connect(combo,&QComboBox::currentIndexChanged,this,schedule);
        connect(name,&QLineEdit::textChanged,this,schedule);
        connect(tree->model(),&QAbstractItemModel::rowsInserted,this,schedule);
        connect(tree->model(),&QAbstractItemModel::rowsRemoved,this,schedule);
        connect(tree->model(),&QAbstractItemModel::dataChanged,this,schedule);
        connect(refresh,&QTimer::timeout,this,[this]{rebindBranchWidgets(tree->invisibleRootItem());refreshAnswerLabels(tree->invisibleRootItem());updateSizeBadge();});
        refreshAnswerLabels(tree->invisibleRootItem());
        updateSizeBadge();
    }
    void updateMode(){
        const bool full=mode==Mode::Rule;
        heading->setVisible(full);
        for(auto button:ruleTools)button->setVisible(full);
        bool showTree=mode!=Mode::ChartStep;
        for(auto item=tree->currentItem();item && !showTree;item=item->parent()){
            const auto type=item->data(0,Qt::UserRole).toJsonObject()["type"].toString();
            showTree=type=="all" || type=="any" || type=="not";
        }
        tree->setVisible(showTree);
        addCondition->setVisible(showTree);
        remove->setVisible(showTree);
        testDraftBtn->setVisible(mode!=Mode::RetailCondition);
        sizeBadge->setVisible(mode!=Mode::RetailCondition);
    }

    SceneEvents candidateRow() const {
        auto candidate=flagState;
        auto trees=candidate.flagEdits()[QString::number(row)].toObject()["trees"].toArray();
        const auto draft=result();
        int index=0;
        while(index<trees.size() && trees[index].toObject()["id"]!=draft["id"])++index;
        if(index==trees.size())trees.append(draft);
        else trees[index]=draft;
        candidate.setTrees(row,trees,*project->scenePrograms());
        return candidate;
    }

    void updateSizeBadge(){
        if(mode==Mode::RetailCondition)return;
        try{
            const auto total=candidateRow().program(row).size();
            sizeBadge->setText(QString("Row total: %1 / 65,534 bytes").arg(total));
            sizeBadge->setStyleSheet(total>56000?"QLabel { color:#b45309; font-size:11px; }":"QLabel { color:#5c4326; font-size:11px; }");
        }catch(const std::exception &e){
            sizeBadge->setText(QString("Validation: %1").arg(QString::fromUtf8(e.what())));
            sizeBadge->setStyleSheet("QLabel { color:#f87171; font-size:11px; }");
        }
    }
    void testDraft(){
        try{
            auto draft=result();
            draft.remove("relativeTo");
            const auto base=flagState.authoredBase(row);
            QByteArray draftEnemies;
            if (EventAuthoring::hasSoloRecruitNodes(QJsonObject{{QString::number(row), QJsonObject{{"trees", QJsonArray{draft}}}}})) {
                project->loadScenarios();
                if (project->scenarios() && project->hasClassData())
                    draftEnemies = project->scenarios()->plan(project->classData()).enemies;
                if (draftEnemies.isEmpty())
                    draftEnemies = ScenarioResources::load(project->rom()).enemyData();
                EventAuthoring::appendSoloRecruitTemplates(
                    QJsonObject{{QString::number(row), QJsonObject{{"trees", QJsonArray{draft}}}}},
                    draftEnemies);
            }
            const auto compiled=EventAuthoring::compile(base,row,QJsonArray{draft},{},draftEnemies.isEmpty()?nullptr:&draftEnemies);
            const auto entries=EventAuthoring::entries(base,row,QJsonArray{draft},{});
            const int entry=entries.value(draft["id"].toString(),-1);
            if(entry<0)throw Error("The draft has no executable entry.");
            EventSimulationState st;
            const int grp=draft["group"].toInt();
            const int tgt=draft["target"].toInt(-1);
            if(tgt>=0){if(grp<=2)st.targetTown=tgt;else st.targetSquad=tgt;}
            const auto sim=EventSimulator::simulateProgram(compiled,row,grp,st,entry,{{entry,draft["id"].toString()}},{{entry,draft["name"].toString()}});
            QStringList lines;
            lines<<QString("Row %1 · %2 · %3 · Isolated draft only").arg(row).arg(trigger->currentText(),draft["name"].toString());
            lines<<"Default mock inputs with the draft target. Other rules and retail gates are excluded.";
            lines<<QString("Status: %1 (%2 steps)").arg(sim.status).arg(sim.totalSteps);
            for(const auto &sc:sim.scenesPlayed)lines<<QString("Play Cutscene %1").arg(sc.selector);
            for(auto it=sim.flagChanges.cbegin();it!=sim.flagChanges.cend();++it)lines<<QString("%1 Flag %2").arg(it.value()?"SET":"CLEAR").arg(it.key());
            for(const auto &ic:sim.itemChanges)lines<<QString("%1 %2 #%3 (count %4)").arg(ic.delta>=0?QString("+%1").arg(ic.delta):QString::number(ic.delta)).arg(ic.inventory).arg(ic.itemId).arg(ic.newCount);
            for(const auto &rc:sim.recruits)lines<<QString("Recruit template #%1").arg(rc.templateId);
            if(sim.gothDelta!=0)lines<<QString("Goth %1%2").arg(sim.gothDelta>0?"+":"").arg(sim.gothDelta);
            if(sim.chaosAfter!=sim.chaosBefore)lines<<QString("Chaos Frame %1 -> %2").arg(sim.chaosBefore).arg(sim.chaosAfter);
            if(lines.size()==3)lines<<"No side effects triggered under default mock state.";
            QMessageBox::information(this,"Draft Simulation Result",lines.join("\n"));
        }catch(const std::exception &e){QMessageBox::warning(this,"Test draft",QString::fromUtf8(e.what()));}
    }
    QJsonObject result()const{auto out=original;if(out["id"].toString().isEmpty())out["id"]=QUuid::createUuid().toString(QUuid::WithoutBraces);out["name"]=name->text().trimmed();out["group"]=trigger->currentData().toInt();out["target"]=target->isEnabled()?target->currentData().toInt():-1;out["after"]=position->currentIndex()==1;if(relative->currentIndex()>0)out["relativeTo"]=QJsonValue::fromVariant(relative->currentData());else out.remove("relativeTo");out["nodes"]=nodes(tree->invisibleRootItem());return out;}
    QJsonArray nodes(QTreeWidgetItem *parent)const{QJsonArray out;for(int i=0;i<parent->childCount();++i)out<<serialize(parent->child(i));return out;}
    QJsonObject serialize(QTreeWidgetItem *item)const{auto n=item->data(0,Qt::UserRole).toJsonObject();const auto type=n["type"].toString();
        if(type=="if"){n["condition"]=serialize(item->child(0));n["then"]=nodes(item->child(1));n["else"]=nodes(item->child(2));}
        else if(type=="choice"){
            QJsonArray branches;
            QJsonArray otherwise;
            for(int c=0;c<item->childCount();++c){
                auto *ch=item->child(c);
                const auto meta=ch->data(0,Qt::UserRole).toJsonObject();
                if(meta["isOtherwise"].toBool()){otherwise=nodes(ch);}
                else {QJsonObject b=meta;b["nodes"]=nodes(ch);branches.append(b);}
            }
            n["branches"]=branches;n["otherwise"]=otherwise;
        }
        else if(type=="all"||type=="any")n["conditions"]=nodes(item);else if(type=="not")n["condition"]=serialize(item->child(0));return n;}
    void rebindBranchWidgets(QTreeWidgetItem *parent){
        for(int i=0;i<parent->childCount();++i){
            auto *child=parent->child(i);
            if(child->data(0,Qt::UserRole+1)=="branch" && !tree->itemWidget(child,0))
                attachBranchButtons(child);
            rebindBranchWidgets(child);
        }
    }
    void attachBranchButtons(QTreeWidgetItem *branch){
        if(!branch||mode==Mode::RetailCondition)return;
        auto *host=new QWidget(tree);
        auto *hl=new QHBoxLayout(host);
        hl->setContentsMargins(0,1,4,1);
        hl->setSpacing(3);
        hl->addStretch();
        auto mkBtn=[&](const QString &txt,const QString &tip){
            auto *b=new QPushButton(txt,host);
            b->setToolTip(tip);
            b->setStyleSheet("QPushButton { padding: 1px 6px; font-size: 11px; }");
            hl->addWidget(b);
            return b;
        };
        auto *bScene=mkBtn("+ Cutscene","Append a Play cutscene step inside this branch.");
        auto *bAction=mkBtn("+ Action","Choose an action (Set Flag, Recruit, Goth, Squad state…) to append inside this branch.");
        auto *bIf=mkBtn("+ IF","Append a nested IF / ELSE inside this branch.");
        connect(bScene,&QPushButton::clicked,this,[this,branch]{
            tree->setCurrentItem(branch);
            auto v=actionDefault("scene");
            v["scene"]=preferredEventSceneSelector(project,row,trigger->currentData().toInt());
            addNode(v);
        });
        connect(bAction,&QPushButton::clicked,this,[this,branch]{
            tree->setCurrentItem(branch);
            const auto type=chooseAction(this,row,trigger->currentData().toInt());
            if(!type.isEmpty()){
                auto v=actionDefault(type);
                if(type=="scene")v["scene"]=preferredEventSceneSelector(project,row,trigger->currentData().toInt());
                if(type=="flag"&&lastCreatedFlag_>=0)v["flag"]=lastCreatedFlag_;
                addNode(v);
            }
        });
        connect(bIf,&QPushButton::clicked,this,[this,branch]{
            tree->setCurrentItem(branch);
            addNode(actionDefault("if"));
        });
        branch->setSizeHint(0,QSize(0,26));
        tree->setItemWidget(branch,0,host);
    }
    void append(QTreeWidgetItem *parent,QJsonObject n,const QString &role){auto item=new QTreeWidgetItem(parent);item->setData(0,Qt::UserRole,n);item->setData(0,Qt::UserRole+1,role);
        auto flags=item->flags()&~(Qt::ItemIsDragEnabled|Qt::ItemIsDropEnabled);
        if(role=="node")flags|=Qt::ItemIsDragEnabled;
        item->setFlags(flags);
        title(item);
        const auto type=n["type"].toString();if(type=="if"){append(item,n["condition"].toObject(),"condition");for(const auto &key:{"then","else"}){auto branch=new QTreeWidgetItem(item,{QString(key).toUpper()});branch->setData(0,Qt::UserRole+1,"branch");branch->setFlags((branch->flags()&~Qt::ItemIsDragEnabled)|Qt::ItemIsDropEnabled);attachBranchButtons(branch);for(const auto &v:n[key].toArray())append(branch,v.toObject(),"node");}}
        else if(type=="choice"){
            for(const auto &bv:n["branches"].toArray()){
                const auto b=bv.toObject();
                const int ans=b["answer"].toInt(1);
                const QString lbl=b["label"].toString().isEmpty()?QString("CHOICE (answer %1)").arg(ans):QString("%1 (answer %2)").arg(b["label"].toString()).arg(ans);
                auto *branch=new QTreeWidgetItem(item,{lbl});
                QJsonObject meta{{"answer",ans}};if(b.contains("label"))meta["label"]=b["label"];
                branch->setData(0,Qt::UserRole,meta);branch->setData(0,Qt::UserRole+1,"branch");
                branch->setFlags((branch->flags()&~Qt::ItemIsDragEnabled)|Qt::ItemIsDropEnabled);
                attachBranchButtons(branch);
                for(const auto &nv:b["nodes"].toArray())append(branch,nv.toObject(),"node");
            }
            auto *other=new QTreeWidgetItem(item,{"OTHERWISE"});
            other->setData(0,Qt::UserRole,QJsonObject{{"isOtherwise",true}});
            other->setData(0,Qt::UserRole+1,"branch");
            other->setFlags((other->flags()&~Qt::ItemIsDragEnabled)|Qt::ItemIsDropEnabled);
            attachBranchButtons(other);
            for(const auto &nv:n["otherwise"].toArray())append(other,nv.toObject(),"node");
        }
        else if(type=="all"||type=="any")for(const auto &v:n["conditions"].toArray())append(item,v.toObject(),"condition");else if(type=="not")append(item,n["condition"].toObject(),"condition");}
    void wrapSelectedInIf(){
        auto *cur=tree->currentItem();
        if(cur && cur->data(0,Qt::UserRole+1)=="node"){
            auto *parent=cur->parent()?cur->parent():tree->invisibleRootItem();
            const int idx=parent->indexOfChild(cur);
            const auto wrapped=serialize(cur);
            QJsonObject ifNode=actionDefault("if");
            if(lastCreatedFlag_>=0){
                auto c=ifNode["condition"].toObject();
                c["flag"]=lastCreatedFlag_;
                ifNode["condition"]=c;
            }
            ifNode["then"]=QJsonArray{wrapped};
            append(parent,ifNode,"node");
            auto *replacement=parent->takeChild(parent->childCount()-1);
            parent->insertChild(idx,replacement);
            delete cur;
            replacement->setExpanded(true);
            for(int i=0;i<replacement->childCount();++i)replacement->child(i)->setExpanded(true);
            tree->setCurrentItem(replacement->child(0));
            error->clear();
            return;
        }
        const auto existing=nodes(tree->invisibleRootItem());
        if(existing.isEmpty()){addNode(actionDefault("if"));return;}
        tree->clear();
        QJsonObject ifNode=actionDefault("if");
        if(lastCreatedFlag_>=0){
            auto c=ifNode["condition"].toObject();
            c["flag"]=lastCreatedFlag_;
            ifNode["condition"]=c;
        }
        ifNode["then"]=existing;
        append(tree->invisibleRootItem(),ifNode,"node");
        tree->expandAll();
        tree->setCurrentItem(tree->topLevelItem(0)->child(0));
        error->clear();
    }
    void applyLiberationPreset(){
        try{
            QString rawTown=target->currentText().trimmed();
            const int bracket=rawTown.lastIndexOf(" [");
            if(bracket>0)rawTown=rawTown.left(bracket).trimmed();
            if(rawTown.isEmpty()||rawTown=="Any")rawTown="Town";
            const QString baseFlagName=QString("%1 liberation scene played").left(80).arg(rawTown);
            int flagId=-1;
            const auto choices=flagState.flagChoices(row);
            for(auto it=choices.cbegin();it!=choices.cend();++it){
                if(it.key()>=256 && it.value().contains(baseFlagName,Qt::CaseInsensitive)){
                    flagId=it.key();
                    break;
                }
            }
            if(flagId<0){
                QString candidate=baseFlagName;
                int suffix=2;
                while(flagId<0){
                    try{flagId=flagState.createFlag(candidate);}
                    catch(const Error &){candidate=QString("%1 %2").arg(baseFlagName).arg(suffix++);}
                }
            }
            lastCreatedFlag_=flagId;
            QJsonObject sceneStep{{"type","scene"},{"scene",preferredEventSceneSelector(project,row,1)}};
            std::function<void(const QJsonArray &)> findExistingScene=[&](const QJsonArray &arr){
                for(const auto &v:arr){
                    const auto o=v.toObject();
                    if(o["type"]=="scene"){sceneStep=o;return;}
                    if(o["type"]=="if"){findExistingScene(o["then"].toArray());findExistingScene(o["else"].toArray());}
                }
            };
            findExistingScene(nodes(tree->invisibleRootItem()));
            QJsonObject preset{
                {"type","if"},
                {"condition",QJsonObject{
                    {"type","all"},
                    {"conditions",QJsonArray{
                        QJsonObject{{"type","flag"},{"flag",flagId},{"value",0},{"comparison",10}},
                        QJsonObject{{"type","squadState"},{"value",1},{"comparison",10}}
                    }}
                }},
                {"then",QJsonArray{
                    QJsonObject{{"type","flag"},{"flag",flagId},{"value",1}},
                    sceneStep
                }},
                {"else",QJsonArray{}}
            };
            tree->clear();
            append(tree->invisibleRootItem(),preset,"node");
            tree->expandAll();
            if(name->text().trimmed().isEmpty()||name->text().trimmed()=="New event"||name->text().trimmed()=="New cutscene rule")
                name->setText(QString("%1 liberation").arg(rawTown));
            auto *thenBranch=tree->topLevelItem(0)->child(1);
            if(thenBranch && thenBranch->childCount()>=2)
                tree->setCurrentItem(thenBranch->child(1));
            else
                tree->setCurrentItem(tree->topLevelItem(0));
            error->clear();
        }catch(const std::exception &e){error->setText(QString::fromUtf8(e.what()));}
    }
    void refreshAnswerLabels(QTreeWidgetItem *parent){
        QJsonObject previous;
        for(int i=0;i<parent->childCount();++i){
            auto *item=parent->child(i);const auto node=item->data(0,Qt::UserRole).toJsonObject();
            if(node["type"]=="if" && item->childCount()==3){
                const auto labels=eventAnswerBranches(*project,previous,serialize(item->child(0)));
                for(int side=0;side<2;++side){
                    auto *branch=item->child(side+1);
                    const auto title=labels.isEmpty()?(side?QString("ELSE"):QString("THEN")):labels[side];
                    if(branch->text(0)!=title)branch->setText(0,title);
                    refreshAnswerLabels(branch);
                }
            }
            previous=node;
        }
    }
    void title(QTreeWidgetItem *item){const auto n=item->data(0,Qt::UserRole).toJsonObject();item->setText(0,item->data(0,Qt::UserRole+1)=="condition"?conditionText(n,row,&flagState):eventTreeSummary(n,row,&flagState,project));}
    void addQuestion(){
        project->loadDialogues();QDialog picker(this);picker.setWindowTitle("Choose a question");picker.resize(660,460);
        auto layout=new QVBoxLayout(&picker);auto search=new QLineEdit;search->setPlaceholderText("Find a scene or answer…");layout->addWidget(search);
        auto list=new QListWidget;list->setObjectName("eventQuestions");list->setWordWrap(true);layout->addWidget(list);
        const auto names=scenes(project);
        for(int selector:EventFlow::questionSelectors(*project->scenePrograms())){
            const auto answers=EventFlow::questionAnswers(selector,*project->scenePrograms(),*project->dialogues());
            if(answers.size()!=2)continue;
            auto item=new QListWidgetItem(names.value(selector,QString::number(selector))+"\n"+answers[0].second+" / "+answers[1].second,list);
            item->setData(Qt::UserRole,selector);item->setData(Qt::UserRole+1,answers[0].first);
        }
        auto buttons=new QDialogButtonBox(QDialogButtonBox::Ok|QDialogButtonBox::Cancel);layout->addWidget(buttons);
        list->setCurrentRow(0);buttons->button(QDialogButtonBox::Ok)->setEnabled(list->currentItem()!=nullptr);
        connect(search,&QLineEdit::textChanged,&picker,[=](const QString &text){
            int first=-1;for(int i=0;i<list->count();++i){auto item=list->item(i);item->setHidden(!item->text().contains(text,Qt::CaseInsensitive));if(!item->isHidden()&&first<0)first=i;}
            list->setCurrentRow(first);buttons->button(QDialogButtonBox::Ok)->setEnabled(first>=0);
        });
        connect(list,&QListWidget::itemDoubleClicked,&picker,&QDialog::accept);
        connect(buttons,&QDialogButtonBox::accepted,&picker,&QDialog::accept);connect(buttons,&QDialogButtonBox::rejected,&picker,&QDialog::reject);
        if(picker.exec()!=QDialog::Accepted || !list->currentItem())return;
        const auto item=list->currentItem();
        for(const auto &step:eventQuestionSteps(item->data(Qt::UserRole).toInt(),item->data(Qt::UserRole+1).toInt()))addNode(step.toObject());
    }
    void addNode(QJsonObject n){
        const auto campaign=NewCampaign::settings(flagState);
        if(n["type"]=="startingArmy"&&!campaign.isEmpty())n["army"]=campaign["army"];
        auto previous=tree->currentItem();auto parent=previous;while(parent&&parent->data(0,Qt::UserRole+1)!="branch"){
        if(parent->data(0,Qt::UserRole).toJsonObject()["type"]=="if"){parent=parent->child(1);break;}parent=parent->parent();}
        if(!parent)parent=tree->invisibleRootItem();append(parent,n,"node");parent->setExpanded(true);auto item=parent->child(parent->childCount()-1);
        const int neighbor=previous?parent->indexOfChild(previous):-1;
        if(neighbor>=0&&previous->data(0,Qt::UserRole+1)=="node"){
            parent->takeChild(parent->indexOfChild(item));parent->insertChild(neighbor+1,item);
        }
        item->setExpanded(true);tree->setCurrentItem(n["type"]=="if"?item->child(0):item);}
    void showFields(){if(auto old=details->takeWidget())old->deleteLater();auto widget=new QWidget;auto form=new QFormLayout(widget);details->setWidget(widget);auto item=tree->currentItem();if(!item){form->addRow(new QLabel("Add a condition or action to start."));return;}
        if(item->data(0,Qt::UserRole+1)=="branch"){
            auto *parent=item->parent();
            const auto meta=item->data(0,Qt::UserRole).toJsonObject();
            if(parent && parent->data(0,Qt::UserRole).toJsonObject()["type"]=="choice" &&
               !meta["isOtherwise"].toBool()){
                auto updateBranchLabel=[item]{
                    const auto m=item->data(0,Qt::UserRole).toJsonObject();
                    const int ans=m["answer"].toInt(1);
                    const QString lbl=m["label"].toString().trimmed();
                    item->setText(0,lbl.isEmpty()?QString("CHOICE (answer %1)").arg(ans):QString("%1 (answer %2)").arg(lbl).arg(ans));
                };
                auto *ansSpin=new QSpinBox;
                ansSpin->setObjectName("eventChoiceBranchAnswer");
                ansSpin->setRange(0,255);
                ansSpin->setKeyboardTracking(false);
                ansSpin->setValue(meta["answer"].toInt(1));
                form->addRow("Answer value",ansSpin);
                connect(ansSpin,&QSpinBox::valueChanged,this,[item,updateBranchLabel](int v){
                    auto m=item->data(0,Qt::UserRole).toJsonObject();
                    m["answer"]=v;
                    item->setData(0,Qt::UserRole,m);
                    updateBranchLabel();
                });
                auto *labelEdit=new QLineEdit(meta["label"].toString());
                labelEdit->setObjectName("eventChoiceBranchLabel");
                labelEdit->setPlaceholderText("Optional branch label");
                form->addRow("Branch label",labelEdit);
                connect(labelEdit,&QLineEdit::textChanged,this,[item,updateBranchLabel](const QString &t){
                    auto m=item->data(0,Qt::UserRole).toJsonObject();
                    if(t.trimmed().isEmpty())m.remove("label");
                    else m["label"]=t;
                    item->setData(0,Qt::UserRole,m);
                    updateBranchLabel();
                });
                int nonOther=0;
                for(int i=0;i<parent->childCount();++i)
                    if(!parent->child(i)->data(0,Qt::UserRole).toJsonObject()["isOtherwise"].toBool())++nonOther;
                auto *delBranch=new QPushButton("Remove this choice branch");
                delBranch->setObjectName("eventChoiceBranchRemove");
                delBranch->setEnabled(nonOther>1);
                form->addRow(delBranch);
                connect(delBranch,&QPushButton::clicked,this,[this,item,parent]{
                    int count=0;
                    for(int i=0;i<parent->childCount();++i)
                        if(!parent->child(i)->data(0,Qt::UserRole).toJsonObject()["isOtherwise"].toBool())++count;
                    if(count<=1)return;
                    delete item;
                    title(parent);
                    tree->setCurrentItem(parent);
                });
                form->addRow(new QLabel("Add actions inside this choice arm using the buttons on the tree row."));
                return;
            }
            form->addRow(new QLabel("Add actions or another IF / ELSE here."));
            return;
        }
        const auto n=item->data(0,Qt::UserRole).toJsonObject();const auto type=n["type"].toString();const bool condition=item->data(0,Qt::UserRole+1)=="condition";
        auto set=[this,item](const QString &key,int value){auto n=item->data(0,Qt::UserRole).toJsonObject();n[key]=value;item->setData(0,Qt::UserRole,n);title(item);};
        auto number=[&](QString key,QString label,int lo,int hi,int initial=0){auto spin=new QSpinBox;spin->setKeyboardTracking(false);spin->setRange(lo,hi);spin->setValue(n[key].toInt(initial));form->addRow(label,spin);connect(spin,&QSpinBox::valueChanged,this,[set,key](int value){set(key,value);});return spin;};
        auto choice=[&](QString key,QString label,QMap<int,QString> options,int initial=0,bool ids=true){auto combo=new QComboBox;combo->setEditable(true);combo->setInsertPolicy(QComboBox::NoInsert);combo->setMinimumContentsLength(22);combo->setSizeAdjustPolicy(QComboBox::AdjustToMinimumContentsLengthWithIcon);
            combo->completer()->setFilterMode(Qt::MatchContains);combo->completer()->setCaseSensitivity(Qt::CaseInsensitive);
            const int value=n[key].toInt(initial);if(!options.contains(value))options[value]=QString("ID %1").arg(value);for(auto [id,text]:options.asKeyValueRange())combo->addItem(text+(ids&&key!="flag"?QString(" [%1]").arg(id):QString{}),id);
            combo->setCurrentIndex(combo->findData(value));
            if(key=="flag"){
                combo->setObjectName("eventTreeFlag");auto field=new QHBoxLayout;field->addWidget(combo,1);
                auto create=new QPushButton("Create flag…");create->setObjectName("eventTreeCreateFlag");field->addWidget(create);form->addRow(label,field);
                connect(create,&QPushButton::clicked,this,[this,set,key,combo]{
                    int nextCustomId=256;
                    const auto existingFlags=flagState.flagChoices(row);
                    while(existingFlags.contains(nextCustomId))++nextCustomId;
                    QInputDialog prompt(this);
                    prompt.setWindowTitle("Create flag");
                    prompt.setLabelText(QString("Flag name (allocates custom Flag %1):").arg(nextCustomId));
                    prompt.setMinimumWidth(420);
                    if(prompt.exec()!=QDialog::Accepted)return;
                    const auto text=prompt.textValue();
                    try{
                        const int id=flagState.createFlag(text);
                        lastCreatedFlag_=id;
                        combo->clear();
                        for(auto [flag,label]:flagState.flagChoices(row).asKeyValueRange())combo->addItem(label,flag);
                        combo->setCurrentIndex(combo->findData(id));set(key,id);error->clear();
                    }catch(const std::exception &e){error->setText(QString::fromUtf8(e.what()));}
                });
            }else if(key=="scene"){
                combo->setObjectName("eventTreeSceneCombo");
                combo->setMinimumContentsLength(26);
                combo->setSizePolicy(QSizePolicy::Expanding,QSizePolicy::Fixed);
                auto field=new QHBoxLayout;field->addWidget(combo,1);
                auto createSceneBtn=new QPushButton("New cutscene…");
                createSceneBtn->setObjectName("eventTreeCreateScene");
                createSceneBtn->setToolTip("Create a blank cutscene using this scenario's stage setup and bind it here.");
                field->addWidget(createSceneBtn);
                QPushButton *openStageBtn=nullptr;
                if(allowOpenInStage){
                    openStageBtn=new QPushButton("Save && Open Stage");
                    openStageBtn->setObjectName("eventTreeOpenScene");
                    openStageBtn->setToolTip("Save this event rule and jump straight into editing the selected cutscene on Stage.");
                    field->addWidget(openStageBtn);
                }
                form->addRow(label,field);
                connect(createSceneBtn,&QPushButton::clicked,this,[this,set,key,combo]{
                    try{
                        const SceneId tmpl=inferTemplateSceneForEvent(project,row,trigger->currentData().toInt());
                        const QString curName=name->text().trimmed();
                        const bool isPlaceholderName=curName.isEmpty()||curName=="New event"||curName=="New cutscene rule";
                        const QString suggested=isPlaceholderName?QString{}:curName;
                        const auto created=CutsceneEditor::promptCreateScene(project,nullptr,this,tmpl,suggested);
                        if(!created)return;
                        const auto sels=project->scenePrograms()->resource(*created).selectors;
                        if(sels.isEmpty())return;
                        const int newSel=sels.first();
                        combo->clear();
                        for(auto [id,text]:scenes(project).asKeyValueRange())
                            combo->addItem(text+QString(" [%1]").arg(id),id);
                        combo->setCurrentIndex(combo->findData(newSel));
                        set(key,newSel);
                        const QString createdTitle=project->scenePrograms()->displayName(*created);
                        if(isPlaceholderName)
                            name->setText(createdTitle);
                        error->clear();
                    }catch(const std::exception &e){error->setText(QString::fromUtf8(e.what()));}
                });
                if(openStageBtn){
                    connect(openStageBtn,&QPushButton::clicked,this,[this,combo]{
                        requestedOpenScene=combo->currentData().toInt();
                        if(auto box=findChild<QDialogButtonBox *>())
                            if(auto okBtn=box->button(QDialogButtonBox::Ok))okBtn->click();
                    });
                }
            }else form->addRow(label,combo);
            connect(combo,&QComboBox::activated,this,[set,key,combo](int at){set(key,combo->itemData(at).toInt());});return combo;};
        if(condition){auto kinds=new QComboBox;const int group=trigger->currentData().toInt();
            bool hasCurrent=false;
            for(const auto &ct:EventAuthoring::conditionTypesFor(group)){
                kinds->addItem(QString("%1 · %2").arg(ct.group,ct.name),ct.type);
                if(ct.type==type)hasCurrent=true;
            }
            if(!hasCurrent)kinds->addItem(EventAuthoring::conditions().value(type,type),type);
            kinds->setCurrentIndex(kinds->findData(type));form->addRow("Condition",kinds);
            connect(kinds,&QComboBox::activated,this,[this,item,kinds](int at){auto parent=item->parent();const int index=parent->indexOfChild(item);const auto value=conditionDefault(kinds->itemData(at).toString());append(parent,value,"condition");auto replacement=parent->takeChild(parent->childCount()-1);parent->insertChild(index,replacement);delete item;tree->setCurrentItem(replacement);replacement->setExpanded(true);});
            if(type=="not"){
                auto *unwrapNot=new QPushButton("Unwrap NOT (keep inner condition)");
                unwrapNot->setObjectName("eventTreeUnwrapNot");
                form->addRow(unwrapNot);
                connect(unwrapNot,&QPushButton::clicked,this,[this,item]{
                    auto *parent=item->parent();
                    if(!parent || item->childCount()!=1)return;
                    const int idx=parent->indexOfChild(item);
                    auto *inner=item->takeChild(0);
                    parent->insertChild(idx,inner);
                    delete item;
                    tree->setCurrentItem(inner);
                });
                return;
            }
            if(type=="all"||type=="any")return;
        }else if(type!="if"&&type!="choice"){
            auto kinds=new QComboBox;
            kinds->setObjectName("eventTreeActionType");
            const int group=trigger->currentData().toInt();
            bool hasCurrent=false;
            for(const auto &at:EventAuthoring::actionTypesFor(row,group)){
                if(at.type=="if"||at.type=="choice")continue;
                kinds->addItem(QString("%1 · %2").arg(at.group,at.name),at.type);
                if(at.type==type)hasCurrent=true;
            }
            if(!hasCurrent)kinds->addItem(EventAuthoring::actions().value(type,type),type);
            kinds->setCurrentIndex(kinds->findData(type));
            form->addRow("Action",kinds);
            connect(kinds,&QComboBox::activated,this,[this,item,kinds](int at){
                const QString nextType=kinds->itemData(at).toString();
                if(nextType==item->data(0,Qt::UserRole).toJsonObject()["type"].toString())return;
                auto nextNode=actionDefault(nextType);
                if(nextType=="scene")nextNode["scene"]=preferredEventSceneSelector(project,row,trigger->currentData().toInt());
                item->setData(0,Qt::UserRole,nextNode);
                title(item);
                QTimer::singleShot(0,this,[this,item]{if(tree->currentItem()==item)showFields();});
            });
        }else form->addRow(new QLabel(EventAuthoring::actions().value(type,type=="if"?"Choose the condition below this IF.":type)));
        auto setStr=[this,item](const QString &key,const QString &val){auto obj=item->data(0,Qt::UserRole).toJsonObject();obj[key]=val;item->setData(0,Qt::UserRole,obj);title(item);};
        auto setBool=[this,item](const QString &key,bool val){auto obj=item->data(0,Qt::UserRole).toJsonObject();obj[key]=val;item->setData(0,Qt::UserRole,obj);title(item);};
        auto itemMap=[&](const QString &inv){
            QMap<int,QString> out;
            for(const auto &r:project->records(inv=="equipment"?Table::Items:Table::Consumables))out[r.id]=r.name;
            return out;
        };
        auto classMap=[&](){
            QMap<int,QString> out;
            for(const auto &r:project->records(Table::Classes))if(r.id>0)out[r.id]=r.name;
            return out;
        };
        if(type=="flag"){choice("flag","Flag",flagState.flagChoices(row));choice("value","State",{{0,"OFF"},{1,"ON"}},1,false);}
        else if(type=="transientFlag"){number("flag","Transient flag ID",0,255,0);choice("value","State",{{0,"OFF"},{1,"ON"}},1,false);}
        else if(type=="chaos")number("value","Chaos Frame",0,100,50);
        else if(type=="chaosDelta")number("delta","Chaos Frame change (-100..+100)",-100,100,5);
        else if(type=="answer"){number("value","Answer ID",0,255,255);form->addRow(new QLabel("Uses the answer from the preceding cutscene. Answer IDs depend on the question."));}
        else if(type=="itemCount"||type=="giveItem"||type=="takeItem"){
            auto *invCombo=new QComboBox;invCombo->addItem("Consumable (40 slots)","consumable");invCombo->addItem("Equipment (278 slots)","equipment");
            const QString curInv=n["inventory"].toString("consumable");
            invCombo->setCurrentIndex(curInv=="equipment"?1:0);
            form->addRow("Inventory",invCombo);
            connect(invCombo,&QComboBox::activated,this,[this,item,invCombo,setStr](int at){
                setStr("inventory",invCombo->itemData(at).toString());
                QTimer::singleShot(0,this,[this,item]{if(tree->currentItem()==item)showFields();});
            });
            choice("item","Item",itemMap(curInv),1);
            if(type=="itemCount")number("value","Owned quantity",0,99,1);
            else number("count","Quantity",1,99,1);
        }
        else if(type=="characterInArmy"||type=="characterAlignment"||type=="removeCharacter"){
            choice("character","Character / identity",classMap(),1);
            if(type=="characterInArmy"){
                auto *alive=new QCheckBox("Must be alive & not petrified");alive->setChecked(n["requireAlive"].toBool(true));form->addRow(alive);
                connect(alive,&QCheckBox::toggled,this,[setBool](bool v){setBool("requireAlive",v);});
                choice("value","Present",{{0,"No (not in army)"},{1,"Yes (in army)"}},1,false);
            }else if(type=="characterAlignment"){
                number("value","Alignment (0..100)",0,100,50);
            }else{
                choice("side","Roster side",{{0,"Player army"},{1,"Opposing roster"}},0,false);
            }
        }
        else if(type=="worldRoad"){
            project->loadCampaignMap();
            QMap<int,QString> roads;
            if(project->campaignMap()){
                const auto &map=*project->campaignMap();
                for(int r=1;r<=map.totalRoads();++r){
                    const auto edge=map.road(r);
                    if(edge.first&&edge.second)
                        roads[r]=QString("%1 <-> %2").arg(map.displayName(edge.first),map.displayName(edge.second));
                }
            }
            const int curRoad=n["road"].toInt(roads.isEmpty()?1:roads.firstKey());
            if(!roads.contains(curRoad))roads[curRoad]=QString("World road %1").arg(curRoad);
            auto *roadCombo=choice("road","World road",roads,curRoad);
            roadCombo->setObjectName("eventWorldRoad");
            if(condition)choice("value","Road state",{{0,"Closed"},{1,"Open"}},1,false);
            else{
                auto *open=new QCheckBox("Open / unlock road");open->setChecked(n["open"].isBool()?n["open"].toBool():n["open"].toInt(1)!=0);form->addRow(open);
                connect(open,&QCheckBox::toggled,this,[setBool](bool v){setBool("open",v);});
            }
        }
        else if(type=="worldLocationState"){
            project->loadCampaignMap();QMap<int,QString> places;for(int id=1;id<=40;++id)if(project->campaignMap()->position(id).x())places[id]=project->campaignMap()->displayName(id);
            choice("location","Map location",places,6);
            choice("state","Location state",{{0,"Hidden (0)"},{1,"Cleared / normal (1)"},{2,"Active scenario (2)"},{3,"Special (3)"}},1,false);
            auto *marker=new QComboBox;
            marker->setObjectName("eventWorldLocationMarker");
            marker->addItem("Leave unchanged","");
            marker->addItem("Set active marker ON","on");
            marker->addItem("Clear active marker OFF","off");
            const QString curMarker=!n.contains("activeMarker")?QString{}:(n["activeMarker"].isBool()?n["activeMarker"].toBool():n["activeMarker"].toInt()!=0)?QString("on"):QString("off");
            marker->setCurrentIndex(qMax(0,marker->findData(curMarker)));
            form->addRow("Active scenario marker",marker);
            connect(marker,&QComboBox::activated,this,[this,item,marker](int at){
                auto a=item->data(0,Qt::UserRole).toJsonObject();
                const auto v=marker->itemData(at).toString();
                if(v.isEmpty())a.remove("activeMarker");
                else a["activeMarker"]=(v=="on");
                item->setData(0,Qt::UserRole,a);
                title(item);
            });
        }
        else if(type=="townOwner"){
            auto townOpts=eventTargets(project,row,2);townOpts.remove(-1);
            if(townOpts.isEmpty())number("town","Town ID",1,255,1);
            else choice("town","Town",townOpts,townOpts.firstKey());
            auto *ownerCombo=new QComboBox;ownerCombo->addItem("Player (liberated)","player");ownerCombo->addItem("Enemy (occupied)","enemy");ownerCombo->addItem("Neutral (unclaimed)","neutral");
            const QString curOwner=n["owner"].toString("player");
            ownerCombo->setCurrentIndex(curOwner=="enemy"?1:curOwner=="neutral"?2:0);
            form->addRow("Owner",ownerCombo);
            connect(ownerCombo,&QComboBox::activated,this,[ownerCombo,setStr](int at){setStr("owner",ownerCombo->itemData(at).toString());});
            if(condition)choice("value","Matches owner",{{0,"No"},{1,"Yes"}},1,false);
        }
        else if(type=="calendar"){
            auto *fCombo=new QComboBox;fCombo->addItem("Year","year");fCombo->addItem("Month","month");fCombo->addItem("Day","day");
            const QString curF=n["field"].toString("month");
            fCombo->setCurrentIndex(curF=="year"?0:curF=="day"?2:1);
            form->addRow("Calendar field",fCombo);
            connect(fCombo,&QComboBox::activated,this,[fCombo,setStr](int at){setStr("field",fCombo->itemData(at).toString());});
            number("value","Value",0,999,1);
        }
        else if(type=="goth"&&condition){
            number("amount","Required Goth",0,65535,1000);
            choice("comparison","Test",{{14,"At least (>=)"},{13,"Less than (<)"}},14,false);
        }
        else if(type=="random"){
            number("chance","Trigger chance (%)",1,99,50);
        }
        else if(type=="sceneSubstitution"){
            auto *sCombo=new QComboBox;sCombo->addItem("Reward / text token","rewardText");sCombo->addItem("Primary class portrait","primaryClass");sCombo->addItem("Secondary class sprite","secondaryClass");
            const QString curS=n["slot"].toString("rewardText");
            sCombo->setCurrentIndex(curS=="primaryClass"?1:curS=="secondaryClass"?2:0);
            form->addRow("Substitution slot",sCombo);
            connect(sCombo,&QComboBox::activated,this,[sCombo,setStr](int at){setStr("slot",sCombo->itemData(at).toString());});
            number("index","Slot index (255 = reward token)",0,255,255);
            number("value","Token / ID value",0,65535,0);
        }
        else if(type=="historyEntry"){
            number("entry","History entry ID",0,255,0);
        }
        else if(type=="reportSection"){
            number("section","Report section ID",0,1023,0);
            auto *inc=new QCheckBox("Include / unlock section");inc->setChecked(n["include"].toBool(true));form->addRow(inc);
            connect(inc,&QCheckBox::toggled,this,[setBool](bool v){setBool("include",v);});
        }
        else if(type=="reportVariant"){
            number("subject","Report subject ID",0,255,0);
            number("variant","Text variant ID",0,255,1);
        }
        else if(type=="reportScene"){
            number("scene","Report grid scene ID",0,255,0);
        }
        else if(type=="promoteClass"){
            choice("matchClass","Matching class",classMap(),1);
            choice("newPrimary","New primary class",classMap(),1);
            QMap<int,QString> sec=classMap();sec[0]="None (0)";
            choice("newSecondary","New secondary class",sec,0);
        }
        else if(type=="transitionRequest"){
            auto *tokCombo=new QComboBox;
            tokCombo->addItem("Return to world map (3)",3);
            tokCombo->addItem("Open post-mission save menu (27)",27);
            const int curTok=n["token"].toInt(3);
            if(tokCombo->findData(curTok)<0)tokCombo->addItem(QString("Transition token %1").arg(curTok),curTok);
            tokCombo->setCurrentIndex(tokCombo->findData(curTok));
            form->addRow("Transition",tokCombo);
            connect(tokCombo,&QComboBox::activated,this,[set,tokCombo](int at){set("token",tokCombo->itemData(at).toInt());});
        }
        else if(type=="rawStep"){
            auto *lbl=new QLabel(QString("Preserved retail bytecode: %1").arg(n["hex"].toString()));
            lbl->setWordWrap(true);
            form->addRow(lbl);
        }
        else if(type=="choice"){
            choice("scene","Question cutscene",scenes(project));
            auto *addArm=new QPushButton("+ Add choice branch");
            addArm->setObjectName("eventChoiceAddBranch");
            form->addRow(addArm);
            connect(addArm,&QPushButton::clicked,this,[this,item]{
                QSet<int> used;
                int insertAt=item->childCount();
                for(int i=0;i<item->childCount();++i){
                    const auto m=item->child(i)->data(0,Qt::UserRole).toJsonObject();
                    if(m["isOtherwise"].toBool()){insertAt=i;break;}
                    used.insert(m["answer"].toInt(-1));
                }
                int nextAns=1;
                while(used.contains(nextAns) && nextAns<255)++nextAns;
                const QString lbl=QString("Option %1").arg(insertAt+1);
                auto *branch=new QTreeWidgetItem();
                branch->setText(0,QString("%1 (answer %2)").arg(lbl).arg(nextAns));
                branch->setData(0,Qt::UserRole,QJsonObject{{"answer",nextAns},{"label",lbl}});
                branch->setData(0,Qt::UserRole+1,"branch");
                branch->setFlags((branch->flags()&~Qt::ItemIsDragEnabled)|Qt::ItemIsDropEnabled);
                item->insertChild(insertAt,branch);
                attachBranchButtons(branch);
                item->setExpanded(true);
                title(item);
                tree->setCurrentItem(branch);
            });
            form->addRow(new QLabel("Select any CHOICE arm on the left to edit its answer value, label, or actions."));
        }
        else if(type=="squad"||type=="town"){auto options=eventTargets(project,row,type=="town"?2:3);options.remove(-1);choice("value",type=="town"?"Town":"Squad",options,1);}
        else if(type=="squadState"&&condition)choice("value","Squad state",{{0,"Absent · friendly"},{1,"Present · friendly"},{128,"Absent · hostile"},{129,"Present · hostile"}},1,false);
        else if(type=="visitingLeaderReady"&&condition){
            choice("value","Visiting leader",{{1,"Alive & unpetrified (friendly squad)"},{0,"Dead, petrified, or non-friendly"}},1,false);
            auto *hint=new QLabel("Checks the contacting squad (0xFE) is present & friendly and its slot-0 leader has HP > 0 without Petrification.");
            hint->setWordWrap(true);
            hint->setStyleSheet("QLabel { color:#5a4631; font-size:11px; }");
            form->addRow(hint);
        }
        else if(type=="targetLeaderDefeated"&&condition){
            choice("value","Target leader",{{1,"Defeated or petrified (HP = 0 or Petrified)"},{0,"Still alive & unpetrified"}},1,false);
            auto *hint=new QLabel("Required for Unit Defeat rules: Group 4 runs every battle round, so this ensures the cutscene waits until the target squad's leader actually falls.");
            hint->setWordWrap(true);
            hint->setStyleSheet("QLabel { color:#5a4631; font-size:11px; }");
            form->addRow(hint);
        }
        else if(type=="deathSubject"){
            QMap<int,QString> subjects=classMap();
            subjects[0]="0 · Disable scripted death handoff";
            subjects[255]="255 · Dying squad leader (standard)";
            choice("subject","Death subject (0xE4)",subjects,255);
            auto *hint=new QLabel("Writes property 0xE4 right before a defeat cutscene so the battle engine hands the death sequence cleanly to the cutscene.");
            hint->setWordWrap(true);
            hint->setStyleSheet("QLabel { color:#5a4631; font-size:11px; }");
            form->addRow(hint);
        }
        else if(type=="squadState"){
            auto options=eventTargets(project,row,3);options.remove(-1);
            if(options.isEmpty())number("squad","Squad ID",0,255,1);
            else choice("squad","Squad",options,options.firstKey());
            const bool initPresent=n["present"].isBool()?n["present"].toBool():n["present"].toInt(1)!=0;
            const bool initHostile=n["hostile"].isBool()?n["hostile"].toBool():n["hostile"].toInt(1)!=0;
            auto present=new QCheckBox("Present on battlefield");
            present->setObjectName("eventSquadPresent");
            present->setChecked(initPresent);
            form->addRow(present);
            auto hostile=new QCheckBox("Hostile to player");
            hostile->setObjectName("eventSquadHostile");
            hostile->setChecked(initHostile);
            form->addRow(hostile);
            connect(present,&QCheckBox::toggled,this,[this,item](bool v){auto a=item->data(0,Qt::UserRole).toJsonObject();a["present"]=v;item->setData(0,Qt::UserRole,a);title(item);});
            connect(hostile,&QCheckBox::toggled,this,[this,item](bool v){auto a=item->data(0,Qt::UserRole).toJsonObject();a["hostile"]=v;item->setData(0,Qt::UserRole,a);title(item);});
        }
        else if(type=="scene")choice("scene","Cutscene",scenes(project));
        else if(type=="startingArmy") {
            QMap<int,QString> options;
            for(const auto &v:NewCampaign::settings(flagState)["armies"].toArray()) {
                const auto a=v.toObject();options[a["id"].toInt()]=a["name"].toString();
            }
            choice("army","Starting army",options,options.isEmpty()?0:options.firstKey(),false);
        }
        else if(type=="prepareBattlefield"){
            project->loadScenarios();QMap<int,QString> maps;for(const auto &s:project->scenarios()->entries())
                if(ScenarioResources::hasScenario(project->rom(),s.key))maps[s.key]=project->scenarioName(s.key);
            choice("battlefield","Battlefield",maps,1);
            auto *breakdown=new QLabel("Included native steps: 1) Store selected scenario (0xE9), 2) Store stage resource (0xE7), 3) Remember current World Map location (0x29).");
            breakdown->setWordWrap(true);
            breakdown->setStyleSheet("QLabel { color:#5a4631; font-size:11px; }");
            form->addRow(breakdown);
        }
        else if(type=="completeMission"||type=="returnToMap"||type=="battleResults"){
            project->loadCampaignMap();QMap<int,QString> places;for(int id=1;id<=40;++id)
                if(project->campaignMap()->position(id).x())places[id]=project->campaignMap()->name(id);
            choice("location","Return to",places,1);
            if(type=="completeMission"){
                auto following=new QCheckBox("Another mission follows at this location");
                following->setChecked(n["nextMission"].toBool());form->addRow(following);
                auto saveMenu=new QCheckBox("Show post-mission / chapter-end Save Menu (token 27)");
                saveMenu->setObjectName("eventCompleteSaveMenu");
                saveMenu->setChecked(n["saveMenu"].toBool());form->addRow(saveMenu);
                auto *breakdown=new QLabel;
                breakdown->setWordWrap(true);
                breakdown->setStyleSheet("QLabel { color:#5a4631; font-size:11px; }");
                auto refreshBreakdown=[breakdown,following,saveMenu]{
                    breakdown->setText(QString("Included native steps: 1) Set location state (%1), 2) %2 active mission marker, 3) Set return World Map location (0xF9 + 0x29), 4) Reset active event row to Row 0, 5) %3.")
                        .arg(following->isChecked()?"Active / Open":"Cleared / Blue Flag",
                             following->isChecked()?"Keep":"Clear",
                             saveMenu->isChecked()?"Open Save Menu (token 27)":"Return to World Map (token 3)"));
                };
                refreshBreakdown();
                form->addRow(breakdown);
                connect(following,&QCheckBox::toggled,this,[this,item,refreshBreakdown](bool enabled){auto action=item->data(0,Qt::UserRole).toJsonObject();action["nextMission"]=enabled;item->setData(0,Qt::UserRole,action);title(item);refreshBreakdown();});
                connect(saveMenu,&QCheckBox::toggled,this,[this,item,refreshBreakdown](bool enabled){auto action=item->data(0,Qt::UserRole).toJsonObject();if(enabled)action["saveMenu"]=true;else action.remove("saveMenu");item->setData(0,Qt::UserRole,action);title(item);refreshBreakdown();});
            }
        }
        else if(type=="recruit") {
            QMap<int, QString> customTemplateNames;
            if(recruitmentTemplates.isEmpty()) {
                project->loadScenarios();
                project->loadGraduationOath();
                QByteArray gradEnemies;
                const bool hasGradSquads = project->graduationOath() && project->graduationOath()->available() &&
                                           project->graduationOath()->squadsModified();
                if (hasGradSquads) {
                    const auto baseEnemies = ScenarioResources::load(project->rom()).enemyData();
                    project->graduationOath()->resolveTemplates(baseEnemies, &gradEnemies);
                }
                if(project->scenarios() && project->hasClassData())
                    recruitmentTemplates=project->scenarios()->plan(project->classData(), hasGradSquads ? &gradEnemies : nullptr).enemies;
                if(recruitmentTemplates.isEmpty())
                    recruitmentTemplates=hasGradSquads ? gradEnemies : ScenarioResources::load(project->rom()).enemyData();
            }
            if (project->graduationOath() && project->graduationOath()->available() &&
                !project->graduationOath()->customTemplates().isEmpty()) {
                const auto baseEnemies = ScenarioResources::load(project->rom()).enemyData();
                const auto resolved = project->graduationOath()->resolveTemplates(baseEnemies);
                for (const auto &tpl : project->graduationOath()->customTemplates()) {
                    const int tid = resolved.customTemplateIds.value(tpl.id, -1);
                    if (tid >= 0) customTemplateNames.insert(tid, tpl.name);
                }
            }
            auto describeFollowers = [&](int tplId) -> QPair<int, QString> {
                const auto fullRec = readSquadRecord(recruitmentTemplates, tplId + 1);
                const auto members = squadMembers(fullRec);
                if (members.size() <= 1) return {0, {}};
                QMap<int, int> counts;
                for (int i = 1; i < members.size(); ++i)
                    counts[members[i].classId]++;
                QStringList parts;
                for (auto it = counts.cbegin(); it != counts.cend(); ++it) {
                    const int fcid = it.key();
                    const QString fname = (fcid > 0 && fcid < project->records(Table::Classes).size())
                                              ? project->record(Table::Classes, fcid).name
                                              : QString("Class %1").arg(fcid);
                    parts << QString("+%1 %2").arg(it.value()).arg(fname);
                }
                return {int(members.size()) - 1, parts.join(", ")};
            };
            const bool isSolo = n["solo"].toBool();
            auto kindCombo = new QComboBox;
            kindCombo->setObjectName("eventRecruitKind");
            kindCombo->addItem("Single character (solo)", true);
            kindCombo->addItem("Existing squad template", false);
            kindCombo->setCurrentIndex(isSolo ? 0 : 1);
            form->addRow("Recruit", kindCombo);
            connect(kindCombo, &QComboBox::activated, this, [this, item, kindCombo](int at) {
                const bool wantSolo = kindCombo->itemData(at).toBool();
                auto action = item->data(0, Qt::UserRole).toJsonObject();
                if (action["solo"].toBool() == wantSolo) return;
                if (wantSolo) {
                    const int tpl = action["template"].toInt(527);
                    int cid = action["classId"].toInt(119);
                    int lv = action["levelOffset"].toInt(0);
                    int g1 = action["gear1"].toInt(0);
                    int g2 = action["gear2"].toInt(0);
                    if (tpl >= 0 && tpl * 35 + 35 <= recruitmentTemplates.size()) {
                        const auto rec = recruitmentTemplates.mid(tpl * 35, 35);
                        if (u8(rec, 0) > 0) cid = u8(rec, 0);
                        lv = qint8(u8(rec, 1));
                        g1 = u16(rec, 2);
                        g2 = u16(rec, 4);
                    }
                    action["solo"] = true;
                    action["classId"] = cid;
                    action["levelOffset"] = lv;
                    action["gear1"] = g1;
                    action["gear2"] = g2;
                    action.remove("template");
                } else {
                    const int cid = action["classId"].toInt(119);
                    int matchTpl = 527;
                    for (int id = 0; id * 35 + 35 <= recruitmentTemplates.size();) {
                        const auto head = recruitmentTemplates.mid(id * 35, 35);
                        const int adv = independentSquad(head) ? int(readSquadRecord(recruitmentTemplates, id + 1).size() / 35) : 1;
                        if (u8(head, 0) == cid) {
                            matchTpl = id;
                            break;
                        }
                        id += adv;
                    }
                    action.remove("solo");
                    action.remove("classId");
                    action.remove("levelOffset");
                    action.remove("gear1");
                    action.remove("gear2");
                    action["template"] = matchTpl;
                }
                item->setData(0, Qt::UserRole, action);
                title(item);
                QTimer::singleShot(0, this, [this, item] { if (tree->currentItem() == item) showFields(); });
            });
            if (isSolo) {
                const int selectedClass = n["classId"].toInt(119);
                auto character = new QComboBox;
                character->setObjectName("eventRecruitCharacter");
                character->setEditable(true);
                character->setInsertPolicy(QComboBox::NoInsert);
                character->completer()->setFilterMode(Qt::MatchContains);
                character->completer()->setCaseSensitivity(Qt::CaseInsensitive);
                for (const auto &r : project->records(Table::Classes))
                    if (r.id > 0) character->addItem(r.name, r.id);
                if (character->findData(selectedClass) < 0)
                    character->addItem(QString("Class ID %1").arg(selectedClass), selectedClass);
                character->setCurrentIndex(character->findData(selectedClass));
                form->addRow("Character / class", character);
                connect(character, &QComboBox::activated, this, [set, character](int at) {
                    set("classId", character->itemData(at).toInt());
                });
                auto levelBox = number("levelOffset", "Level offset", -128, 127, 0);
                levelBox->setObjectName("eventRecruitLevelOffset");
                levelBox->setToolTip("Added to the scenario's base level (0 uses the scenario base level).");
                QMap<int, QString> gearChoices;
                gearChoices[0] = "Class default";
                for (const auto &r : project->records(Table::Items))
                    if (r.id > 0) gearChoices[r.id] = r.name;
                auto g1 = choice("gear1", "Starting gear 1", gearChoices, 0);
                g1->setObjectName("eventRecruitGear1");
                auto g2 = choice("gear2", "Starting gear 2", gearChoices, 0);
                g2->setObjectName("eventRecruitGear2");
                choice("mode", "Placement", {{1, "In reserve"}, {0, "New 1-character squad"}}, 1, false);
                auto note = new QLabel(
                    "Recruits only this single character. A dedicated 1-character template is allocated automatically on export.");
                note->setWordWrap(true);
                form->addRow(note);
            } else {
                const int selected = n["template"].toInt(527);
                const int selectedClass =
                    selected >= 0 && selected * 35 + 35 <= recruitmentTemplates.size()
                        ? u8(recruitmentTemplates, selected * 35)
                        : -1;
                QMap<int, QString> classes, variants;
                QMap<int, int> firstTemplate;
                int selectedFollowers = 0;
                QString selectedFollowerText;
                for (int id = 0; id * 35 + 35 <= recruitmentTemplates.size();) {
                    const auto record = recruitmentTemplates.mid(id * 35, 35);
                    const int adv = independentSquad(record) ? int(readSquadRecord(recruitmentTemplates, id + 1).size() / 35) : 1;
                    const int classId = u8(record, 0);
                    if ((classId <= 0 && classId != selectedClass) ||
                        classId >= project->records(Table::Classes).size()) {
                        id += adv;
                        continue;
                    }
                    classes[classId] = project->record(Table::Classes, classId).name;
                    if (!firstTemplate.contains(classId)) firstTemplate[classId] = id;
                    if (classId != selectedClass) {
                        id += adv;
                        continue;
                    }
                    const int level = qint8(u8(record, 1));
                    auto gear = [&](int offset) {
                        const int itemId = u16(record, offset);
                        return itemId == 0
                                   ? QString("Class default")
                                   : itemId < project->records(Table::Items).size()
                                         ? project->record(Table::Items, itemId).name
                                         : QString("Item ID %1").arg(itemId);
                    };
                    const auto [fCount, fText] = describeFollowers(id);
                    if (id == selected) {
                        selectedFollowers = fCount;
                        selectedFollowerText = fText;
                    }
                    const QString customPrefix = customTemplateNames.contains(id)
                                                     ? (customTemplateNames.value(id) + " · ")
                                                     : QString{};
                    variants[id] = QString("%1Template %2 · Lv %3%4 · %5 / %6 · %7")
                                       .arg(customPrefix)
                                       .arg(id)
                                       .arg(level >= 0 ? "+" : "")
                                       .arg(level)
                                       .arg(gear(2), gear(4), fCount > 0 ? fText : QString("Solo"));
                    id += adv;
                }
                auto character = new QComboBox;
                character->setObjectName("eventRecruitCharacter");
                character->setEditable(true);
                character->setInsertPolicy(QComboBox::NoInsert);
                character->completer()->setFilterMode(Qt::MatchContains);
                character->completer()->setCaseSensitivity(Qt::CaseInsensitive);
                for (auto [id, label] : classes.asKeyValueRange()) character->addItem(label, id);
                character->setCurrentIndex(character->findData(selectedClass));
                form->addRow("Character / class", character);
                connect(character, &QComboBox::activated, this,
                        [this, item, character, firstTemplate, set](int at) {
                            const int classId = character->itemData(at).toInt();
                            if (!firstTemplate.contains(classId)) return;
                            set("template", firstTemplate.value(classId));
                            QTimer::singleShot(0, this, [this, item] {
                                if (tree->currentItem() == item) showFields();
                            });
                        });
                auto preset = choice("template", "Preset", variants, 527);
                preset->setObjectName("eventRecruitPreset");
                connect(preset, &QComboBox::activated, this, [this, item](int) {
                    QTimer::singleShot(0, this, [this, item] {
                        if (tree->currentItem() == item) showFields();
                    });
                });
                choice("mode", "Placement",
                       {{0, "Form new squad (all template members)"},
                        {1, "Add all template members to reserve"}},
                       1, false);
                if (selectedFollowers > 0) {
                    auto warn = new QLabel(
                        QString("This template includes %1 follower%2 (%3). Both placement options recruit every member in the template. Switch Recruit to Single character (solo) above to recruit only the leader.")
                            .arg(selectedFollowers)
                            .arg(selectedFollowers == 1 ? "" : "s")
                            .arg(selectedFollowerText));
                    warn->setWordWrap(true);
                    form->addRow(warn);
                }
            }
        }
        else if(type=="goth")number("amount","Goth (negative = take)",-32767,32767,1);
        else if(type=="days")number("amount","Days (negative = earlier)",-32767,32767,1);
        else if(type=="program"){QMap<int,QString> programs;for(int r=1;r<SceneEvents::rowCapacity;++r){const auto name=flagState.missionName(r);if(!EventAuthoring::newMissionSlot(r)||!name.isEmpty())programs[r]=name.isEmpty()?EventScript::rowName(r):name;}choice("program","Event row",programs,4);number("clearFrom","Clear flags from",0,255,200);number("clearTo","Clear flags before",0,255,255);}
        if(condition && type!="goth" && type!="random" && (type!="flag" || n["comparison"].toInt(10)!=10)){auto options=QMap<int,QString>{{10,"Equals"},{11,"Does not equal"},{12,"Greater than"},{13,"Less than"},{14,"At least"},{15,"At most"}};if(type=="flag"||type=="squadState"||type=="visitingLeaderReady"||type=="targetLeaderDefeated"||type=="characterInArmy"||type=="worldRoad"||type=="townOwner"||type=="transientFlag")options={{10,"Is"},{11,"Is not"}};choice("comparison","Test",options,10,false);}
    }
};
}
QString eventTreeSummary(const QJsonObject &n,int row,const SceneEvents *flags,const Project *project){const auto type=n["type"].toString();if(type=="if")return "IF";if(type=="flag")return QString("%1 %2").arg(n["value"].toInt(1)?"Set":"Clear",flags?flags->flagName(n["flag"].toInt(),row):EventScript::flagName(n["flag"].toInt(),row));
    if(type=="scene") {
        const int selector=n["scene"].toInt();
        QString title=named("scene",row).value(selector,QString::number(selector));
        if(project && project->scenePrograms()) {
            const auto &programs=*project->scenePrograms();
            title=programs.replacementNames().value(programs.original().selectors().value(selector),title);
            for(const auto &scene:programs.authoredScenes())if(scene.selector==selector){title=scene.name;break;}
        }
        return "Play cutscene · "+title;
    }
    if(type=="squadState"){
        const int sq=n["squad"].toInt(0);
        const auto sqName=project?eventTargets(const_cast<Project *>(project),row,3).value(sq,QString("Squad %1").arg(sq)):named("scenario-squad",row).value(sq,QString("Squad %1").arg(sq));
        const bool p=n["present"].isBool()?n["present"].toBool():n["present"].toInt(1)!=0;
        const bool h=n["hostile"].isBool()?n["hostile"].toBool():n["hostile"].toInt(1)!=0;
        return QString("Set %1: %2, %3").arg(sqName,p?"present":"absent",h?"hostile":"friendly");
    }
    if(type=="recruit"){
        if (n["solo"].toBool()) {
            const int cid = n["classId"].toInt();
            QString cname;
            if (project && cid > 0 && cid < project->records(Table::Classes).size())
                cname = project->record(Table::Classes, cid).name;
            if (cname.isEmpty())
                cname = named("identity-class", row).value(cid, QString("Class %1").arg(cid));
            const QString placement = n["mode"].toInt(1) == 0 ? " (new squad)" : "";
            return QString("Recruit solo · %1%2").arg(cname, placement);
        }
        const int tpl=n["template"].toInt();
        QString label=named("recruitment-template",row).value(tpl);
        QByteArray ed;
        if (project) {
            if (project->scenarios() && project->hasClassData())
                ed = project->scenarios()->plan(project->classData()).enemies;
            else
                ed = ScenarioResources::load(project->rom()).enemyData();
        }
        int followers = 0;
        if(tpl>=0&&tpl*35+35<=ed.size()){
            const int cid=u8(ed,tpl*35);
            if(label.isEmpty()&&project&&cid>0&&cid<project->records(Table::Classes).size())
                label=QString("%1 (Custom Template %2)").arg(project->record(Table::Classes,cid).name).arg(tpl);
            for (int off : {13, 14, 15, 22, 23, 24})
                if (u8(ed, tpl * 35 + off) != 0) ++followers;
        }
        QString base = label.isEmpty()?QString("Template ID %1").arg(tpl):label;
        if (followers > 0)
            base += QString(" (+%1 follower%2)").arg(followers).arg(followers == 1 ? "" : "s");
        return "Add characters · " + base;
    }
    if(type=="choice")return QString("Dialogue choice · Cutscene %1 (%2 branches)").arg(n["scene"].toInt()).arg(n["branches"].toArray().size());
    if(type=="giveItem")return QString("Give %1 #%2 x%3").arg(n["inventory"].toString("consumable")).arg(n["item"].toInt()).arg(n["count"].toInt(1));
    if(type=="takeItem")return QString("Take %1 #%2 x%3").arg(n["inventory"].toString("consumable")).arg(n["item"].toInt()).arg(n["count"].toInt(1));
    if(type=="chaosDelta")return QString("Adjust Chaos Frame %1%2").arg(n["delta"].toInt()>=0?"+":"").arg(n["delta"].toInt());
    if(type=="worldRoad"){
        const int roadId=n["road"].toInt();
        QString label=QString("world road %1").arg(roadId);
        if(project && project->campaignMap() && roadId>=1 && roadId<=project->campaignMap()->totalRoads()){
            const auto edge=project->campaignMap()->road(roadId);
            if(edge.first && edge.second)
                label=QString("road · %1 <-> %2").arg(project->campaignMap()->name(edge.first),project->campaignMap()->name(edge.second));
        }
        return QString("%1 %2").arg(n["open"].toBool(true)?"Open":"Close",label);
    }
    if(type=="worldLocationState"){
        const int locId=n["location"].toInt();
        const QString place=project&&project->campaignMap()?project->campaignMap()->name(locId):named("world-location",row).value(locId,QString("Map location %1").arg(locId));
        static const QMap<int,QString> stateLabels{{0,"Hidden"},{1,"Cleared / normal"},{2,"Active scenario"},{3,"Special"}};
        const int st=n["state"].toInt(1);
        QString out=QString("Set %1 · %2").arg(place,stateLabels.value(st,QString("state %1").arg(st)));
        if(n.contains("activeMarker"))
            out+=(n["activeMarker"].isBool()?n["activeMarker"].toBool():n["activeMarker"].toInt()!=0)?" · marker ON":" · marker OFF";
        return out;
    }
    if(type=="townOwner")return QString("Set town %1 owner to %2").arg(n["town"].toInt()).arg(n["owner"].toString("player"));
    if(type=="sceneSubstitution")return QString("Set cutscene %1[%2] = %3").arg(n["slot"].toString("rewardText")).arg(n["index"].toInt(255)).arg(n["value"].toInt());
    if(type=="removeCharacter")return QString("Remove character #%1").arg(n["character"].toInt());
    if(type=="historyEntry")return QString("Record history entry #%1").arg(n["entry"].toInt());
    if(type=="reportSection")return QString("%1 report section #%2").arg(n["include"].toBool(true)?"Unlock":"Hide").arg(n["section"].toInt());
    if(type=="reportVariant")return QString("Set report subject #%1 variant %2").arg(n["subject"].toInt()).arg(n["variant"].toInt());
    if(type=="reportScene")return QString("Set report grid scene #%1").arg(n["scene"].toInt());
    if(type=="promoteClass"){
        const int m=n["matchClass"].toInt(),p=n["newPrimary"].toInt();
        auto clsName=[&](int id){return project&&id>0&&id<project->records(Table::Classes).size()?project->record(Table::Classes,id).name.simplified():QString("Class %1").arg(id);};
        return QString("Promote %1 -> %2").arg(clsName(m),clsName(p));
    }
    if(type=="transitionRequest"){
        const int tok=n["token"].toInt(3);
        return tok==3?QString("Return to world map (request 3)"):tok==27?QString("Open post-mission save menu (request 27)"):QString("Request transition %1").arg(tok);
    }
    if(type=="rawStep")return QString("Preserved retail step (%1)").arg(n["hex"].toString());
    if(type=="transientFlag")return QString("%1 transient flag %2").arg(n["value"].toInt(1)?"Set":"Clear").arg(n["flag"].toInt());
    if(type=="initializeCampaign")return "Initialize campaign settings";
    if(type=="startingArmy") {
        QString name=QString("Army %1").arg(n["army"].toInt()+1);
        if(flags)for(const auto &v:NewCampaign::settings(*flags)["armies"].toArray())
            if(v.toObject()["id"]==n["army"])name=v.toObject()["name"].toString();
        return "Use starting army · "+name;
    }
    if(type=="program"){const int id=n["program"].toInt();return "Load "+(flags&&!flags->missionName(id).isEmpty()?flags->missionName(id):EventScript::rowName(id));}
    if(type=="goth")return QString("%1 %2 Goth").arg(n["amount"].toInt()<0?"Take":"Give").arg(qAbs(n["amount"].toInt()));
    if(type=="days")return QString("Change calendar by %1 days").arg(n["amount"].toInt());
    if(type=="chaos")return QString("Set Chaos Frame to %1").arg(n["value"].toInt());
    if(type=="deathSubject"){
        const int subj=n["subject"].toInt(255);
        if(subj==255)return "Set scripted death subject · Dying squad leader (0xE4 = 255)";
        if(subj==0)return "Disable scripted death subject (0xE4 = 0)";
        return QString("Set scripted death subject · ID %1 (0xE4)").arg(subj);
    }
    if(type=="prepareBattlefield")return project?"Select battlefield · "+project->scenarioName(n["battlefield"].toInt())+" (+ remember map location)":QString("Select battlefield %1 (+ remember map location)").arg(n["battlefield"].toInt());
    if(type=="completeMission"||type=="battleResults"||type=="returnToMap"){
        const QString place=project&&project->campaignMap()?project->campaignMap()->name(n["location"].toInt()):named("world-location",row).value(n["location"].toInt(),QString("Map location %1").arg(n["location"].toInt()));
        if(type=="completeMission" && n["saveMenu"].toBool())return "Finish mission and open save menu · "+place;
        return QString(type=="battleResults"?"Open post-mission save menu":type=="returnToMap"?"Return to world map":"Finish mission and return to world map")+" · "+place;
    }
    return EventAuthoring::actions().value(type,"Unknown action · "+type);}
QString eventConditionSummary(const QJsonObject &n,int row,const SceneEvents *flags){const auto type=n["type"].toString();if(type=="all"||type=="any"){QStringList children;for(const auto &v:n["conditions"].toArray())children<<"("+eventConditionSummary(v.toObject(),row,flags)+")";return children.join(type=="all"?" AND ":" OR ");}if(type=="not")return "NOT ("+eventConditionSummary(n["condition"].toObject(),row,flags)+")";return conditionText(n,row,flags);}
QString eventTargetSummary(int row,int group,int target){return targets(row,group).value(target,QString("Target ID %1").arg(target));}
QJsonArray eventQuestionSteps(int selector,int firstAnswer){
    return {QJsonObject{{"type","scene"},{"scene",selector}},QJsonObject{{"type","if"},
        {"condition",QJsonObject{{"type","answer"},{"value",firstAnswer},{"comparison",10}}},
        {"then",QJsonArray{}},{"else",QJsonArray{}}}};
}
QStringList eventAnswerBranches(Project &project,const QJsonObject &previous,const QJsonObject &condition){
    if(previous["type"]!="scene" || condition["type"]!="answer")return {};
    const int relation=condition["comparison"].toInt(10);
    if(relation!=10 && relation!=11)return {};
    project.loadDialogues();
    const auto answers=EventFlow::questionAnswers(previous["scene"].toInt(-1),*project.scenePrograms(),*project.dialogues());
    const int value=condition["value"].toInt(255);
    if(answers.size()!=2 || (answers[0].first!=value && answers[1].first!=value))return {};
    const int yes=(answers[0].first==value)==(relation==10)?0:1;
    return {answers[yes].second,answers[1-yes].second};
}
QMap<int,QString> eventTargets(Project *p,int row,int group){
    if(group==0||group==5)return {{-1,"Any"}};
    auto out=targets(row,group);auto keys=catalog()["rows"].toObject()[QString::number(row)].toObject()["scenarioKeys"].toArray();
    if(EventAuthoring::newMissionSlot(row)&&p->sceneEvents()){
        for(auto tree:p->sceneEvents()->flagEdits()[QString::number(row)].toObject()["trees"].toArray())
            for(auto node:tree.toObject()["nodes"].toArray())if(node.toObject()["type"]=="prepareBattlefield")keys.append(node.toObject()["battlefield"]);
    }
    if(keys.size()!=1)return out;const int key=keys.first().toInt();
    if(group==3||group==4){p->loadScenarios();if(!p->scenarios()->entries().contains(key))return out;const auto &scenario=p->scenarios()->scenario(key);out={{-1,"Any"}};
        for(int i=0;i<scenario.squads.size()&&i<scenario.layout.deployments.size();++i){const int id=u8(scenario.layout.deployments[i],0)&127;const auto members=squadMembers(scenario.squads[i]);out[id]=members.isEmpty()?QString("Squad %1 (empty)").arg(id):p->record(Table::Classes,members.first().classId).name.simplified()+" squad";}
    }else {
        // Some investigation rows have a catalog key without a world-site record.
        if(key<=0 || key>=MissionTables::keyCount || !MissionTables::hasScenario(p->rom(),key))return out;
        p->loadWorld();
        const auto &sites=p->world()->scenario(key).sites;
        out={{-1,"Any"}};
        for(int i=0;i<p->world()->siteCount(key);++i)
            out[i+1]=p->world()->townName(u16(sites,1+i*4));
    }
    return out;
}
std::optional<QJsonObject> editEventTree(Project *p,int row,QJsonObject tree,QWidget *parent,QJsonObject *flagState,const QVector<int> &path,ChartTreeEdit edit,bool fromChart,int *openSceneSelector){
    if(tree["id"].toString().isEmpty())tree["id"]=QUuid::createUuid().toString(QUuid::WithoutBraces);
    const bool step=fromChart && (!path.isEmpty() || edit!=ChartTreeEdit::Edit);
    TreeDialog dialog(p,row,tree,parent,openSceneSelector!=nullptr,step?TreeDialog::Mode::ChartStep:TreeDialog::Mode::Rule);
    auto item=dialog.tree->invisibleRootItem();
    for(int child:path){item=item->child(child);if(!item)throw Error("The selected step has changed");}
    if(item&&!path.isEmpty()){dialog.tree->setCurrentItem(item);dialog.tree->scrollToItem(item);}
    if(edit!=ChartTreeEdit::Edit){
        if(path.isEmpty())dialog.tree->setCurrentItem(nullptr);
        if(edit==ChartTreeEdit::AddDecision)dialog.addNode(actionDefault("if"));
        if(edit==ChartTreeEdit::AddAction){const auto type=chooseAction(parent,row,dialog.trigger->currentData().toInt());if(type.isEmpty())return {};
            auto node=actionDefault(type);if(type=="scene")node["scene"]=preferredEventSceneSelector(p,row,dialog.trigger->currentData().toInt());
            dialog.addNode(node);}
        if(edit==ChartTreeEdit::Remove){
            if(item==dialog.tree->invisibleRootItem())throw Error("Select a step to delete");
            // A decision card represents its IF, including both branches.
            if(item->data(0,Qt::UserRole+1)=="condition"){
                while(item&&item->data(0,Qt::UserRole+1)=="condition")item=item->parent();
                if(!item)throw Error("Could not locate the selected decision");
            }
            if(item->data(0,Qt::UserRole).toJsonObject()["type"]=="if"){
                QMessageBox confirm(QMessageBox::Question,"Remove IF condition","Which branch should run in its place?",QMessageBox::Cancel,parent);
                auto yes=confirm.addButton("Keep THEN",QMessageBox::ActionRole);
                auto no=confirm.addButton("Keep ELSE",QMessageBox::ActionRole);
                auto both=confirm.addButton("Remove both branches",QMessageBox::DestructiveRole);
                confirm.exec();auto answer=confirm.clickedButton();
                if(answer!=yes&&answer!=no&&answer!=both)return {};
                if(answer!=both){
                    auto list=item->parent()?item->parent():dialog.tree->invisibleRootItem();
                    const int index=list->indexOfChild(item);
                    list->insertChildren(index,item->child(answer==yes?1:2)->takeChildren());
                }
            }
            delete item;if(flagState)*flagState=dialog.flagState.json();return dialog.result();
        }
    }
    if(step && dialog.tree->currentItem()){
        dialog.updateMode();
        dialog.setWindowTitle(dialog.tree->currentItem()->text(0));dialog.resize(610,340);
    }
    if(dialog.exec()!=QDialog::Accepted){
        if(p->scenePrograms()&&p->scenePrograms()->json()!=dialog.initialScenePrograms)
            p->setScenePrograms(dialog.initialScenePrograms);
        if(p->dialogues()&&p->dialogues()->json()!=dialog.initialDialogues)
            p->setDialogues(dialog.initialDialogues);
        return {};
    }
    if(flagState)*flagState=dialog.flagState.json();
    if(openSceneSelector)*openSceneSelector=dialog.requestedOpenScene;
    return dialog.result();
}
std::optional<QJsonObject> editEventTrigger(Project *project,int row,QJsonObject value,QWidget *parent){
    QDialog dialog(parent);dialog.setWindowTitle("Change WHEN");auto form=new QFormLayout(&dialog);auto group=new QComboBox;for(auto [id,label]:EventAuthoring::triggers().asKeyValueRange())group->addItem(label,id);group->setCurrentIndex(group->findData(value["group"].toInt()));form->addRow("Event",group);auto target=new QComboBox;form->addRow("Target",target);
    auto refresh=[&](int wanted){target->clear();for(auto [id,label]:eventTargets(project,row,group->currentData().toInt()).asKeyValueRange())target->addItem(label+(id>=0?QString(" [%1]").arg(id):QString{}),id);if(target->findData(wanted)<0)target->addItem(QString("Target ID %1").arg(wanted),wanted);target->setCurrentIndex(target->findData(wanted));target->setEnabled(group->currentData().toInt()>=1&&group->currentData().toInt()<=4&&value["guard"].toInt(-1)>=0);};refresh(value["target"].toInt(-1));QObject::connect(group,&QComboBox::activated,&dialog,[&](int){refresh(-1);});
    auto buttons=new QDialogButtonBox(QDialogButtonBox::Ok|QDialogButtonBox::Cancel);form->addRow(buttons);QObject::connect(buttons,&QDialogButtonBox::accepted,&dialog,&QDialog::accept);QObject::connect(buttons,&QDialogButtonBox::rejected,&dialog,&QDialog::reject);
    if(dialog.exec()!=QDialog::Accepted)return {};value["group"]=group->currentData().toInt();value["target"]=target->isEnabled()?target->currentData().toInt():-1;return value;
}
std::optional<QJsonObject> editRetailCondition(Project *project,int row,int group,QJsonObject gate,QWidget *parent,QJsonObject *flags){
    QJsonObject node{{"type","if"},{"condition",gate.contains("condition")?gate["condition"].toObject():conditionDefault()},
                     {"then",QJsonArray{}},{"else",QJsonArray{}}};
    QJsonObject tree{{"id","condition-editor-draft"},{"name","Additional condition"},{"group",group},{"nodes",QJsonArray{node}}};
    TreeDialog dialog(project,row,tree,parent,false,TreeDialog::Mode::RetailCondition);
    dialog.setWindowTitle("Add or edit condition");
    auto root=dialog.tree->topLevelItem(0);root->setText(0,"IF");root->child(1)->setHidden(true);root->child(2)->setHidden(true);
    dialog.tree->setCurrentItem(root->child(0));

    auto outcome=[&](const QString &key,const QString &label,const QString &fallback){
        auto box=new QComboBox;box->addItem("Check the original condition","original");box->addItem("Take the original THEN branch","yes");box->addItem("Take the original ELSE branch","no");
        box->setCurrentIndex(box->findData(gate[key].toString(fallback)));dialog.outcomes->addRow(label,box);return box;
    };
    auto yes=outcome("yes","When this is true","original"),no=outcome("no","Otherwise","no");
    if(dialog.exec()!=QDialog::Accepted)return {};
    if(flags)*flags=dialog.flagState.json();
    return QJsonObject{{"mode","if"},{"condition",dialog.result()["nodes"].toArray().first().toObject()["condition"]},
                       {"yes",yes->currentData().toString()},{"no",no->currentData().toString()}};
}
}
