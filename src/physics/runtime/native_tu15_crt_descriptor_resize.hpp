#pragma once

#include "physics/runtime/native_tu15_crt_descriptor.hpp"
#include "physics/runtime/native_tu15_stack_probe_abi.hpp"
#include "physics/runtime/native_tu15_stack_probe_observed.hpp"

namespace halo2::native_tu15_crt_descriptor {

namespace descriptor_resize_detail {
template<class State, bool Literal>
struct Frame : Port<State, true, Literal> {
    explicit Frame(State &state) : Port<State, true, Literal>{state,nullptr,nullptr,{}} {}

    // The callback sees the registers at the instruction entry and may
    // publish new values. Resolve all live operands after it has run.
    void load(std::uint32_t pc, unsigned reg, unsigned base, std::uint32_t offset) {
        this->at(pc);
        this->gp[reg] = physics_step_detail::r(this->s.memory, this->gp[base]+offset, 4);
    }
    void save(std::uint32_t pc, unsigned base, std::uint32_t offset, unsigned reg) {
        this->at(pc);
        physics_step_detail::w(this->s.memory, this->s.observe, pc, this->gp[base]+offset, 4, this->gp[reg]);
    }
    void store_immediate(std::uint32_t pc, unsigned base, std::uint32_t offset, std::uint32_t value) {
        this->at(pc);
        physics_step_detail::w(this->s.memory, this->s.observe, pc, this->gp[base]+offset, 4, value);
    }
    void push_register(std::uint32_t pc, unsigned reg) {
        this->at(pc);
        this->s.push(pc, this->gp[reg]);
    }
    void push_local(std::uint32_t pc, unsigned base, std::uint32_t offset) {
        this->at(pc);
        this->s.push(pc, physics_step_detail::r(this->s.memory, this->gp[base]+offset, 4));
    }
};

template<bool Literal, SourcePhysicsContactImage Image, class State>
void probe_resize_stack(State &state) {
    if (!state.services.instruction) {
        native_stack_probe_detail::run_admitted(state, native_page_window_detail::Noop{},
                                                 Image == SourcePhysicsContactImage::MapPack11 ? 0x3b70u : 0u);
        return;
    }

    native_stack_probe_detail::run_observed<Literal, Image>(state);
}
} // namespace descriptor_resize_detail

// SetEndOfFile queries the current offset, then submits distinct EOF and
// allocation-size requests. Each request retains its original stack frame.
template<bool Literal, SourcePhysicsContactImage Image = SourcePhysicsContactImage::TitleUpdate15,
         class State, class Route>
void set_end_of_file(State &state, Route route) {
    using Address = native_crt_image::Addresses<Image>;
    constexpr auto pc = Address::xapi;
    descriptor_resize_detail::Frame<State, Literal> p{state};
    auto &g = p.gp;
    auto &flags = p.flags;

    p.push_register(pc(0x2dc2f4u), ebp);
    p.at(pc(0x2dc2f5u)); g[ebp] = g[esp];
    p.at(pc(0x2dc2f7u)); g[esp] = flags.minus(g[esp], 0x20u, 4);
    p.push(pc(0x2dc2fau), 14u);
    p.push(pc(0x2dc2fcu), 8u);
    p.at(pc(0x2dc2feu)); g[eax] = g[ebp] - 8u;
    p.push_register(pc(0x2dc301u), eax);
    p.at(pc(0x2dc302u)); g[eax] = g[ebp] - 0x20u;
    p.push_register(pc(0x2dc305u), eax);
    p.push_local(pc(0x2dc306u), ebp, 8u);
    call_cell(p, pc(0x2dc309u), pc(0x2dc30fu), Address::data(0x41b65cu, 0x417bbcu), route);
    p.at(pc(0x2dc30fu)); flags.logic(g[eax], 4);
    p.at(pc(0x2dc311u));
    if (flags.sf != flags.of) {
        p.push_register(pc(0x2dc313u), eax);
        p.call_routed(route, pc(0x2dc314u), pc(0x2dc319u), pc(0x2dbc84u));
        p.at(pc(0x2dc319u)); g[eax] = flags.logic(0, 4);
        p.at(pc(0x2dc31bu));
    } else {
        p.load(pc(0x2dc31du), eax, ebp, 0u - 8u);
        p.push_register(pc(0x2dc320u), esi);
        g[esi] = p.read(pc(0x2dc321u), Address::data(0x41b664u, 0x417bc4u), 4);
        p.save(pc(0x2dc327u), ebp, 0u - 0x10u, eax);
        p.load(pc(0x2dc32au), eax, ebp, 0u - 4u);
        p.push(pc(0x2dc32du), 20u);
        p.save(pc(0x2dc32fu), ebp, 0u - 0xcu, eax);
        p.push(pc(0x2dc332u), 8u);
        p.at(pc(0x2dc334u)); g[eax] = g[ebp] - 0x10u;
        p.push_register(pc(0x2dc337u), eax);
        p.at(pc(0x2dc338u)); g[eax] = g[ebp] - 0x20u;
        p.push_register(pc(0x2dc33bu), eax);
        p.push_local(pc(0x2dc33cu), ebp, 8u);
        p.at(pc(0x2dc33fu));
        const auto extent_target = g[esi];
        state.push(pc(0x2dc33fu), pc(0x2dc341u));
        route(state, extent_target, pc(0x2dc33fu));
        p.at(pc(0x2dc341u)); flags.logic(g[eax], 4);
        p.at(pc(0x2dc343u));
        bool failed = flags.sf != flags.of;
        if (!failed) {
            p.load(pc(0x2dc345u), eax, ebp, 0u - 8u);
            p.save(pc(0x2dc348u), ebp, 0u - 0x18u, eax);
            p.load(pc(0x2dc34bu), eax, ebp, 0u - 4u);
            p.push(pc(0x2dc34eu), 19u);
            p.save(pc(0x2dc350u), ebp, 0u - 0x14u, eax);
            p.push(pc(0x2dc353u), 8u);
            p.at(pc(0x2dc355u)); g[eax] = g[ebp] - 0x18u;
            p.push_register(pc(0x2dc358u), eax);
            p.at(pc(0x2dc359u)); g[eax] = g[ebp] - 0x20u;
            p.push_register(pc(0x2dc35cu), eax);
            p.push_local(pc(0x2dc35du), ebp, 8u);
            p.at(pc(0x2dc360u));
            const auto allocation_target = g[esi];
            state.push(pc(0x2dc360u), pc(0x2dc362u));
            route(state, allocation_target, pc(0x2dc360u));
            p.at(pc(0x2dc362u)); flags.logic(g[eax], 4);
            p.at(pc(0x2dc364u));
            failed = flags.sf != flags.of;
        }
        if (failed) {
            p.push_register(pc(0x2dc36bu), eax);
            p.call_routed(route, pc(0x2dc36cu), pc(0x2dc371u), pc(0x2dbc84u));
            p.at(pc(0x2dc371u)); g[eax] = flags.logic(0, 4);
        } else {
            p.at(pc(0x2dc366u)); g[eax] = flags.logic(0, 4);
            p.at(pc(0x2dc368u)); g[eax] = flags.increment(g[eax], 4, false);
            p.at(pc(0x2dc369u));
        }
        g[esi] = p.pop(pc(0x2dc373u));
    }
    p.at(pc(0x2dc374u)); g[esp] = g[ebp]; g[ebp] = state.pop();
    p.ret(pc(0x2dc375u), 4);
}

// The descriptor worker assumes the caller owns the descriptor. Its
// extension path writes chunks through the same unlocked descriptor owner
// as ordinary writes, and restores the prior text mode on either result.
template<bool Literal, SourcePhysicsContactImage Image = SourcePhysicsContactImage::TitleUpdate15,
         class State, class Route>
void resize_descriptor(State &state, Route route) {
    using Address = native_crt_image::Addresses<Image>;
    constexpr auto pc = Address::crt;
    descriptor_resize_detail::Frame<State, Literal> p{state};
    auto &g = p.gp;
    auto &flags = p.flags;

    p.push_register(pc(0x3335cdu), ebp);
    p.at(pc(0x3335ceu)); g[ebp] = g[esp];
    p.at(pc(0x3335d0u)); g[eax] = 0x1008u;
    p.call(pc(0x3335d5u), pc(0x3335dau), pc(0x32a660u),
           descriptor_resize_detail::probe_resize_stack<Literal, Image, State>);
    p.push_register(pc(0x3335dau), esi);
    p.push_register(pc(0x3335dbu), edi);
    p.push(pc(0x3335dcu), 1u);
    p.at(pc(0x3335deu)); g[esi] = flags.logic(0, 4);
    p.push_register(pc(0x3335e0u), esi);
    p.push_local(pc(0x3335e1u), ebp, 8u);
    p.call_routed(route, pc(0x3335e4u), pc(0x3335e9u), pc(0x33188eu));
    p.at(pc(0x3335e9u)); g[edi] = flags.logic(0xffffffffu, 4);
    p.at(pc(0x3335ecu)); g[esp] = flags.plus(g[esp], 0xcu, 4);
    p.at(pc(0x3335efu)); flags.minus(g[eax], g[edi], 4);
    p.save(pc(0x3335f1u), ebp, 0u - 4u, eax);
    p.at(pc(0x3335f4u));
    bool failed_seek = flags.zf;
    if (!failed_seek) {
        p.push(pc(0x3335fau), 2u);
        p.push_register(pc(0x3335fcu), esi);
        p.push_local(pc(0x3335fdu), ebp, 8u);
        p.call_routed(route, pc(0x333600u), pc(0x333605u), pc(0x33188eu));
        p.at(pc(0x333605u)); g[esp] = flags.plus(g[esp], 0xcu, 4);
        p.at(pc(0x333608u)); flags.minus(g[eax], g[edi], 4);
        p.at(pc(0x33360au));
        failed_seek = flags.zf;
    }
    if (failed_seek) {
        p.at(pc(0x3336eau)); g[eax] = g[edi];
    } else {
        p.push_register(pc(0x333610u), ebx);
        p.load(pc(0x333611u), ebx, ebp, 0xcu);
        p.at(pc(0x333614u)); g[ebx] = flags.minus(g[ebx], g[eax], 4);
        p.at(pc(0x333616u)); flags.logic(g[ebx], 4);
        p.at(pc(0x333618u));
        if (!flags.zf && flags.sf == flags.of) {
            p.push(pc(0x33361au), 0x8000u);
            p.push_local(pc(0x33361fu), ebp, 8u);
            p.at(pc(0x333622u)); g[eax] = flags.logic(0, 4);
            p.at(pc(0x333624u)); g[ecx] = 0x400u;
            p.at(pc(0x333629u)); g[edi] = g[ebp] - 0x1008u;
            p.at(pc(0x33362fu));
            while (g[ecx]) {
                physics_step_detail::w(state.memory, state.observe, pc(0x33362fu), g[edi], 4, g[eax]);
                g[edi] += (state.other_flags & 0x400u) ? -4u : 4u;
                --g[ecx];
            }
            p.call_routed(route, pc(0x333631u), pc(0x333636u), pc(0x333da7u));
            g[ecx] = p.pop(pc(0x333636u));
            g[ecx] = p.pop(pc(0x333637u));
            p.save(pc(0x333638u), ebp, 0u - 8u, eax);
            p.at(pc(0x33363bu)); g[edi] = 0x1000u;
            for (;;) {
                p.at(pc(0x333640u)); flags.minus(g[ebx], g[edi], 4);
                p.at(pc(0x333642u)); g[eax] = g[edi];
                p.at(pc(0x333644u));
                if (flags.sf != flags.of) { p.at(pc(0x333646u)); g[eax] = g[ebx]; }
                p.push_register(pc(0x333648u), eax);
                p.at(pc(0x333649u)); g[eax] = g[ebp] - 0x1008u;
                p.push_register(pc(0x33364fu), eax);
                p.push_local(pc(0x333650u), ebp, 8u);
                p.call_routed(route, pc(0x333653u), pc(0x333658u), pc(0x330936u));
                p.at(pc(0x333658u)); g[esp] = flags.plus(g[esp], 0xcu, 4);
                p.at(pc(0x33365bu)); flags.minus(g[eax], 0xffffffffu, 4);
                p.at(pc(0x33365eu));
                if (flags.zf) {
                    p.call_routed(route, pc(0x333668u), pc(0x33366du), pc(0x32f1eeu));
                    p.at(pc(0x33366du)); flags.minus(physics_step_detail::r(state.memory, g[eax], 4), 5u, 4);
                    p.at(pc(0x333670u));
                    if (flags.zf) {
                        p.call_routed(route, pc(0x333672u), pc(0x333677u), pc(0x32f1e5u));
                        p.store_immediate(pc(0x333677u), eax, 0u, 13u);
                    }
                    p.at(pc(0x33367du)); g[esi] = flags.logic(0xffffffffu, 4);
                    break;
                }
                p.at(pc(0x333660u)); g[ebx] = flags.minus(g[ebx], g[eax], 4);
                p.at(pc(0x333662u)); flags.logic(g[ebx], 4);
                p.at(pc(0x333664u));
                if (flags.zf || flags.sf != flags.of) {
                    p.at(pc(0x333666u));
                    break;
                }
            }
            p.push_local(pc(0x333680u), ebp, 0u - 8u);
            p.push_local(pc(0x333683u), ebp, 8u);
            p.call_routed(route, pc(0x333686u), pc(0x33368bu), pc(0x333da7u));
            g[ecx] = p.pop(pc(0x33368bu));
            g[ecx] = p.pop(pc(0x33368cu));
            p.at(pc(0x33368du));
        } else {
            p.at(pc(0x33368fu));
            if (flags.sf != flags.of) {
                p.push(pc(0x333691u), 0u);
                p.push_local(pc(0x333693u), ebp, 0xcu);
                p.push_local(pc(0x333696u), ebp, 8u);
                p.call_routed(route, pc(0x333699u), pc(0x33369eu), pc(0x33188eu));
                p.push_local(pc(0x33369eu), ebp, 8u);
                p.call_routed(route, pc(0x3336a1u), pc(0x3336a6u), pc(0x3306b7u));
                p.at(pc(0x3336a6u)); g[esp] = flags.plus(g[esp], 0x10u, 4);
                p.push_register(pc(0x3336a9u), eax);
                p.call_routed(route, pc(0x3336aau), pc(0x3336afu), Address::xapi(0x2dc2f4u));
                p.at(pc(0x3336afu)); g[esi] = g[eax];
                p.at(pc(0x3336b1u)); g[esi] = flags.minus(0, g[esi], 4);
                p.at(pc(0x3336b3u)); g[esi] = flags.borrow(g[esi], g[esi], 4);
                p.at(pc(0x3336b5u)); g[esi] = flags.minus(0, g[esi], 4);
                p.at(pc(0x3336b7u)); g[esi] = flags.increment(g[esi], 4, true);
                p.at(pc(0x3336b8u)); flags.minus(g[esi], g[edi], 4);
                p.at(pc(0x3336bau));
                if (flags.zf) {
                    p.call_routed(route, pc(0x3336bcu), pc(0x3336c1u), pc(0x32f1e5u));
                    p.store_immediate(pc(0x3336c1u), eax, 0u, 13u);
                    p.call_routed(route, pc(0x3336c7u), pc(0x3336ccu), pc(0x32f1eeu));
                    p.at(pc(0x3336ccu)); g[edi] = g[eax];
                    p.call_routed(route, pc(0x3336ceu), pc(0x3336d3u), Address::xapi(0x2dbc2eu));
                    p.save(pc(0x3336d3u), edi, 0u, eax);
                }
            }
        }
        p.push(pc(0x3336d5u), 0u);
        p.push_local(pc(0x3336d7u), ebp, 0u - 4u);
        p.push_local(pc(0x3336dau), ebp, 8u);
        p.call_routed(route, pc(0x3336ddu), pc(0x3336e2u), pc(0x33188eu));
        p.at(pc(0x3336e2u)); g[esp] = flags.plus(g[esp], 0xcu, 4);
        p.at(pc(0x3336e5u)); g[eax] = g[esi];
        g[ebx] = p.pop(pc(0x3336e7u));
        p.at(pc(0x3336e8u));
    }
    g[edi] = p.pop(pc(0x3336ecu));
    g[esi] = p.pop(pc(0x3336edu));
    p.at(pc(0x3336eeu)); g[esp] = g[ebp]; g[ebp] = state.pop();
    p.ret(pc(0x3336efu), 0);
}

} // namespace halo2::native_tu15_crt_descriptor
