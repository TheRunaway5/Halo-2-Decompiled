#pragma once

#include "physics/runtime/native_tu15_frame_camera_aim.hpp"
#include "physics/runtime/native_tu15_frame_tick.hpp"
#include "physics/runtime/native_tu15_perpendicular.hpp"
#include "halo2/source_runtime_memory.hpp"
#include "halo2/source_runtime_write_protection.hpp"
#include <cstring>

namespace halo2::native_frame_camera_basis {
using namespace native_object_tick_detail::boundary;
using native_frame_camera_aim::State;
using native_frame_camera_aim::Word;
using Owner = native_frame_tick::Owner;
using Window = SourceRuntimeNativeWriteWindow;
namespace basis = native_perpendicular_detail;
namespace local = native_unit_camera_position::local;
namespace logic = native_perpendicular::perpendicular;

struct Counts {
    unsigned long long calls{}, direct{}, declined{}, faults{}, axes{}, fields{}, stores{};
    ~Counts() {
        if (calls) std::fprintf(stderr,
            "Native camera basis: calls=%llu direct=%llu declined=%llu faults=%llu axes=%llu fields=%llu stores=%llu\n",
            calls, direct, declined, faults, axes, fields, stores);
    }
};
inline Counts *metrics() {
    static const bool enabled = std::getenv("HALO2_NATIVE_FRAME_TICK_STATS") != nullptr;
    if (!enabled) return nullptr;
    thread_local Counts counts;
    return &counts;
}

inline bool reference() {
    static const bool disabled = std::getenv("HALO2_REFERENCE_FRAME_CAMERA_BASIS") ||
                                 std::getenv("HALO2_CENSUS_NATIVE_BRIDGES");
    return disabled || basis::reference_mode() || basis::verify_mode();
}

// CD5A9 passes a vector in the caller's scratch frame and a distinct
// output in EDX. No callback occurs in 11FA50. Its constants and the
// optional default axis still come from the actual TU1.5 bank at each PC.
template<class Output>
struct Frame : basis::Perpendicular<State> {
    using Base = basis::Perpendicular<State>;
    using Vector = std::array<Word, 3>;
    Output &window;
    Counts *counts;
    Vector ray;
    std::array<Word, 4> scratch{};
    Word saved_esi{};
    Frame(State &s, Word *pc, Output &w, Counts *c, Vector input)
        : Base(s, pc, nullptr), window(w), counts(c), ray(input) {}

    void write(Word pc, Word address, Word value) {
        at(pc);
        if (!window.store(address, std::as_bytes(std::span(&value, 1)))) std::terminate();
        if (counts) ++counts->stores;
    }
    void save_esi() {
        saved_esi = gp[esi];
        gp[esp] -= 4;
        depth += 4;
        write(0x11fabbu, gp[esp], saved_esi);
    }
    void restore_esi() {
        at(0x11fae2u);
        gp[esi] = saved_esi;
        gp[esp] += 4;
        depth -= 4;
        if (counts) ++counts->axes;
    }
    Word load32(Access a, Word address) {
        using enum Access;
        Word value;
        switch (a) {
        case x_read: case y_read: case cross_x: case cross_y: case cross_z:
        case cross_x_again: case cross_y_again: case cross_z_again:
            value = ray[(address - gp[ecx]) / 4];
            if (counts) ++counts->fields;
            break;
        case negated_square: case y_load: case y_square: case length_read:
        case scale_y: case scale_x: case axis_x_load: case axis_y_load: case axis_z_load:
            value = scratch[(address - local(Local::length)) / 4];
            break;
        default:
            return Memory<Frame>{*this}.load32(a, address);
        }
        at(instruction(a, address));
        loaded(a, address, value);
        return value;
    }
    void store32(Access a, Word address, Word value) {
        using enum Access;
        if (a != result_x && a != result_y && a != result_z)
            scratch[(address - local(Local::length)) / 4] = value;
        write(instruction(a, address), address, value);
    }
    void run() {
        load();
        gp[esp] = flags.minus(gp[esp], basis::frame_bytes, 4);
        const auto direction = logic::of(*this, *this, gp[ecx], gp[edx]);
        using Direction = logic::Direction;
        reached(direction == Direction::horizontal ? basis::horizontal :
                direction == Direction::short_length ? basis::short_length : basis::zero_length);
        gp[eax] = gp[edx];
        gp[esp] = flags.plus(gp[esp], basis::frame_bytes, 4);
        // The entire extent remains readable, including the saved CALL word.
        gp[esp] += 4;
        publish(0x11fb31u);
        basis::coverage().fetch_or(hit, std::memory_order_relaxed);
    }
};

template<class Output>
inline void issue(State &s, Word &cursor, Word top, std::array<Word, 8> &gp,
                  Port<State>::Flags &flags, Counts *counts,
                  const typename Frame<Output>::Vector &input, Output &window) {
    Frame<Output> frame{s, &cursor, window, counts, input};
    frame.write(0xcd5a9u, top - 4, 0xcd5aeu);
    s.gp = gp;
    s.gp[esp] = top - 4;
    s.flags = flags;
    s.fp.status = s.fp.word();
    try {
        frame.run();
    } catch (...) {
        s.fp.status = s.fp.word();
        if (counts) ++counts->faults;
        throw;
    }
    s.fp.status = s.fp.word();
    gp = s.gp;
    flags = s.flags;
    if (counts) ++counts->direct;
}

// The caller has already checked the World, service policy, entry, cursor
// and saved registers. Admit the CALL, deepest axis spill and output as one
// uninterrupted write interval. Declines must leave the caller untouched.
inline bool apply(State &s, const Owner &owner, Word top, std::array<Word, 8> &gp,
                  Port<State>::Flags &flags, Counts *counts) {
    const auto view = owner.bank.try_read_view(top - 24, 24 + local::end + 12);
    if (!view) return false;
    using Range = SourceRuntimeNativeWriteRange;
    const std::array ranges{Range{top - 24, 24}, Range{gp[edx], 12}};
    for (const auto &range : ranges)
        if (!owner.unwatched(owner.receipts, range.address, range.bytes)) return false;
    const std::array inert{owner.receipts};
    Window window(owner.bank, ranges, owner.serial, inert, Window::PinPhysicalPages{});
    if (!window) return false;
    Frame<Window>::Vector input;
    std::memcpy(input.data(), view->data() + 24 + local::ray, sizeof(input));
    issue(s, owner.cursor, top, gp, flags, counts, input, window);
    return true;
}
} // namespace halo2::native_frame_camera_basis
