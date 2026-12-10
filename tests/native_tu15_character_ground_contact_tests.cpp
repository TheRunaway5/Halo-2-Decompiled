// Validate native TU1.5 character ground-contact evaluator (1F9C80) against its
// source body in physics_live_support. Covers all 29 branch outcomes, all 4
// direct and dispatched children (122B60, 1FA510, 1D9EC0, 1FA0B0), x87 FUCOMIP
// & FCOMIP, contact ranking (walkable/dynamic/static), dual-NaN scalar SSE,
// bit-15 handles, x87 depth overflow, and memory faults.
#include "native_tu15_frame_misc_harness.hpp"
#include "physics/runtime/native_tu15_character_ground_contact.hpp"

using namespace frame_misc_harness;
namespace owner = halo2::native_character_ground_contact_detail;

namespace {
constexpr std::uint32_t havok_tbl = 0x10000000u;
constexpr std::uint32_t havok_data = 0x10001000u;
constexpr std::uint32_t body_pos_mem = 0x10020000u;
constexpr std::uint32_t contacts_mem = 0x10030000u;
constexpr std::uint32_t ctx_mem = 0x10040000u;
constexpr std::uint32_t mode_mem = 0x10041000u;
constexpr std::uint32_t phys_state_mem = 0x10050000u;
constexpr std::uint32_t out_ctx_mem = 0x10060000u;
constexpr std::uint32_t def_up_mem = 0x10070000u;
constexpr std::uint32_t zero_vec_mem = 0x10071000u;
constexpr std::uint32_t scratch = 0x10600000u;

unsigned case_shape = 0;

unsigned arg_count(std::uint32_t target) {
    return (target == 0x1fa510u) ? 6u : 0u;
}

void stub(WorldState &s, std::uint32_t target) {
    std::uint64_t h = entry_hash(s, target);
    const auto args = arg_count(target);
    for (unsigned k = 1u; k <= args; ++k) h = mix(h, r(s.memory, s.gp[4] + 4u * k));
    log_call(h);

    std::mt19937_64 rng(h);
    std::uint32_t answer = std::uint32_t(rng());
    if (target == 0x1fa510u) {
        if (case_shape == 14u) {
            answer = answer & 0xffffff00u; // fallback false
        } else {
            const auto out70_ptr = r(s.memory, s.gp[4] + 20u); // arg5 = phys_state + 0x70
            w(s.memory, s.observe, 0x1fa511u, out70_ptr, 4, u((case_shape == 15u) ? 0.5f : 0.0f));
            answer = (answer & 0xffffff00u) | 1u;
        }
    } else if (target == 0x1d9ec0u) {
        answer = (case_shape == 19u) ? (answer & 0xffffff00u) : ((answer & 0xffffff00u) | 1u);
    }

    w(s.memory, s.observe, target + 2u, scratch + std::uint32_t(rng() % 64u) * 4u, 4, std::uint32_t(rng()));
    s.gp[0] = answer;
    s.gp[1] = std::uint32_t(rng());
    s.gp[2] = std::uint32_t(rng());
    s.flags.load(std::uint32_t(rng()) & 0x8d5u);
    if (policy & 1u) _mm_setcsr(_mm_getcsr() | std::uint32_t(rng() % 64u));
    s.gp[4] += 4u + 4u * args;
}
} // namespace

namespace original {
using namespace halo2::physics_world_runtime_detail;
struct LiveState : halo2::physics_world_runtime_detail::WorldState {
    using halo2::physics_world_runtime_detail::WorldState::WorldState;
    void unordered_compare_and_pop(long double other) {
        const auto value = fp.st(0);
        unsigned char carry, zero, parity;
        asm volatile("fldt %4\n\tfldt %3\n\tfucomip %%st(1),%%st\n\tsetb %0\n\tsete %1\n\tsetp %2\n\tfstp %%st(0)"
            : "=qm"(carry), "=qm"(zero), "=qm"(parity) : "m"(value), "m"(other) : "cc", "st");
        flags.cf = carry; flags.zf = zero; flags.pf = parity; flags.af = flags.sf = flags.of = false;
        fp.status &= ~0x200u; fp.pop();
    }
};
using WorldState = LiveState;
static void run_122b60(WorldState &s) { stub(s, 0x122b60u); }
static void run_1fa510(WorldState &s) { stub(s, 0x1fa510u); }
static void dispatch(WorldState &s, std::uint32_t target, std::uint32_t, bool) {
    if (target == 0x1d9ec0u || target == 0x1fa0b0u) stub(s, target);
    else throw std::runtime_error("Unbound character ground contact dispatch target");
}
#include "body.inc"
#include "reference.inc"
} // namespace original

namespace {
struct LiveSync {
    WorldState &outer;
    original::LiveState inner;
    explicit LiveSync(WorldState &s) : outer(s), inner{s.memory, s.observe, s.services, s.image} {
        inner.gp = s.gp;
        for (unsigned i = 0; i < 8u; ++i) inner.xmm[i] = s.xmm[i];
        inner.fp = s.fp; inner.flags = s.flags; inner.active_mmx = s.active_mmx;
    }
    ~LiveSync() {
        outer.gp = inner.gp;
        for (unsigned i = 0; i < 8u; ++i) outer.xmm[i] = inner.xmm[i];
        outer.fp = inner.fp; outer.flags = inner.flags; outer.active_mmx = inner.active_mmx;
    }
};

template<class Mem>
void put_contact(Mem &m, unsigned idx, std::uint32_t obj_h, std::uint32_t body_h,
                 float nx, float ny, float nz, float depth, std::uint8_t flags) {
    const std::uint32_t base = contacts_mem + idx * 0x48u;
    m.put(base + 0x14u, body_h);
    m.put(base + 0x18u, obj_h);
    m.put(base + 0x28u, u(nx));
    m.put(base + 0x2cu, u(ny));
    m.put(base + 0x30u, u(nz));
    m.put(base + 0x38u, u(depth));
    m.put(base + 0x44u, flags, 1);
}

Case author(std::mt19937 &rng, unsigned index) {
    Case c;
    auto &m = c.memory;
    const auto pick = [&](std::uint32_t k) { return std::uint32_t(rng() % k); };
    const auto fill = [&](std::uint32_t from, std::uint32_t size) {
        for (std::uint32_t at = from; at < from + size; at += 4u) m.put(at, std::uint32_t(rng()));
    };
    const auto shape = index % 25u;
    case_shape = shape;
    const auto stack = 0x20020000u + pick(16u) * 4u;

    m.put(0x52be5cu, havok_tbl);
    m.put(0x474d10u, def_up_mem);
    m.put(0x474d04u, zero_vec_mem);
    m.put(0x48a0b0u, 0x1234u, 2);
    m.put(0x46a0e8u, 0u);
    m.put(0x44aac8u, u(-1.0e10f));
    m.put(0x46a720u, u(0.5f));
    m.put(0x46a0ccu, u(0.5f));
    m.put(0x46a0ecu, u(0.01f));

    fill(def_up_mem, 0x10u);
    fill(zero_vec_mem, 0x10u);

    const auto hcomp_idx = (pick(2u) ? 0x8000u : 0u) + pick(4u);
    fill(havok_tbl, 0x50u); m.put(havok_tbl + 0x44u, havok_data);
    const std::uint32_t hentry = havok_data + hcomp_idx * 160u;
    fill(hentry, 0xa0u);
    m.put(hentry + 0x70u, body_pos_mem);
    m.put(hentry + 0x88u, contacts_mem);
    m.put(hentry + 0x8cu, (shape == 5u || shape == 14u) ? 0u : 3u);

    fill(body_pos_mem, 0x30u);
    // body_vel at +0x0c..+0x14
    m.put(body_pos_mem + 0x0cu, u((shape == 8u) ? 2.0f : 0.0f));
    m.put(body_pos_mem + 0x10u, u((shape == 8u) ? 2.0f : 0.0f));
    m.put(body_pos_mem + 0x14u, u((shape == 7u) ? 1.0f : -1.0f));

    fill(contacts_mem, 4u * 0x48u);
    // Contact defaults: 3 contacts crafted per shape
    if (shape == 6u) {
        // Unwalkable flag (bit 2 clear, non-biped) + steep contact (nz small)
        put_contact(m, 0, 0x1111u, 0x2222u, 0.0f, 0.0f, 0.1f, 0.2f, 0x00u); // contact_unwalkable_flag -> static_better
        put_contact(m, 1, 0x1111u, 0x2222u, 0.0f, 0.0f, 0.2f, 0.2f, 0x04u); // contact_steep (dot=0.2 < 0.5) -> static_better
        put_contact(m, 2, 0x1111u, 0x2222u, 0.0f, 0.0f, 0.3f, 0.2f, 0x02u); // dyn_first
    } else if (shape == 7u) {
        // Static separating (body_h == none, vel_dot > 0 -> xmm1 < 0)
        put_contact(m, 0, 0x1111u, 0xffffffffu, 0.0f, 0.0f, 1.0f, 0.2f, 0x04u);
        put_contact(m, 1, 0x1111u, 0x2222u, 0.0f, 0.0f, 0.9f, 0.0001f, 0x04u); // skip_tiny_depth
        put_contact(m, 2, 0x1111u, 0x2222u, 0.0f, 0.0f, 0.95f, 0.2f, 0x04u);   // accept_walkable
    } else if (shape == 8u) {
        // non-biped xy > 0.5 -> skip_nonbiped_xy
        put_contact(m, 0, 0x1111u, 0x2222u, 0.5f, 0.5f, 0.9f, 0.2f, 0x04u);
        put_contact(m, 1, 0x1111u, 0x2222u, 0.0f, 0.0f, 0.8f, 0.2f, 0x04u);
        put_contact(m, 2, 0x1111u, 0x2222u, 0.0f, 0.0f, 0.7f, 0.2f, 0x04u); // worse walkable
    } else if (shape == 9u) {
        // Two walkable contacts: first better (negative depth tests fabs), second worse -> skip_worse_walkable + commit_walkable_contact
        put_contact(m, 0, 0x1111u, 0x2222u, 0.0f, 0.0f, 1.0f, -0.2f, 0x04u);
        put_contact(m, 1, 0x1111u, 0x2222u, 0.0f, 0.0f, 0.6f, 0.2f, 0x04u);
        put_contact(m, 2, 0x1111u, 0x2222u, 0.0f, 0.0f, 0.7f, 0.2f, 0x04u);
    } else if (shape == 10u || shape == 15u || shape == 16u) {
        // Non-walkable contacts: dyn_first, then dyn_better -> fallback_1fa510_true -> set_out_bit1 + store_nonwalkable_idx + match_ground_obj
        put_contact(m, 0, 0xaaaa0001u, 0x2222u, 0.0f, 0.0f, 0.1f, 0.2f, 0x02u); // dyn_first
        put_contact(m, 1, 0xaaaa0001u, 0x2222u, 0.0f, 0.0f, 0.3f, 0.2f, 0x02u); // dyn_better
        put_contact(m, 2, 0xaaaa0001u, 0x2222u, 0.0f, 0.0f, 0.2f, 0.2f, 0x00u); // static skipped because best_dyn=1
    } else if (shape == 11u) {
        // Pure static non-walkable -> static_better twice
        put_contact(m, 0, 0xaaaa0001u, 0x2222u, 0.0f, 0.0f, 0.1f, 0.2f, 0x00u);
        put_contact(m, 1, 0xaaaa0001u, 0x2222u, 0.0f, 0.0f, 0.2f, 0.2f, 0x00u);
        put_contact(m, 2, 0xaaaa0001u, 0x2222u, 0.0f, 0.0f, 0.15f, 0.2f, 0x00u);
    } else {
        put_contact(m, 0, 0xaaaa0001u, 0x2222u, 0.0f, 0.0f, 0.9f, 0.2f, 0x04u);
        put_contact(m, 1, 0xaaaa0001u, 0x2222u, 0.0f, 0.0f, 0.8f, 0.2f, 0x04u);
        put_contact(m, 2, 0xaaaa0001u, 0x2222u, 0.0f, 0.0f, 0.7f, 0.2f, 0x04u);
    }

    fill(mode_mem, 0x10u);
    // bit 3 = is_biped_flag
    const bool is_biped = !(shape == 6u || shape == 8u || shape == 10u || shape == 11u || shape == 15u || shape == 16u);
    m.put(mode_mem + 0u, is_biped ? 0x08u : 0x00u);

    fill(ctx_mem, 0x50u);
    m.put(ctx_mem + 0x00u, mode_mem);
    m.put(ctx_mem + 0x04u, 0xaaaa0001u); // ground_obj
    m.put(ctx_mem + 0x08u, (shape == 16u || shape == 19u) ? 0xffffffffu : 0x1234u); // surface_handle
    std::uint32_t cflags = 0u;
    if (shape == 0u) cflags = 0x04u;       // gate_bit2_set -> airborne_reset_noflag (bit1=0, bit34=0)
    else if (shape == 1u) cflags = 0x01u;  // gate_bit0_no_bit1 -> airborne_reset_noflag
    else if (shape == 2u) cflags = 0x08u;  // gate_bit34_set -> airborne_reset_flag
    else if (shape == 3u) cflags = 0x06u;  // bit2+bit1, bit34=0 -> airborne_skip_reset!
    m.put(ctx_mem + 0x18u, cflags);
    m.put(ctx_mem + 0x28u, u(0.0f));
    m.put(ctx_mem + 0x2cu, u(0.0f));
    m.put(ctx_mem + 0x30u, u(-1.0f)); // motion_z -> -dot(n, motion)*dt = nz * 1.0
    m.put(ctx_mem + 0x34u, u(1.0f));  // dt
    m.put(ctx_mem + 0x40u, (std::uint32_t(rng()) & 0xffff0000u) | hcomp_idx);

    fill(phys_state_mem, 0x80u);
    if (shape == 4u) {
        m.put(phys_state_mem + 0u, 0u);
        m.put(phys_state_mem + 4u, 0u);
        m.put(phys_state_mem + 8u, 0u);
    } else if (shape == 18u) {
        m.put(phys_state_mem + 0u, 0x7fc00001u); // NaN vel -> FUCOMIP PF=1 -> vel_nonzero!
        m.put(phys_state_mem + 4u, 0u);
        m.put(phys_state_mem + 8u, 0u);
    } else {
        m.put(phys_state_mem + 0u, u(1.0f));
        m.put(phys_state_mem + 4u, u(2.0f));
        m.put(phys_state_mem + 8u, u(3.0f));
    }

    fill(out_ctx_mem, 0x20u);
    m.put(out_ctx_mem + 4u, 0u);
    m.put(out_ctx_mem + 8u, 1u);

    if (shape == 20u) {
        std::mt19937_64 fp_rng(rng());
        for (unsigned k = 0; k < 3u; ++k) {
            const std::uint32_t base = contacts_mem + k * 0x48u;
            m.put(base + 0x28u, special_float(fp_rng));
            m.put(base + 0x2cu, special_float(fp_rng));
            m.put(base + 0x30u, special_float(fp_rng));
        }
        m.put(body_pos_mem + 0x0cu, special_float(fp_rng));
        m.put(body_pos_mem + 0x10u, special_float(fp_rng));
        m.put(body_pos_mem + 0x14u, special_float(fp_rng));
        m.put(ctx_mem + 0x28u, special_float(fp_rng));
        m.put(ctx_mem + 0x2cu, special_float(fp_rng));
        m.put(ctx_mem + 0x30u, special_float(fp_rng));
    }

    fill(scratch, 0x100u);
    fill(stack - 0x60u, 0x80u);
    m.put(stack + 0x00u, 0x1f9000u + pick(0x100u));
    m.put(stack + 0x04u, phys_state_mem);
    m.put(stack + 0x08u, out_ctx_mem);
    random_abi(rng, c, stack);
    c.abi.gp[7] = ctx_mem;
    if (c.abi.x87_depth > 4u && shape != 24u) c.abi.x87_depth = pick(4u);

    if (shape == 21u) m.drop(havok_tbl);
    else if (shape == 22u) m.drop(phys_state_mem);
    else if (shape == 23u) m.drop(out_ctx_mem);
    else if (shape == 24u) c.abi.x87_depth = 4u + pick(5u);
    return c;
}

bool native(WorldState &s) {
    LiveSync sync{s};
    return owner::bridge(sync.inner,
        [](auto &v) { original::native_frame_misc_reference_1f9c80(v); },
        [](auto &v, std::uint32_t target, std::uint32_t site) { original::dispatch(v, target, site, false); },
        [](auto &v, std::uint32_t target) {
            switch (target) {
            case 0x122b60u: original::run_122b60(v); break;
            case 0x1fa510u: original::run_1fa510(v); break;
            default: throw std::logic_error("Unbound character ground contact direct child");
            }
        });
}

void reference(WorldState &s) {
    LiveSync sync{s};
    original::run_1f9c80(sync.inner);
}
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_CHARACTER_GROUND_CONTACT");
    std::mt19937 rng(0x1f9c80u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
    Totals t;
    for (unsigned n = 0; n < cases; ++n) {
        const auto c = author(rng, n);
        if (!compare(n, c, native, reference, t)) return 1;
    }
    if (!census_mode) check_refusals(author(rng, 9u), native);
    report(cases, t, owner::coverage().load(), unsigned(owner::branch_count), mode);
    return 0;
} catch (const std::exception &e) {
    std::fprintf(stderr, "%s\n", e.what());
    return 1;
}
