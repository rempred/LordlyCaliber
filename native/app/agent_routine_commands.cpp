#include "app/agent_operations.h"
#include "app/agent_routine_check.h"
#include "app/agent_schema.h"
#include "engine/project.h"
#include "rebuild/user_patches.h"
#include <QTemporaryDir>

namespace lordly {
namespace {
QJsonValue checkRoutine(AgentExecutionContext &ctx, const QJsonObject &o) {
    auto &p = ctx.project;
    const auto &root = ctx.library;
    const auto &tools = ctx.tools;
    if (agentOptBool(o, "useProjectBuild")) {
        QTemporaryDir buildDir(QDir(QDir::tempPath()).filePath("lordly-routine-XXXXXX"));
        if (!buildDir.isValid())
            throw Error("Cannot create temporary routine.check build directory");
        const auto built = rebuild(p, tools, buildDir.path());
        const auto candidateRom = Rom::fromBytes(built.image, "in-memory project build");
        return agentRoutineCheck(p.rom(), root.absolutePath(), o, &candidateRom,
                                 built.linkedLayout ? &*built.linkedLayout : nullptr);
    }
    return agentRoutineCheck(p.rom(), root.absolutePath(), o, nullptr, nullptr,
                             hasEnabledShiftablePatches(p.codePatches()));
}
} // namespace

void registerRoutineOperations(AgentRegistry &registry) {
    using namespace agent_schema;
    const auto routine = agentRoutineCheckSchema();
    const auto request = routine["request"].toObject();
    const auto response = routine["response"].toObject();
    registry.insert(
        {"routine.check",
         "compare original and candidate ROM or in-project build routines on bounded named input cases",
         readOnly, noPage, checkRoutine, request, response, response, routine["example"].toObject(),
         routine["notes"]});
}
} // namespace lordly
