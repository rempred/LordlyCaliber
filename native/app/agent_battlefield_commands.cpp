#include "app/agent_operations.h"
#include "app/agent_schema.h"
#include "engine/project.h"
#include <QSet>

namespace lordly {
namespace {
QJsonValue handleBattlefield(AgentExecutionContext &ctx, const QJsonObject &o) {
    auto &p = ctx.project;
    auto &edited = ctx.edited;
    const QString op = o["op"].toString();
    if (op == "battlefield") {
        agentRequireRev0(p, op);
        p.loadMapEdits();
        const auto &me = *p.mapEdits();
        const QJsonValue keyVal = o.contains("key") ? o["key"] : o["id"];
        const int key = agentBoundedInt(keyVal, "key", 1, ScenarioResources::keyCount - 1);
        const auto &src = me.source(key);
        const auto bnd = me.boundary(key);
        const auto wb = src.map.bounds;
        const auto pts = me.points(key);
        QJsonArray sites, peaks, cities, assets, shared, brushes;
        for (int k : me.sharedScenarios(key))
            shared.append(k);
        for (int i = 0; i < pts.size(); ++i)
            sites.append(QJsonObject{{"row", i},
                                     {"x", pts[i].x()},
                                     {"y", pts[i].y()},
                                     {"z", pts[i].y()},
                                     {"canMove", me.canMoveSite(key, i)}});
        for (const auto &pk : me.mountainPeaks(key))
            peaks.append(QJsonObject{{"x", pk.position.x()},
                                     {"y", pk.position.y()},
                                     {"height", pk.height},
                                     {"defaultHeight", pk.defaultHeight},
                                     {"addedId", pk.addedId},
                                     {"removed", pk.removed}});
        for (int i = 0; i < me.changes(key).city.size(); ++i) {
            const auto &c = me.changes(key).city[i];
            cities.append(QJsonObject{{"row", i},
                                      {"asset", c.asset},
                                      {"x", c.position.x()},
                                      {"y", c.position.y()},
                                      {"z", c.position.y()},
                                      {"rotation", c.rotation}});
        }
        for (int t = 1; t <= 14; ++t)
            brushes.append(QJsonObject{{"terrain", t}, {"name", Encounters::mapTerrainName(t)}});
        brushes.append(QJsonObject{{"terrain", 32}, {"name", "Cobblestone paving"}});
        brushes.append(QJsonObject{{"terrain", 33}, {"name", "Cobblestone road"}});
        brushes.append(QJsonObject{{"terrain", 34}, {"name", "Romulus road"}});
        brushes.append(QJsonObject{{"terrain", 35}, {"name", "Talpaea road"}});
        brushes.append(QJsonObject{{"terrain", 255}, {"name", "Erase painted terrain"}});
        if (o["includeCityAssets"].toBool(false)) {
            for (const auto &ca : me.cityAssets())
                assets.append(QJsonObject{{"id", ca.id},
                                          {"name", ca.name},
                                          {"scenario", ca.scenario},
                                          {"faceCount", ca.faces.size()},
                                          {"bounds", QJsonObject{{"x", ca.bounds.x()},
                                                                 {"y", ca.bounds.y()},
                                                                 {"z", ca.bounds.y()},
                                                                 {"width", ca.bounds.width()},
                                                                 {"height", ca.bounds.height()}}}});
        }
        const int modelBytes = int(me.model(key).size());
        QJsonObject res{{"key", key},
                        {"name", p.scenarioName(key)},
                        {"modelId", src.modelId},
                        {"modelBytes", modelBytes},
                        {"modelByteLimit", 524288},
                        {"sharedScenarios", shared},
                        {"worldBounds", QJsonObject{{"x", wb.x()},
                                                    {"y", wb.y()},
                                                    {"z", wb.y()},
                                                    {"width", wb.width()},
                                                    {"height", wb.height()}}},
                        {"boundary", QJsonObject{{"x", bnd.x()},
                                                 {"y", bnd.y()},
                                                 {"z", bnd.y()},
                                                 {"width", bnd.width()},
                                                 {"height", bnd.height()}}},
                        {"terrainBrushes", brushes},
                        {"sites", sites},
                        {"mountainPeaks", peaks},
                        {"cities", cities}};
        if (o["includeCityAssets"].toBool(false))
            res["cityAssets"] = assets;
        return res;
    }

    if (op == "battlefield.set") {
        agentRequireRev0(p, op);
        p.loadMapEdits();
        auto me = *p.mapEdits();
        const QJsonValue keyVal = o.contains("key") ? o["key"] : o["id"];
        const int key = agentBoundedInt(keyVal, "key", 1, ScenarioResources::keyCount - 1);
        auto yOrZ = [](const QJsonObject &obj, const QString &ctx) -> double {
            if (obj.contains("y"))
                return obj["y"].toDouble();
            if (obj.contains("z"))
                return obj["z"].toDouble();
            throw Error(ctx + " requires y (or z)");
        };
        if (o["restore"].toBool(false)) {
            me.restore(key);
        } else {
            auto applyPaint = [&](const QJsonObject &pt) {
                const int terrain = agentBoundedInt(pt["terrain"], "terrain", 1, 255);
                if (terrain != 255 && !cityPaint(terrain) && (terrain < 1 || terrain > 14))
                    throw Error(
                        "terrain must be 1..14 (landscape), 32..35 (city paving/roads), or 255 (erase)");
                const double radius = pt.contains("radius") ? pt["radius"].toDouble(4.0) : 4.0;
                QVector<QPointF> stroke;
                const auto strokeArr = pt["stroke"].toArray();
                if (strokeArr.size() == 2 && strokeArr[0].isDouble() && strokeArr[1].isDouble()) {
                    stroke.append(QPointF{strokeArr[0].toDouble(), strokeArr[1].toDouble()});
                } else {
                    for (const auto &sv : strokeArr) {
                        if (sv.isObject()) {
                            const auto so = sv.toObject();
                            stroke.append(QPointF{so["x"].toDouble(), yOrZ(so, "paint.stroke[]")});
                        } else {
                            const auto xy = sv.toArray();
                            if (xy.size() != 2)
                                throw Error("Each paint stroke point must be [x, y]");
                            stroke.append(QPointF{xy[0].toDouble(), xy[1].toDouble()});
                        }
                    }
                }
                if (stroke.isEmpty())
                    throw Error("paint.stroke requires at least one [x, y] coordinate");
                me.paint(key, stroke, terrain, radius);
            };
            if (o.contains("paint"))
                applyPaint(o["paint"].toObject());
            if (o.contains("paints")) {
                for (const auto &pv : o["paints"].toArray())
                    applyPaint(pv.toObject());
            }
            if (o.contains("moveSite")) {
                const auto ms = o["moveSite"].toObject();
                const int row = agentBoundedInt(ms["row"], "row", 0, 255);
                me.moveSite(key, row, QPointF{ms["x"].toDouble(), yOrZ(ms, "moveSite")});
            }
            if (o.contains("boundary")) {
                const auto b = o["boundary"].toObject();
                me.setBoundary(key, QRectF{b["x"].toDouble(), yOrZ(b, "boundary"),
                                           b["width"].toDouble(), b["height"].toDouble()});
            }
            if (o.contains("addPeak")) {
                const auto ap = o["addPeak"].toObject();
                me.addPeak(key, QPointF{ap["x"].toDouble(), yOrZ(ap, "addPeak")},
                           ap.contains("height") ? ap["height"].toDouble(1.6) : 1.6);
            }
            if (o["restorePeaks"].toBool(false))
                me.restorePeaks(key);
            auto applyPlaceCity = [&](const QJsonObject &pc) {
                const int rot = pc.contains("rotation")
                                    ? agentBoundedInt(pc["rotation"], "rotation", 0, 359)
                                    : 0;
                me.placeCity(key, agentReqStr(pc, "asset"),
                             QPointF{pc["x"].toDouble(), yOrZ(pc, "placeCity")}, rot);
            };
            if (o.contains("placeCity"))
                applyPlaceCity(o["placeCity"].toObject());
            if (o.contains("placeCities")) {
                for (const auto &cv : o["placeCities"].toArray())
                    applyPlaceCity(cv.toObject());
            }
            if (o.contains("moveCity")) {
                const auto mc = o["moveCity"].toObject();
                const int row = agentBoundedInt(mc["row"], "moveCity.row", 0,
                                                int(me.changes(key).city.size()) - 1);
                const auto &cur = me.changes(key).city[row];
                const double x = mc.contains("x") ? mc["x"].toDouble() : cur.position.x();
                const double y = (mc.contains("y") || mc.contains("z")) ? yOrZ(mc, "moveCity")
                                                                        : cur.position.y();
                const int rot = mc.contains("rotation")
                                    ? agentBoundedInt(mc["rotation"], "rotation", 0, 359)
                                    : cur.rotation;
                me.moveCity(key, row, QPointF{x, y}, rot);
            }
            if (o.contains("removeCityRow"))
                me.removeCity(key, agentBoundedInt(o["removeCityRow"], "removeCityRow", 0, 1024));
        }
        p.setMapEdits(me.json());
        edited = true;
        return handleBattlefield(ctx, QJsonObject{{"op", "battlefield"}, {"key", key}});
    }
    throw Error("No domain handler for " + op);
}
} // namespace

void registerBattlefieldOperations(AgentRegistry &registry) {
    using namespace agent_schema;
    const auto numVal = type("number");
    const auto bounds =
        shape({{"x", numVal}, {"y", numVal}, {"z", numVal}, {"width", numVal}, {"height", numVal}},
              {"x", "y", "z", "width", "height"});
    const auto view =
        shape({{"key", number()},
               {"name", text()},
               {"modelId", number()},
               {"modelBytes", number()},
               {"modelByteLimit", number()},
               {"sharedScenarios", list(number())},
               {"worldBounds", bounds},
               {"boundary", bounds},
               {"terrainBrushes", list(object())},
               {"sites", list(object())},
               {"mountainPeaks", list(object())},
               {"cities", list(object())},
               {"cityAssets", list(object())}},
              {"key", "name", "modelId", "modelBytes", "modelByteLimit", "sharedScenarios",
               "worldBounds", "boundary", "terrainBrushes", "sites", "mountainPeaks", "cities"});

    registry.add("battlefield", handleBattlefield, readOnly, noPage,
                 "read scenario battlefield boundaries, site coordinates, peaks and city props",
                 {{"key", intOrHex()}, {"id", intOrHex()}, {"includeCityAssets", type("boolean")}},
                 {}, view, {{"key", 1}});
    const auto pointShape = [&](QJsonObject fields, QStringList required = {}) {
        fields["x"] = numVal;
        fields["y"] = numVal;
        fields["z"] = numVal;
        required << "x";
        auto point = strictShape(fields, required);
        point["anyOf"] = QJsonArray{QJsonObject{{"required", QJsonArray{"y"}}},
                                    QJsonObject{{"required", QJsonArray{"z"}}}};
        return point;
    };
    const QJsonObject xy{{"type", "array"}, {"items", numVal}, {"minItems", 2}, {"maxItems", 2}};
    auto points = list(either({xy, pointShape({})}));
    points["minItems"] = 1;
    const auto paintStrokeSchema =
        strictShape({{"terrain", intOrHex()}, {"radius", numVal}, {"stroke", either({xy, points})}},
                    {"terrain", "stroke"});
    const auto placeCitySchema =
        pointShape({{"asset", text()}, {"rotation", intOrHex()}}, {"asset"});
    registry.add(
        "battlefield.set", handleBattlefield, writesProject, noPage,
        "paint battlefield terrain, move sites/boundaries, or edit peaks and cities",
        {{"key", intOrHex()},
         {"id", intOrHex()},
         {"paint", paintStrokeSchema},
         {"paints", list(paintStrokeSchema)},
         {"moveSite", pointShape({{"row", intOrHex()}}, {"row"})},
         {"boundary", pointShape({{"width", numVal}, {"height", numVal}}, {"width", "height"})},
         {"addPeak", pointShape({{"height", numVal}})},
         {"restorePeaks", type("boolean")},
         {"placeCity", placeCitySchema},
         {"placeCities", list(placeCitySchema)},
         {"moveCity", strictShape({{"row", intOrHex()},
                                   {"x", numVal},
                                   {"y", numVal},
                                   {"z", numVal},
                                   {"rotation", intOrHex()}},
                                  {"row"})},
         {"removeCityRow", intOrHex()},
         {"restore", type("boolean")}},
        {}, view,
        {{"key", 1},
         {"paint", QJsonObject{{"terrain", 2},
                               {"radius", 4.0},
                               {"stroke", QJsonArray{QJsonValue(QJsonArray{128, 128})}}}}});
}
} // namespace lordly
