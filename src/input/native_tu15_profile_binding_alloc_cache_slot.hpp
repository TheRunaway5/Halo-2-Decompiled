#pragma once
// Boundary adapter for profile cache slot allocator, 65690
// (native_tu15_profile_binding_alloc_cache_slot_systems.hpp).
// ABI: stdcall (key_ptr*) -> eax=slot_idx, RET 4. Direct child: 14DF40.
// HALO2_REFERENCE_PROFILE_BINDING_ALLOC_CACHE_SLOT=1 restores the translated body.
// HALO2_VERIFY_PROFILE_BINDING_ALLOC_CACHE_SLOT=1 records and replays against reference.
#include "input/native_tu15_profile_binding_alloc_cache_slot_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"
#include "input/native_tu15_profile_binding_port.hpp"

namespace halo2::native_profile_binding_alloc_cache_slot_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_profile_binding_alloc_cache_slot;
using Access = logic::profile_binding_alloc_cache_slot::Access;
using Outcome = logic::profile_binding_alloc_cache_slot::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_PROFILE_BINDING_ALLOC_CACHE_SLOT"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_PROFILE_BINDING_ALLOC_CACHE_SLOT"); return v; }
enum Branch : unsigned {
    allocated_with_key,
    allocated_generated_key,
    all_slots_full_neg1,
    branch_count,
};
static_assert(unsigned(Outcome::all_slots_full_neg1) + 1u == Branch::branch_count);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Profile binding alloc cache slot"}; return v; }

inline constexpr std::uint32_t sites[]{
    0x65695u, 0x656a5u, 0x656e4u, 0x656e6u, 0x656e9u,
    0x656f2u, 0x656f4u, 0x656f8u, 0x656fbu, 0x656ffu,
};
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::slot_key2_write) + 1u);

template<class State, class XuidChild, bool PublishInstructions = false>
struct Adapter : native_profile_binding_detail::Port<State, PublishInstructions> {
    XuidChild &xuid_child;

    Adapter(State &s, std::uint32_t *c, Trace<State> *t, XuidChild &xc)
        : native_profile_binding_detail::Port<State, PublishInstructions>(s, c, t, {}), xuid_child(xc) {}

    std::uint32_t instruction(Access a, std::uint32_t) const { return sites[unsigned(a)]; }
    std::uint32_t esp_val() const { return this->gp[esp]; }
    bool df_set() const { return (this->s.other_flags & 0x400u) != 0u; }

    void sub_frame_and_push_ebx_ebp(std::uint32_t frame) {
        this->at(0x65690u);
        this->gp[esp] = this->flags.minus(this->gp[esp], frame, 4);
        this->push(0x65693u, this->gp[ebx]);
        this->push(0x65694u, this->gp[ebp]);
    }
    std::uint32_t init_scan(std::uint32_t base) {
        this->push(0x65699u, this->gp[esi]);
        this->at(0x6569au);
        this->gp[ebx] = this->flags.logic(this->gp[ebx] | 0xffffffffu, 4);
        this->push(0x6569du, this->gp[edi]);
        this->at(0x6569eu);
        this->gp[ecx] = this->flags.logic(this->gp[ecx] ^ this->gp[ecx], 4);
        this->at(0x656a0u);
        this->gp[eax] = base;
        return this->gp[eax];
    }
    bool is_zero_cmp0_byte(std::uint8_t v) {
        this->flags.minus(std::uint32_t(v), 0u, 1);
        this->at(0x656a8u);
        return this->flags.zf;
    }
    std::uint32_t select_slot(std::uint32_t idx) {
        this->at(0x656b9u);
        this->gp[ebx] = idx;
        return this->gp[ebx];
    }
    bool advance_scan(std::uint32_t &cursor, std::uint32_t &idx, std::uint32_t stride, std::uint32_t end) {
        this->at(0x656aau);
        this->gp[eax] = this->flags.plus(cursor, stride, 4);
        cursor = this->gp[eax];
        this->at(0x656afu);
        this->gp[ecx] = this->flags.increment(idx, 4, false);
        idx = this->gp[ecx];
        this->at(0x656b0u);
        this->flags.minus(cursor, end, 4);
        this->at(0x656b5u);
        if (this->flags.sf != this->flags.of) return true;
        this->at(0x656b7u);
        return false;
    }
    bool is_nonzero32(std::uint32_t v) {
        this->at(0x656bbu);
        this->flags.logic(v & v, 4);
        this->at(0x656bdu);
        return !this->flags.zf;
    }
    std::uint32_t call_build_xuid(std::uint32_t slot, std::uint32_t target) {
        this->push(0x656bfu, slot);
        this->at(0x656c0u);
        this->gp[ecx] = this->gp[esp] + 0x14u;
        this->call(0x656c4u, 0x656c9u, target, xuid_child);
        this->at(0x656c9u);
        this->gp[ebp] = this->gp[esp] + 0x10u;
        return this->gp[ebp];
    }
    std::uint32_t compute_slot_and_setup_stosd(
        std::uint32_t slot, std::uint32_t stride, std::uint32_t base, std::uint32_t dwords, std::uint32_t &slot_off) {
        this->at(0x656cdu);
        this->gp[edx] = slot;
        this->at(0x656cfu);
        this->gp[edx] = this->flags.product(this->gp[edx], stride);
        slot_off = this->gp[edx];
        this->at(0x656d5u);
        this->gp[esi] = base + slot_off;
        this->at(0x656dbu);
        this->gp[eax] = this->flags.logic(this->gp[eax] ^ this->gp[eax], 4);
        this->at(0x656ddu);
        this->gp[edi] = this->gp[esi];
        this->at(0x656dfu);
        this->gp[ecx] = dwords;
        return this->gp[esi];
    }
    std::uint32_t step_stosd(std::uint32_t dst, std::uint32_t step) {
        this->gp[edi] = dst + step;
        --this->gp[ecx];
        return this->gp[edi];
    }
    void set_eax_key_dst(std::uint32_t addr) {
        this->at(0x656ecu);
        this->gp[eax] = addr;
    }
    void pop_edi() { this->gp[edi] = this->pop(0x656f7u); }
    void pop_esi() { this->gp[esi] = this->pop(0x656feu); }
    void finish(std::uint32_t slot, std::uint32_t frame, std::uint32_t pop_bytes) {
        this->gp[ebp] = this->pop(0x65702u);
        this->at(0x65703u);
        this->gp[eax] = slot;
        this->gp[ebx] = this->pop(0x65705u);
        this->at(0x65706u);
        this->gp[esp] = this->flags.plus(this->gp[esp], frame, 4);
        this->ret(0x65709u, pop_bytes);
        this->publish(0x65709u);
    }

    void loaded(Access a, std::uint32_t, std::uint32_t v) {
        using enum Access;
        switch (a) {
        case arg_key_read: this->gp[ebp] = v; break;
        case key_w0_read:
        case key_w2_read: this->gp[ecx] = v; break;
        case key_w1_read: this->gp[edx] = v; break;
        default: break;
        }
    }
    void stored(Access, std::uint32_t, std::uint32_t) {}

    void run() {
        Memory<Adapter> memory{*this};
        const auto outcome = logic::profile_binding_alloc_cache_slot::run(memory, *this);
        this->reached(unsigned(outcome));
    }
};

template<class State, class XuidChild>
void run_native(State &s, XuidChild xuid_child) {
    Adapter<State, XuidChild, true> owner(s, nullptr, nullptr, xuid_child);
    owner.run();
}

template<class State, class Reference, class XuidChild>
bool bridge(State &s, Reference reference, XuidChild xuid_child) {
    return run_owner(s, 0x65690u, 0x65709u, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) {
            return Adapter<State, XuidChild>(v, c, t, xuid_child);
        });
}
} // namespace halo2::native_profile_binding_alloc_cache_slot_detail
