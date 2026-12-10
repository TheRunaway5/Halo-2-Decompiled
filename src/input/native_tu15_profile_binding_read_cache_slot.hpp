#pragma once
// Boundary adapter for profile cache slot reader, 65850
// (native_tu15_profile_binding_read_cache_slot_systems.hpp).
// ABI: edx=slot_idx, ecx=out_header*, ebx=out_footer*, stack (out_payload*) -> al, RET 4.
// HALO2_REFERENCE_PROFILE_BINDING_READ_CACHE_SLOT=1 restores the translated body.
// HALO2_VERIFY_PROFILE_BINDING_READ_CACHE_SLOT=1 records and replays against reference.
#include "input/native_tu15_profile_binding_read_cache_slot_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"
#include "input/native_tu15_profile_binding_port.hpp"

namespace halo2::native_profile_binding_read_cache_slot_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_profile_binding_read_cache_slot;
using Access = logic::profile_binding_read_cache_slot::Access;
using Outcome = logic::profile_binding_read_cache_slot::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_PROFILE_BINDING_READ_CACHE_SLOT"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_PROFILE_BINDING_READ_CACHE_SLOT"); return v; }
enum Branch : unsigned {
    slot_inactive,
    active_no_outputs,
    active_payload_only,
    active_all_outputs,
    branch_count,
};
static_assert(unsigned(Outcome::active_all_outputs) + 1u == Branch::branch_count);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Profile binding read cache slot"}; return v; }

inline constexpr std::uint32_t sites[]{
    0x65858u, 0x6585fu, 0x65869u, 0x6586fu, 0x65881u,
    0x65881u, 0x65888u, 0x6588eu,
};
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::out_footer_write) + 1u);

template<class State, bool PublishInstructions = false>
struct Adapter : native_profile_binding_detail::Port<State, PublishInstructions> {
    Adapter(State &s, std::uint32_t *c, Trace<State> *t)
        : native_profile_binding_detail::Port<State, PublishInstructions>(s, c, t, {}) {}

    std::uint32_t instruction(Access a, std::uint32_t) const { return sites[unsigned(a)]; }
    std::uint32_t esp_val() const { return this->gp[esp]; }
    std::uint32_t ecx_val() const { return this->gp[ecx]; }
    std::uint32_t ebx_val() const { return this->gp[ebx]; }
    bool df_set() const { return (this->s.other_flags & 0x400u) != 0u; }

    std::uint32_t mul_slot_stride(std::uint32_t stride) {
        this->at(0x65850u);
        this->gp[edx] = this->flags.product(this->gp[edx], stride);
        this->at(0x65856u);
        const std::uint32_t al = this->flags.logic((this->gp[eax] ^ this->gp[eax]) & 0xffu, 1);
        this->gp[eax] = (this->gp[eax] & ~0xffu) | (al & 0xffu);
        return this->gp[edx];
    }
    bool cmp_active_and_push_edi(std::uint8_t active) {
        this->flags.minus(std::uint32_t(active), this->gp[eax] & 0xffu, 1);
        this->push(0x6585eu, this->gp[edi]);
        return !this->flags.zf;
    }
    bool is_nonzero32(std::uint32_t v, std::uint32_t site) {
        this->at(site);
        this->flags.logic(v & v, 4);
        this->at(site + 2);
        return !this->flags.zf;
    }
    std::uint32_t setup_movsd(std::uint32_t src, std::uint32_t dwords) {
        this->push(0x65875u, this->gp[esi]);
        this->at(0x65876u);
        this->gp[esi] = src;
        this->at(0x6587cu);
        this->gp[ecx] = dwords;
        return this->gp[esi];
    }
    void step_movsd(std::uint32_t &src, std::uint32_t &dst, std::uint32_t step) {
        src += step;
        dst += step;
        this->gp[esi] = src;
        this->gp[edi] = dst;
        --this->gp[ecx];
    }
    void pop_esi() { this->gp[esi] = this->pop(0x65883u); }
    void set_al_one() {
        this->at(0x65890u);
        this->gp[eax] = (this->gp[eax] & ~0xffu) | 1u;
    }
    void store(std::uint32_t pc, std::uint32_t address, unsigned width, std::uint32_t value) {
        if (pc == 0x65881u)
            this->store_after_read(pc, address, width, value);
        else
            native_profile_binding_detail::Port<State, PublishInstructions>::store(pc, address, width, value);
    }
    void finish(std::uint32_t pop_bytes) {
        this->gp[edi] = this->pop(0x65892u);
        this->ret(0x65893u, pop_bytes);
        this->publish(0x65893u);
    }

    void loaded(Access a, std::uint32_t, std::uint32_t v) {
        using enum Access;
        switch (a) {
        case arg_payload_read: this->gp[edi] = v; break;
        case header_word_read: this->gp[eax] = v; break;
        case footer_word_read: this->gp[ecx] = v; break;
        default: break;
        }
    }
    void stored(Access, std::uint32_t, std::uint32_t) {}

    void run() {
        Memory<Adapter> memory{*this};
        const auto outcome = logic::profile_binding_read_cache_slot::run(memory, *this);
        this->reached(unsigned(outcome));
    }
};

template<class State>
void run_native(State &s) {
    Adapter<State, true> owner(s, nullptr, nullptr);
    owner.run();
}

template<class State, class Reference>
bool bridge(State &s, Reference reference) {
    return run_owner(s, 0x65850u, 0x65893u, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) {
            return Adapter<State>(v, c, t);
        });
}
} // namespace halo2::native_profile_binding_read_cache_slot_detail
