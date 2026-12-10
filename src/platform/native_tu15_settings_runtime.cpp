#include "halo2/source_tu15_settings.hpp"
#include "assets/native_tu15_nv_setting_thunk_systems.hpp"
#include "physics/runtime/physics_world_runtime_internal.hpp"

namespace halo2 {
namespace {
using namespace physics_world_runtime_detail;

constexpr unsigned result_register = 0;
constexpr unsigned stack_pointer = 4;
constexpr unsigned frame_pointer = 5;
constexpr std::uint32_t status_import_slot = 0x41b610u;

// These tags preserve the existing diagnostics at the call boundary.
void observe_step(const WorldState &frame, std::uint32_t site) {
    if (frame.services.instruction) {
        frame.services.instruction(site);
    }
}

void query_startup_settings(WorldState &frame) {
    struct Argument {
        std::uint32_t caller_offset;
        std::uint32_t store_site;
    };
    constexpr std::array arguments{
        Argument{24, 0x2e0fe5u},
        Argument{20, 0x2e0fe8u},
        Argument{16, 0x2e0febu},
        Argument{12, 0x2e0feeu},
        Argument{8, 0x2e0ff1u},
    };
    for (const auto &argument : arguments) {
        observe_step(frame, argument.store_site);
        const auto value = r(frame.memory, frame.gp[frame_pointer] + argument.caller_offset, 4);
        frame.push(argument.store_site, value);
    }

    constexpr std::uint32_t query_call_site = 0x2e0ff4u;
    constexpr std::uint32_t query_return = 0x2e0ff9u;
    constexpr std::uint32_t query_thunk = 0x2e101cu;
    observe_step(frame, query_call_site);
    frame.push(query_call_site, query_return);
    observe_step(frame, query_thunk);
    const auto target = r(frame.memory, native_nv_setting_thunk::import_slot_global, 4);
    frame.required(query_thunk, target, true);
}

void convert_settings_status(WorldState &frame) {
    constexpr std::uint32_t save_status_site = 0x2e0ff9u;
    constexpr std::uint32_t status_call_site = 0x2e0ffau;
    constexpr std::uint32_t status_return = 0x2e1000u;
    observe_step(frame, save_status_site);
    frame.push(save_status_site, frame.gp[result_register]);
    observe_step(frame, status_call_site);
    frame.push(status_call_site, status_return);
    const auto target = r(frame.memory, status_import_slot, 4);
    frame.required(status_call_site, target, false);
}

void run_settings_wrapper(WorldState &frame) {
    // The surrounding startup owners inspect this retained stack frame.
    constexpr std::uint32_t save_frame_site = 0x2e0fe2u;
    observe_step(frame, save_frame_site);
    frame.push(save_frame_site, frame.gp[frame_pointer]);
    observe_step(frame, 0x2e0fe3u);
    frame.gp[frame_pointer] = frame.gp[stack_pointer];

    query_startup_settings(frame);
    convert_settings_status(frame);

    observe_step(frame, 0x2e1000u);
    frame.gp[frame_pointer] = frame.pop();
    observe_step(frame, 0x2e1001u);
    frame.pop();
    frame.gp[stack_pointer] += 5 * sizeof(std::uint32_t);
}
} // namespace

void source_run_tu15_settings_runtime(
    SourcePhysicsContactMemory &memory, SourcePhysicsContactRuntimeAbi &abi,
    SourcePhysicsFactoryFloatingPoint fp, const SourcePhysicsContactRuntimeServices &services,
    const SourcePhysicsContactRecordObserver &observe) {
    FpScope scope(fp);
    WorldState frame{memory, observe, services, SourcePhysicsContactImage::TitleUpdate15};
    frame.load(abi);
    try {
        run_settings_wrapper(frame);
    } catch (...) {
        abi = frame.save();
        throw;
    }
    abi = frame.save();
}
} // namespace halo2
