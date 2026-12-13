#include "app/agent_schema.h"
#include "app/agent_workspace.h"
#include "engine/rom.h"

namespace lordly {
const QMap<QString, WorkspaceOperation> &workspaceOperations() {
    using namespace agent_schema;
    static const auto registry = [] {
        QMap<QString, WorkspaceOperation> ops;
        auto add = [&](WorkspaceOp op, const QString &name, QJsonObject fields = {},
                       QStringList required = {}) {
            if (ops.contains(name))
                throw Error("Duplicate workspace operation registration: " + name);
            fields["op"] = QJsonObject{{"const", name}};
            required.prepend("op");
            ops.insert(name, {op, strictShape(fields, required)});
        };
        const auto flag = type("boolean");
        const auto titles = either({text(), list(text())});
        const QJsonObject destination{{"path", text()}, {"file", text()}};
        add(WorkspaceOp::Windows, "windows");
        add(WorkspaceOp::UseWindow, "useWindow", {{"id", number()}}, {"id"});
        add(WorkspaceOp::Pages, "pages");
        add(WorkspaceOp::OpenPage, "openPage", {{"path", titles}, {"page", titles}});
        add(WorkspaceOp::Controls, "controls", {{"query", text()}});
        add(WorkspaceOp::Clipboard, "clipboard", {{"text", text()}});
        add(WorkspaceOp::Navigate, "navigate",
            {{"location",
              strictShape(
                  {{"editor", text()}, {"id", number()}, {"child", number()}, {"key", text()}},
                  {"editor"})}},
            {"location"});
        add(WorkspaceOp::Save, "save", destination);
        add(WorkspaceOp::Export, "export",
            {{"path", text()}, {"file", text()}, {"buildPlan", flag}});

        auto control = [&](WorkspaceOp op, const QString &name, QJsonObject fields = {},
                           QStringList required = {}) {
            fields["id"] = number();
            fields["name"] = text();
            add(op, name, fields, required);
        };
        const auto path = list(number());
        const QJsonObject row{{"index", either({number(), path})},
                              {"row", number()},
                              {"path", path},
                              {"column", number()}};
        auto with = [](QJsonObject fields, const QJsonObject &extra) {
            for (auto it = extra.begin(); it != extra.end(); ++it)
                fields[it.key()] = it.value();
            return fields;
        };
        control(WorkspaceOp::Inspect, "inspect");
        control(WorkspaceOp::Image, "image", destination);
        control(WorkspaceOp::MenuItems, "menuItems");
        control(WorkspaceOp::Items, "items",
                {{"parent", path}, {"start", number()}, {"limit", number()}});
        control(WorkspaceOp::Cell, "cell", with(row, {{"decoration", flag}}));
        control(WorkspaceOp::Select, "select", with(row, {{"text", text()}, {"extend", flag}}));
        control(WorkspaceOp::Expand, "expand", with(row, {{"expanded", flag}}));
        control(WorkspaceOp::Edit, "edit", with(row, {{"value", QJsonObject{}}}), {"value"});
        control(WorkspaceOp::Activate, "activate",
                {{"count", QJsonObject{{"type", "integer"}, {"minimum", 1}, {"maximum", 5000}}}});
        control(
            WorkspaceOp::Set, "set",
            {{"value", QJsonObject{}}, {"autoAdvance", flag}, {"commit", flag}, {"readBack", flag}},
            {"value"});
        control(WorkspaceOp::Focus, "focus");
        control(WorkspaceOp::Key, "key", {{"key", text()}, {"text", text()}}, {"key"});
        const QJsonObject point{{"x", number()}, {"y", number()}, {"modifiers", list(text())}};
        const auto event = options({"press", "release", "move", "click", "double", "context"});
        control(WorkspaceOp::Pointer, "pointer",
                with(point, {{"event", event},
                             {"action", event},
                             {"button", options({"left", "middle", "right"})}}));
        control(WorkspaceOp::Wheel, "wheel", with(point, {{"dx", number()}, {"dy", number()}}));
        const auto drop = with(point, {{"action", options({"move", "copy"})}});
        control(
            WorkspaceOp::Drop, "drop",
            with(
                drop,
                {{"paths", list(text())}, {"text", text()}, {"mime", text()}, {"base64", text()}}));
        control(WorkspaceOp::Transfer, "transfer",
                with(drop, {{"from", number()}, {"index", path}, {"column", number()}}),
                {"from", "index"});
        control(WorkspaceOp::File, "file", {{"path", text()}, {"paths", list(text())}});
        control(WorkspaceOp::Reject, "reject");

        auto requireEither = [&](const QString &op, const QString &a, const QString &b) {
            ops[op].schema["anyOf"] = QJsonArray{QJsonObject{{"required", QJsonArray{a}}},
                                                 QJsonObject{{"required", QJsonArray{b}}}};
        };
        requireEither("openPage", "path", "page");
        requireEither("save", "path", "file");
        requireEither("export", "path", "file");
        requireEither("file", "path", "paths");
        requireEither("pointer", "event", "action");
        return ops;
    }();
    return registry;
}
} // namespace lordly
