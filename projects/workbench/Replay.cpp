#include <array>
#include <fstream>
#include <iostream>
#include <iterator>
#include <orion/Scene.h>
#include <stdexcept>
#include <wsbc/Runtime.hpp>

namespace workbench {
/// @brief Describe one replay step.
/// @details Both input paths receive the same typed values.
struct Step final {
    const char* name; ///< Export and operation name.
    orion::SceneAction action; ///< Matching permission.
    unsigned value; ///< Operation argument.
    unsigned grants; ///< Available operations.
};

/// @brief Reject a difference between replay paths.
/// @details A failed comparison aborts this test with a diagnostic.
/// @param condition Required comparison.
void require(bool condition)
{
    if (!condition) {
        throw std::runtime_error("scene replay mismatch");
    }
}

/// @brief Invoke one compiled Warspite rule.
/// @details Bind exactly one capability when the corresponding grant exists.
/// @param scene Current scene.
/// @param runtime Verified bytecode instance.
/// @param step Requested command.
/// @return True on state transition.
bool scripted(orion::Scene& scene, wsbc::Runtime& runtime, const Step& step)
{
    const std::array<wsbc::HostValue, 2> args { wsbc::capability("scene"),
        wsbc::makeHostInt(static_cast<int>(step.value)) };
    const bool allowed { (step.grants & static_cast<unsigned>(step.action)) != 0U };
    std::map<std::string, wsbc::HostCap> grants;
    if (allowed) {
        wsbc::HostCap grant;
        grant.meta = { "scene", true, { { step.name, true, true } } };
        grant.cb   = [&](const std::string& op, const std::vector<wsbc::HostValue>& values) {
            require(op == step.name);
            const unsigned id { static_cast<unsigned>(std::get<1>(values.at(0).storage())) };
            const bool result { scene.apply(step.action, id, step.grants) };
            return wsbc::HostValue { wsbc::VmStorage { 3, static_cast<int>(result), 0.0, { }, { }, { } } };
        };
        grants.emplace("scene", grant);
    }
    const wsbc::VmOutcome outcome { runtime.invoke(step.name, args, grants) };
    if (!allowed) {
        require(!std::get<0>(outcome.result) && outcome.transcript.empty());
        return false;
    }
    require(std::get<0>(outcome.result));
    require(outcome.transcript.size() == 1U);
    return std::get<1>(std::get<2>(outcome.result).storage()) != 0;
}

/// @brief Run the same trace through direct and scripted dispatch.
/// @details The last two commands exercise denial and an unknown identifier.
/// @param runtime Verified scene module.
void replay(wsbc::Runtime& runtime)
{
    const Step steps[] = { { "select", orion::SceneAction::Select, 1, 1 },
        { "select", orion::SceneAction::Select, 2, 1 }, { "highlight", orion::SceneAction::Highlight, 2, 4 },
        { "filter", orion::SceneAction::Filter, 2, 2 }, { "filter", orion::SceneAction::Filter, 7, 2 },
        { "highlight", orion::SceneAction::Highlight, 3, 0 }, { "select", orion::SceneAction::Select, 5, 1 } };
    orion::Scene manual;
    orion::Scene script;
    for (unsigned id = 1; id <= 3; ++id) {
        require(manual.add(id, id));
        require(script.add(id, id));
    }
    for (const Step& step : steps) {
        const bool expected { manual.apply(step.action, step.value, step.grants) };
        require(scripted(script, runtime, step) == expected);
        require(manual.selection() == script.selection());
        require(manual.highlight() == script.highlight());
        for (unsigned id = 1; id <= 3; ++id) {
            require(manual.visible(id) == script.visible(id));
        }
    }
    require((script.selection() == 2U) && (script.highlight() == 2U));
    std::cout << "PASS seven native scene transitions\n";
}
}
/// @brief Load a precompiled module without the compiler.
/// @details The caller supplies the frozen bytes.
/// @param argc Argument count.
/// @param argv Program name and bytecode path.
/// @return Zero for exact parity.
int main(int argc, char** argv)
{
    if (argc != 2) {
        return 2;
    }
    std::ifstream input(argv[1], std::ios::binary);
    const std::string bytes(std::istreambuf_iterator<char>(input), { });
    wsbc::Runtime runtime(bytes);
    workbench::replay(runtime);
}
