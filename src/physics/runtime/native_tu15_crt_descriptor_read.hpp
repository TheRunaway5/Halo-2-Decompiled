#pragma once

#include "physics/runtime/native_tu15_crt_descriptor.hpp"

namespace halo2::native_tu15_crt_descriptor {

template<class State, bool Literal>
struct ReadPort : Port<State, true, Literal> {
    using Base = Port<State, true, Literal>;
    explicit ReadPort(State& state) : Base{state, nullptr, nullptr, {}} {}

    template<class Address>
    std::uint32_t load(std::uint32_t pc, Address address, unsigned width) {
        this->at(pc);
        return physics_step_detail::r(this->s.memory, address(), width);
    }

    template<class Address, class Value>
    void save(std::uint32_t pc, Address address, unsigned width, Value value) {
        this->at(pc);
        physics_step_detail::w(this->s.memory, this->s.observe, pc, address(), width, value());
    }
};

// Both image variants use this XAPI read frame. The kernel retains ownership
// of the I/O status block, pending waits, and error status.
template<bool Literal, SourcePhysicsContactImage Image, class State, class Route>
void read_file_handle(State& state, Route route) {
    using Address = native_crt_image::Addresses<Image>;
    constexpr auto pc = Address::xapi;
    constexpr auto read_import = Address::data(0x41b6acu, 0x417c0cu);
    constexpr auto wait_import = Address::data(0x41b6a8u, 0x417c08u);
    constexpr std::uint32_t pending = 0x103u, end_of_file = 0xc0000011u;
    ReadPort<State, Literal> p{state};
    auto& g = p.gp;
    auto& flags = p.flags;
    p.at(pc(0x2dc131u)); state.push(pc(0x2dc131u), g[ebp]);
    p.at(pc(0x2dc132u)); g[ebp] = g[esp];
    p.at(pc(0x2dc134u)); g[esp] = flags.minus(g[esp], 0x10u, 4);
    p.at(pc(0x2dc137u)); state.push(pc(0x2dc137u), g[ebx]);
    p.at(pc(0x2dc138u)); state.push(pc(0x2dc138u), g[esi]);
    p.at(pc(0x2dc139u)); state.push(pc(0x2dc139u), g[edi]);
    g[edi] = p.load(pc(0x2dc13au), [&] { return g[ebp] + 0x14u; }, 4);
    p.at(pc(0x2dc13du)); g[ebx] = flags.logic(0, 4);
    p.at(pc(0x2dc13fu)); flags.minus(g[edi], g[ebx], 4);
    p.at(pc(0x2dc141u));
    if (!flags.zf) p.save(pc(0x2dc143u), [&] { return g[edi]; }, 4, [&] { return g[ebx]; });
    g[esi] = p.load(pc(0x2dc145u), [&] { return g[ebp] + 0x18u; }, 4);
    p.at(pc(0x2dc148u)); flags.minus(g[esi], g[ebx], 4);
    p.at(pc(0x2dc14au));

    bool success = false;
    bool status_on_stack = false;
    if (!flags.zf) {
        g[eax] = p.load(pc(0x2dc14cu), [&] { return g[esi] + 8u; }, 4);
        p.save(pc(0x2dc14fu), [&] { return g[ebp] - 0x10u; }, 4, [&] { return g[eax]; });
        g[eax] = p.load(pc(0x2dc152u), [&] { return g[esi] + 0xcu; }, 4);
        p.save(pc(0x2dc155u), [&] { return g[ebp] - 0xcu; }, 4, [&] { return g[eax]; });
        g[eax] = p.load(pc(0x2dc158u), [&] { return g[esi] + 0x10u; }, 4);
        p.at(pc(0x2dc15bu)); g[ecx] = g[ebp] - 0x10u;
        p.at(pc(0x2dc15eu)); state.push(pc(0x2dc15eu), g[ecx]);
        p.at(pc(0x2dc15fu)); state.push(pc(0x2dc15fu), physics_step_detail::r(state.memory, g[ebp] + 0x10u, 4));
        p.at(pc(0x2dc162u)); g[ecx] = g[eax];
        p.at(pc(0x2dc164u)); state.push(pc(0x2dc164u), physics_step_detail::r(state.memory, g[ebp] + 0xcu, 4));
        p.at(pc(0x2dc167u)); g[ecx] = (g[ecx] & ~0xffu) | flags.logic(g[ecx] & 1u, 1);
        p.at(pc(0x2dc16au)); g[ecx] = (g[ecx] & ~0xffu) | flags.minus(0, g[ecx] & 0xffu, 1);
        p.at(pc(0x2dc16cu)); state.push(pc(0x2dc16cu), g[esi]);
        p.at(pc(0x2dc16du)); g[edi] = pending;
        p.save(pc(0x2dc172u), [&] { return g[esi]; }, 4, [&] { return g[edi]; });
        p.at(pc(0x2dc174u)); g[ecx] = flags.borrow(g[ecx], g[ecx], 4);
        p.at(pc(0x2dc176u)); g[ecx] = ~g[ecx];
        p.at(pc(0x2dc178u)); g[ecx] = flags.logic(g[ecx] & g[esi], 4);
        p.at(pc(0x2dc17au)); state.push(pc(0x2dc17au), g[ecx]);
        p.at(pc(0x2dc17bu)); state.push(pc(0x2dc17bu), g[ebx]);
        p.at(pc(0x2dc17cu)); state.push(pc(0x2dc17cu), g[eax]);
        p.at(pc(0x2dc17du)); state.push(pc(0x2dc17du), physics_step_detail::r(state.memory, g[ebp] + 8u, 4));
        call_cell(p, pc(0x2dc180u), pc(0x2dc186u), read_import, route);
        p.at(pc(0x2dc186u)); flags.minus(g[eax], g[ebx], 4);
        p.at(pc(0x2dc188u));
        success = flags.sf == flags.of;
        if (success) {
            p.at(pc(0x2dc18au)); flags.minus(g[eax], g[edi], 4);
            p.at(pc(0x2dc18cu)); success = !flags.zf;
        }
        if (success) {
            g[eax] = p.load(pc(0x2dc18eu), [&] { return g[ebp] + 0x14u; }, 4);
            p.at(pc(0x2dc191u)); flags.minus(g[eax], g[ebx], 4);
            p.at(pc(0x2dc193u));
            if (!flags.zf) {
                g[ecx] = p.load(pc(0x2dc195u), [&] { return g[esi] + 4u; }, 4);
                p.save(pc(0x2dc198u), [&] { return g[eax]; }, 4, [&] { return g[ecx]; });
            }
        } else {
            p.at(pc(0x2dc19fu)); g[ecx] = end_of_file;
            p.at(pc(0x2dc1a4u)); flags.minus(g[eax], g[ecx], 4);
            p.at(pc(0x2dc1a6u));
            if (flags.zf) {
                g[eax] = p.load(pc(0x2dc1a8u), [&] { return g[ebp] + 0x14u; }, 4);
                p.at(pc(0x2dc1abu)); flags.minus(g[eax], g[ebx], 4);
                p.at(pc(0x2dc1adu));
                if (!flags.zf) p.save(pc(0x2dc1afu), [&] { return g[eax]; }, 4, [&] { return g[ebx]; });
                p.at(pc(0x2dc1b1u)); state.push(pc(0x2dc1b1u), g[ecx]);
                p.at(pc(0x2dc1b2u));
                status_on_stack = true;
            }
        }
    } else {
        p.at(pc(0x2dc1b4u)); state.push(pc(0x2dc1b4u), g[ebx]);
        p.at(pc(0x2dc1b5u)); state.push(pc(0x2dc1b5u), physics_step_detail::r(state.memory, g[ebp] + 0x10u, 4));
        p.at(pc(0x2dc1b8u)); g[eax] = g[ebp] - 8u;
        p.at(pc(0x2dc1bbu)); state.push(pc(0x2dc1bbu), physics_step_detail::r(state.memory, g[ebp] + 0xcu, 4));
        p.at(pc(0x2dc1beu)); state.push(pc(0x2dc1beu), g[eax]);
        p.at(pc(0x2dc1bfu)); state.push(pc(0x2dc1bfu), g[ebx]);
        p.at(pc(0x2dc1c0u)); state.push(pc(0x2dc1c0u), g[ebx]);
        p.at(pc(0x2dc1c1u)); state.push(pc(0x2dc1c1u), g[ebx]);
        p.at(pc(0x2dc1c2u)); state.push(pc(0x2dc1c2u), physics_step_detail::r(state.memory, g[ebp] + 8u, 4));
        call_cell(p, pc(0x2dc1c5u), pc(0x2dc1cbu), read_import, route);
        p.at(pc(0x2dc1cbu)); flags.minus(g[eax], pending, 4);
        p.at(pc(0x2dc1d0u));
        bool wait_failed = false;
        if (flags.zf) {
            p.at(pc(0x2dc1d2u)); state.push(pc(0x2dc1d2u), g[ebx]);
            p.at(pc(0x2dc1d3u)); state.push(pc(0x2dc1d3u), g[ebx]);
            p.at(pc(0x2dc1d4u)); state.push(pc(0x2dc1d4u), physics_step_detail::r(state.memory, g[ebp] + 8u, 4));
            call_cell(p, pc(0x2dc1d7u), pc(0x2dc1ddu), wait_import, route);
            p.at(pc(0x2dc1ddu)); flags.minus(g[eax], g[ebx], 4);
            p.at(pc(0x2dc1dfu));
            wait_failed = flags.sf != flags.of;
            if (!wait_failed) g[eax] = p.load(pc(0x2dc1e1u), [&] { return g[ebp] - 8u; }, 4);
        }
        if (!wait_failed) {
            p.at(pc(0x2dc1e4u)); flags.minus(g[eax], g[ebx], 4);
            p.at(pc(0x2dc1e6u)); success = flags.sf == flags.of;
        }
        if (success) {
            g[eax] = p.load(pc(0x2dc1e8u), [&] { return g[ebp] - 4u; }, 4);
            p.save(pc(0x2dc1ebu), [&] { return g[edi]; }, 4, [&] { return g[eax]; });
            p.at(pc(0x2dc1edu));
        } else {
            p.at(pc(0x2dc1efu)); flags.minus(g[eax], end_of_file, 4);
            p.at(pc(0x2dc1f4u));
            success = flags.zf;
            if (success) {
                p.save(pc(0x2dc1f6u), [&] { return g[edi]; }, 4, [&] { return g[ebx]; });
                p.at(pc(0x2dc1f8u));
            } else {
                p.at(pc(0x2dc1fau)); g[ecx] = g[eax];
                p.at(pc(0x2dc1fcu)); g[ecx] = flags.logic(g[ecx] & 0xc0000000u, 4);
                p.at(pc(0x2dc202u)); flags.minus(g[ecx], 0x80000000u, 4);
                p.at(pc(0x2dc208u));
                if (flags.zf) {
                    g[ecx] = p.load(pc(0x2dc20au), [&] { return g[ebp] - 4u; }, 4);
                    p.save(pc(0x2dc20du), [&] { return g[edi]; }, 4, [&] { return g[ecx]; });
                }
            }
        }
    }
    if (success) {
        p.at(pc(0x2dc19au)); g[eax] = flags.logic(0, 4);
        p.at(pc(0x2dc19cu)); g[eax] = flags.increment(g[eax], 4, false);
        p.at(pc(0x2dc19du));
    } else {
        if (!status_on_stack) {
            p.at(pc(0x2dc20fu));
            state.push(pc(0x2dc20fu), g[eax]);
        }
        p.call_routed(route, pc(0x2dc210u), pc(0x2dc215u), pc(0x2dbc84u));
        p.at(pc(0x2dc215u)); g[eax] = flags.logic(0, 4);
    }
    g[edi] = p.pop(pc(0x2dc217u));
    g[esi] = p.pop(pc(0x2dc218u));
    g[ebx] = p.pop(pc(0x2dc219u));
    p.at(pc(0x2dc21au)); g[esp] = g[ebp]; g[ebp] = state.pop();
    p.ret(pc(0x2dc21bu), 0x14u);
}

template<bool Literal, SourcePhysicsContactImage Image, class State, class Route>
void read_unlocked_descriptor(State& state, Route route) {
    using Address = native_crt_image::Addresses<Image>;
    constexpr auto pc = Address::crt;
    constexpr auto xapi = Address::xapi;
    constexpr auto descriptor_table = Address::data(0x573740u, 0x56b820u);
    ReadPort<State, Literal> p{state};
    auto& g = p.gp;
    auto& flags = p.flags;
    const auto update = [&](std::uint32_t site, auto resolve, unsigned width, auto operation) {
        p.at(pc(site));
        const auto address = resolve();
        const auto previous = physics_step_detail::r(state.memory, address, width);
        physics_step_detail::w(state.memory, state.observe, pc(site), address, width, operation(previous));
    };
    const auto low_al = [&](std::uint32_t value) { g[eax] = (g[eax] & ~0xffu) | value; };
    const auto descriptor_field = [&](unsigned offset) { return g[eax] + g[esi] + offset; };
    const auto read_file = [&](std::uint32_t site, std::uint32_t resume) {
        p.call_routed(route, pc(site), pc(resume), xapi(0x2dc131u));
    };
    const auto return_to_caller = [&] {
        g[edi] = p.pop(pc(0x3317deu));
        g[esi] = p.pop(pc(0x3317dfu));
        g[ebx] = p.pop(pc(0x3317e0u));
        p.at(pc(0x3317e1u)); g[esp] = g[ebp]; g[ebp] = state.pop();
        p.ret(pc(0x3317e2u), 0);
    };
    const auto return_zero = [&] {
        p.at(pc(0x3317dcu)); g[eax] = flags.logic(0, 4);
        return_to_caller();
    };
    p.at(pc(0x33160cu)); state.push(pc(0x33160cu), g[ebp]);
    p.at(pc(0x33160du)); g[ebp] = g[esp];
    p.at(pc(0x33160fu)); g[esp] = flags.minus(g[esp], 0xcu, 4);
    update(0x331612u, [&] { return g[ebp] - 8u; }, 4, [&](auto) { return flags.logic(0, 4); });
    flags.minus(p.load(pc(0x331616u), [&] { return g[ebp] + 0x10u; }, 4), 0, 4);
    p.at(pc(0x33161au)); state.push(pc(0x33161au), g[ebx]);
    g[ebx] = p.load(pc(0x33161bu), [&] { return g[ebp] + 0xcu; }, 4);
    p.at(pc(0x33161eu)); state.push(pc(0x33161eu), g[esi]);
    p.at(pc(0x33161fu)); state.push(pc(0x33161fu), g[edi]);
    p.at(pc(0x331620u)); g[edx] = g[ebx];
    p.at(pc(0x331622u));
    if (flags.zf) { return_zero(); return; }

    g[eax] = p.load(pc(0x331628u), [&] { return g[ebp] + 8u; }, 4);
    p.at(pc(0x33162bu)); g[ecx] = g[eax];
    p.at(pc(0x33162du)); g[eax] = flags.logic(g[eax] & 0x1fu, 4);
    p.at(pc(0x331630u)); g[ecx] = flags.right(g[ecx], 5, 4, true);
    p.at(pc(0x331633u)); g[esi] = g[eax] * 5u;
    p.at(pc(0x331636u)); g[edi] = descriptor_table + g[ecx] * 4u;
    g[eax] = p.load(pc(0x33163du), [&] { return g[edi]; }, 4);
    p.at(pc(0x33163fu)); g[esi] = flags.shift(g[esi], 3, 4);
    p.at(pc(0x331642u)); g[eax] = flags.plus(g[eax], g[esi], 4);
    const auto mode = p.load(pc(0x331644u), [&] { return g[eax] + 4u; }, 1);
    g[ecx] = (g[ecx] & ~0xffu) | mode;
    p.at(pc(0x331647u)); flags.logic(g[ecx] & 2u, 1);
    p.at(pc(0x33164au));
    if (!flags.zf) { return_zero(); return; }
    p.at(pc(0x331650u)); flags.logic(g[ecx] & 0x48u, 1);
    p.at(pc(0x331653u));
    if (!flags.zf) {
        flags.minus(p.load(pc(0x331655u), [&] { return g[eax] + 5u; }, 1), 0xau, 1);
        p.at(pc(0x331659u));
        if (!flags.zf) {
            g[eax] = p.load(pc(0x33165bu), [&] { return g[edi]; }, 4);
            low_al(p.load(pc(0x33165du), [&] { return descriptor_field(5); }, 1));
            update(0x331661u, [&] { return g[ebp] + 0x10u; }, 4, [&](auto v) { return flags.increment(v, 4, true); });
            p.save(pc(0x331664u), [&] { return g[ebx]; }, 1, [&] { return g[eax]; });
            g[eax] = p.load(pc(0x331666u), [&] { return g[edi]; }, 4);
            p.at(pc(0x331668u)); g[edx] = g[ebx] + 1u;
            p.save(pc(0x33166bu), [&] { return g[ebp] - 8u; }, 4, [&] { return 1; });
            p.save(pc(0x331672u), [&] { return descriptor_field(5); }, 1, [&] { return 0xa; });
        }
    }
    p.push(pc(0x331677u), 0);
    p.at(pc(0x331679u)); g[eax] = g[ebp] - 0xcu;
    p.at(pc(0x33167cu)); state.push(pc(0x33167cu), g[eax]);
    p.at(pc(0x33167du)); state.push(pc(0x33167du), physics_step_detail::r(state.memory, g[ebp] + 0x10u, 4));
    g[eax] = p.load(pc(0x331680u), [&] { return g[edi]; }, 4);
    p.at(pc(0x331682u)); state.push(pc(0x331682u), g[edx]);
    p.at(pc(0x331683u)); state.push(pc(0x331683u), physics_step_detail::r(state.memory, descriptor_field(0), 4));
    read_file(0x331686u, 0x33168bu);
    p.at(pc(0x33168bu)); flags.logic(g[eax], 4);
    p.at(pc(0x33168du));
    if (flags.zf) {
        p.call_routed(route, pc(0x33168fu), pc(0x331694u), xapi(0x2dbc2eu));
        p.push(pc(0x331694u), 5);
        g[esi] = p.pop(pc(0x331696u));
        p.at(pc(0x331697u)); flags.minus(g[eax], g[esi], 4);
        p.at(pc(0x331699u));
        if (flags.zf) {
            p.call_routed(route, pc(0x33169bu), pc(0x3316a0u), pc(0x32f1e5u));
            p.save(pc(0x3316a0u), [&] { return g[eax]; }, 4, [&] { return 9; });
            p.call_routed(route, pc(0x3316a6u), pc(0x3316abu), pc(0x32f1eeu));
            p.save(pc(0x3316abu), [&] { return g[eax]; }, 4, [&] { return g[esi]; });
            p.at(pc(0x3316adu));
        } else {
            p.at(pc(0x3316afu)); flags.minus(g[eax], 0x6du, 4);
            p.at(pc(0x3316b2u));
            if (flags.zf) { return_zero(); return; }
            p.at(pc(0x3316b8u)); state.push(pc(0x3316b8u), g[eax]);
            p.call_routed(route, pc(0x3316b9u), pc(0x3316beu), pc(0x32f1f7u));
            g[ecx] = p.pop(pc(0x3316beu));
        }
        p.at(pc(0x3316bfu)); g[eax] = flags.logic(0xffffffffu, 4);
        p.at(pc(0x3316c2u));
        return_to_caller();
        return;
    }

    g[eax] = p.load(pc(0x3316c7u), [&] { return g[ebp] - 0xcu; }, 4);
    g[ecx] = p.load(pc(0x3316cau), [&] { return g[edi]; }, 4);
    update(0x3316ccu, [&] { return g[ebp] - 8u; }, 4, [&](auto v) { return flags.plus(v, g[eax], 4); });
    flags.logic(p.load(pc(0x3316cfu), [&] { return g[ecx] + g[esi] + 4u; }, 1) & 0x80u, 1);
    p.at(pc(0x3316d4u));
    if (!flags.zf) {
        p.at(pc(0x3316dau)); flags.logic(g[eax], 4);
        p.at(pc(0x3316dcu));
        bool first_is_lf = false;
        if (!flags.zf) {
            flags.minus(p.load(pc(0x3316deu), [&] { return g[ebx]; }, 1), 0xa, 1);
            p.at(pc(0x3316e1u)); first_is_lf = flags.zf;
        }
        if (first_is_lf) {
            p.at(pc(0x3316e3u)); g[eax] = g[ecx];
            p.at(pc(0x3316e5u)); g[eax] = descriptor_field(4);
            update(0x3316e9u, [&] { return g[eax]; }, 1, [&](auto v) { return flags.logic(v | 4u, 1); });
            p.at(pc(0x3316ecu));
        } else {
            g[eax] = p.load(pc(0x3316eeu), [&] { return g[edi]; }, 4);
            p.at(pc(0x3316f0u)); g[eax] = descriptor_field(4);
            update(0x3316f4u, [&] { return g[eax]; }, 1, [&](auto v) { return flags.logic(v & 0xfbu, 1); });
        }

        // The original compacts the caller's buffer in place. ESP locals
        // are the published read cursor and exclusive end of that buffer.
        g[eax] = p.load(pc(0x3316f7u), [&] { return g[ebp] + 0xcu; }, 4);
        g[ecx] = p.load(pc(0x3316fau), [&] { return g[ebp] - 8u; }, 4);
        p.at(pc(0x3316fdu)); g[ecx] = flags.plus(g[ecx], g[eax], 4);
        p.at(pc(0x3316ffu)); flags.minus(g[eax], g[ecx], 4);
        p.save(pc(0x331701u), [&] { return g[ebp] + 0x10u; }, 4, [&] { return g[eax]; });
        p.save(pc(0x331704u), [&] { return g[ebp] - 8u; }, 4, [&] { return g[ecx]; });
        p.at(pc(0x331707u));
        while (flags.cf) {
            g[eax] = p.load(pc(0x33170du), [&] { return g[ebp] + 0x10u; }, 4);
            low_al(p.load(pc(0x331710u), [&] { return g[eax]; }, 1));
            p.at(pc(0x331712u)); flags.minus(g[eax] & 0xffu, 0x1a, 1);
            p.at(pc(0x331714u));
            if (flags.zf) {
                g[eax] = p.load(pc(0x3317c1u), [&] { return g[edi]; }, 4);
                flags.logic(p.load(pc(0x3317c3u), [&] { return descriptor_field(4); }, 1) & 0x40u, 1);
                p.at(pc(0x3317c8u));
                if (flags.zf) {
                    p.at(pc(0x3317cau)); g[esi] = descriptor_field(4);
                    update(0x3317ceu, [&] { return g[esi]; }, 1, [&](auto v) { return flags.logic(v | 2u, 1); });
                }
                break;
            }
            p.at(pc(0x33171au)); flags.minus(g[eax] & 0xffu, 0xd, 1);
            p.at(pc(0x33171cu));
            if (!flags.zf) {
                p.save(pc(0x33171eu), [&] { return g[ebx]; }, 1, [&] { return g[eax]; });
                p.at(pc(0x331720u)); g[ebx] = flags.increment(g[ebx], 4, false);
                update(0x331721u, [&] { return g[ebp] + 0x10u; }, 4, [&](auto v) { return flags.increment(v, 4, false); });
                p.at(pc(0x331724u));
            } else {
                // CRLF within the buffer is replaced with LF. A trailing
                // CR goes through the original one-byte read/lookahead path.
                p.at(pc(0x331729u)); g[ecx] = flags.increment(g[ecx], 4, true);
                flags.minus(p.load(pc(0x33172au), [&] { return g[ebp] + 0x10u; }, 4), g[ecx], 4);
                p.at(pc(0x33172du));
                bool emit_cr = false, emit_lf = false, advance = true;
                if (flags.cf) {
                    g[eax] = p.load(pc(0x33172fu), [&] { return g[ebp] + 0x10u; }, 4);
                    p.at(pc(0x331732u)); g[eax] = flags.increment(g[eax], 4, false);
                    flags.minus(p.load(pc(0x331733u), [&] { return g[eax]; }, 1), 0xa, 1);
                    p.at(pc(0x331736u));
                    if (flags.zf) {
                        update(0x331738u, [&] { return g[ebp] + 0x10u; }, 4, [&](auto v) { return flags.plus(v, 2, 4); });
                        p.at(pc(0x33173cu)); emit_lf = true;
                    } else {
                        p.save(pc(0x33173eu), [&] { return g[ebp] + 0x10u; }, 4, [&] { return g[eax]; });
                        p.at(pc(0x331741u)); emit_cr = true;
                    }
                } else {
                    update(0x331743u, [&] { return g[ebp] + 0x10u; }, 4, [&](auto v) { return flags.increment(v, 4, false); });
                    p.push(pc(0x331746u), 0);
                    p.at(pc(0x331748u)); g[eax] = g[ebp] - 0xcu;
                    p.at(pc(0x33174bu)); state.push(pc(0x33174bu), g[eax]);
                    p.push(pc(0x33174cu), 1);
                    p.at(pc(0x33174eu)); g[eax] = g[ebp] - 1u;
                    p.at(pc(0x331751u)); state.push(pc(0x331751u), g[eax]);
                    g[eax] = p.load(pc(0x331752u), [&] { return g[edi]; }, 4);
                    p.at(pc(0x331754u)); state.push(pc(0x331754u), physics_step_detail::r(state.memory, descriptor_field(0), 4));
                    read_file(0x331757u, 0x33175cu);
                    p.at(pc(0x33175cu)); flags.logic(g[eax], 4);
                    p.at(pc(0x33175eu));
                    if (flags.zf) {
                        p.call_routed(route, pc(0x331760u), pc(0x331765u), xapi(0x2dbc2eu));
                        p.at(pc(0x331765u)); flags.logic(g[eax], 4);
                        p.at(pc(0x331767u)); emit_cr = !flags.zf;
                    }
                    if (!emit_cr) {
                        flags.minus(p.load(pc(0x331769u), [&] { return g[ebp] - 0xcu; }, 4), 0, 4);
                        p.at(pc(0x33176du)); emit_cr = flags.zf;
                    }
                    if (!emit_cr) {
                        g[eax] = p.load(pc(0x33176fu), [&] { return g[edi]; }, 4);
                        flags.logic(p.load(pc(0x331771u), [&] { return descriptor_field(4); }, 1) & 0x48u, 1);
                        p.at(pc(0x331776u));
                        if (!flags.zf) {
                            low_al(p.load(pc(0x331778u), [&] { return g[ebp] - 1u; }, 1));
                            p.at(pc(0x33177bu)); flags.minus(g[eax] & 0xffu, 0xa, 1);
                            p.at(pc(0x33177du)); emit_lf = flags.zf;
                            if (!emit_lf) {
                                p.save(pc(0x33177fu), [&] { return g[ebx]; }, 1, [&] { return 0xd; });
                                g[ecx] = p.load(pc(0x331782u), [&] { return g[edi]; }, 4);
                                p.save(pc(0x331784u), [&] { return g[ecx] + g[esi] + 5u; }, 1, [&] { return g[eax]; });
                                p.at(pc(0x331788u));
                            }
                        } else {
                            flags.minus(g[ebx], p.load(pc(0x33178au), [&] { return g[ebp] + 0xcu; }, 4), 4);
                            p.at(pc(0x33178du));
                            if (flags.zf) {
                                flags.minus(p.load(pc(0x33178fu), [&] { return g[ebp] - 1u; }, 1), 0xa, 1);
                                p.at(pc(0x331793u)); emit_lf = flags.zf;
                            }
                            if (!emit_lf) {
                                p.push(pc(0x33179au), 1);
                                p.push(pc(0x33179cu), 0xffffffffu);
                                p.at(pc(0x33179eu)); state.push(pc(0x33179eu), physics_step_detail::r(state.memory, g[ebp] + 8u, 4));
                                p.call_routed(route, pc(0x3317a1u), pc(0x3317a6u), pc(0x33188eu));
                                p.at(pc(0x3317a6u)); g[esp] = flags.plus(g[esp], 0xcu, 4);
                                flags.minus(p.load(pc(0x3317a9u), [&] { return g[ebp] - 1u; }, 1), 0xa, 1);
                                p.at(pc(0x3317adu)); emit_cr = !flags.zf; advance = emit_cr;
                            }
                        }
                    }
                }
                if (emit_lf) {
                    p.save(pc(0x331795u), [&] { return g[ebx]; }, 1, [&] { return 0xa; });
                    p.at(pc(0x331798u));
                }
                if (emit_cr) p.save(pc(0x3317afu), [&] { return g[ebx]; }, 1, [&] { return 0xd; });
                if (advance) { p.at(pc(0x3317b2u)); g[ebx] = flags.increment(g[ebx], 4, false); }
            }
            g[ecx] = p.load(pc(0x3317b3u), [&] { return g[ebp] - 8u; }, 4);
            flags.minus(p.load(pc(0x3317b6u), [&] { return g[ebp] + 0x10u; }, 4), g[ecx], 4);
            p.at(pc(0x3317b9u));
            if (!flags.cf) { p.at(pc(0x3317bfu)); break; }
        }
        g[ebx] = flags.minus(g[ebx], p.load(pc(0x3317d1u), [&] { return g[ebp] + 0xcu; }, 4), 4);
        p.save(pc(0x3317d4u), [&] { return g[ebp] - 8u; }, 4, [&] { return g[ebx]; });
    }
    g[eax] = p.load(pc(0x3317d7u), [&] { return g[ebp] - 8u; }, 4);
    p.at(pc(0x3317dau));
    return_to_caller();
}

} // namespace halo2::native_tu15_crt_descriptor
