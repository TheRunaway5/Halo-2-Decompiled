#pragma once

#include "physics/vehicles/native_tu15_motion_transforms.hpp"
#include "physics/vehicles/physics_vehicle_motion_internal.hpp"
#include "physics/runtime/native_tu15_frame_world_queries_boundary.hpp"

namespace halo2::native_motion_frame {
using Word = std::uint32_t;
using State = physics_vehicle_motion_detail::MotionState;
namespace fp = physics_vehicle_motion_detail;
namespace sse = native_aim_clusters::sse;

// Direct vehicle entries observe the original MotionState keys. The
// synchronous Phantom adapter forwards those same keys to selected PCs.
// Stores always carry canonical addresses into their original observer.
struct Frame {
    State& s;
    Word* cursor{};
    Word delta{};

    template<Word displacement, std::size_t N>
    bool bind(const Word (&sites)[N]) {
        cursor = nullptr;
        delta = 0;
        if (native_motion_transforms::reference() || !sse::available ||
            s.image != SourcePhysicsContactImage::TitleUpdate15 || s.active_mmx ||
            (_mm_getcsr() & 0x1f80u) != 0x1f80u) return false;
        if (!s.services.instruction) return !s.observe;
        const auto* policy = s.literal_service_sites ? s.live_instruction_cursor() : nullptr;
        const auto* map = s.services.instruction.target<PhysicsInstructionRemapTu15>();
        if (map) {
            if (!map->source || s.instruction_cursor || s.literal_service_sites) return false;
            if (!map->source->instruction) return !s.observe;
            policy = map->live_cursor();
            if (!policy || !native_motion_transforms::covers<displacement>(*map, sites)) return false;
            delta = displacement;
        }
        if (!policy || !State::has_literal_service_sites(*policy) ||
            (policy->first_trace && *policy->first_trace) || (policy->second_trace && *policy->second_trace) ||
            (!policy->observation_only_stores && !source_physics_store_observer_is_read_only_tu15(s.observe)))
            return false;
        for (Word pc : policy->service_sites)
            if (pc >= sites[0] + delta && pc <= sites[N - 1] + delta) return false;
        cursor = policy->position;
        return true;
    }

    Word at(Word pc) const {
        if (cursor) *cursor = pc + delta;
        return pc;
    }
    Word read(Word pc, Word ptr) const {
        at(pc);
        if (auto value = native_frame_world_queries::ordinary<Word>(s.memory, ptr)) return *value;
        return fp::r(s.memory, ptr, 4);
    }
    __m128 scalar(Word pc, Word ptr) const { return sse::scalar(read(pc, ptr)); }
    void store(Word pc, Word ptr, Word value) const {
        fp::w(s.memory, s.observe, at(pc), ptr, 4, value);
    }
    void push(Word pc, Word value) const { s.push(at(pc), value); }
    Word pop(Word pc) const {
        Word value = read(pc, s.gp[4]);
        s.gp[4] += 4;
        return value;
    }
};

// TU1.5 1459B0. Reuse the scene's ordered rotation product. The
// MotionState caller also needs the loaded scalar on a failing second
// operand, and a fault in REP MOVSD must precede the factor reassignment.
struct Rotation {
    using Access = native_rotation_product::rotation_product::Access;
    Frame& io;
    unsigned element{}, term_index{};
    bool saved{};

    Word copy_to() const { return io.s.gp[4] + 12; }
    Word step() const { return (io.s.other_flags & 0x400) ? 0u - 4 : 4; }
    void compared(Word factor, Word output) {
        io.s.flags.minus(factor, output, 4);
        if (saved) return;
        auto& g = io.s.gp;
        io.push(0x144625, g[3]);
        io.push(0x144626, g[6]);
        io.push(0x144627, g[7]);
        g[3] = g[1];
        saved = true;
    }
    void copying(unsigned, Word from, Word to) {
        auto& g = io.s.gp;
        g[6] = from;
        g[1] = native_rotation_product::words;
        g[7] = to;
    }
    void at_term(unsigned e, unsigned k) {
        element = e;
        term_index = k;
    }
    void term(unsigned, unsigned k, Word product, Word sum) {
        auto& x = io.s.xmm;
        if (k) x[1] = sse::scalar(product);
        x[0] = sse::scalar(sum);
    }
    Word load32(Access access, Word address) const {
        using namespace native_rotation_product_detail;
        constexpr auto delta = native_motion_transforms::displacement;
        if (access == Access::first) {
            const auto value = io.read(first_sites[element][term_index] - delta, address);
            io.s.xmm[term_index ? 1 : 0] = sse::scalar(value);
            return value;
        }
        if (access == Access::second)
            return io.read(second_sites[element][term_index] - delta, address);
        return io.read(access == Access::copy_left_read ? 0x144637 : 0x14464c, address);
    }
    void store32(Access access, Word address, Word value) {
        if (access == Access::product_store) {
            io.store(native_rotation_product_detail::store_sites[element] - native_motion_transforms::displacement,
                     address, value);
            return;
        }
        const bool left = access == Access::copy_left_write;
        io.store(left ? 0x144637 : 0x14464c, address, value);
        auto& g = io.s.gp;
        const auto amount = step();
        g[6] += amount;
        g[7] += amount;
        if (!--g[1]) g[left ? 2 : 3] = copy_to();
    }
    void run() {
        auto& g = io.s.gp;
        g[4] = io.s.flags.minus(g[4], 36, 4);
        native_rotation_product::rotation_product::multiply(*this, *this, g[0], g[2], g[1]);
        g[7] = io.pop(0x1447ce);
        g[6] = io.pop(0x1447cf);
        g[3] = io.pop(0x1447d0);
        g[4] = io.s.flags.plus(g[4], 36, 4);
        io.pop(0x1447d4);
    }
};

enum class Result { complete, reference, resume };

// TU1.5 120150. Split a quaternion into a normalized axis and an angle
// on the shorter arc. Retain the original FPATAN inputs, x87 spill and
// extended comparison before changing either sign or the output angle.
template<std::size_t N>
Result axis_angle(State& s, const Word (&sites)[N], void (*normalize)(State&)) {
    constexpr Word displacement = 0x12a0;
    Frame io{s};
    if (!io.bind<displacement>(sites)) return Result::reference;
    auto& [value, source, target, saved, stack, frame, axis, angle] = s.gp;
    auto& x = s.xmm;
    stack = s.flags.minus(stack, 8, 4);
    source = value;
    io.push(0x11eeb5, saved);
    saved = io.read(0x11eeb6, source);
    target = axis;
    io.store(0x11eeba, target, saved);
    saved = io.read(0x11eebc, source + 4);
    io.store(0x11eebf, target + 4, saved);
    source = io.read(0x11eec2, source + 8);
    io.store(0x11eec5, target + 8, source);
    target = io.read(0x11eec8, value + 12);
    value = axis;
    io.store(0x11eecd, stack + 8, target);
    io.push(0x11eed1, 0x120176);
    normalize(s);
    if (!io.bind<displacement>(sites)) return Result::resume;

    io.store(0x11eed6, stack + 4, sse::bits(x[0]));
    s.fp.push(fp::ext(fp::f(io.read(0x11eedc, stack + 4))));
    saved = io.pop(0x11eee0);
    s.fp.push(fp::ext(fp::f(io.read(0x11eee1, stack + 4))));
    io.at(0x11eee5);
    s.arctangent();
    io.at(0x11eee7);
    s.fp.st(0) = fp::add(s.fp.st(0), s.fp.st(0));
    io.at(0x11eee9);
    io.store(0x11eee9, angle, fp::u(fp::spill(s.fp.st(0))));
    s.fp.push(fp::ext(fp::f(io.read(0x11eeeb, 0x556554))));
    io.at(0x11eef1);
    std::swap(s.fp.st(0), s.fp.st(1));
    io.at(0x11eef3);
    s.compare_and_pop(s.fp.st(1));
    io.at(0x11eef5);
    s.fp.status &= ~0x200u;
    s.fp.pop();
    if (!s.flags.cf && !s.flags.zf) {
        x[0] = _mm_setzero_ps();
        x[1] = x[0];
        x[1] = _mm_sub_ss(x[1], io.scalar(0x11eeff, axis));
        io.store(0x11ef03, axis, sse::bits(x[1]));
        x[1] = x[0];
        x[0] = _mm_sub_ss(x[0], io.scalar(0x11ef0a, axis + 8));
        x[1] = _mm_sub_ss(x[1], io.scalar(0x11ef0f, axis + 4));
        io.store(0x11ef14, axis + 8, sse::bits(x[0]));
        x[0] = io.scalar(0x11ef19, 0x556558);
        io.store(0x11ef21, axis + 4, sse::bits(x[1]));
        x[0] = _mm_sub_ss(x[0], io.scalar(0x11ef26, angle));
        io.store(0x11ef2a, angle, sse::bits(x[0]));
    }
    stack = s.flags.plus(stack, 8, 4);
    io.pop(0x11ef31);
    return Result::complete;
}
} // namespace halo2::native_motion_frame

namespace halo2::native_motion_transforms {
// Restrict this overload to the one MotionState invocation with the
// authenticated 105-site table. Keep the existing remap path intact.
// Only the direct cursor and additional read-only cases need a new port.
template<Word Entry, std::size_t N> requires (Entry == 0x144620u && N == 105)
bool run(native_motion_frame::State& state, const Word (&sites)[N]) {
    if (run<Entry, native_motion_frame::State, N>(state, sites)) return true;
    if (math::reference_mode() || native_rotation_product_detail::reference_mode()) return false;
    native_motion_frame::Frame io{state};
    if (!io.bind<displacement>(sites)) return false;
    native_motion_frame::Rotation{io}.run();
    return true;
}
} // namespace halo2::native_motion_transforms
