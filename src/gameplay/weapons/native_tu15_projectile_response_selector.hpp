#pragma once

#include "physics/runtime/physics_world_runtime_internal.hpp"

namespace halo2::native_projectile_response_selector {

namespace detail {
using physics_world_runtime_detail::WorldState;
using namespace physics_step_detail;

class Selector {
    struct RangeSites {
        std::uint32_t load_upper, compare_zero, read_flags, mask_flags, check_range;
        std::uint32_t test_admission, check_admission, load_value, compare_lower, check_lower;
        std::uint32_t reload_upper, compare_upper, check_upper, admit, join, reject;
    };

    WorldState &state;
    decltype(WorldState::gp) &gp = state.gp;
    decltype(WorldState::flags) &flags = state.flags;
    decltype(WorldState::xmm) &xmm = state.xmm;
    static constexpr unsigned eax = 0, ecx = 1, edx = 2, esp = 4, ebp = 5, edi = 7;

    void at(std::uint32_t pc) { state.instruction_literal(pc); }
    std::uint32_t frame(unsigned offset) const { return gp[esp] + offset; }
    std::uint32_t row(unsigned offset) const { return gp[edi] + offset; }
    std::uint32_t hit(unsigned offset) const { return gp[ebp] + offset; }
    std::uint32_t load(std::uint32_t address, unsigned bytes = 4) { return r(state.memory, address, bytes); }
    __m128 scalar(std::uint32_t address) { return _mm_set_ss(f(load(address))); }
    void test_admission() { flags.logic(state.reg(ecx, 1, 0), 1); }
    void set_admission() { state.set(ecx, 1u, 1, 0); }
    void clear_admission() { state.set(ecx, flags.logic(0u, 1), 1, 0); }

    // An upper bound equal to zero disables this authored range. The two
    // original tests use identical comparisons and different ABI slots.
    void apply_range(const RangeSites &site, unsigned upper, unsigned impact_value) {
        at(site.load_upper); xmm[0] = scalar(row(upper));
        at(site.compare_zero); flags.scalar_compare(xmm[0], xmm[5], true);
        at(site.read_flags); state.set(eax, flags.bits() | 2u, 1, 8);
        at(site.mask_flags); flags.logic(state.reg(eax, 1, 8) & 0x44u, 1);
        at(site.check_range);
        if (!flags.pf) return;
        at(site.test_admission); test_admission();
        at(site.check_admission);
        if (!flags.zf) {
            at(site.load_value); xmm[0] = scalar(frame(impact_value));
            at(site.compare_lower); flags.scalar_compare(xmm[0], scalar(row(upper - 4u)), false);
            at(site.check_lower);
            if (!flags.cf) {
                at(site.reload_upper); xmm[1] = scalar(row(upper));
                at(site.compare_upper); flags.scalar_compare(xmm[1], xmm[0], false);
                at(site.check_upper);
                if (!flags.cf) {
                    at(site.admit); set_admission();
                    at(site.join);
                    return;
                }
            }
        }
        at(site.reject); clear_admission();
    }

    void require_non_unit() {
        at(0x10002cu); test_admission();
        at(0x10002eu);
        if (!flags.zf) {
            at(0x100030u); flags.minus(load(hit(0)), 4u, 4);
            at(0x100034u);
            if (!flags.zf) {
                at(0x100065u); set_admission();
                at(0x100067u);
                return;
            }
            at(0x100036u); gp[eax] = load(hit(0x40u));
            at(0x100039u); gp[edi] = load(frame(0x14u));
            at(0x10003du); gp[eax] = flags.logic(gp[eax] & 0xffffu, 4);
            at(0x100042u); gp[ecx] = gp[eax] * 3u;
            at(0x100045u); gp[eax] = load(0x4ecbd0u);
            at(0x10004au); gp[eax] = load(gp[eax] + 0x44u);
            at(0x10004du); state.set(ecx, load(gp[eax] + gp[ecx] * 4u + 3u, 1), 1, 0);
            at(0x100051u); w(state.memory, state.observe, 0x100051u, frame(0x10u), 4, gp[edx]);
            at(0x100055u); gp[edx] = 1u;
            at(0x10005au); gp[edx] = flags.shift(gp[edx], state.reg(ecx, 1, 0), 4);
            at(0x10005cu); flags.logic(gp[edx] & 3u, 1);
            at(0x10005fu); gp[edx] = load(frame(0x10u));
            at(0x100063u);
            if (flags.zf) {
                at(0x100065u); set_admission();
                at(0x100067u);
                return;
            }
        }
        at(0x100069u); clear_admission();
    }

    void require_unit() {
        at(0x100070u); test_admission();
        at(0x100072u);
        if (!flags.zf) {
            at(0x100074u); flags.minus(load(hit(0)), 4u, 4);
            at(0x100078u);
            if (flags.zf) {
                at(0x10007au); gp[eax] = load(hit(0x40u));
                at(0x10007du); gp[edx] = load(0x4ecbd0u);
                at(0x100083u); gp[eax] = flags.logic(gp[eax] & 0xffffu, 4);
                at(0x100088u); gp[ecx] = gp[eax] * 3u;
                at(0x10008bu); gp[eax] = load(gp[edx] + 0x44u);
                at(0x10008eu); state.set(ecx, load(gp[eax] + gp[ecx] * 4u + 3u, 1), 1, 0);
                at(0x100092u); gp[edx] = 1u;
                at(0x100097u); gp[edx] = flags.shift(gp[edx], state.reg(ecx, 1, 0), 4);
                at(0x100099u); flags.logic(gp[edx] & 3u, 1);
                at(0x10009cu);
                if (!flags.zf) {
                    at(0x10009eu); set_admission();
                    at(0x1000a0u);
                    return;
                }
            }
        }
        at(0x1000a2u); clear_admission();
    }

    bool draw_alternate_response() {
        at(0x1000b6u); gp[ecx] = load(0x4f3cd8u);
        at(0x1000bcu); gp[eax] = load(gp[ecx]);
        at(0x1000beu); gp[eax] = flags.product(gp[eax], 0x19660du);
        at(0x1000c4u); gp[eax] = flags.plus(gp[eax], 0x3c6ef35fu, 4);
        at(0x1000c9u); w(state.memory, state.observe, 0x1000c9u, gp[ecx], 4, gp[eax]);
        at(0x1000cbu); gp[eax] = flags.right(gp[eax], 16u, 4, false);
        at(0x1000ceu); flags.logic(gp[eax], 4);
        at(0x1000d0u); w(state.memory, state.observe, 0x1000d0u, frame(0x48u), 4, gp[eax]);
        at(0x1000d4u); state.fp.push(static_cast<long double>(si(load(frame(0x48u)))));
        at(0x1000d8u);
        if (flags.sf != flags.of) {
            at(0x1000dau); state.fp.st(0) = add(state.fp.st(0), ext(f(load(0x46a0c8u))));
        }
        at(0x1000e0u); state.fp.st(0) = mul(state.fp.st(0), ext(f(load(0x46a160u))));
        at(0x1000e6u); state.fp.push(ext(f(load(row(0x18u)))));
        at(0x1000e9u); state.compare_and_pop(state.fp.st(1));
        at(0x1000ebu); (void)state.fp.st(0); state.fp.pop();
        at(0x1000edu);
        return !flags.cf && !flags.zf;
    }

    bool choose_alternate_response() {
        at(0x1000a4u); xmm[0] = scalar(0x46a0d0u);
        at(0x1000acu); flags.scalar_compare(xmm[0], scalar(row(0x18u)), false);
        at(0x1000b0u);
        if (flags.cf || flags.zf) {
            at(0x10010cu); test_admission();
            at(0x10010eu);
            return !flags.zf;
        }
        at(0x1000b2u); test_admission();
        at(0x1000b4u);
        return !flags.zf && draw_alternate_response();
    }

    std::uint32_t select_effect_route(bool alternate) {
        if (alternate) {
            at(0x100110u); gp[eax] = flags.logic(0u, 4);
            at(0x100112u); state.set(eax, load(row(0x14u), 2), 2, 0);
            at(0x100116u);
        } else {
            at(0x1000efu); gp[eax] = flags.logic(0u, 4);
            at(0x1000f1u); state.set(eax, load(row(2u), 2), 2, 0);
        }
        at(0x1000f5u); w(state.memory, state.observe, 0x1000f5u, frame(0x10u), 4, gp[eax]);
        at(0x1000f9u); gp[eax] = std::uint32_t(std::bit_cast<std::int16_t>(std::uint16_t(gp[eax])));
        at(0x1000fcu); flags.minus(gp[eax], 6u, 4);
        at(0x1000ffu);
        if (!flags.cf && !flags.zf) return 0x100192u;
        at(0x100105u);
        return load(0x100d04u + gp[eax] * 4u);
    }

public:
    explicit Selector(WorldState &state) : state(state) {}

    std::uint32_t choose() {
        at(0xfffb0u); gp[edi] = load(frame(0x14u));
        at(0xfffb4u); xmm[0] = scalar(row(0x18u));
        at(0xfffb9u); xmm[5] = _mm_setzero_ps();
        at(0xfffbcu); flags.scalar_compare(xmm[0], xmm[5], false);
        at(0xfffbfu);
        if (flags.cf || flags.zf) {
            at(0xfffc5u); clear_admission();
        } else {
            at(0xfffc1u); set_admission();
            at(0xfffc3u);
        }
        constexpr RangeSites angle{0xfffc7u,0xfffccu,0xfffcfu,0xfffd0u,0xfffd3u,0xfffd5u,0xfffd7u,
                                   0xfffd9u,0xfffdfu,0xfffe3u,0xfffe5u,0xfffeau,0xfffedu,
                                   0xfffefu,0xffff1u,0xffff3u};
        constexpr RangeSites speed{0xffff5u,0xffffau,0xffffdu,0xffffeu,0x100001u,0x100003u,0x100005u,
                                   0x100007u,0x10000du,0x100011u,0x100013u,0x100018u,0x10001bu,
                                   0x10001du,0x10001fu,0x100021u};
        apply_range(angle, 0x20u, 0x20u);
        apply_range(speed, 0x28u, 0x10u);
        at(0x100023u); state.set(edx, load(row(0x16u), 2), 2, 0);
        at(0x100027u); flags.logic(gp[edx] & 2u, 1);
        at(0x10002au);
        if (!flags.zf) require_non_unit();
        at(0x10006bu); flags.logic(gp[edx] & 1u, 1);
        at(0x10006eu);
        if (!flags.zf) require_unit();
        return select_effect_route(choose_alternate_response());
    }
};
} // namespace detail

inline std::uint32_t choose(physics_world_runtime_detail::WorldState &state) {
    return detail::Selector(state).choose();
}

} // namespace halo2::native_projectile_response_selector
