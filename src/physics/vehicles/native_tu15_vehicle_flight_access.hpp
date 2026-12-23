#pragma once
#include "physics/vehicles/physics_vehicle_motion_internal.hpp"
#include "physics/runtime/native_tu15_scalar_sse.hpp"
#include "physics/runtime/physics_instruction_remap_tu15.hpp"
#include <cstdlib>

namespace halo2::native_vehicle_flight {
using physics_vehicle_motion_detail::MotionState;
using Word = std::uint32_t;
namespace fp = physics_vehicle_motion_detail;
using native_scalar_sse::add_scalar;
using native_scalar_sse::mul_scalar;
using Route = void (*)(MotionState &, Word);
struct Resume { Word pc; };
struct Vector3 { float x, y, z; };
static_assert(sizeof(Vector3) == 12);

inline bool reference() {
    static const bool selected = std::getenv("HALO2_REFERENCE_VEHICLE_FLIGHT") ||
                                 std::getenv("HALO2_REFERENCE_VEHICLE_MOTION_UPDATES");
    return selected;
}

// MotionState publishes canonical instruction and store locations through
// the TU1.5 remapper. Child targets and return addresses always use TU1.5.
struct Access {
    MotionState &s;
    std::span<const Word> sites;
    Route route;
    Word delta;
    Access(MotionState &state, std::span<const Word> locations, Route child, Word shift)
        : s(state), sites(locations), route(child), delta(shift) {}

    Word *cursor{};
    Word displacement{};
    Word &ax=s.gp[0], &cx=s.gp[1], &dx=s.gp[2], &bx=s.gp[3];
    Word &sp=s.gp[4], &bp=s.gp[5], &src=s.gp[6], &dst=s.gp[7];
    decltype((s.xmm)) x=s.xmm;
    decltype((s.flags)) flags=s.flags;
    decltype((s.fp)) st=s.fp;

    // These calls occur on every route through their containing function.
    // Validate all PCs in the next such interval, including both sides of
    // conditional branches. A child can rebind the services, so check the
    // interval it actually returns to before executing the first operation.
    std::span<const Word> interval(Word resume) const {
        const auto begin = resume ? std::lower_bound(sites.begin(), sites.end(), resume) : sites.begin();
        auto through = [&](Word call) {
            return std::span<const Word>{begin, std::upper_bound(begin, sites.end(), call)};
        };
        if (sites.front() == 0xf5e40) {
            constexpr Word calls[]{0xf5edc, 0xf603c, 0xf6196, 0xf6354, 0xf6e61, 0xf6e6f,
                                   0xf6fd0, 0xf7035, 0xf7214};
            for (const auto call : calls) if (resume <= call) return through(call);
        } else if (sites.front() == 0xf5ae0) {
            if (resume <= 0xf5b03) return through(0xf5b03);
            if (resume <= 0xf5bbc) return through(0xf5bbc);
        }
        return {begin, sites.end()};
    }

    bool admit(Word resume = 0) {
        cursor = nullptr;
        displacement = 0;
        if (reference() || s.image != SourcePhysicsContactImage::TitleUpdate15 || s.active_mmx ||
            (_mm_getcsr() & 0x1f80) != 0x1f80 || std::endian::native != std::endian::little) return false;
        if (!s.services.instruction) return !s.instruction_cursor && !s.observe;
        const auto *policy = s.live_instruction_cursor();
        if (!policy) {
            const auto *mapping = s.services.instruction.target<PhysicsInstructionRemapTu15>();
            if (s.instruction_cursor || !mapping || !(policy = mapping->live_cursor())) return false;
            // The real table is sorted. Validate each row, including the
            // alternate branches, before publishing a selected PC directly.
            const auto next = interval(resume);
            if (next.empty() || (resume && next.front() != resume)) return false;
            auto *row = mapping->find(next.front());
            const auto *limit = mapping->bindings.data() + mapping->bindings.size();
            for (const auto pc : next) {
                if (!row || row == limit || row->key != pc || row->value != pc + delta) return false;
                ++row;
            }
            displacement = delta;
        }
        if (!MotionState::has_literal_service_sites(*policy) ||
            (policy->first_trace && *policy->first_trace) || (policy->second_trace && *policy->second_trace) ||
            (s.observe && !policy->observation_only_stores)) return false;
        cursor = policy->position;
        return true;
    }

    void at(Word pc) { if (cursor) *cursor = pc + displacement; }

    // A direct page is valid only within a contiguous run of native reads.
    // No borrowed address crosses a write, a virtual read or a service call.
    const std::byte *page{};
    Word page_base{};
    Word read(Word pc, Word at_field, unsigned width = 4) {
        at(pc);
        if (!page || at_field - page_base > 4096 - width) {
            page = nullptr;
            const auto *next = s.memory.direct_page(at_field, width);
            if (!next) return fp::r(s.memory, at_field, width);
            page = next->bytes;
            page_base = at_field & ~4095u;
        }
        Word bits{};
        std::memcpy(&bits, page + (at_field - page_base), width);
        return bits;
    }
    void store(Word pc, Word address, Word bits, unsigned width=4) {
        at(pc);
        page = nullptr;
        fp::w(s.memory, s.observe, pc, address, width, bits);
    }
    void push(Word pc, Word value) { sp -= 4; store(pc, sp, value); }
    Word pop(Word pc) {
        const auto value = read(pc, sp);
        sp += 4;
        return value;
    }
    void finish(Word pc, Word arguments=0) { pop(pc); sp += arguments; }
    void call(Word pc) {
        push(pc, pc + delta + 5);
        route(s, pc);
        if (!admit(pc + 5)) throw Resume{pc + 5};
    }
    Word slot(Word pc, Word offset) { return read(pc, sp + offset); }
    __m128 scalar(Word pc, Word address) { return _mm_set_ss(fp::f(read(pc, address))); }
    __m128 local(Word pc, Word offset) { return scalar(pc, sp + offset); }
    void write(Word pc, Word address, __m128 v) { store(pc, address, fp::u(_mm_cvtss_f32(v))); }
    void save(Word pc, Word offset, __m128 v) { write(pc, sp + offset, v); }
    long double real(Word pc, Word address) { return fp::ext(fp::f(read(pc, address))); }
    void round(Word pc, Word address, bool pop_value = true) {
        at(pc);
        store(pc, address, fp::u(fp::spill(st.st(0))));
        if (pop_value) st.pop();
    }
    bool above(__m128 a, __m128 b) {
        flags.scalar_compare(a, b, false);
        return !flags.cf && !flags.zf;
    }
    bool different(__m128 a, __m128 b) {
        flags.scalar_compare(a, b, true);
        s.set(0, flags.bits() | 2u, 1, 8);
        flags.logic((ax >> 8) & 0x44, 1);
        return flags.pf;
    }
};
} // namespace halo2::native_vehicle_flight
