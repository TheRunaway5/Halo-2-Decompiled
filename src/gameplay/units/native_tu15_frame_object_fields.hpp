#pragma once

#include "gameplay/units/native_tu15_unit_camouflage_systems.hpp"
#include "physics/runtime/native_tu15_frame_world_queries_boundary.hpp"

namespace halo2::native_frame_object_fields {
using namespace native_frame_world_queries;
namespace camouflage = native_unit_camouflage;

inline bool disabled() {
    static const bool value = [] {
        const auto *p = std::getenv("HALO2_REFERENCE_FRAME_OBJECT_FIELDS");
        return p && *p;
    }();
    return value;
}

struct NodeRange {
    std::byte prefix[0x18];
    std::int8_t index;
    std::byte reserved[0x5b];
    std::int32_t count;
};
static_assert(offsetof(NodeRange, index) == 0x18 && offsetof(NodeRange, count) == 0x74);

// B87D0. Negative indices skip the count read and the register save.
// A rejected index returns -1 in AX with the caller's upper EAX intact.
template<class State> bool node_index(State &s) {
    Queries<State> frame{s, nullptr, 0xb87d0, 0xb87ec, 0};
    if (disabled() || !frame.admit()) return false;
    auto &g = s.gp;
    const Byte index = frame.template read<Byte>(0xb87d0, g[1] + offsetof(NodeRange, index));
    s.set(0, index, 1, 0);
    s.flags.logic(index, 1);
    if (std::bit_cast<std::int8_t>(index) >= 0) {
        frame.push(0xb87d7, g[6]);
        g[6] = frame.read(0xb87d8, g[1] + offsetof(NodeRange, count));
        g[2] = index;
        s.flags.minus(g[2], g[6], 4);
        g[6] = frame.pop(0xb87e0);
        if (s.flags.sf != s.flags.of) {
            s.set(0, index, 2, 0);
            frame.finish(0xb87e7);
            return true;
        }
    }
    s.set(0, s.flags.logic(0xffff, 2), 2, 0);
    frame.finish(0xb87ec);
    return true;
}

// D33A0, observed at D2310 by canonical clients. This updates the same
// fields as the regular camouflage tick, with a different minimum and
// rate override. An active timer goes to C7C20 before either argument is
// read. A changed diagnostic policy resumes after that call exactly once.
template<class State, class Transition, class Notify>
Word reduce_camouflage(State &s, Transition transition, Notify notify) {
    Queries<State> frame{s, nullptr, 0xd33a0, 0xd3463, 0xd33a0 - 0xd2310};
    if (disabled() || !frame.admit()) return none;
    auto &[value, offset, unit, saved, stack, unused, objects, caller] = s.gp;
    auto &flags = s.flags;
    auto &amount = s.xmm[0];
    const auto scalar = [&](Word site, Word address) { return sse::scalar(frame.read(site, address)); };
    const auto restore = [&](Word pc) {
        objects = frame.pop(pc);
        saved = frame.pop(pc + 1);
    };
    const auto finish = [&]() -> Word {
        restore(0xd33ce);
        frame.finish(0xd33d0, 8);
        return 0;
    };
    frame.push(0xd33a0, saved);
    offset = flags.logic(value & 0xffffu, 4);
    frame.push(0xd33a9, objects);
    objects = frame.read(0xd33aa, camouflage::globals::objects);
    unit = frame.read(0xd33b0, objects + camouflage::datum_data);
    static_assert(camouflage::row_size == 3 * sizeof(Word));
    offset = flags.shift(offset * 3u, 2, 4);
    unit = frame.read(0xd33b9, unit + offset + camouflage::row_object);
    constexpr Word timer = 0x2bc;
    s.set(3, frame.template read<Byte>(0xd33bd, unit + timer), 1, 0);
    if (frame.test(Byte(saved), 1)) {
        frame.push(0xd33c7, 0);
        frame.push(0xd33c9, 0xd33ce);
        transition(s);
        return frame.admit() ? finish() : 0xd233e;
    }

    // UCOMISS, LAHF, TEST AH,44h selects the default for equality only.
    // Unordered and signed zero must follow the original SSE paths.
    amount = scalar(0xd33d3, stack + 16);
    flags.scalar_compare(amount, scalar(0xd33d9, 0x46a0e8), true);
    s.set(0, flags.bits() | 2u, 1, 8);
    flags.logic((value >> 8) & 0x44u, 1);
    if (!flags.pf) amount = scalar(0xd33e6, 0x46a130);
    const Word rate = unit + camouflage::unit::rate;
    flags.scalar_compare(amount, scalar(0xd33ee, rate), false);
    if (!flags.cf && !flags.zf) amount = scalar(0xd33f7, rate);
    value = frame.read(0xd33ff, unit + camouflage::unit::flags);
    frame.store(0xd3405, rate, sse::bits(amount));

    const Word level = unit + camouflage::unit::camouflage;
    amount = scalar(0xd340d, level);
    amount = sse::scalar(sse::subtract(sse::bits(amount), frame.read(0xd3415, stack + 12)));
    value = flags.right(value, 3, 4, false);
    flags.logic(value & 1u, 1);
    frame.store(0xd3420, level, sse::bits(amount));
    if (!flags.zf) {
        s.xmm[1] = scalar(0xd342a, 0x46a12c);
        flags.scalar_compare(s.xmm[1], amount, false);
        if (!flags.cf && !flags.zf) frame.store(0xd3437, level, sse::bits(s.xmm[1]));
    }

    // Reload after the ordinary stores. The attachment may have changed.
    unit = frame.read(0xd343f, objects + camouflage::datum_data);
    offset = frame.read(0xd3442, unit + offset + camouflage::row_object);
    value = frame.read(0xd3446, offset + camouflage::object::attachment);
    if (frame.equal(value, none)) return finish();
    restore(0xd3455);
    frame.store(0xd3457, stack + 8, camouflage::attachment_notice);
    frame.store(0xd345f, stack + 4, value);
    frame.at(0xd3463);
    notify(s); // B7E50 owns the original return address and both arguments.
    return 0;
}
} // namespace halo2::native_frame_object_fields
