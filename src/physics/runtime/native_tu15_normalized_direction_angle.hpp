#pragma once

#include "audio/native_tu15_sound_x87_primitives.hpp"
#include "gameplay/vehicles/native_tu15_vector3d_angle_between_systems.hpp"
#include "halo2/native_tu15_bsp_surface_2d_kernel.hpp"
#include "physics/runtime/native_crt_stack_store.hpp"
#include "physics/runtime/native_tu15_object_tick.hpp"
#include "physics/runtime/native_tu15_live_support_systems.hpp"
#include "physics/runtime/physics_contact_runtime_internal.hpp"

namespace halo2::native_normalized_direction_angle {

#if (defined(__i386__) || defined(__x86_64__)) && !defined(_MSC_VER)
namespace vector = native_vector3d_angle_between;
namespace sse = native_bsp_surface_2d_detail;

template<bool Literal, class State, class Acos>
void run(State &state, Acos &&acos) {
    constexpr unsigned eax = 0, ecx = 1, edx = 2, esp = 4;
    auto &gp = state.gp;
    auto &flags = state.flags;
    auto &xmm = state.xmm;
    native_object_tick_detail::boundary::Port<State,true,Literal> port{state,nullptr,nullptr,{}};
    const auto scalar = [&](std::uint32_t site, std::uint32_t address) {
        return sse::scalar(port.read(site,address,4));
    };
    const auto same_word = [&](std::uint32_t offset, std::uint32_t load, std::uint32_t compare,
                               std::uint32_t branch) {
        gp[edx] = port.read(load,gp[ecx]+offset,4);
        flags.minus(gp[edx],port.read(compare,gp[eax]+offset,4),4);
        port.at(branch);
        return flags.zf;
    };
    const auto push = [&](std::uint32_t site, std::uint32_t value) {
        port.at(site);
        native_crt_stack::push(state,site,value);
    };
    const auto finish = [&](std::uint32_t restore, std::uint32_t ret) {
        gp[ecx] = port.pop(restore);
        port.ret(ret,0);
    };
    const auto spill_scalar = [&](std::uint32_t site, unsigned lane) {
        port.store(site,gp[esp],4,std::bit_cast<std::uint32_t>(_mm_cvtss_f32(xmm[lane])));
    };
    const auto greater = [&](std::uint32_t compare, std::uint32_t branch, unsigned left, unsigned right) {
        port.at(compare);
        flags.scalar_compare(xmm[left],xmm[right],false);
        port.at(branch);
        return !flags.cf && !flags.zf;
    };
    const auto call_acos = [&](std::uint32_t load, std::uint32_t site, std::uint32_t returned,
                               std::uint32_t reload, std::uint32_t restore, std::uint32_t ret) {
        const auto bits = port.read(load,gp[esp],4);
        state.fp.push(native_live_support::x87::load_single(bits));
        state.fp.status &= ~0x200u;
        push(site,returned);
        port.enter(vector::crt_acos_target,[&](State &active) { acos(active,vector::crt_acos_target,site); });

        // A rejected destination write leaves ST0 and the x87 status intact.
        // A post-store observer sees the newly retired stack and status.
        port.at(returned);
        using physics_contact_runtime_detail::source_load_x87_exception_flags;
        using physics_contact_runtime_detail::source_x87_exception_flags;
        const auto previous = source_x87_exception_flags();
        auto status = state.fp.status;
        const auto value = native_sound_x87_detail::single_spill(state.fp.st(0),status);
        bool retired = false;
        const auto commit = [&] { state.fp.status = status; state.fp.pop(); retired = true; };
        try {
            if (state.observe) {
                const SourcePhysicsContactRecordObserver publish = [&](const auto &record) {
                    commit();
                    state.observe(record);
                };
                physics_step_detail::w(state.memory,publish,returned,gp[esp],4,value);
            } else {
                physics_step_detail::w(state.memory,state.observe,returned,gp[esp],4,value);
                commit();
            }
        } catch (...) {
            if (!retired) source_load_x87_exception_flags(previous);
            throw;
        }
        xmm[0] = scalar(reload,gp[esp]);
        finish(restore,ret);
    };

    push(0x11f910u,gp[ecx]);
    if (same_word(offsetof(vector::Vec3,x),0x11f911u,0x11f913u,0x11f915u) &&
        same_word(offsetof(vector::Vec3,y),0x11f917u,0x11f91au,0x11f91du) &&
        same_word(offsetof(vector::Vec3,z),0x11f91fu,0x11f922u,0x11f925u)) {
        port.at(0x11f927u); xmm[0] = _mm_setzero_ps();
        finish(0x11f92au,0x11f92bu);
        return;
    }

    // Form the dot product in Z, Y, X order. Both operands are re-read
    // after the integer early equality test, including overlapping inputs.
    xmm[0] = scalar(0x11f92cu,gp[ecx]+offsetof(vector::Vec3,z));
    xmm[0] = sse::multiply(xmm[0],scalar(0x11f931u,gp[eax]+offsetof(vector::Vec3,z)));
    xmm[1] = scalar(0x11f936u,gp[ecx]+offsetof(vector::Vec3,y));
    xmm[1] = sse::multiply(xmm[1],scalar(0x11f93bu,gp[eax]+offsetof(vector::Vec3,y)));
    port.at(0x11f940u); xmm[0] = sse::add(xmm[0],xmm[1]);
    xmm[1] = scalar(0x11f944u,gp[ecx]+offsetof(vector::Vec3,x));
    xmm[1] = sse::multiply(xmm[1],scalar(0x11f948u,gp[eax]+offsetof(vector::Vec3,x)));
    port.at(0x11f94cu); xmm[0] = sse::add(xmm[0],xmm[1]);

    xmm[1] = scalar(0x11f950u,vector::float_neg_one_global);
    bool use_stack_clamp = false;
    if (greater(0x11f958u,0x11f95bu,1,0)) {
        port.at(0x11f95du); xmm[0] = xmm[1];
        port.at(0x11f960u);
    } else {
        xmm[2] = scalar(0x11f962u,vector::float_one_global);
        if (greater(0x11f96au,0x11f96du,0,2)) {
            port.at(0x11f96fu); xmm[0] = xmm[2];
            port.at(0x11f972u);
        } else if (greater(0x11f974u,0x11f977u,1,0)) {
            spill_scalar(0x11f979u,1);
            call_acos(0x11f97eu,0x11f981u,0x11f986u,0x11f989u,0x11f98eu,0x11f98fu);
            return;
        } else {
            port.at(0x11f990u); flags.scalar_compare(xmm[0],xmm[2],false);
            spill_scalar(0x11f993u,2);
            port.at(0x11f998u); use_stack_clamp = !flags.cf && !flags.zf;
        }
    }
    if (!use_stack_clamp) spill_scalar(0x11f99au,0);
    call_acos(0x11f99fu,0x11f9a2u,0x11f9a7u,0x11f9aau,0x11f9afu,0x11f9b0u);
}
#else
template<bool Literal, class State, class Acos>
void run(State &, Acos &&) {
    throw std::runtime_error("Native normalized direction angle arithmetic backend unavailable");
}
#endif

} // namespace halo2::native_normalized_direction_angle
