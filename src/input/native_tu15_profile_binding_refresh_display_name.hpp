#pragma once
// Boundary adapter for profile display name refresher, 193CD1
// (native_tu15_profile_binding_refresh_display_name_systems.hpp).
// ABI: stdcall (user_idx) -> void, RET 4.
// Direct children: 23CBF2, 142650. Routed children: 1425A0, 192CB7.
// HALO2_REFERENCE_PROFILE_BINDING_REFRESH_DISPLAY_NAME=1 restores the translated body.
// HALO2_VERIFY_PROFILE_BINDING_REFRESH_DISPLAY_NAME=1 records and replays against reference.
#include "input/native_tu15_profile_binding_refresh_display_name_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"
#include "input/native_tu15_profile_binding_port.hpp"

namespace halo2::native_profile_binding_refresh_display_name_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_profile_binding_refresh_display_name;
using Access = logic::profile_binding_refresh_display_name::Access;
using Outcome = logic::profile_binding_refresh_display_name::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_PROFILE_BINDING_REFRESH_DISPLAY_NAME"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_PROFILE_BINDING_REFRESH_DISPLAY_NAME"); return v; }
enum Branch : unsigned {
    bit5_guest_formatted,
    bit5_plain_formatted,
    bit4_copied_name,
    neither_cleared_name,
    branch_count,
};
static_assert(unsigned(Outcome::neither_cleared_name) + 1u == Branch::branch_count);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Profile binding refresh display name"}; return v; }

inline constexpr std::uint32_t sites[]{
    0x193cdbu, 0x193ceau, 0x193d09u, 0x193d16u, 0x193d1au,
    0x193d1au, 0x193d25u, 0x193d45u, 0x193da2u, 0x193da2u, 0x193daau,
};
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::arg_user_notify_read) + 1u);

template<class State, class LookupChild, class FormatChild, class Route, bool PublishInstructions = false>
struct Adapter : native_profile_binding_detail::Port<State, PublishInstructions> {
    LookupChild &lookup_child;
    FormatChild &format_child;
    Route &route;

    Adapter(State &s, std::uint32_t *c, Trace<State> *t, LookupChild &lc, FormatChild &fc, Route &rt)
        : native_profile_binding_detail::Port<State, PublishInstructions>(s, c, t, {}), lookup_child(lc), format_child(fc), route(rt) {}

    std::uint32_t instruction(Access a, std::uint32_t) const { return sites[unsigned(a)]; }

    std::uint32_t enter_frame(std::uint32_t frame) {
        this->push(0x193cd1u, this->gp[ebp]);
        this->at(0x193cd2u);
        this->gp[ebp] = this->gp[esp];
        this->at(0x193cd4u);
        this->gp[esp] = this->flags.minus(this->gp[esp], frame, 4);
        this->push(0x193cdau, this->gp[ebx]);
        return this->gp[ebp];
    }
    std::uint32_t compute_profile_ptr(std::uint32_t idx, std::uint32_t stride, std::uint32_t base) {
        this->at(0x193cdeu);
        this->gp[ebx] = this->flags.product(idx, stride);
        this->at(0x193ce4u);
        this->gp[ebx] = base + this->gp[ebx];
        return this->gp[ebx];
    }
    bool test_bit5_and_push_esi_edi(std::uint32_t flags) {
        this->at(0x193cecu);
        this->gp[ecx] = flags;
        this->at(0x193ceeu);
        this->gp[ecx] = this->flags.right(this->gp[ecx], 5u, 4, false);
        this->at(0x193cf1u);
        this->flags.logic((this->gp[ecx] & 0xffu) & 1u, 1);
        this->push(0x193cf4u, this->gp[esi]);
        this->push(0x193cf5u, this->gp[edi]);
        this->at(0x193cf6u);
        return !this->flags.zf;
    }
    std::uint32_t set_live_block(std::uint32_t addr) {
        this->at(0x193cfcu);
        this->gp[edi] = addr;
        return this->gp[edi];
    }
    std::uint32_t cmovnz_live(std::uint32_t live, std::uint32_t site) {
        this->at(site);
        this->gp[eax] = this->flags.logic(this->gp[eax] ^ this->gp[eax], 4);
        this->at(site + 2);
        this->flags.logic(live & live, 4);
        this->at(site + 4);
        if (!this->flags.zf) this->gp[eax] = live;
        return this->gp[eax];
    }
    bool test_guest_bits(std::uint8_t gf) {
        this->flags.logic(std::uint32_t(gf) & 3u, 1);
        this->at(0x193d0du);
        return !this->flags.zf;
    }
    std::uint16_t zero_u16(std::uint16_t v) {
        return std::uint16_t(this->flags.logic(std::uint32_t(v) & 0u, 2));
    }
    std::uint32_t mask_guest_num(std::uint8_t) {
        this->at(0x193d22u);
        this->gp[eax] = this->flags.logic(this->gp[eax] & 3u, 4);
        return this->gp[eax];
    }
    void call_lookup_string(std::uint32_t fmt_buf, std::uint32_t str_id, std::uint32_t target) {
        this->at(0x193d28u);
        this->gp[esi] = fmt_buf;
        this->at(0x193d2eu);
        this->gp[eax] = str_id;
        this->call(0x193d33u, 0x193d38u, target, lookup_child);
    }
    std::uint32_t select_name_arg(std::uint32_t live, std::uint32_t fallback, std::uint32_t site) {
        this->at(site);
        this->flags.logic(live & live, 4);
        this->at(site + 2);
        this->gp[eax] = fallback;
        this->at(site + 7);
        if (!this->flags.zf) {
            this->at(site + 9);
            this->gp[eax] = live + 0xcu;
        }
        return this->gp[eax];
    }
    void push_guest_name_arg(std::uint32_t name_arg) { this->push(0x193d44u, name_arg); }
    void call_format_guest(std::uint16_t, std::uint32_t fmt_buf, std::uint32_t dst, std::uint32_t target) {
        this->push(0x193d49u, this->gp[eax]);
        this->at(0x193d4au);
        this->gp[eax] = fmt_buf;
        this->push(0x193d50u, fmt_buf);
        this->push(0x193d51u, 0x20u);
        this->at(0x193d53u);
        this->gp[edi] = dst;
        this->gp[esi] = this->pop(0x193d59u);
        this->call(0x193d5au, 0x193d5fu, target, format_child);
        this->at(0x193d5fu);
        this->gp[esp] = this->flags.plus(this->gp[esp], 0xcu, 4);
        this->at(0x193d62u);
    }
    void call_format_plain(std::uint32_t name_arg, std::uint32_t fmt, std::uint32_t dst, std::uint32_t target) {
        this->push(0x193d70u, name_arg);
        this->push(0x193d71u, fmt);
        this->push(0x193d76u, 0x20u);
        this->at(0x193d78u);
        this->gp[edi] = dst;
        this->gp[esi] = this->pop(0x193d7eu);
        this->call(0x193d7fu, 0x193d84u, target, format_child);
        this->gp[ecx] = this->pop(0x193d84u);
        this->gp[ecx] = this->pop(0x193d85u);
        this->at(0x193d86u);
    }
    bool test_bit4(std::uint32_t flags) {
        this->at(0x193d88u);
        this->gp[eax] = this->flags.right(flags, 4u, 4, false);
        this->at(0x193d8bu);
        this->flags.logic((this->gp[eax] & 0xffu) & 1u, 1);
        this->at(0x193d8du);
        return !this->flags.zf;
    }
    void call_copy_wide(std::uint32_t src, std::uint32_t dst, std::uint32_t target) {
        this->push(0x193d8fu, 0x20u);
        this->at(0x193d91u);
        this->gp[ecx] = src;
        this->at(0x193d94u);
        this->gp[edi] = dst;
        this->gp[esi] = this->pop(0x193d9au);
        this->call_routed(route, 0x193d9bu, 0x193da0u, target);
        this->at(0x193da0u);
    }
    void call_notify(std::uint32_t, std::uint32_t target) {
        this->call_routed(route, 0x193dadu, 0x193db2u, target);
    }
    void store(std::uint32_t pc, std::uint32_t address, unsigned width, std::uint32_t value) {
        if (pc == 0x193d1au || pc == 0x193da2u)
            this->store_after_read(pc, address, width, value);
        else
            native_profile_binding_detail::Port<State, PublishInstructions>::store(pc, address, width, value);
    }
    void finish(std::uint32_t pop_bytes) {
        this->gp[edi] = this->pop(0x193db2u);
        this->gp[esi] = this->pop(0x193db3u);
        this->gp[ebx] = this->pop(0x193db4u);
        this->leave(0x193db5u);
        this->ret(0x193db6u, pop_bytes);
        this->publish(0x193db6u);
    }

    void loaded(Access a, std::uint32_t, std::uint32_t v) {
        using enum Access;
        switch (a) {
        case arg_user_init_read: this->gp[ebx] = v; break;
        case profile_flags_read: this->gp[eax] = v; break;
        case guest_flags_load_read:
            this->gp[eax] = std::uint32_t(std::int32_t(std::int8_t(std::uint8_t(v))));
            break;
        case guest_num_read:
            this->gp[eax] = std::uint32_t(std::int32_t(std::int16_t(std::uint16_t(v))));
            break;
        case arg_user_notify_read: this->gp[edi] = v; break;
        default: break;
        }
    }
    void stored(Access, std::uint32_t, std::uint32_t) {}

    void run() {
        Memory<Adapter> memory{*this};
        const auto outcome = logic::profile_binding_refresh_display_name::run(memory, *this);
        this->reached(unsigned(outcome));
    }
};

template<class State, class LookupChild, class FormatChild, class Route>
void run_native(State &s, LookupChild lookup_child, FormatChild format_child, Route route) {
    Adapter<State, LookupChild, FormatChild, Route, true> owner(s, nullptr, nullptr, lookup_child, format_child, route);
    owner.run();
}

template<class State, class Reference, class LookupChild, class FormatChild, class Route>
bool bridge(State &s, Reference reference, LookupChild lookup_child, FormatChild format_child, Route route) {
    return run_owner(s, 0x193cd1u, 0x193db6u, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) {
            return Adapter<State, LookupChild, FormatChild, Route>(v, c, t, lookup_child, format_child, route);
        });
}
} // namespace halo2::native_profile_binding_refresh_display_name_detail
