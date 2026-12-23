#pragma once
// Boundary adapter for object loop audio find-tagged-loop (18FFB0).
// ABI: custom(tag=[ESP+4]), returns handle or -1 in EAX, RET 4.
#include "audio/native_tu15_object_loop_audio_find_tagged_loop_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"
#include <bit>
#include <cstdint>

namespace halo2::native_object_loop_audio_find_tagged_loop_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_object_loop_audio_find_tagged_loop;
using Outcome = logic::object_loop_audio_find_tagged_loop::Outcome;

inline bool reference_mode() {
    static const bool v = flag("HALO2_REFERENCE_OBJECT_LOOP_AUDIO_FIND_TAGGED_LOOP");
    return v;
}
inline bool verify_mode() {
    static const bool v = flag("HALO2_VERIFY_OBJECT_LOOP_AUDIO_FIND_TAGGED_LOOP");
    return v;
}
enum Branch : unsigned {
    empty_pool,
    found_on_first_slot,
    found_after_scan,
    not_found_after_scan,
    branch_count,
};
static_assert(unsigned(Outcome::not_found_after_scan) + 1u == Branch::branch_count);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Object loop audio find tagged loop"}; return v; }

template<class State, class Route>
struct Adapter : Port<State> {
    Route &route;
    Adapter(State &s, std::uint32_t *c, Trace<State> *t, Route &r)
        : Port<State>(s, c, t, {}), route(r) {}

    static std::uint32_t sign_ext16(std::uint32_t v) {
        return std::uint32_t(std::int32_t(std::bit_cast<std::int16_t>(std::uint16_t(v))));
    }

    Outcome scan_pool() {
        auto &gp = this->gp;
        auto &flags = this->flags;

        this->push(0x18ffb0u, gp[ebp]);
        gp[ebp] = this->read(0x18ffb1u, logic::globals::kLoopingSoundPoolPtr, 4);
        gp[edx] = flags.logic(gp[edx] ^ gp[edx], 4);
        gp[ecx] = gp[ebp];
        this->call_routed(route, 0x18ffbbu, 0x18ffc0u, logic::kFirstSlotTarget);
        gp[ecx] = gp[eax];
        gp[eax] = flags.logic(gp[eax] | 0xffffffffu, 4);
        flags.minus(gp[ecx], 0xffffffffu, 4);
        if (!flags.zf) {
            gp[eax] = this->read(0x18ffcau, gp[ebp] + logic::kPoolStrideOff, 4);
            gp[edx] = this->read(0x18ffcdu, gp[ebp] + logic::kPoolDataOff, 4);
            gp[eax] = flags.product(gp[eax], gp[ecx]);
            gp[eax] = sign_ext16(this->read(0x18ffd3u, gp[eax] + gp[edx], 2));
            gp[eax] = flags.shift(gp[eax], 0x10u, 4);
            gp[eax] = flags.logic(gp[eax] | gp[ecx], 4);
        }
        flags.minus(gp[eax], 0xffffffffu, 4);
        if (flags.zf) {
            gp[ebp] = this->pop(0x190079u);
            this->ret(0x19007au, 4u);
            this->publish(0x19007au);
            return Outcome::empty_pool;
        }

        this->push(0x18ffe5u, gp[ebx]);
        this->push(0x18ffe6u, gp[esi]);
        this->push(0x18ffe7u, gp[edi]);

        bool scanned = false;
        bool found = false;
        for (;;) {
            gp[edx] = this->read(0x18fff0u, gp[ebp] + logic::kPoolDataOff, 4);
            gp[edi] = this->read(0x18fff3u, gp[esp] + 0x14u, 4);
            gp[ecx] = gp[eax];
            gp[ecx] = flags.logic(gp[ecx] & 0xffffu, 4);
            gp[esi] = gp[ecx] + gp[ecx] * 2u;
            gp[edx] = gp[edx] + gp[esi] * 8u;
            gp[esi] = this->read(0x190005u, gp[edx] + 0xcu, 4);
            flags.minus(gp[esi], gp[edi], 4);
            if (flags.zf) {
                set_low_byte(gp[edx], this->read(0x19000cu, gp[edx] + 4u, 1));
                set_low_byte(gp[edx], flags.right(gp[edx] & 0xffu, 5u, 1, false));
                flags.logic((gp[edx] & 0xffu) & 1u, 1);
                if (!flags.zf) {
                    found = true;
                    break;
                }
            }
            scanned = true;
            flags.minus(gp[eax], 0xffffffffu, 4);
            if (flags.zf) {
                gp[eax] = flags.logic(gp[eax] ^ gp[eax], 4);
            } else {
                gp[eax] = gp[ecx] + 1u;
            }
            gp[edx] = flags.logic(gp[edx] | 0xffffffffu, 4);
            flags.logic(gp[eax] & gp[eax], 4);
            if (flags.sf == flags.of) {
                gp[edi] = this->read(0x19002au, gp[ebp] + logic::kPoolCountOff, 4);
                flags.minus(gp[eax], gp[edi], 4);
                if (flags.sf != flags.of) {
                    gp[esi] = this->read(0x190031u, gp[ebp] + logic::kPoolBitsetOff, 4);
                    for (;;) {
                        gp[ecx] = gp[eax];
                        gp[ecx] = flags.logic(gp[ecx] & 0x1fu, 4);
                        gp[ebx] = 1u;
                        gp[ebx] = flags.shift(gp[ebx], gp[ecx] & 0xffu, 4);
                        gp[ecx] = gp[eax];
                        gp[ecx] = flags.right(gp[ecx], 5u, 4, true);
                        flags.logic(this->read(0x190045u, gp[esi] + gp[ecx] * 4u, 4) & gp[ebx], 4);
                        if (!flags.zf) {
                            gp[edx] = gp[eax];
                            break;
                        }
                        gp[eax] = flags.increment(gp[eax], 4, false);
                        flags.minus(gp[eax], gp[edi], 4);
                        if (flags.sf == flags.of) break;
                    }
                }
            }
            gp[eax] = flags.logic(gp[eax] | 0xffffffffu, 4);
            flags.minus(gp[edx], 0xffffffffu, 4);
            if (!flags.zf) {
                gp[ecx] = this->read(0x19005bu, gp[ebp] + logic::kPoolStrideOff, 4);
                gp[eax] = this->read(0x19005eu, gp[ebp] + logic::kPoolDataOff, 4);
                gp[ecx] = flags.product(gp[ecx], gp[edx]);
                gp[eax] = sign_ext16(this->read(0x190064u, gp[ecx] + gp[eax], 2));
                gp[eax] = flags.shift(gp[eax], 0x10u, 4);
                gp[eax] = flags.logic(gp[eax] | gp[edx], 4);
            }
            flags.minus(gp[eax], 0xffffffffu, 4);
            if (flags.zf) break;
        }

        gp[edi] = this->pop(0x190076u);
        gp[esi] = this->pop(0x190077u);
        gp[ebx] = this->pop(0x190078u);
        gp[ebp] = this->pop(0x190079u);
        this->ret(0x19007au, 4u);
        this->publish(0x19007au);
        if (!found) return Outcome::not_found_after_scan;
        return scanned ? Outcome::found_after_scan : Outcome::found_on_first_slot;
    }

    void run() {
        const auto outcome = logic::object_loop_audio_find_tagged_loop::run(*this);
        this->reached(unsigned(outcome));
    }
};

template<class State, class Reference, class Route>
inline bool bridge(State &s, Reference reference, Route route) {
    return run_owner(
        s, 0x18ffb0u, 0x19007au, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) { return Adapter<State, Route>{v, c, t, route}; });
}
} // namespace halo2::native_object_loop_audio_find_tagged_loop_detail
