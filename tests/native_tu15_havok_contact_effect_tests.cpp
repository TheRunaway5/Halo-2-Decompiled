// Validate native TU1.5 Havok contact effect update (20FBB0) against its source
// body in physics_live_support. Stubs all six dispatched children and direct
// 230E40 with full entry ABI hashing, random caller-saved/XMM/flags, policy
// register/stack drift, bit-15 handle indices, and memory faults.
#include "native_tu15_frame_misc_harness.hpp"
#include "physics/runtime/native_tu15_havok_contact_effect.hpp"

using namespace frame_misc_harness;
namespace owner = halo2::native_havok_contact_effect_detail;

namespace {
constexpr std::uint32_t objects_tbl = 0x10000000u;
constexpr std::uint32_t objects_data = 0x10001000u;
constexpr std::uint32_t object_mem = 0x10100000u;
constexpr std::uint32_t phys_tbl = 0x10002000u;
constexpr std::uint32_t phys_data = 0x10200000u;
constexpr std::uint32_t effects_tbl = 0x10003000u;
constexpr std::uint32_t effects_data = 0x10800000u;
constexpr std::uint32_t desc_a = 0x10004000u;
constexpr std::uint32_t desc_b = 0x10004200u;
constexpr std::uint32_t handle_box = 0x10005000u;
constexpr std::uint32_t scratch = 0x10600000u;

unsigned arg_count(std::uint32_t target) {
    switch (target) {
    case 0x1dd710u: return 1u;
    case 0x230f60u: return 1u;
    case 0x20fcb0u: return 2u;
    case 0x1dd7b0u: return 1u;
    case 0x22cea0u: return 2u;
    case 0x20d940u: return 1u;
    case 0x230e40u: return 2u;
    default: return 0u;
    }
}

void stub(WorldState &s, std::uint32_t target) {
    std::uint64_t h = entry_hash(s, target);
    const auto args = arg_count(target);
    for (unsigned k = 1u; k <= args; ++k) h = mix(h, r(s.memory, s.gp[4] + 4u * k));
    log_call(h);

    std::mt19937_64 rng(h);
    std::uint32_t answer = std::uint32_t(rng());
    if (target == 0x1dd710u) {
        if (rng() % 3u == 0u) {
            const auto idx = (rng() % 2u) ? (0x8000u + std::uint32_t(rng() % 4u)) : std::uint32_t(rng() % 4u);
            answer = (std::uint32_t(rng()) & 0xffff0000u) | idx;
        } else {
            answer = 0xffffffffu;
        }
    } else if (target == 0x230f60u) {
        s.xmm[0] = _mm_set_ss(float(int(rng() % 200u) - 100) * 0.125f);
    } else if (target == 0x1dd7b0u) {
        answer = (rng() % 4u == 0u) ? (answer & 0xffffff00u) : ((answer & 0xffffff00u) | 1u + std::uint32_t(rng() % 255u));
    } else if (target == 0x22cea0u) {
        // Must return an index whose effects_data slot is mapped (0..3 or 0x8000..0x8003, or 0xffffffff -> idx 0xffff!)
        if (rng() % 4u == 0u) {
            answer = 0xffffffffu;
        } else {
            const auto idx = (rng() % 2u) ? (0x8000u + std::uint32_t(rng() % 4u)) : std::uint32_t(rng() % 4u);
            answer = (std::uint32_t(rng()) & 0xffff0000u) | idx;
        }
    }

    w(s.memory, s.observe, target + 1u, scratch + std::uint32_t(rng() % 64u) * 4u, 4, std::uint32_t(rng()));
    s.gp[0] = answer;
    s.gp[1] = std::uint32_t(rng());
    s.gp[2] = std::uint32_t(rng());
    if ((policy & 2u) && target == 0x20d940u && rng() % 5u == 0u) s.gp[6] = 0xffffffffu;
    if ((policy & 2u) && target != 0x20d940u && rng() % 13u == 0u) s.gp[5] = (rng() % 2u) ? desc_a : desc_b;
    s.flags.load(std::uint32_t(rng()) & 0x8d5u);
    if (policy & 1u) _mm_setcsr(_mm_getcsr() | std::uint32_t(rng() % 64u));
    if (target != 0x230f60u) {
        std::array<std::uint32_t, 4> lanes{std::uint32_t(rng()), std::uint32_t(rng()), std::uint32_t(rng()), std::uint32_t(rng())};
        std::memcpy(&s.xmm[rng() % 8u], lanes.data(), 16);
    }
    std::uint32_t cleanup = 0u;
    if ((policy & 2u) && rng() % 23u == 0u) cleanup = 4u * std::uint32_t(rng() % 3u);
    s.gp[4] += 4u + 4u * args + cleanup;
}
} // namespace

namespace original {
using namespace halo2::physics_world_runtime_detail;
static void run_230e40(WorldState &s) { stub(s, 0x230e40u); }
static void dispatch(WorldState &s, std::uint32_t target, std::uint32_t, bool) {
    switch (target) {
    case 0x1dd710u:
    case 0x230f60u:
    case 0x20fcb0u:
    case 0x1dd7b0u:
    case 0x22cea0u:
    case 0x20d940u: stub(s, target); break;
    default: throw std::runtime_error("Unbound havok contact effect dispatch target");
    }
}
#include "body.inc"
#include "reference.inc"
} // namespace original

namespace {
Case author(std::mt19937 &rng, unsigned index) {
    Case c;
    auto &m = c.memory;
    const auto pick = [&](std::uint32_t k) { return std::uint32_t(rng() % k); };
    const auto fill = [&](std::uint32_t from, std::uint32_t size) {
        for (std::uint32_t at = from; at < from + size; at += 4u) m.put(at, std::uint32_t(rng()));
    };
    const auto shape = index % 16u;
    const auto stack = 0x20020000u + pick(16u) * 4u;

    m.put(0x4ecbd0u, objects_tbl);
    m.put(0x52be5cu, phys_tbl);
    m.put(0x52d68cu, effects_tbl);
    fill(objects_tbl, 0x50u); m.put(objects_tbl + 0x44u, objects_data);
    fill(phys_tbl, 0x50u); m.put(phys_tbl + 0x44u, phys_data);
    fill(effects_tbl, 0x50u); m.put(effects_tbl + 0x44u, effects_data);

    const auto obj_idx = (pick(2u) ? 0x8000u : 0u) + pick(4u);
    const auto phys_idx = (pick(2u) ? 0x8000u : 0u) + pick(4u);
    m.put(handle_box, (std::uint32_t(rng()) & 0xffff0000u) | obj_idx);
    fill(objects_data + 12u * obj_idx, 12u);
    m.put(objects_data + 12u * obj_idx + 8u, object_mem);
    fill(object_mem, 0xc0u);
    m.put(object_mem + 0xb4u, (std::uint32_t(rng()) & 0xffff0000u) | phys_idx);
    fill(phys_data + 0xa0u * phys_idx, 0xa0u);

    for (std::uint32_t idx : {0u, 1u, 2u, 3u, 0x8000u, 0x8001u, 0x8002u, 0x8003u, 0xffffu})
        fill(effects_data + 0xa0u * idx, 0xa0u);

    for (const auto d : {desc_a, desc_b}) {
        fill(d, 0x40u);
        m.put(d + 0x38u, (pick(2u) == 0u) ? 0u : (1u + pick(255u)), 1);
    }
    fill(scratch, 0x100u);
    fill(stack - 0x60u, 0xa0u);

    m.put(stack + 0x00u, 0x20f000u + pick(0x100u));
    m.put(stack + 0x04u, handle_box);
    m.put(stack + 0x08u, desc_a);
    m.put(stack + 0x0cu, std::uint32_t(rng()));
    m.put(stack + 0x10u, std::uint32_t(rng()));
    m.put(stack + 0x14u, std::uint32_t(rng()));
    random_abi(rng, c, stack);

    if (shape == 15u) {
        static constexpr std::uint32_t areas[]{objects_tbl, phys_tbl, effects_tbl, desc_a, handle_box, object_mem};
        m.drop(areas[pick(6u)]);
    }
    return c;
}

bool native(WorldState &s) {
    return owner::bridge(s,
        [](auto &v) { original::native_frame_misc_reference_20fbb0(v); },
        [](auto &v, std::uint32_t target, std::uint32_t site) { original::dispatch(v, target, site, false); },
        [](auto &v) { original::run_230e40(v); });
}

void reference(WorldState &s) { original::run_20fbb0(s); }
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_HAVOK_CONTACT_EFFECT");
    std::mt19937 rng(0x20fbb0u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
    Totals t;
    for (unsigned n = 0; n < cases; ++n) {
        const auto c = author(rng, n);
        if (!compare(n, c, native, reference, t)) return 1;
    }
    if (!census_mode) check_refusals(author(rng, 1u), native);
    report(cases, t, owner::coverage().load(), unsigned(owner::branch_count), mode);
    return 0;
} catch (const std::exception &e) {
    std::fprintf(stderr, "%s\n", e.what());
    return 1;
}
