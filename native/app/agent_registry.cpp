#include "app/agent_registry.h"
#include "app/agent_commands.h"
#include "app/agent_operations.h"
#include "engine/rom.h"
#include <QJsonDocument>
#include <QRegularExpression>
#include <cmath>

namespace lordly {
namespace {
QString describe(const QJsonValue &value) {
    return QString::fromUtf8(value.toJson(QJsonValue::JsonFormat::Compact));
}

bool matchesType(const QJsonValue &value, const QString &type) {
    if (type == "string")
        return value.isString();
    if (type == "boolean")
        return value.isBool();
    if (type == "number")
        return value.isDouble() && std::isfinite(value.toDouble());
    if (type == "integer")
        return value.isDouble() && std::isfinite(value.toDouble()) &&
               std::trunc(value.toDouble()) == value.toDouble();
    if (type == "object")
        return value.isObject();
    if (type == "array")
        return value.isArray();
    if (type == "null")
        return value.isNull();
    return type.isEmpty();
}

QString boundsError(qint64 size, const QJsonObject &schema, const QString &path,
                    const QString &minKey, const QString &maxKey) {
    if (schema.contains(minKey) && size < schema[minKey].toInteger())
        return path + " violates " + minKey + " " + describe(schema[minKey]);
    if (schema.contains(maxKey) && size > schema[maxKey].toInteger())
        return path + " violates " + maxKey + " " + describe(schema[maxKey]);
    return {};
}

// Return the first failure with its path. Failed alternatives are normal during branch selection.
class SchemaValidator {
  public:
    explicit SchemaValidator(const QJsonObject &root) : definitions_(root["$defs"].toObject()) {}

    QString check(const QJsonValue &value, const QJsonObject &schema, const QString &path) const {
        const auto reason = checkValue(value, schema, path);
        const auto hint = schema["description"].toString();
        return reason.isEmpty() || hint.isEmpty() ? reason : reason + ". " + hint;
    }

  private:
    QJsonObject definitions_;

    QString checkValue(const QJsonValue &value, const QJsonObject &schema,
                       const QString &path) const {
        if (schema.contains("$ref")) {
            const auto ref = schema["$ref"].toString();
            const auto target = definitions_.value(ref.mid(8));
            if (!ref.startsWith("#/$defs/") || !target.isObject())
                throw Error("Invalid schema reference " + ref);
            if (auto error = check(value, target.toObject(), path); !error.isEmpty())
                return error;
        }
        const auto type = schema["type"].toString();
        if (!matchesType(value, type))
            return path + " must be of type " + type;
        if (schema.contains("const") && schema["const"] != value)
            return path + " must equal " + describe(schema["const"]);
        if (schema.contains("enum") && !schema["enum"].toArray().contains(value))
            return path + " must be one of " + describe(schema["enum"]);
        if (schema.contains("not") && check(value, schema["not"].toObject(), path).isEmpty())
            return path + " matches a prohibited schema";
        for (const auto key : {"anyOf", "oneOf"}) {
            if (!schema.contains(key))
                continue;
            const auto error = alternatives(value, schema[key].toArray(), path, key);
            if (!error.isEmpty())
                return error;
        }
        if (schema.contains("if")) {
            const bool condition = check(value, schema["if"].toObject(), path).isEmpty();
            const auto branch = schema[condition ? "then" : "else"];
            if (branch.isObject()) {
                if (auto error = check(value, branch.toObject(), path); !error.isEmpty())
                    return error;
            }
        }
        if (value.isObject())
            return checkObject(value.toObject(), schema, path);
        if (value.isArray()) {
            const auto items = value.toArray();
            const auto error = boundsError(items.size(), schema, path, "minItems", "maxItems");
            if (!error.isEmpty())
                return error;
            const auto item = schema["items"].toObject();
            if (!item.isEmpty()) {
                for (qsizetype i = 0; i < items.size(); ++i) {
                    const auto reason =
                        check(items.at(i), item, path + '[' + QString::number(i) + ']');
                    if (!reason.isEmpty())
                        return reason;
                }
            }
        }
        if (value.isString()) {
            const auto text = value.toString();
            if (schema.contains("minLength") || schema.contains("maxLength")) {
                const auto error =
                    boundsError(text.toUcs4().size(), schema, path, "minLength", "maxLength");
                if (!error.isEmpty())
                    return error;
            }
            if (schema.contains("pattern")) {
                const auto pattern = schema["pattern"].toString();
                if (!QRegularExpression(pattern).match(text).hasMatch())
                    return path + " must match pattern " + pattern;
            }
        }
        // Apply the same bounds to the decimal and hexadecimal spellings of a CLI integer.
        if (value.isDouble() || schema["format"] == "intOrHex") {
            double n = value.toDouble();
            if (schema["format"] == "intOrHex") {
                const auto parsed = agentParseInt(value);
                if (!parsed)
                    return path + " must be a 32-bit integer or hexadecimal string";
                n = double(*parsed);
            }
            const auto low = schema["minimum"], high = schema["maximum"];
            if ((low.isDouble() && n < low.toDouble()) ||
                (high.isDouble() && n > high.toDouble())) {
                const auto range = low.isDouble() && high.isDouble()
                                       ? describe(low) + ".." + describe(high)
                                   : low.isDouble() ? "minimum " + describe(low)
                                                    : "maximum " + describe(high);
                return path + " out of range (" + range + ")";
            }
        }
        return {};
    }

    QString checkObject(const QJsonObject &object, const QJsonObject &schema,
                        const QString &path) const {
        const auto properties = schema["properties"].toObject();
        const auto additional = schema["additionalProperties"];
        const auto dependencies = schema["dependentRequired"].toObject();
        const auto dependentSchemas = schema["dependentSchemas"].toObject();
        auto required = [&](const QJsonArray &keys, const QString &source) -> QString {
            for (const auto &key : keys) {
                if (!object.contains(key.toString()))
                    return path + '.' + key.toString() + " is missing. " + source + " requires " +
                           key.toString();
            }
            return {};
        };
        if (auto reason = required(schema["required"].toArray(), path); !reason.isEmpty())
            return reason;
        for (auto it = object.begin(); it != object.end(); ++it) {
            const auto field = path + '.' + it.key();
            if (dependencies.contains(it.key())) {
                const auto reason = required(dependencies[it.key()].toArray(), field);
                if (!reason.isEmpty())
                    return reason;
            }
            if (dependentSchemas.contains(it.key())) {
                const auto reason = check(object, dependentSchemas[it.key()].toObject(), path);
                if (!reason.isEmpty())
                    return field + " dependency failed. " + reason;
            }
            const auto child = properties.contains(it.key()) ? properties[it.key()] : additional;
            if (child.isBool() && !child.toBool()) {
                auto allowed = properties.keys();
                allowed.removeAll("op");
                return QString("%1: Unknown parameter \"%2\" for \"%3\". Valid parameters: %4")
                    .arg(field, it.key(), path,
                         allowed.isEmpty() ? QString("(none)") : allowed.join(", "));
            }
            if (child.isObject()) {
                if (auto reason = check(it.value(), child.toObject(), field); !reason.isEmpty())
                    return reason;
            }
        }
        return {};
    }

    static QString selectorError(const QJsonObject &object, const QJsonArray &branches,
                                 const QString &path) {
        if (branches.isEmpty())
            return {};
        // If all branches require the same selector, show its legal values together.
        const auto first = branches.first().toObject();
        for (const auto &keyValue : first["required"].toArray()) {
            const auto name = keyValue.toString();
            QJsonArray choices;
            for (const auto &entry : branches) {
                const auto branch = entry.toObject();
                const auto selector = branch["properties"].toObject()[name].toObject();
                auto options = selector["enum"].toArray();
                if (selector.contains("const"))
                    options.append(selector["const"]);
                if (options.isEmpty() || !branch["required"].toArray().contains(name)) {
                    choices = {};
                    break;
                }
                for (const auto &option : options)
                    if (!choices.contains(option))
                        choices.append(option);
            }
            if (choices.isEmpty())
                continue;
            const auto field = object.value(name);
            if (field.isUndefined())
                return path + '.' + name + " is missing";
            if (!choices.contains(field))
                return path + '.' + name + " must be one of " + describe(choices);
        }
        return {};
    }

    QString alternatives(const QJsonValue &value, const QJsonArray &branches, const QString &path,
                         const QString &key) const {
        int matches = 0;
        QStringList reasons;
        int bestScore = -1;
        for (const auto &entry : branches) {
            const auto branch = entry.toObject();
            const auto reason = check(value, branch, path);
            if (reason.isEmpty()) {
                if (key == "anyOf")
                    return {};
                ++matches;
                continue;
            }

            // Prefer diagnostics from branches matching the supplied type and action.
            int score = matchesType(value, branch["type"].toString()) ? 1 : 0;
            const auto properties = branch["properties"].toObject();
            for (auto it = properties.begin(); it != properties.end(); ++it) {
                const auto selector = it.value().toObject();
                const auto field = value.toObject().value(it.key());
                if (field.isUndefined())
                    continue;
                if (selector["const"] == field || selector["enum"].toArray().contains(field))
                    ++score;
            }
            if (score > bestScore) {
                reasons.clear();
                bestScore = score;
            }
            if (score == bestScore)
                reasons << reason;
        }
        if (matches == 1)
            return {};
        if (matches > 1)
            return path + " must match exactly one oneOf branch";
        if (value.isObject()) {
            const auto error = selectorError(value.toObject(), branches, path);
            if (!error.isEmpty())
                return error;
        }
        reasons.removeDuplicates();
        return path + " failed " + key + ". " + reasons.join(" or ");
    }
};
} // namespace

void AgentRegistry::registerOperations() {
    registerDiscoveryOperations(*this);
    registerProjectOperations(*this);
    registerRecordOperations(*this);
    registerTextOperations(*this);
    registerContentOperations(*this);
    registerArtworkOperations(*this);
    registerCombatOperations(*this);
    registerRulesOperations(*this);
    registerAnimationOperations(*this);
    registerWorldOperations(*this);
    registerMapOperations(*this);
    registerScenarioOperations(*this);
    registerBattlefieldOperations(*this);
    registerDialogueOperations(*this);
    registerSceneOperations(*this);
    registerStoryOperations(*this);
    registerCodeOperations(*this);
    registerScopeOperations(*this);
    registerPatchOperations(*this);
    registerSaveOperations(*this);
    registerMissionOperations(*this);
    registerSimulationOperations(*this);
    registerToolboxOperations(*this);
    registerRoutineOperations(*this);
    registerSearchOperations(*this);
    registerSymbolOperations(*this);
    registerXrefOperations(*this);
}

AgentRegistry::AgentRegistry() {
    registerOperations();
}

const AgentRegistry &AgentRegistry::instance() {
    static const AgentRegistry registry;
    return registry;
}

const QMap<QString, AgentOperationSpec> &AgentRegistry::operations() const {
    return operations_;
}

bool AgentPagination::supportsPage() const {
    return mode != None;
}

bool AgentOperationSpec::readOnly() const {
    return effects.kind == AgentEffects::ReadOnly;
}

void AgentRegistry::insert(AgentOperationSpec spec) {
    if (spec.name.isEmpty() || spec.description.isEmpty() || !spec.handler ||
        spec.requestSchema.isEmpty() || spec.responseSchema.isEmpty() ||
        spec.unpagedResponse.isEmpty())
        throw Error("Incomplete operation registration: " + spec.name);
    const auto properties = spec.requestSchema["properties"].toObject();
    if (properties["op"].toObject()["const"] != spec.name ||
        properties.contains("page") != spec.pagination.supportsPage() ||
        (!spec.effects.outputField.isEmpty() && !properties.contains(spec.effects.outputField)))
        throw Error("Inconsistent operation registration: " + spec.name);
    if (operations_.contains(spec.name))
        throw Error("Duplicate operation registration: " + spec.name);
    const auto name = spec.name;
    operations_.insert(name, std::move(spec));
}

const AgentOperationSpec *AgentRegistry::find(const QString &name) const {
    const auto it = operations_.constFind(name);
    return it == operations_.cend() ? nullptr : &it.value();
}

QJsonObject AgentOperationSpec::definition() const {
    return {{"operation", name},
            {"readOnly", readOnly()},
            {"request", requestSchema},
            {"response", responseSchema},
            {"unpagedResponse", unpagedResponse},
            {"supportsPage", pagination.supportsPage()},
            {"example", example},
            {"notes", notes}};
}

void AgentOperationSpec::validate(const QJsonObject &request) const {
    validateAgentRequest(request, requestSchema, name);
}

void validateAgentValue(const QJsonValue &value, const QJsonObject &schema, const QString &path) {
    const auto error = SchemaValidator(schema).check(value, schema, path);
    if (!error.isEmpty())
        throw Error(error);
}

void validateAgentRequest(const QJsonObject &request, const QJsonObject &schema,
                          const QString &name) {
    validateAgentValue(request, schema, name);
}

bool AgentEffects::fileOutputPredicate(const QJsonObject &request) const {
    return (!outputField.isEmpty() && !request[outputField].toString().isEmpty()) ||
           (additionalOutput && additionalOutput(request));
}

bool AgentOperationSpec::eligibleForReadBatch(const QJsonObject &request) const {
    return readOnly() && !effects.fileOutputPredicate(request);
}

QJsonObject agentCapabilities() {
    QJsonObject result;
    for (const auto &spec : AgentRegistry::instance().operations())
        result[spec.name] = spec.description;
    return result;
}

bool agentOperationIsReadOnly(const QString &operation) {
    const auto *spec = AgentRegistry::instance().find(operation);
    return spec && spec->readOnly();
}

QJsonObject AgentPagination::apply(const QJsonObject &command, const QJsonValue &value) const {
    if (!supportsPage())
        throw Error("Pagination is unavailable for this operation");
    auto object = value.toObject();
    auto key = collection;
    if (mode == RomMap) {
        const auto filter = command["filter"].toString("all");
        if (filter == "owned")
            key = "ownedSpans";
        else if (filter == "lha")
            key = "lhaArchives";
        else if (filter == "free")
            key = "freePaddingRuns";
        else {
            QJsonArray spans;
            for (const auto field : {"ownedSpans", "lhaArchives", "freePaddingRuns"}) {
                for (const auto &span : object.take(field).toArray()) {
                    auto row = span.toObject();
                    row["collection"] = field;
                    spans.append(row);
                }
            }
            object[key] = spans;
        }
    }
    const auto target = value.isArray() ? value : object.value(key);
    if (!target.isArray())
        throw Error("Pagination needs a list result");
    const auto all = target.toArray();
    const auto page = command["page"].toObject();
    const auto start = agentInt(page["start"], "page.start");
    const auto limit = agentInt(page["limit"], "page.limit");
    QJsonArray items;
    if (mode == Window) {
        // Large ROM reads materialize only the requested window.
        items = all;
    } else {
        for (auto i = start; i < all.size() && i - start < limit; ++i)
            items.append(all.at(i));
        object["total"] = all.size();
    }
    if (value.isObject())
        object[key] = items;
    object["items"] = items;
    object["start"] = start;
    return object;
}
} // namespace lordly
