#include "app/event_row_presentation.h"
#include "app/event_tree_dialog.h"
#include "engine/event_authoring.h"
#include "engine/project.h"
#include "engine/scenario_resources.h"
#include "engine/squad_members.h"
#include <QJsonArray>
#include <QSet>

namespace lordly {
namespace {
using Path = QVector<int>;
struct Tail {
    int step;
    QString label;
};
using Tails = QVector<Tail>;

// A tail is an edge waiting for the next executable node. Empty branches retain
// their incoming edges, while exits produce no tails.
struct AuthoredBuilder {
    Project &project;
    const SceneEvents &flags;
    EventRulePresentation &rule;
    ChartEvent &graph;
    QMap<Path, int> requests, sceneRefs;
    QStringList branches;
    QStringList actions;

    int append(const Tails &incoming, ChartStep step) {
        const int id = graph.steps.size();
        step.reachable = !incoming.isEmpty();
        graph.steps << step;
        for (const auto &tail : incoming)
            if (tail.step >= 0) graph.edges.append({tail.step, id, tail.label});
        return id;
    }
    ChartAddress address(const Path &path) const {
        auto result = graph.address;
        result.path = path;
        result.offset = rule.stepOffsets.value(path, result.offset);
        return result;
    }
    QPair<Tails, Tails> condition(QJsonObject c, Path path, const Path &decision, Tails incoming) {
        const auto type = c["type"].toString();
        const QString title = type == "all"   ? "ALL OF (AND)"
                              : type == "any" ? "ANY OF (OR)"
                              : type == "not" ? "NOT"
                                              : eventConditionSummary(c, graph.address.row, &flags);
        rule.outline.append(
            {path, title, !incoming.isEmpty(), -1, -1, type == "flag" ? c["flag"].toInt() : -1});
        if (type == "not") {
            auto result = condition(c["condition"].toObject(), path + Path{0}, decision, incoming);
            return {result.second, result.first};
        }
        if (type == "all" || type == "any") {
            Tails bypass;
            const auto children = c["conditions"].toArray();
            for (int i = 0; i < children.size(); ++i) {
                auto result = condition(children[i].toObject(), path + Path{i}, decision, incoming);
                if (type == "all") {
                    incoming = result.first;
                    bypass += result.second;
                } else {
                    incoming = result.second;
                    bypass += result.first;
                }
            }
            return type == "all" ? qMakePair(incoming, bypass) : qMakePair(bypass, incoming);
        }
        ChartStep step{title, address(path), {}, true};
        step.decisionPath = decision;
        if (type == "flag") step.flags.append({c["flag"].toInt(), "Checks"});
        const int id = append(incoming, step);
        if (incoming.isEmpty()) return {};
        return {Tails{{id, "Yes"}}, Tails{{id, "No"}}};
    }

    Tails branch(const QJsonArray &nodes, const Path &path, const QString &title, const Tails &incoming) {
        rule.outline.append({path, title, !incoming.isEmpty()});
        return body(nodes, path, incoming);
    }
    Tails body(const QJsonArray &nodes, const Path &parent, Tails incoming) {
        QJsonObject previous;
        for (int i = 0; i < nodes.size(); ++i) {
            const auto node = nodes[i].toObject();
            const auto path = parent + Path{i};
            const auto type = node["type"].toString();
            const bool reachable = !incoming.isEmpty();
            const auto title = eventTreeSummary(node, graph.address.row, &flags, &project);
            const int scene = sceneRefs.value(path, -1);
            const int request = requests.contains(path) ? graph.address.offset + requests.value(path) : -1;
            rule.outline.append(
                {path, title, reachable, scene, request, type == "flag" ? node["flag"].toInt() : -1});
            if (scene >= 0) rule.summary.scenes.append({scene, request});
            if (type == "if") {
                const auto test = node["condition"].toObject();
                if (parent.isEmpty() && reachable)
                    actions << "IF " + eventConditionSummary(test, graph.address.row, &flags);
                auto arms = condition(test, path + Path{0}, path, incoming);
                const auto labels = eventAnswerBranches(project, previous, test);
                if (labels.size() == 2) {
                    for (auto &tail : arms.first)
                        tail.label = labels[0];
                    for (auto &tail : arms.second)
                        tail.label = labels[1];
                }
                branches << (node["else"].toArray().isEmpty() ? "IF" : "IF / ELSE");

                const auto yes =
                    branch(node["then"].toArray(), path + Path{1}, labels.value(0, "THEN"), arms.first);
                const auto no =
                    branch(node["else"].toArray(), path + Path{2}, labels.value(1, "ELSE"), arms.second);
                incoming = yes + no;
            } else {
                if (parent.isEmpty() && reachable) actions << title;
                if (reachable &&
                    (type == "startBattlefield" ||
                     (type == "transitionRequest" && node["token"].toInt() == 2)))
                    rule.summary.startsBattle = true;
                ChartStep step{title, address(path)};
                step.scene = scene;
                if (type == "flag")
                    step.flags.append(
                        {node["flag"].toInt(), node["value"].toInt(1) ? "Sets ON" : "Clears OFF"});
                if (type == "choice") {
                    const auto answers = node["branches"].toArray();
                    branches << QString("Choice (%1 answers + otherwise)").arg(answers.size());
                    step.decision = true;
                    for (int j = 0; j < answers.size(); ++j) {
                        const auto answer = answers[j].toObject();
                        const auto name = answer["label"].toString();
                        step.answers << QString("%1Answer %2")
                                            .arg(name.isEmpty() ? QString{} : name + " · ")
                                            .arg(answer["answer"].toInt(j + 1));
                    }
                    step.answers << "Otherwise";
                    const int id = append(incoming, step);
                    incoming.clear();
                    QSet<int> seen;
                    for (int j = 0; j <= answers.size(); ++j) {
                        const bool other = j == answers.size();
                        const auto answer = other ? QJsonObject{} : answers[j].toObject();
                        const int value = answer["answer"].toInt(j + 1);
                        const auto children = other ? node["otherwise"].toArray() : answer["nodes"].toArray();
                        Tails edge;
                        if (reachable && (other ? seen.size() < 256 : !seen.contains(value)))
                            edge.append({id, step.answers[j]});
                        seen.insert(value);
                        incoming += branch(children, path + Path{j}, step.answers[j], edge);
                    }
                } else {
                    const int id = append(incoming, step);
                    incoming.clear();
                    if (reachable && !EventAuthoring::endsHandler(type)) incoming.append(Tail{id, {}});
                }
            }
            previous = node;
        }
        return incoming;
    }

    void build() {
        auto &summary = rule.summary;
        graph.address = {graph.address.row, summary.entry, summary.authoredId};
        graph.title = summary.title;
        graph.trigger = summary.trigger;
        graph.group = summary.group;
        sceneRefs = EventAuthoring::sceneReferences(rule.tree["nodes"].toArray());
        requests = EventAuthoring::sceneRequests(rule.tree, &rule.stepOffsets);
        for (auto &offset : rule.stepOffsets)
            offset += summary.entry;
        Tails start{{-1, {}}};
        const bool targeted = !summary.targetLabel.isEmpty();
        if (targeted) {
            append(start, {summary.trigger + " · " + summary.targetLabel, graph.address, {}, true});
            start = {{0, "Yes"}};
        }
        auto tails = body(rule.tree["nodes"].toArray(), {}, start);
        rule.fallsThrough = !tails.isEmpty();
        if (targeted) tails.append({0, "No"});
        if (!tails.isEmpty())
            append(tails, {rule.fallsThrough ? "Continue with other events" : "Try the next rule", {}});
        summary.doSummary = actions.mid(0, 4).join(", ") + (actions.size() > 4 ? " …" : "");
        branches.removeDuplicates();
        summary.branchSummary = branches.mid(0, 2).join(" · ");
        if (branches.size() > 2) summary.branchSummary += " …";
        for (const auto &item : rule.outline)
            summary.details << QString(2 * (item.path.size() - 1), ' ') +
                                   (item.reachable ? "" : "Unreachable · ") + item.label;
    }
};
} // namespace

QVector<StoryEvent> EventRowPresentationModel::readEvents(Project &project, int row) {
    project.loadCampaignMap();
    project.loadDialogues();
    project.loadScenarios();
    EventNameContext nameCtx;
    QByteArray enemyBytes;
    QMap<int, QString> customTemplateNames;
    project.loadGraduationOath();
    QByteArray gradEnemies;
    const bool hasGradSquads = project.graduationOath() && project.graduationOath()->available() &&
                               project.graduationOath()->squadsModified();
    if (hasGradSquads) {
        const auto baseEnemies = ScenarioResources::load(project.rom()).enemyData();
        const auto resolved = project.graduationOath()->resolveTemplates(baseEnemies, &gradEnemies);
        for (const auto &tpl : project.graduationOath()->customTemplates()) {
            const int tid = resolved.customTemplateIds.value(tpl.id, -1);
            if (tid >= 0) customTemplateNames.insert(tid, tpl.name);
        }
    }
    if (project.scenarios() && project.hasClassData()) {
        enemyBytes = project.scenarios()->plan(project.classData(), hasGradSquads ? &gradEnemies : nullptr).enemies;
    } else {
        enemyBytes = hasGradSquads ? gradEnemies : ScenarioResources::load(project.rom()).enemyData();
    }
    if (project.sceneEvents())
        EventAuthoring::appendSoloRecruitTemplates(project.sceneEvents()->flagEdits(), enemyBytes);
    nameCtx.enemyData = enemyBytes;
    const auto &classes = project.records(Table::Classes);
    for (int id = 0; id * 35 + 35 <= enemyBytes.size();) {
        const auto head = enemyBytes.mid(id * 35, 35);
        int advance = 1;
        int followers = 0;
        if (independentSquad(head)) {
            const auto full = readSquadRecord(enemyBytes, id + 1);
            advance = int(full.size() / 35);
            followers = qMax(0, int(squadMembers(full).size()) - 1);
        } else {
            for (int off : {13, 14, 15, 22, 23, 24})
                if (u8(head, off) != 0) ++followers;
        }
        const int cid = u8(head, 0);
        const QString cname =
            (cid > 0 && cid < classes.size()) ? classes[cid].name : QString("Class %1").arg(cid);
        const QString customPrefix = customTemplateNames.contains(id)
                                         ? (customTemplateNames.value(id) + " · ")
                                         : QString{};
        nameCtx.templates.insert(
            id, followers == 0 ? QString("%1%2 (Solo · Template %3)").arg(customPrefix, cname).arg(id)
                               : QString("%1%2 (+%3 follower%4 · Template %5)")
                                     .arg(customPrefix, cname)
                                     .arg(followers)
                                     .arg(followers == 1 ? "" : "s")
                                     .arg(id));
        id += advance;
    }
    for (const auto &r : project.records(Table::Consumables))
        nameCtx.consumables.insert(r.id, r.name);
    for (const auto &r : project.records(Table::Items))
        nameCtx.equipment.insert(r.id, r.name);
    for (const auto &r : classes)
        nameCtx.characters.insert(r.id, r.name);
    return EventFlow::read(project.rom(), *project.sceneEvents(), *project.scenePrograms(), row,
                           project.runtimeRom().isVanillaRetail(), true, &*project.campaignMap(),
                           &*project.dialogues(), &nameCtx);
}

EventRowPresentationModel::EventRowPresentationModel(Project &project, int row,
                                                     const QVector<StoryEvent> &events) {
    const auto &flags = *project.sceneEvents();
    QHash<QString, QJsonObject> trees;
    for (const auto &v : flags.flagEdits()[QString::number(row)].toObject()["trees"].toArray()) {
        const auto tree = v.toObject();
        trees.insert(tree["id"].toString(), tree);
    }
    QMap<int, QMap<int, QString>> targets;
    rules_.reserve(events.size());
    for (const auto &e : events) {
        EventRulePresentation rule;
        auto &s = rule.summary;
        s.eventIndex = rules_.size();
        s.entry = e.entry;
        s.group = e.group;
        s.ruleIndex = e.ruleIndex;
        s.disabled = e.disabled;
        s.title = e.title;
        s.trigger = e.trigger;
        s.authoredId = e.authoredId;
        s.isRetail = e.authoredId.isEmpty();
        rule.tree = trees.value(e.authoredId);
        if (e.group >= 1 && e.group <= 4) {
            s.target = s.isRetail ? (e.triggerFields.isEmpty() ? -1 : e.triggerFields.first().value)
                                  : rule.tree["target"].toInt(-1);
            if (s.target >= 0 && !targets.contains(e.group))
                targets[e.group] = eventTargets(&project, row, e.group);
            if (s.target >= 0)
                s.targetLabel = targets[e.group].value(
                    s.target, QString("%1 %2").arg(e.group <= 2 ? "Town" : "Squad").arg(s.target));
        }
        QStringList when, actions;
        auto addFlag = [&](int id, bool read) {
            if (id < 0 || id >= 768) return;
            auto &list = read ? s.flagsRead : s.flagsWritten;
            const auto ref = qMakePair(id, flags.flagName(id, row));
            if (!list.contains(ref)) list << ref;
        };
        if (!s.isRetail) {
            rule.graph.address.row = row;
            AuthoredBuilder{project, flags, rule, rule.graph}.build();
            for (const auto &step : rule.graph.steps)
                for (const auto &flag : step.flags)
                    addFlag(flag.id, flag.use == "Checks");
        } else {
            auto readFlags = [&](auto &&self, const StoryCondition &test) -> void {
                for (const auto &f : test.fields)
                    if (f.kind == "flag" || f.label == "Flag") addFlag(f.value, true);
                for (const auto &child : test.children)
                    self(self, child);
            };
            for (const auto &a : e.requirements + e.actions) {
                const bool check = a.kind == "condition" || a.kind == "requirement";
                if (check)
                    when << a.title;
                else if (a.kind == "action" || a.kind == "program") {
                    actions << a.title;
                    if (a.title.contains("start selected battlefield", Qt::CaseInsensitive) ||
                        a.title.compare("Start battle", Qt::CaseInsensitive) == 0)
                        s.startsBattle = true;
                }
                if (a.scene >= 0) s.scenes.append({a.scene, a.requestOffset});
                readFlags(readFlags, a.condition);
                for (const auto &f : a.fields)
                    if (f.kind == "flag" || f.label == "Flag") addFlag(f.value, check);
            }
        }
        s.whenSummary = when.mid(0, 3).join(" & ") + (when.size() > 3 ? " …" : "");
        if (s.isRetail) s.doSummary = actions.mid(0, 4).join(", ") + (actions.size() > 4 ? " …" : "");
        rules_ << std::move(rule);
    }
}
} // namespace lordly
