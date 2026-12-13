#include "app/agent_operations.h"
#include "app/agent_schema.h"
#include "engine/project.h"

namespace lordly {
namespace {
QJsonValue texts(AgentExecutionContext &ctx, const QJsonObject &o) {
    auto &p = ctx.project;
    auto &edited = ctx.edited;
    const auto op = o["op"].toString();
    p.loadTexts();
    const bool hasConvenience =
        o.contains("classId") || o.contains("locationNode") || o.contains("attackId");
    if (op == "text" && !o.contains("bank") && !o.contains("id") && !hasConvenience) {
        QStringList banks = p.textBanks().keys();
        banks.append("classDescriptions");
        banks.sort();
        return QJsonArray::fromStringList(banks);
    }
    if (op == "text" && o.contains("bank") && !o.contains("id") && !hasConvenience) {
        const QString bankName = agentReqStr(o, "bank");
        const QString q = o["query"].toString().trimmed();
        QJsonArray rows;
        if (bankName == "classDescriptions") {
            const int nCls = int(p.records(Table::Classes).size());
            const auto &cb = p.textBanks()["classes"];
            for (int cid = 0; cid < nCls; ++cid) {
                const int idx = Project::classDescriptionIndex(cid);
                if (idx < 0 || idx >= cb.entries.size())
                    continue;
                const QString txt = cb.text(idx);
                const QString nm = p.record(Table::Classes, cid).name.simplified();
                if (!q.isEmpty() && !txt.contains(q, Qt::CaseInsensitive) &&
                    !nm.contains(q, Qt::CaseInsensitive))
                    continue;
                rows.append(
                    QJsonObject{{"id", cid}, {"classId", cid}, {"name", nm}, {"text", txt}});
            }
            return rows;
        }
        if (!p.textBanks().contains(bankName))
            throw Error("Unknown text bank: " + bankName + ". Valid banks: " +
                        (p.textBanks().keys() + QStringList{"classDescriptions"}).join(", "));
        if (bankName == "locations" && p.runtimeRom().revision() == 0)
            p.loadCampaignMap();
        if (bankName == "actions" && p.runtimeRom().revision() == 0)
            p.loadAttacks();
        const auto &tb = p.textBanks()[bankName];
        for (int idx = 0; idx < tb.entries.size(); ++idx) {
            const QString txt = tb.text(idx);
            QString label;
            if (bankName == "locations" && p.campaignMap()) {
                const int loc = idx + 1;
                label = loc <= CampaignMap::nodeCount ? p.campaignMap()->name(loc)
                                                      : p.campaignMap()->labels().value(loc);
            } else if (bankName == "actions") {
                label = p.catalog()["ACTION_NAMES"].toObject()[QString::number(idx)].toString();
            } else if (bankName == "items" && idx < p.records(Table::Items).size()) {
                label = p.record(Table::Items, idx).name.simplified();
            } else if (bankName == "consumables" && idx < p.records(Table::Consumables).size()) {
                label = p.record(Table::Consumables, idx).name.simplified();
            }
            if (!q.isEmpty() && !txt.contains(q, Qt::CaseInsensitive) &&
                !label.contains(q, Qt::CaseInsensitive))
                continue;
            QJsonObject row{{"id", idx}, {"text", txt}};
            if (!label.isEmpty())
                row["label"] = label;
            if (bankName == "locations" && idx < CampaignMap::nodeCount)
                row["locationNode"] = idx + 1;
            if (bankName == "actions" && idx >= 1)
                row["attackId"] = idx;
            rows.append(row);
        }
        return rows;
    }
    QString bank;
    int id = -1;
    if (hasConvenience) {
        const int convCount = int(o.contains("classId")) + int(o.contains("locationNode")) +
                              int(o.contains("attackId"));
        if (convCount > 1 || o.contains("bank") || o.contains("id"))
            throw Error("Pass exactly one selector: classId, locationNode, attackId, OR bank + id");
        if (o.contains("classId")) {
            const int clsId = agentBoundedInt(o["classId"], "classId", 0,
                                              int(p.records(Table::Classes).size()) - 1);
            bank = "classes";
            id = Project::classDescriptionIndex(clsId);
        } else if (o.contains("locationNode")) {
            const int loc =
                agentBoundedInt(o["locationNode"], "locationNode", 1, CampaignMap::nodeCount);
            bank = "locations";
            id = loc - 1;
        } else {
            if (p.runtimeRom().revision() == 0)
                p.loadAttacks();
            const int maxAtk = p.attacks() ? int(p.attacks()->entries().size()) - 1
                                           : int(p.textBanks()["actions"].entries.size()) - 1;
            const int atk = agentBoundedInt(o["attackId"], "attackId", 1, qMax(1, maxAtk));
            bank = "actions";
            id = atk;
        }
    } else {
        if (!o.contains("bank") || !o.contains("id"))
            throw Error("text requires bank + id (or classId, locationNode, or attackId)");
        bank = agentReqStr(o, "bank");
        const int rawId = agentBoundedInt(o["id"], "id", 0, 65535);
        if (bank == "classDescriptions") {
            if (rawId >= p.records(Table::Classes).size())
                throw Error(QString("Unknown class ID %1 for classDescriptions (valid 0..%2)")
                                .arg(rawId)
                                .arg(p.records(Table::Classes).size() - 1));
            bank = "classes";
            id = Project::classDescriptionIndex(rawId);
        } else {
            if (op == "text.set" && bank == "classes" && rawId >= 165 && rawId < 225 &&
                !o["rawBankIndex"].toBool(false)) {
                throw Error(
                    "Bank \"classes\" indices 165..224 are retail system UI labels, not custom "
                    "class descriptions! Use \"bank\": \"classDescriptions\" with \"id\": "
                    "<classId> (or pass \"classId\": <classId>), or set \"rawBankIndex\": true "
                    "if you intentionally want to edit a system label.");
            }
            id = rawId;
        }
    }
    if (bank == "actions" && p.runtimeRom().revision() == 0)
        p.loadAttacks();
    if (!p.textBanks().contains(bank))
        throw Error("Unknown text bank: " + bank + ". Valid banks: " +
                    (p.textBanks().keys() + QStringList{"classDescriptions"}).join(", "));
    if (id < 0 || id >= p.textBanks()[bank].entries.size()) {
        throw Error(QString("Unknown text entry %1 in bank \"%2\" (valid 0..%3)")
                        .arg(id)
                        .arg(bank)
                        .arg(p.textBanks()[bank].entries.size() - 1));
    }
    if (op == "text.set") {
        if (!o["text"].isString())
            throw Error("Expected text");
        p.setText(bank, id, o["text"].toString());
        edited = true;
    }
    return p.textBanks()[bank].text(id);
}
} // namespace

void registerTextOperations(AgentRegistry &registry) {
    using namespace agent_schema;
    QJsonArray singleEntry;
    for (const auto key : {"id", "classId", "locationNode", "attackId"})
        singleEntry.append(QJsonObject{{"required", QJsonArray{key}}});
    const QJsonObject textPage{{"not", either(singleEntry)}};
    registry.add(
        "text", texts, readOnly, arrayPage,
        "bank and optional id (or classDescriptions / classId / locationNode / attackId); omit "
        "bank to list banks",
        {{"bank", text()},
         {"id", intOrHex()},
         {"classId", intOrHex()},
         {"locationNode", intOrHex()},
         {"attackId", intOrHex()},
         {"query", text()}},
        {}, either({text(), list(text()), list(object())}), {},
        "Without arguments lists bank names. Pass bank alone (with optional query/page) to list "
        "entries in that bank, or pass classId / locationNode (1..40) / attackId (1..254).",
        {{"dependentSchemas", QJsonObject{{"page", textPage}}},
         {"dependentRequired", QJsonObject{{"id", QJsonArray{"bank"}}}}});
    registry.add("text.set", texts, writesProject, noPage,
                 "bank and id (or classDescriptions / classId / locationNode / attackId) and text",
                 {{"bank", text()},
                  {"id", intOrHex()},
                  {"classId", intOrHex()},
                  {"locationNode", intOrHex()},
                  {"attackId", intOrHex()},
                  {"text", text()},
                  {"rawBankIndex", type("boolean")}},
                 {"text"}, text(), {{"classId", 1}, {"text", "Updated class description"}},
                 "Pass classId, locationNode (1..40), attackId (1..254), or bank + id.");
}
} // namespace lordly
