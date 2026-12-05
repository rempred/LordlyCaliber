#include "app/event_tree_dialog.h"
#include "app/cutscene_editor.h"
#include "engine/event_authoring.h"
#include "engine/event_flow.h"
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
    return {{"type",type},{"flag",200},{"value",type=="answer"?255:type=="chaos"?50:1},{"comparison",10}};
}
QJsonObject actionDefault(QString type){
    if(type=="if")return {{"type",type},{"condition",conditionDefault()},{"then",QJsonArray{}},{"else",QJsonArray{}}};
    if(type=="squadState")return {{"type",type},{"squad",1},{"present",true},{"hostile",true}};
    if(type=="startingArmy")return {{"type",type},{"army",0}};
    if(type=="prepareBattlefield")return {{"type",type},{"battlefield",1}};
    if(type=="completeMission"||type=="battleResults"||type=="returnToMap")return {{"type",type},{"location",6}};
    return {{"type",type},{"flag",200},{"value",type=="chaos"?50:1},{"scene",0},{"template",527},{"mode",1},{"amount",1},{"program",4},{"clearFrom",200},{"clearTo",255}};
}
QString conditionText(const QJsonObject &n,int row,const SceneEvents *flags=nullptr){const auto type=n["type"].toString();const auto rel=QMap<int,QString>{{10,"="},{11,"≠"},{12,">"},{13,"<"},{14,"≥"},{15,"≤"}}.value(n["comparison"].toInt(10));
    if(type=="flag")return (flags?flags->flagName(n["flag"].toInt(),row):EventScript::flagName(n["flag"].toInt(),row))+" "+rel+" "+(n["value"].toInt()?"ON":"OFF");
    if(type=="all"||type=="any"||type=="not")return EventAuthoring::conditions().value(type);
    if(type=="squadState")return "Contacting squad "+rel+" "+QMap<int,QString>{{0,"absent, friendly"},{1,"present, friendly"},{128,"absent, hostile"},{129,"present, hostile"}}.value(n["value"].toInt(1));
    return EventAuthoring::conditions().value(type)+" "+rel+" "+QString::number(n["value"].toInt());
}
class TreeDialog:public QDialog {
  public:
    Project *project;int row;QJsonObject original;SceneEvents flagState;QJsonObject initialScenePrograms,initialDialogues;QByteArray recruitmentTemplates;QLineEdit *name;QComboBox *trigger,*target,*position,*relative;QWidget *placementWidget=nullptr;QLabel *placementLabel=nullptr;QLabel *placementHint=nullptr;QPushButton *liberationPresetBtn=nullptr;QTreeWidget *tree;QScrollArea *details;QLabel *error;int requestedOpenScene=-1;bool allowOpenInStage=false;int lastCreatedFlag_=-1;
    TreeDialog(Project *p,int r,QJsonObject value,QWidget *parent,bool canOpenStage=false):QDialog(parent),project(p),row(r),original(value),flagState(*p->sceneEvents()),allowOpenInStage(canOpenStage){
        p->loadScenePrograms();initialScenePrograms=p->scenePrograms()->json();
        p->loadDialogues();initialDialogues=p->dialogues()->json();
        setWindowTitle("Edit event logic");resize(1050,740);auto outer=new QVBoxLayout(this);auto when=new QFormLayout;outer->addLayout(when);
        name=new QLineEdit(value["name"].toString("New event"));name->setMaxLength(120);name->setObjectName("eventTreeName");when->addRow("Name",name);
        trigger=new QComboBox;trigger->setObjectName("eventTreeWhen");for(auto [id,label]:EventAuthoring::triggers().asKeyValueRange())if(row!=1||id==0){
            QString friendly=label;
            if(id==1)friendly+=" (automatic on capture / arrival)";
            else if(id==2)friendly+=" (manual 'Enter' menu command)";
            trigger->addItem(row==1?QString("New Game"):friendly,id);
        }
        trigger->setCurrentIndex(trigger->findData(row==1?0:value["group"].toInt(3)));when->addRow("Trigger",trigger);target=new QComboBox;target->setObjectName("eventTreeTarget");when->addRow("Target",target);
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
        if(value["id"]!="condition-editor-draft") {
            project->loadCampaignMap();
            project->loadDialogues();
            const bool origText=sha256(project->runtimeRom().bytes())=="571e83396bc81e70da4c0a20313d82dbd7dfe685f2c37418c8e27f927e2cc67a";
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
            if(liberationPresetBtn)liberationPresetBtn->setVisible(grp==1 && original["id"]!="condition-editor-draft");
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
        auto addCondition=new QPushButton("Add condition");bar->addWidget(addCondition);
        auto remove=new QPushButton("Remove");remove->setObjectName("eventTreeRemove");bar->addWidget(remove);auto up=new QPushButton("Move up"),down=new QPushButton("Move down");bar->addWidget(up);bar->addWidget(down);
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
        connect(remove,&QPushButton::clicked,this,[this]{auto item=tree->currentItem();if(!item)return;auto parent=item->parent();const auto role=item->data(0,Qt::UserRole+1).toString();
            if(role=="branch"||(role=="condition"&&parent&&(parent->data(0,Qt::UserRole+1)=="node"||parent->data(0,Qt::UserRole).toJsonObject()["type"]=="not"))){error->setText("Change this condition using its selector.");return;}delete item;});
        auto move=[this](int d){auto item=tree->currentItem();if(!item||item->data(0,Qt::UserRole+1)!="node")return;auto parent=item->parent();if(!parent)parent=tree->invisibleRootItem();const int at=parent->indexOfChild(item),to=at+d;if(to<0||to>=parent->childCount())return;parent->takeChild(at);parent->insertChild(to,item);tree->setCurrentItem(item);};
        connect(up,&QPushButton::clicked,this,[move]{move(-1);});connect(down,&QPushButton::clicked,this,[move]{move(1);});
        error=new QLabel;error->setWordWrap(true);outer->addWidget(error);auto buttons=new QDialogButtonBox(QDialogButtonBox::Ok|QDialogButtonBox::Cancel);outer->addWidget(buttons);connect(buttons,&QDialogButtonBox::rejected,this,&QDialog::reject);
        connect(buttons,&QDialogButtonBox::accepted,this,[this]{try{auto trees=project->sceneEvents()->flagEdits()[QString::number(row)].toObject()["trees"].toArray();const auto value=result();bool found=false;for(int i=0;i<trees.size();++i)if(trees[i].toObject()["id"]==value["id"]){trees[i]=value;found=true;}if(!found)trees<<value;auto events=flagState;events.setTrees(row,trees,*project->scenePrograms());accept();}catch(const std::exception &e){error->setText(QString::fromUtf8(e.what()));}});
        if(tree->topLevelItemCount())tree->setCurrentItem(tree->topLevelItem(0));else showFields();
        auto refresh=new QTimer(this);refresh->setSingleShot(true);
        auto schedule=[refresh]{refresh->start(0);};
        connect(tree->model(),&QAbstractItemModel::rowsInserted,this,schedule);
        connect(tree->model(),&QAbstractItemModel::rowsRemoved,this,schedule);
        connect(tree->model(),&QAbstractItemModel::dataChanged,this,schedule);
        connect(refresh,&QTimer::timeout,this,[this]{rebindBranchWidgets(tree->invisibleRootItem());refreshAnswerLabels(tree->invisibleRootItem());});
        refreshAnswerLabels(tree->invisibleRootItem());
    }
    QJsonObject result()const{auto out=original;if(out["id"].toString().isEmpty())out["id"]=QUuid::createUuid().toString(QUuid::WithoutBraces);out["name"]=name->text().trimmed();out["group"]=trigger->currentData().toInt();out["target"]=target->isEnabled()?target->currentData().toInt():-1;out["after"]=position->currentIndex()==1;if(relative->currentIndex()>0)out["relativeTo"]=QJsonValue::fromVariant(relative->currentData());else out.remove("relativeTo");out["nodes"]=nodes(tree->invisibleRootItem());return out;}
    QJsonArray nodes(QTreeWidgetItem *parent)const{QJsonArray out;for(int i=0;i<parent->childCount();++i)out<<serialize(parent->child(i));return out;}
    QJsonObject serialize(QTreeWidgetItem *item)const{auto n=item->data(0,Qt::UserRole).toJsonObject();const auto type=n["type"].toString();
        if(type=="if"){n["condition"]=serialize(item->child(0));n["then"]=nodes(item->child(1));n["else"]=nodes(item->child(2));}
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
        if(!branch||original["id"]=="condition-editor-draft")return;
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
        if(item->data(0,Qt::UserRole+1)=="branch"){form->addRow(new QLabel("Add actions or another IF / ELSE here."));return;}
        const auto n=item->data(0,Qt::UserRole).toJsonObject();const auto type=n["type"].toString();const bool condition=item->data(0,Qt::UserRole+1)=="condition";
        auto set=[this,item](const QString &key,int value){auto n=item->data(0,Qt::UserRole).toJsonObject();n[key]=value;item->setData(0,Qt::UserRole,n);title(item);};
        auto number=[&](QString key,QString label,int lo,int hi,int initial=0){auto spin=new QSpinBox;spin->setKeyboardTracking(false);spin->setRange(lo,hi);spin->setValue(n[key].toInt(initial));form->addRow(label,spin);connect(spin,&QSpinBox::valueChanged,this,[set,key](int value){set(key,value);});};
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
        if(condition){auto kinds=new QComboBox;auto kindsAvailable=EventAuthoring::conditions();const int group=trigger->currentData().toInt();
            if(group!=1&&group!=2)kindsAvailable.remove("town");if(group!=3&&group!=4)kindsAvailable.remove("squad");if(group<1||group>3)kindsAvailable.remove("squadState");
            if(!kindsAvailable.contains(type))kindsAvailable[type]=EventAuthoring::conditions().value(type);for(auto [id,text]:kindsAvailable.asKeyValueRange())kinds->addItem(text,id);kinds->setCurrentIndex(kinds->findData(type));form->addRow("Condition",kinds);
            connect(kinds,&QComboBox::activated,this,[this,item,kinds](int at){auto parent=item->parent();const int index=parent->indexOfChild(item);const auto value=conditionDefault(kinds->itemData(at).toString());append(parent,value,"condition");auto replacement=parent->takeChild(parent->childCount()-1);parent->insertChild(index,replacement);delete item;tree->setCurrentItem(replacement);replacement->setExpanded(true);});
            if(type=="all"||type=="any"||type=="not")return;
        }else form->addRow(new QLabel(EventAuthoring::actions().value(type,type=="if"?"Choose the condition below this IF.":type)));
        if(type=="flag"){choice("flag","Flag",flagState.flagChoices(row));choice("value","State",{{0,"OFF"},{1,"ON"}},1,false);}
        else if(type=="chaos")number("value","Chaos Frame",0,100,50);
        else if(type=="answer"){number("value","Answer ID",0,255,255);form->addRow(new QLabel("Uses the answer from the preceding cutscene. Answer IDs depend on the question."));}
        else if(type=="squad"||type=="town"){auto options=eventTargets(project,row,type=="town"?2:3);options.remove(-1);choice("value",type=="town"?"Town":"Squad",options,1);}
        else if(type=="squadState"&&condition)choice("value","Squad state",{{0,"Absent · friendly"},{1,"Present · friendly"},{128,"Absent · hostile"},{129,"Present · hostile"}},1,false);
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
        }
        else if(type=="completeMission"||type=="returnToMap"||type=="battleResults"){
            project->loadCampaignMap();QMap<int,QString> places;for(int id=1;id<=40;++id)
                if(project->campaignMap()->position(id).x())places[id]=project->campaignMap()->name(id);
            choice("location","Return to",places,1);
            if(type=="completeMission"){
                auto following=new QCheckBox("Another mission follows at this location");
                following->setChecked(n["nextMission"].toBool());form->addRow(following);
                connect(following,&QCheckBox::toggled,this,[this,item](bool enabled){auto action=item->data(0,Qt::UserRole).toJsonObject();action["nextMission"]=enabled;item->setData(0,Qt::UserRole,action);title(item);});
            }
        }
        else if(type=="recruit") {
            if(recruitmentTemplates.isEmpty()) recruitmentTemplates=ScenarioResources::load(project->rom()).enemyData();
            const int selected=n["template"].toInt(527);
            const int selectedClass=selected>=0&&selected*35+35<=recruitmentTemplates.size()?u8(recruitmentTemplates,selected*35):-1;
            QMap<int,QString> classes,variants;
            QMap<int,int> firstTemplate;
            for(int id=0;id<556&&id*35+35<=recruitmentTemplates.size();++id) {
                const int classId=u8(recruitmentTemplates,id*35);
                if((classId<=0&&classId!=selectedClass)||classId>=project->records(Table::Classes).size()) continue;
                classes[classId]=project->record(Table::Classes,classId).name;
                if(!firstTemplate.contains(classId)) firstTemplate[classId]=id;
                if(classId!=selectedClass) continue;
                const auto record=recruitmentTemplates.mid(id*35,35);
                const int level=qint8(u8(record,1));
                auto gear=[&](int offset){const int itemId=u16(record,offset);return itemId==0?QString("Class default"):itemId<project->records(Table::Items).size()?project->record(Table::Items,itemId).name:QString("Item ID %1").arg(itemId);};
                variants[id]=QString("Level offset %1%2 · %3 / %4").arg(level>=0?"+":"").arg(level).arg(gear(2),gear(4));
            }
            auto character=new QComboBox;
            character->setObjectName("eventRecruitCharacter");
            character->setEditable(true);character->setInsertPolicy(QComboBox::NoInsert);
            character->completer()->setFilterMode(Qt::MatchContains);character->completer()->setCaseSensitivity(Qt::CaseInsensitive);
            for(auto [id,label]:classes.asKeyValueRange()) character->addItem(label,id);
            character->setCurrentIndex(character->findData(selectedClass));
            form->addRow("Character / class",character);
            connect(character,&QComboBox::activated,this,[this,item,character,firstTemplate,set](int at){
                const int classId=character->itemData(at).toInt();if(!firstTemplate.contains(classId))return;
                set("template",firstTemplate.value(classId));
                QTimer::singleShot(0,this,[this,item]{if(tree->currentItem()==item)showFields();});
            });
            auto preset=choice("template","Preset",variants,527);
            preset->setObjectName("eventRecruitPreset");
            choice("mode","Create",{{0,"Squad and its characters"},{1,"Characters in reserve"}},1,false);
        }
        else if(type=="goth")number("amount","Goth (negative = take)",-32767,32767,1);
        else if(type=="days")number("amount","Days (negative = earlier)",-32767,32767,1);
        else if(type=="program"){QMap<int,QString> programs;for(int r=1;r<SceneEvents::rowCapacity;++r){const auto name=flagState.missionName(r);if(!EventAuthoring::newMissionSlot(r)||!name.isEmpty())programs[r]=name.isEmpty()?EventScript::rowName(r):name;}choice("program","Event program",programs,4);number("clearFrom","Clear flags from",0,255,200);number("clearTo","Clear flags before",0,255,255);}
        if(condition && (type!="flag" || n["comparison"].toInt(10)!=10)){auto options=QMap<int,QString>{{10,"Equals"},{11,"Does not equal"},{12,"Greater than"},{13,"Less than"},{14,"At least"},{15,"At most"}};if(type=="flag"||type=="squadState")options={{10,"Is"},{11,"Is not"}};choice("comparison","Test",options,10,false);}
    }
};
}
QString eventTreeSummary(const QJsonObject &n,int row,const SceneEvents *flags,const Project *project){const auto type=n["type"].toString();if(type=="if")return "IF";if(type=="flag")return QString("%1 %2").arg(n["value"].toInt()?"Set":"Clear",flags?flags->flagName(n["flag"].toInt(),row):EventScript::flagName(n["flag"].toInt(),row));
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
    if(type=="recruit")return "Add characters · "+named("recruitment-template",row).value(n["template"].toInt(),QString("Template ID %1").arg(n["template"].toInt()));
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
    if(type=="prepareBattlefield")return project?"Select battlefield · "+project->scenarioName(n["battlefield"].toInt()):QString("Select battlefield %1").arg(n["battlefield"].toInt());
    if(type=="completeMission"||type=="battleResults"||type=="returnToMap")return QString(type=="battleResults"?"Open post-mission save menu":type=="returnToMap"?"Return to world map":"Finish mission and return to world map")+" · "+(project&&project->campaignMap()?project->campaignMap()->name(n["location"].toInt()):named("world-location",row).value(n["location"].toInt(),QString("Map location %1").arg(n["location"].toInt())));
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
    }else {p->loadWorld();const auto &sites=p->world()->scenario(key).sites;out={{-1,"Any"}};for(int i=0;i<p->world()->siteCount(key);++i)out[i+1]=p->world()->townName(u16(sites,1+i*4));}
    return out;
}
std::optional<QJsonObject> editEventTree(Project *p,int row,QJsonObject tree,QWidget *parent,QJsonObject *flagState,const QVector<int> &path,ChartTreeEdit edit,bool fromChart,int *openSceneSelector){
    if(tree["id"].toString().isEmpty())tree["id"]=QUuid::createUuid().toString(QUuid::WithoutBraces);
    TreeDialog dialog(p,row,tree,parent,openSceneSelector!=nullptr);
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
                auto yes=confirm.addButton("Keep Yes",QMessageBox::ActionRole);
                auto no=confirm.addButton("Keep No",QMessageBox::ActionRole);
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
    if(fromChart && dialog.tree->currentItem() && (!path.isEmpty() || edit!=ChartTreeEdit::Edit)){
        // Present only the selected step's controls. The canvas remains the
        // surrounding navigation; the full event editor is available on its title.
        auto layout=static_cast<QVBoxLayout *>(dialog.layout());
        for(int i=0;i<2;++i)for(int j=0;j<layout->itemAt(i)->layout()->count();++j)
            if(auto w=layout->itemAt(i)->layout()->itemAt(j)->widget())w->hide();
        dialog.tree->hide();
        auto showCompound=[&dialog,layout]{
            const auto selected=dialog.tree->currentItem();if(!selected)return;
            bool compound=false;
            for(auto parent=selected;parent;parent=parent->parent()){
                const auto type=parent->data(0,Qt::UserRole).toJsonObject()["type"].toString();
                compound|=type=="all"||type=="any"||type=="not";
            }
            dialog.tree->setVisible(compound);
            for(int j=0;j<layout->itemAt(1)->layout()->count();++j)
                if(auto button=qobject_cast<QPushButton *>(layout->itemAt(1)->layout()->itemAt(j)->widget()))
                    button->setVisible(compound&&(button->text()=="Add condition"||button->text()=="Remove"));
        };
        QObject::connect(dialog.tree,&QTreeWidget::currentItemChanged,&dialog,showCompound);showCompound();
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
    TreeDialog dialog(project,row,tree,parent);dialog.setWindowTitle("Add or edit condition");
    auto layout=static_cast<QVBoxLayout *>(dialog.layout());
    auto heading=layout->itemAt(0)->layout();
    for(int i=0;i<heading->count();++i)if(auto widget=heading->itemAt(i)->widget())widget->hide();
    auto tools=layout->itemAt(1)->layout();
    for(int i=0;i<tools->count();++i)if(auto widget=tools->itemAt(i)->widget()){
        const auto button=qobject_cast<QPushButton *>(widget);
        if(button&&button->text()!="Add condition"&&button->text()!="Remove")widget->hide();
    }
    auto root=dialog.tree->topLevelItem(0);root->setText(0,"IF");root->child(1)->setHidden(true);root->child(2)->setHidden(true);
    dialog.tree->setCurrentItem(root->child(0));
    auto outcomes=new QFormLayout;
    auto outcome=[&](const QString &key,const QString &label,const QString &fallback){
        auto box=new QComboBox;box->addItem("Check the original condition","original");box->addItem("Take the original Yes branch","yes");box->addItem("Take the original No branch","no");
        box->setCurrentIndex(box->findData(gate[key].toString(fallback)));outcomes->addRow(label,box);return box;
    };
    auto yes=outcome("yes","When this is true","original"),no=outcome("no","Otherwise","no");
    layout->insertLayout(layout->count()-2,outcomes);
    if(dialog.exec()!=QDialog::Accepted)return {};
    if(flags)*flags=dialog.flagState.json();
    return QJsonObject{{"mode","if"},{"condition",dialog.result()["nodes"].toArray().first().toObject()["condition"]},
                       {"yes",yes->currentData().toString()},{"no",no->currentData().toString()}};
}
}
