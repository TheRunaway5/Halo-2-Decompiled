#pragma once

#include "campaign/ai/native_campaign_ai_behavior_score_frame_tu15.hpp"

namespace halo2 {

namespace native_tu15_entity_dirty_detail {

inline bool enabled() {
    static const bool reference = [] {
        const auto *value = std::getenv("HALO2_REFERENCE_ENTITY_DIRTY_B7E50");
        return value && *value && *value != '0';
    }();
    return !reference;
}

// B7E50 receives a simulation entity and its update mask from the two
// stack arguments. Only a publishing session and an active entity row
// can change the retained mask.
template<class State, class Pc, class At, class Finish>
void run(State &state, Pc pc, At at, Finish finish) {
    using physics_step_detail::r;
    using physics_step_detail::w;
    auto &eax = state.gp[0], &ecx = state.gp[1], &edx = state.gp[2];
    auto &flags = state.flags;
    const auto stack = state.gp[4];
    const auto read = [&](std::uint32_t site, std::uint32_t address, unsigned width = 4) {
        at(site);
        return r(state.memory, address, width);
    };
    const auto write_mask = [&](std::uint32_t address) {
        constexpr std::uint32_t write_site = 0xb7e97u;
        const auto old_mask = read(write_site, address);
        auto result_flags = flags;
        const auto mask = result_flags.logic(old_mask | edx, 4u);
        if (state.observe) {
            const SourcePhysicsContactRecordObserver committed = [&](const auto &event) {
                flags = result_flags;
                state.observe(event);
            };
            w(state.memory, committed, pc(write_site), address, 4u, mask);
        } else {
            w(state.memory, {}, pc(write_site), address, 4u, mask);
            flags = result_flags;
        }
    };
    ecx = read(0xb7e50u, 0x4dc04cu);
    eax = read(0xb7e56u, ecx + 8u);
    at(0xb7e59u);
    flags.minus(eax, 4u, 4u);
    at(0xb7e5cu);
    if (!flags.zf) {
        at(0xb7e5eu);
        flags.minus(eax, 5u, 4u);
        at(0xb7e61u);
        if (!flags.zf) {
            finish();
            return;
        }
    }
    at(0xb7e63u);
    flags.minus(eax, 3u, 4u);
    at(0xb7e66u);
    if (flags.zf) {
        finish();
        return;
    }
    at(0xb7e68u);
    flags.minus(eax, 5u, 4u);
    at(0xb7e6bu);
    if (!flags.zf) {
        eax = read(0xb7e6du, ecx + 4u);
        ecx = read(0xb7e70u, stack + 4u);
        edx = read(0xb7e74u, eax + 0x20a4u);
        at(0xb7e7au);
        eax = flags.plus(eax, 0x2098u, 4u);
        at(0xb7e7fu);
        ecx = flags.logic(ecx & 0x3ffu, 4u);
        flags.logic(read(0xb7e85u, edx + ecx * 8u + 0x44u, 1u) & 4u, 1u);
        at(0xb7e8au);
        if (!flags.zf) {
            edx = read(0xb7e8cu, stack + 8u);
            at(0xb7e90u);
            ecx *= 9u;
            at(0xb7e93u);
            eax += ecx * 4u + 0x14u;
            write_mask(eax + 0xcu);
        }
    }
    finish();
}

template<class State, class Pc, class Observe>
void dispatch(State &state, Pc pc, Observe observe) {
    const auto at = [&](std::uint32_t site) { observe(pc(site)); };
    const auto finish = [&] {
        at(0xb7e9au);
        state.pop();
        state.gp[4] += 8u;
    };
    run(state, pc, at, finish);
}

} // namespace native_tu15_entity_dirty_detail

inline void native_tu15_mark_entity_dirty_frame(native_campaign_ai_behavior_score_detail::Frame &frame,
    std::uint32_t continuation) {
    native_tu15_entity_dirty_detail::run(frame, [](auto pc) { return pc; },
        [&](auto pc) { frame.at(pc); }, [&] { frame.finish(0xb7e9au, continuation, 8u); });
}

} // namespace halo2
