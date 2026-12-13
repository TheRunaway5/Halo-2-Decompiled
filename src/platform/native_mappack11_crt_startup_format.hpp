#pragma once

#include "halo2/death_startup_runtime.hpp"
#include "physics/runtime/physics_world_runtime_internal.hpp"
#include "platform/native_mappack11_crt_narrow.hpp"

namespace halo2::native_mappack11_crt_float {

inline bool owns_startup_format_call(const SourceUnitAnimationRuntimeCall& call) {
    return call.target == 0x327f10u && !call.tail &&
        (call.instruction == 0x11e0ffu || call.instruction == 0x1c7eadu);
}

template<class Required>
void format_startup_buffer(SourcePhysicsContactMemory& memory, const SourceUnitAnimationRuntimeCall& call,
                           SourceUnitAnimationRuntimeAbi& abi, SourcePhysicsFactoryFloatingPoint fp,
                           const SourceUnitAnimationRuntimeServices& startup,
                           const SourcePhysicsContactRecordObserver& observe, Required required) {
    if (!owns_startup_format_call(call) || physics_step_detail::r(memory,abi.gp[4]) != call.instruction+5u)
        throw std::runtime_error("Unverified MapPack11 startup formatter caller");

    auto contact = SourcePhysicsContactRuntimeServices{};
    contact.instruction = startup.instruction;
    contact.required_owner = [&](auto& bank, const auto& child_call, auto& child_abi, const auto& child_observe) {
        SourceUnitAnimationRuntimeAbi child = abi;
        static_cast<SourcePhysicsContactRuntimeAbi&>(child) = child_abi;
        try {
            required(bank,child_call,child,child_observe);
        } catch (...) {
            child_abi = static_cast<const SourcePhysicsContactRuntimeAbi&>(child);
            throw;
        }
        child_abi = static_cast<const SourcePhysicsContactRuntimeAbi&>(child);
    };
    if (!abi.floating_point) abi.floating_point = fp;
    const physics_step_detail::FpScope environment{*abi.floating_point};
    physics_world_runtime_detail::WorldState state{memory,observe,contact,SourcePhysicsContactImage::MapPack11};
    state.load(abi);
    const auto commit = [&] { static_cast<SourcePhysicsContactRuntimeAbi&>(abi) = state.save(); };
    try {
        format_narrow_buffer<false>(state,[](auto& owner, auto target, auto origin) {
            owner.required(origin,target,false);
        });
    } catch (...) {
        commit();
        throw;
    }
    commit();
}

} // namespace halo2::native_mappack11_crt_float
