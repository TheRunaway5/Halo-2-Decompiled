#pragma once

#include "physics/runtime/native_tu15_observed_contact_frame.hpp"
#include "physics/runtime/native_tu15_frame_convex_bounds.hpp"
#include "physics/runtime/native_tu15_frame_item_notice.hpp"
#include "physics/runtime/native_tu15_frame_motion_kind.hpp"
#include <cstdlib>

namespace halo2::native_component_updates {
using namespace native_tu15_contact;

inline bool admitted(SourcePhysicsContactImage image) {
    static const bool reference = std::getenv("HALO2_REFERENCE_COMPONENT_UPDATES") != nullptr;
    return image == SourcePhysicsContactImage::TitleUpdate15 && !reference;
}

// 1CD6A0. The vehicle caller can supply either velocity independently. A
// biped uses the component's signed root slot. Other types walk all bodies.
// The setters and queries are genuine child calls and may change the table.
template<class State, class Dispatch>
void velocities(State &s, Dispatch dispatch) {
    Frame<State, 0x5270u> f{s};
    auto &[value, arg, data, linear, sp, offset, component, slot] = s.gp;
    auto &flags = s.flags;
    constexpr Word headers = 0x4ecbd0u, components = 0x52be5cu;
    constexpr Word body_table = 0x70u, count = 0x74u, stride = 0x60u;
    constexpr Word none = 0xffffffffu;
    const auto test_low = [&](Word site, Word word) {
        f.at(site);
        flags.logic(word & 0xffu, 1);
    };
    // The two call pairs differ only by the saved EBP in the loop frame.
    const auto deliver = [&](Word site, Word angular_offset) {
        f.at(site); flags.logic(linear, 4);
        f.at(site + 2);
        if (!flags.zf) {
            f.push(site + 4, component);
            f.at(site + 5); value = linear;
            f.at(site + 7); arg = slot;
            f.call(site + 9, site + 14, 0x1d9080u, dispatch);
        }
        arg = f.read(site + 14, sp + angular_offset);
        f.at(site + 18); flags.logic(arg, 4);
        f.at(site + 20);
        if (flags.zf) return false;
        f.push(site + 22, component);
        f.at(site + 23); value = slot;
        f.call(site + 25, site + 30, 0x1d9100u, dispatch);
        return true;
    };
    const auto root = [&] {
        s.set(0, f.read(0x1cd70bu, component + 0x18, 1), 1);
        test_low(0x1cd70eu, value);
        f.at(0x1cd710u);
        bool valid = flags.sf == flags.of;
        if (valid) {
            data = f.read(0x1cd712u, component + count);
            f.at(0x1cd715u); arg = Word(std::int8_t(value));
            f.at(0x1cd718u); flags.minus(arg, data, 4);
            f.at(0x1cd71au); valid = flags.sf != flags.of;
        }
        if (valid) {
            f.at(0x1cd71cu); s.set(0, Word(std::int8_t(value)), 2);
            f.at(0x1cd720u);
        } else {
            f.at(0x1cd722u); value = flags.logic(none, 4);
        }
        f.at(0x1cd725u); slot = Word(std::int16_t(value));
        f.at(0x1cd728u); flags.minus(slot, none, 4);
        f.at(0x1cd72bu);
        if (flags.zf) return;
        value = f.read(0x1cd731u, component + body_table);
        f.at(0x1cd734u); data = slot * 3u;
        f.at(0x1cd737u); data = flags.shift(data, 5, 4);
        arg = f.read(0x1cd73au, data + value + 0x40);
        s.set(0, f.read(0x1cd73eu, arg + 0x40, 1), 1);
        test_low(0x1cd741u, value);
        f.at(0x1cd743u);
        if (!flags.zf) return;
        f.at(0x1cd749u); value = slot;
        f.at(0x1cd74bu); arg = component;
        if (!native_frame_motion_kind::transfer_live(s, 0x1cd74du, f.pc(0x1cd74du), 0x1cd752u))
            f.call(0x1cd74du, 0x1cd752u, 0x1d8eb0u, dispatch);
        test_low(0x1cd752u, value);
        f.at(0x1cd754u);
        if (flags.zf && deliver(0x1cd756u, 12)) f.at(0x1cd774u);
    };
    const auto all = [&] {
        value = f.read(0x1cd776u, component + count);
        f.at(0x1cd779u); slot = flags.logic(0, 4);
        f.at(0x1cd77bu); flags.logic(value, 4);
        f.at(0x1cd77du);
        if (flags.zf || flags.sf != flags.of) return;
        f.push(0x1cd77fu, offset);
        f.at(0x1cd780u); offset = flags.logic(0, 4);
        do {
            data = f.read(0x1cd782u, component + body_table);
            value = f.read(0x1cd785u, data + offset + 0x40);
            s.set(1, f.read(0x1cd789u, value + 0x40, 1), 1);
            test_low(0x1cd78cu, arg);
            f.at(0x1cd78eu);
            if (flags.zf) {
                value = f.read(0x1cd790u, value + 0x3c);
                data = f.read(0x1cd793u, value);
                f.at(0x1cd795u); arg = value;
                f.indirect(0x1cd797u, 0x1cd79au, data + 0x18, dispatch);
                f.at(0x1cd79au); flags.minus(value, 6, 4);
                f.at(0x1cd79du);
                if (!flags.zf) deliver(0x1cd79fu, 16);
            }
            value = f.read(0x1cd7bdu, component + count);
            f.at(0x1cd7c0u); slot = flags.increment(slot, 4, false);
            f.at(0x1cd7c1u); offset = flags.plus(offset, stride, 4);
            f.at(0x1cd7c4u); flags.minus(slot, value, 4);
            f.at(0x1cd7c6u);
        } while (flags.sf != flags.of);
        f.pop(0x1cd7c8u, 5);
    };
    const auto update = [&] {
        f.at(0x1cd6d6u); component = value * 5u;
        s.set(0, f.read(0x1cd6d9u, sp + 16, 1), 1);
        f.at(0x1cd6ddu); component = flags.shift(component, 5, 4);
        f.at(0x1cd6e0u); component = flags.plus(component, arg, 4);
        test_low(0x1cd6e2u, value);
        f.at(0x1cd6e4u);
        if (flags.zf) {
            f.call(0x1cd6e6u, 0x1cd6ebu, 0x1d9ec0u, dispatch);
            test_low(0x1cd6ebu, value);
            f.at(0x1cd6edu);
            if (flags.zf) return;
        }
        value = f.read(0x1cd6f3u, headers);
        arg = f.read(0x1cd6f8u, value + 0x44);
        s.set(1, f.read(0x1cd6fbu, arg + slot + 3, 1), 1);
        f.at(0x1cd6ffu); data = 1;
        f.at(0x1cd704u); data = flags.shift(data, arg & 255u, 4);
        test_low(0x1cd706u, data & 2u);
        f.at(0x1cd709u);
        if (flags.zf) all();
        else root();

        s.set(0, f.read(0x1cd7c9u, sp + 16, 1), 1);
        test_low(0x1cd7cdu, value);
        f.at(0x1cd7cfu);
        if (!flags.zf) {
            value = f.read(0x1cd7d1u, component + 4);
            f.at(0x1cd7d4u); value = flags.right(value, 5, 4, false);
            test_low(0x1cd7d7u, value & 1u);
            f.at(0x1cd7d9u);
            if (!flags.zf && !native_frame_item_notice::transfer_live(s, 0x1cd7dbu, f.pc(0x1cd7dbu), 0x1cd7e0u, component))
                f.call(0x1cd7dbu, 0x1cd7e0u, 0x1d9f10u, dispatch);
        }
    };
    f.at(0x1cd6a0u); value = flags.logic(value & 0xffffu, 4);
    f.push(0x1cd6a5u, slot);
    f.at(0x1cd6a6u); slot = value * 3u;
    value = f.read(0x1cd6a9u, headers);
    arg = f.read(0x1cd6aeu, value + 0x44);
    f.at(0x1cd6b1u); slot = flags.shift(slot, 2, 4);
    value = f.read(0x1cd6b4u, arg + slot + 8);
    value = f.read(0x1cd6b8u, value + 0xb4);
    f.at(0x1cd6beu); flags.minus(value, none, 4);
    f.at(0x1cd6c1u);
    if (!flags.zf) {
        data = f.read(0x1cd6c7u, components);
        arg = f.read(0x1cd6cdu, data + 0x44);
        f.at(0x1cd6d0u); value = flags.logic(value & 0xffffu, 4);
        f.push(0x1cd6d5u, component);
        update();
        f.pop(0x1cd7e0u, 6);
    }
    f.pop(0x1cd7e1u, 7);
    f.finish(0x1cd7e2u, 8);
}

// 2F3430. The contact header points into a per-thread stack block until a
// growing list needs separate storage. Handle the signed quota test and the
// overflow allocator call without discarding the active exception record.
template<class State, class Dispatch>
void initialize_contacts(State &s, Dispatch dispatch) {
    Frame<State, 0x3ac0u> f{s};
    auto &[size, allocator, left, base, sp, top, entries, count] = s.gp;
    auto &flags = s.flags;
    constexpr Word external = 0x80000000u;
    f.push(0x2f3430u, 0xffffffffu);
    f.push(0x2f3432u, 0x37e608u);
    size = f.read(0x2f3437u, s.fs_base);
    f.push(0x2f343du, size);
    f.store(0x2f343eu, s.fs_base, 4, sp);
    f.push(0x2f3445u, allocator);
    f.push(0x2f3446u, entries);
    f.at(0x2f3447u); entries = allocator;
    f.at(0x2f3449u); size = flags.logic(0, 4);
    f.push(0x2f344bu, count);
    f.store(0x2f344cu, sp + 8, 4, entries);
    f.store(0x2f3450u, entries, 4, size);
    f.store(0x2f3452u, entries + 4, 4, size);
    f.store(0x2f3455u, entries + 8, 4, external);
    count = f.read(0x2f345cu, sp + 28);
    allocator = f.read(0x2f3460u, 0x48c938u);
    left = f.read(0x2f3466u, allocator + 12);
    f.store(0x2f3469u, sp + 20, 4, size);
    f.at(0x2f346du); size = count * 3;
    f.at(0x2f3470u); size = size * 4 + 15;
    f.at(0x2f3477u); size = flags.logic(size & ~15u, 4);
    f.at(0x2f347au); flags.minus(size, left, 4);
    f.at(0x2f347cu);
    if (flags.zf || flags.sf != flags.of) {
        f.push(0x2f3486u, base);
        base = f.read(0x2f3487u, allocator + 8);
        f.push(0x2f348au, top);
        f.at(0x2f348bu); top = base + size;
        f.store(0x2f348eu, allocator + 8, 4, top);
        f.at(0x2f3491u); left = flags.minus(left, size, 4);
        f.pop(0x2f3493u, 5);
        f.at(0x2f3494u); size = base;
        f.store(0x2f3496u, allocator + 12, 4, left);
        f.pop(0x2f3499u, 3);
    } else {
        left = f.read(0x2f347eu, allocator);
        f.push(0x2f3480u, size);
        f.indirect(0x2f3481u, 0x2f3484u, left + 0x24, dispatch);
        f.at(0x2f3484u);
    }
    f.at(0x2f349au); allocator = count;
    f.at(0x2f349cu); allocator = flags.logic(allocator | external, 4);
    f.store(0x2f34a2u, entries + 8, 4, allocator);
    allocator = f.read(0x2f34a5u, sp + 12);
    f.store(0x2f34a9u, entries + 16, 4, count);
    f.store(0x2f34acu, entries, 4, size);
    f.store(0x2f34aeu, entries + 12, 4, size);
    f.pop(0x2f34b1u, 7);
    f.at(0x2f34b2u); size = entries;
    f.pop(0x2f34b4u, 6);
    f.store(0x2f34b5u, s.fs_base, 4, allocator);
    f.at(0x2f34bcu); sp = flags.plus(sp, 16, 4);
    f.finish(0x2f34bfu, 4);
}

// 317870 and 2F34D0. Both lists return scratch storage before releasing
// owned data. The 12-byte contact stride introduces two extra instructions
// compared to the 8-byte edge stride, hence the three observation bases.
template<bool contacts, class State, class Dispatch, class IO>
void release_list_body(State &s, Dispatch &dispatch, IO &f) {
    constexpr Word entry = contacts ? 0x2f34d0u : 0x317870u;
    constexpr Word release = contacts ? 0x2f3504u : 0x3178a1u;
    constexpr Word finalize = contacts ? 0x2f3554u : 0x3178eeu;
    auto &[size, allocator, data, bx, sp, bp, entries, limit] = s.gp;
    auto &flags = s.flags;
    constexpr Word active_allocator = 0x48c938u;
    f.push(entry, 0xffffffffu);
    f.push(entry + 0x2, contacts ? 0x37e608u : 0x37f3e8u);
    size = f.read(entry + 0x7, s.fs_base);
    f.push(entry + 0xd, size);
    f.store(entry + 0xe, s.fs_base, 4, sp);
    f.push(entry + 0x15, allocator);
    f.push(entry + 0x16, entries);
    f.at(entry + 0x17); entries = allocator;
    f.push(entry + 0x19, limit);
    f.store(entry + 0x1a, sp + 8, 4, entries);
    size = f.read(entry + 0x1e, entries + 16);
    data = f.read(entry + 0x21, entries + 12);
    allocator = f.read(entry + 0x24, active_allocator);
    if constexpr (contacts) {
        f.at(0x2f34fau); size *= 3;
        f.at(0x2f34fdu); size = size * 4 + 15;
    } else {
        f.at(0x31789au); size = size * 8 + 15;
    }
    f.at(release); size = flags.logic(size & ~15u, 4);
    f.store(release + 0x3, sp + 20, 4, 0);
    f.at(release + 0xb);
    bool local = flags.zf;
    if (!local) {
        limit = f.read(release + 0xd, allocator + 20);
        f.at(release + 0x10); flags.minus(data, limit, 4);
        f.at(release + 0x12);
        if (!flags.zf) {
            f.at(release + 0x14); flags.logic(limit, 4);
            f.at(release + 0x16); local = !flags.zf;
        }
    }
    if (local) {
        limit = f.read(release + 0x21, allocator + 8);
        data = f.read(release + 0x24, allocator + 12);
        f.at(release + 0x27); limit = flags.minus(limit, size, 4);
        f.at(release + 0x29); data = flags.plus(data, size, 4);
        f.store(release + 0x2b, allocator + 8, 4, limit);
        f.store(release + 0x2e, allocator + 12, 4, data);
    } else {
        limit = f.read(release + 0x18, allocator);
        f.push(release + 0x1a, size);
        f.push(release + 0x1b, data);
        f.indirect(release + 0x1c, release + 0x1f, limit + 0x28, dispatch);
        f.at(release + 0x1f);
    }
    size = f.read(release + 0x31, entries + 8);
    f.at(release + 0x34); flags.logic(size, 4);
    f.store(release + 0x36, sp + 20, 4, 0xffffffffu);
    f.at(release + 0x3e);
    if (!flags.sf) {
        allocator = f.read(release + 0x40, active_allocator);
        data = f.read(release + 0x46, allocator);
        f.at(release + 0x48); size = flags.logic(size & 0x7fffffffu, 4);
        if constexpr (contacts) { f.at(0x2f3551u); size *= 3; }
        f.push(finalize, 0x12u);
        f.at(finalize + 0x2); size = flags.shift(size, contacts ? 2 : 3, 4);
        f.push(finalize + 0x5, size);
        size = f.read(finalize + 0x6, entries);
        f.push(finalize + 0x8, size);
        f.indirect(finalize + 0x9, finalize + 0xc, data + 0x14, dispatch);
    }
    allocator = f.read(finalize + 0xc, sp + 12);
    f.pop(finalize + 0x10, 7);
    f.pop(finalize + 0x11, 6);
    f.store(finalize + 0x12, s.fs_base, 4, allocator);
    f.at(finalize + 0x19); sp = flags.plus(sp, 16, 4);
    f.finish(finalize + 0x1c, 0);
}

template<bool contacts, class State, class Dispatch>
void release_list(State &s, Dispatch dispatch) {
    Frame<State, contacts ? 0x3ac0u : 0x3a20u> f{s};
    release_list_body<contacts>(s, dispatch, f);
}

template<class State, class Dispatch>
void release_edges(State &s, Dispatch dispatch) {
    release_list<false>(s, dispatch);
}

template<class State, class Dispatch>
void release_contacts(State &s, Dispatch dispatch) {
    release_list<true>(s, dispatch);
}

// 2E5E80. Obtain the wrapped shape's bounds first. The callback may change
// the motion owner. Expand the low and high endpoints independently using
// the post-call velocity and exact ordered SSE operands, including lane W.
template<class State, class Dispatch>
void motion_bounds(State &s, Dispatch dispatch) {
    Frame<State, 0x3b00u> frame{s};
    auto &[value, child, argument, bx, sp, bp, shape, out] = s.gp;
    auto &flags = s.flags;
    auto &delta = s.xmm[0];
    auto &point = s.xmm[1];
    auto &expanded = s.xmm[2];
    frame.push(0x2e5e80u, bp);
    frame.at(0x2e5e81u); bp = sp;
    frame.at(0x2e5e83u); sp = flags.logic(sp & ~15u, 4);
    frame.at(0x2e5e86u); sp = flags.minus(sp, 8, 4);
    argument = frame.read(0x2e5e89u, bp + 12);
    frame.push(0x2e5e8cu, shape);
    frame.push(0x2e5e8du, out);
    out = frame.read(0x2e5e8eu, bp + 16);
    auto prepare = [&] {
        native_frame_convex_bounds::Call call{};
        frame.push(0x2e5e91u, call.output = out);
        frame.at(0x2e5e92u); shape = child;
        child = frame.read(0x2e5e94u, shape + 0x30);
        value = frame.read(0x2e5e97u, child);
        frame.push(0x2e5e99u, call.margin = argument);
        argument = frame.read(0x2e5e9au, bp + 8);
        frame.push(0x2e5e9du, call.transform = argument);
        auto select = [&](State &, Word target, Word, bool) { call.target = target; };
        frame.indirect(0x2e5e9eu, 0x2e5ea1u, value + 0x18, select);
        return call;
    };
    if (const auto target = native_frame_convex_bounds::invoke(s, prepare))
        dispatch(s, *target, 0x2e239eu, false);

    shape = frame.read(0x2e5ea1u, shape + 0x34);
    frame.at(0x2e5ea4u); flags.logic(shape, 4);
    frame.at(0x2e5ea6u);
    if (!flags.zf) {
        value = frame.read(0x2e5ea8u, shape + 8);
        frame.at(0x2e5eabu); flags.logic(value, 4);
        frame.at(0x2e5eadu);
    }
    if (!flags.zf) {
        value = frame.read(0x2e5eafu, value + 0x150);
        child = frame.read(0x2e5eb5u, shape + 0x3c);
        frame.at(0x2e5eb8u); point = v(s.memory, child + 0x40);
        frame.store(0x2e5ebcu, sp + 12, 4, value);
        delta = _mm_set_ss(f(frame.read(0x2e5ec0u, sp + 12)));
        frame.at(0x2e5ec6u); expanded = delta;
        frame.at(0x2e5ec9u); expanded = _mm_shuffle_ps(expanded, delta, 0);
        frame.at(0x2e5ecdu); delta = expanded;
        frame.at(0x2e5ed0u); delta = _mm_mul_ps(delta, point);
        frame.at(0x2e5ed3u);
    } else {
        frame.at(0x2e5ed5u); delta = _mm_setzero_ps();
    }
    frame.at(0x2e5ed8u); point = v(s.memory, out + 16);
    frame.at(0x2e5edcu); expanded = point;
    frame.at(0x2e5edfu); expanded = _mm_add_ps(expanded, delta);
    frame.at(0x2e5ee2u); expanded = _mm_max_ps(expanded, point);
    frame.at(0x2e5ee5u); point = v(s.memory, out);
    frame.at(0x2e5ee8u); vw(s.memory, s.observe, frame.pc(0x2e5ee8u), out + 16, expanded);
    frame.at(0x2e5eecu); expanded = point;
    frame.at(0x2e5eefu); expanded = _mm_add_ps(expanded, delta);
    frame.at(0x2e5ef2u); expanded = _mm_min_ps(expanded, point);
    frame.at(0x2e5ef5u); vw(s.memory, s.observe, frame.pc(0x2e5ef5u), out, expanded);
    frame.pop(0x2e5ef8u, 7);
    frame.pop(0x2e5ef9u, 6);
    frame.at(0x2e5efau); sp = bp;
    frame.pop(0x2e5efcu, 5);
    frame.finish(0x2e5efdu, 12);
}

// 3077C0. Fetch the first point from three SoA lanes. The output may alias
// the input descriptor, so the two later pointer loads must stay ordered.
template<class State>
void center(State &s) {
    Frame<State, 0x4000u> f{s};
    auto &[out, shape, lane, bx, sp, bp, si, di] = s.gp;
    out = f.read(0x3077c0u, shape + 0x30);
    lane = f.read(0x3077c3u, out);
    out = f.read(0x3077c5u, sp + 4);
    f.store(0x3077c9u, out, 4, lane);
    lane = f.read(0x3077cbu, shape + 0x30);
    lane = f.read(0x3077ceu, lane + 16);
    f.store(0x3077d1u, out + 4, 4, lane);
    shape = f.read(0x3077d4u, shape + 0x30);
    lane = f.read(0x3077d7u, shape + 32);
    f.store(0x3077dau, out + 8, 4, lane);
    f.store(0x3077ddu, out + 12, 4, 0);
    f.finish(0x3077e4u, 4);
}
} // namespace halo2::native_component_updates
