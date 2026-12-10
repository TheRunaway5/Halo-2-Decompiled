// Validate native TU1.5 scenario light instance creator (C2550) against
// its source body in native_scenario_lights_tu15_generated.cpp.
#include "pstencil/native_tu15_scenario_light_create.hpp"
#include "native_tu15_frame_misc_harness.hpp"
#include <array>
#include <bit>
#include <cstring>

using namespace frame_misc_harness;
namespace owner = halo2::native_scenario_light_create_detail;

namespace {
constexpr std::uint32_t tag_table_base = 0x10000000u;
constexpr std::uint32_t light_def_base = 0x10010000u;
constexpr std::uint32_t placement_base = 0x10020000u;
constexpr std::uint32_t light_array_base = 0x10030000u;
constexpr std::uint32_t light_elements_base = 0x10040000u;
constexpr std::uint32_t scratch = 0x10050000u;

struct Policy {
    std::uint32_t alloc_return = 0x12340002u;
    std::uint32_t proj_type = 1u;
    std::uint32_t radius_x_bits = 0x40800000u;
    std::uint32_t radius_y_bits = 0x40000000u;
    std::uint32_t frustum_far_bits = 0x41400000u;
    std::array<std::uint32_t, 3> basis_up{0u, 0u, 0x3f800000u};
    std::array<std::uint32_t, 3> basis_forward{0x3f800000u, 0u, 0u};
    std::array<std::uint32_t, 3> norm_dir{0x3f800000u, 0u, 0u};
    std::uint32_t norm_len_bits = 0x40200000u;
};

Policy active_policy{};

void child_dispatch(WorldState &s, std::uint32_t target, std::uint32_t site, bool tail) {
    auto hash = entry_hash(s, target ^ (site << 1u) ^ (tail ? 1u : 0u));
    if (target == 0x1447e0u) {
        hash = mix(hash, r(s.memory, s.gp[4] + 4u, 4));
        hash = mix(hash, r(s.memory, s.gp[4] + 8u, 4));
        hash = mix(hash, r(s.memory, s.gp[4] + 12u, 4));
    } else if (target == 0xc2cb0u) {
        hash = mix(hash, r(s.memory, s.gp[4] + 4u, 4));
    } else if (target == 0x30bd0u) {
        hash = mix(hash, r(s.memory, s.gp[0] + 0u, 4));
        hash = mix(hash, r(s.memory, s.gp[0] + 4u, 4));
        hash = mix(hash, r(s.memory, s.gp[0] + 8u, 4));
    }
    log_call(hash);
    w(s.memory, s.observe, site, scratch, 4, std::uint32_t(hash));

    std::mt19937_64 random(hash);
    s.gp[4] += 4u; // pop return address
    if (target == 0x16e6a0u) {
        s.gp[0] = active_policy.alloc_return;
        s.gp[1] = std::uint32_t(random());
        s.flags.load(std::uint32_t(random()) & 0x8d5u);
    } else if (target == 0xc3a20u) {
        const std::uint32_t out = s.gp[7];
        w(s.memory, s.observe, 0xc3a20u, out + 0x00u, 4, active_policy.proj_type);
        w(s.memory, s.observe, 0xc3a20u, out + 0x04u, 4, active_policy.radius_x_bits);
        w(s.memory, s.observe, 0xc3a20u, out + 0x08u, 4, active_policy.radius_y_bits);
        w(s.memory, s.observe, 0xc3a20u, out + 0x14u, 4, active_policy.frustum_far_bits);
        s.gp[0] = std::uint32_t(random());
        s.gp[1] = std::uint32_t(random());
        s.gp[2] = std::uint32_t(random());
        s.flags.load(std::uint32_t(random()) & 0x8d5u);
    } else if (target == 0x1447e0u) {
        const std::uint32_t out = s.gp[0];
        for (std::uint32_t i = 0; i < 3u; ++i) {
            w(s.memory, s.observe, 0x1447e0u, out + 0x10u + i * 4u, 4, active_policy.basis_up[i]);
            w(s.memory, s.observe, 0x1447e0u, out + 0x1cu + i * 4u, 4, active_policy.basis_forward[i]);
        }
        s.gp[0] = std::uint32_t(random());
        s.gp[1] = std::uint32_t(random());
        s.gp[2] = std::uint32_t(random());
        s.flags.load(std::uint32_t(random()) & 0x8d5u);
        s.gp[4] += 12u; // ret 12
    } else if (target == 0x30bd0u) {
        const std::uint32_t vec = s.gp[0];
        for (std::uint32_t i = 0; i < 3u; ++i) {
            w(s.memory, s.observe, 0x30bd0u, vec + i * 4u, 4, active_policy.norm_dir[i]);
        }
        s.xmm[0] = _mm_set_ss(std::bit_cast<float>(active_policy.norm_len_bits));
        s.gp[0] = std::uint32_t(random());
        s.gp[1] = std::uint32_t(random());
        s.gp[2] = std::uint32_t(random());
        s.flags.load(std::uint32_t(random()) & 0x8d5u);
    } else if (target == 0xc2cb0u) {
        s.gp[0] = std::uint32_t(random());
        s.gp[1] = std::uint32_t(random());
        s.gp[2] = std::uint32_t(random());
        s.flags.load(std::uint32_t(random()) & 0x8d5u);
        s.gp[4] += 4u; // ret 4
    } else {
        throw std::runtime_error("Unexpected child dispatch in c2550 harness");
    }
}
} // namespace

namespace original {
using namespace halo2::physics_world_runtime_detail;
static std::uint32_t selected(std::uint32_t p, SourcePhysicsContactImage) { return p; }
static void dispatch(WorldState &s, std::uint32_t target, std::uint32_t site, bool tail) {
    child_dispatch(s, target, site, tail);
}
#include "body.inc"
#include "reference.inc"
} // namespace original

namespace {
std::uint32_t fbits(float x) { return std::bit_cast<std::uint32_t>(x); }

struct Authored {
    Case c;
    Policy p;
};

Authored author_with_policy(std::mt19937 &rng, unsigned n) {
    Authored out{};
    Case &c = out.c;
    Policy &p = out.p;
    auto &m = c.memory;
    const auto pick = [&](std::uint32_t k) { return std::uint32_t(rng() % k); };
    const auto pick_f = [&](float lo, float hi) {
        return lo + (hi - lo) * (float(rng() & 0xffffu) / 65535.0f);
    };

    const unsigned shape = n % 16u;
    const auto stack = 0x20010400u + pick(32u) * 4u;
    for (std::uint32_t at = stack - 0x140u; at < stack + 0x40u; at += 4u) {
        m.put(at, std::uint32_t(rng()));
    }

    const std::uint32_t tag_slot = pick(64u);
    const std::uint32_t tag_datum = ((rng() & 0xffffu) << 16u) | tag_slot;
    const std::uint32_t light_def = light_def_base + pick(16u) * 0x100u;
    const std::uint32_t placement = placement_base + pick(16u) * 0x100u;
    const std::uint32_t light_slot = pick(32u);
    const std::uint32_t light_addr = light_elements_base + light_slot * 0x110u;

    m.put(scratch, 0u);
    m.put(0x4f0414u, tag_table_base);
    m.put(tag_table_base + (tag_slot << 4u) + 0x08u, light_def);
    m.put(0x4ecbdcu, light_array_base);
    m.put(light_array_base + 0x44u, light_elements_base);
    m.put(0x4ecbd8u, std::uint32_t(rng()));
    for (std::uint32_t off = 0u; off < 0x110u; off += 4u) m.put(light_addr + off, std::uint32_t(rng()));

    m.put(0x46a0ccu, fbits(0.25f));
    m.put(0x46a0d0u, fbits(1.0f));
    m.put(0x46a0e8u, fbits(0.0f));
    m.put(0x46a180u, fbits(0.05f));

    m.put(placement + 0x08u, fbits(pick_f(-10.0f, 10.0f)));
    m.put(placement + 0x0cu, fbits(pick_f(-10.0f, 10.0f)));
    m.put(placement + 0x10u, fbits(pick_f(-10.0f, 10.0f)));
    m.put(placement + 0x14u, fbits(pick_f(-3.0f, 3.0f)));
    m.put(placement + 0x18u, fbits(pick_f(-3.0f, 3.0f)));
    m.put(placement + 0x1cu, fbits(pick_f(-3.0f, 3.0f)));
    m.put(placement + 0x3eu, std::uint32_t(rng() & 0xffu), 1);
    m.put(placement + 0x4cu, fbits(pick_f(-10.0f, 10.0f)));
    m.put(placement + 0x50u, fbits(pick_f(-10.0f, 10.0f)));
    m.put(placement + 0x54u, fbits(pick_f(-10.0f, 10.0f)));

    p.alloc_return = ((rng() & 0xffffu) << 16u) | light_slot;
    p.proj_type = ((rng() & 0xffffu) << 16u) | 1u;
    p.radius_x_bits = fbits(pick_f(0.5f, 10.0f));
    p.radius_y_bits = fbits(pick_f(0.5f, 10.0f));
    p.frustum_far_bits = fbits(pick_f(1.0f, 20.0f));
    p.basis_up = {fbits(pick_f(-1.0f, 1.0f)), fbits(pick_f(-1.0f, 1.0f)), fbits(pick_f(-1.0f, 1.0f))};
    p.basis_forward = {fbits(0.8f), fbits(0.5f), fbits(0.3f)};
    p.norm_dir = {fbits(0.7f), fbits(0.6f), fbits(0.4f)};
    p.norm_len_bits = fbits(pick_f(0.2f, 5.0f));

    std::uint8_t def_flags = 0u;
    std::uint16_t lightmap_type = 1u;
    std::uint8_t override_flag = 0u;
    std::uint32_t shader_tag = 0x12345678u;

    switch (shape) {
    case 0u: // rejected_flag_bit0
        def_flags = std::uint8_t(0x01u | (rng() & 0xfeu));
        shader_tag = 0xffffffffu;
        break;
    case 1u: // rejected_lightmap_override_zero
        def_flags = std::uint8_t(rng() & 0xfeu);
        lightmap_type = 3u;
        override_flag = 0u;
        shader_tag = 0xffffffffu;
        break;
    case 2u: // alloc_failed_shader_valid
        def_flags = 0x01u;
        shader_tag = 0x00010002u;
        p.alloc_return = 0xffffffffu;
        break;
    case 3u: // alloc_failed_allowed_by_type
        def_flags = 0x00u;
        lightmap_type = 2u;
        shader_tag = 0xffffffffu;
        p.alloc_return = 0xffffffffu;
        break;
    case 4u: // alloc_failed_allowed_by_override
        def_flags = 0x00u;
        lightmap_type = 3u;
        override_flag = std::uint8_t((rng() & 0x7fu) + 1u);
        shader_tag = 0xffffffffu;
        p.alloc_return = 0xffffffffu;
        break;
    case 5u: // zero_len_frustum_nudged
        def_flags = std::uint8_t(rng() & 0xf6u);
        p.norm_len_bits = fbits(0.0f);
        p.proj_type = 0x0001u;
        break;
    case 6u: // zero_len_spherical_rx_gt_ry
        def_flags = 0x08u;
        p.norm_len_bits = fbits(0.0f);
        p.proj_type = rng() & 0xffff0000u;
        p.radius_x_bits = fbits(9.0f);
        p.radius_y_bits = fbits(3.0f);
        break;
    case 7u: // nonzero_spherical_rx_le_ry
        def_flags = 0x00u;
        p.norm_len_bits = fbits(3.5f);
        p.proj_type = 0x12340000u;
        p.radius_x_bits = fbits(2.0f);
        p.radius_y_bits = fbits(6.0f);
        break;
    case 8u: // nonzero_frustum_kept_no_nudge
        def_flags = 0x08u;
        p.norm_len_bits = fbits(2.0f);
        p.proj_type = 0x0002u;
        p.basis_forward = {fbits(1.0f), fbits(0.0f), fbits(0.0f)};
        p.norm_dir = {fbits(0.9f), fbits(0.2f), fbits(0.1f)};
        break;
    case 9u: // nonzero_frustum_fallback_nudged
        def_flags = 0x00u;
        p.norm_len_bits = fbits(1.5f);
        p.proj_type = 0x0003u;
        p.basis_forward = {fbits(1.0f), fbits(0.0f), fbits(0.0f)};
        p.norm_dir = {fbits(-0.5f), fbits(0.2f), fbits(0.1f)};
        break;
    case 10u: // created_other (nonzero frustum kept + nudged)
        def_flags = 0x00u;
        p.norm_len_bits = fbits(1.5f);
        p.proj_type = 0x0001u;
        p.basis_forward = {fbits(0.0f), fbits(1.0f), fbits(0.0f)};
        p.norm_dir = {fbits(0.0f), fbits(1.0f), fbits(0.0f)};
        break;
    case 11u: // NaN norm_length (ucomiss unordered -> jp taken)
        def_flags = 0x01u;
        shader_tag = 0x55555555u;
        p.norm_len_bits = 0x7fc01234u;
        p.proj_type = 0x0001u;
        p.basis_forward = {fbits(0.5f), fbits(0.5f), fbits(0.5f)};
        p.norm_dir = {fbits(0.5f), fbits(0.5f), fbits(0.5f)};
        break;
    case 12u: // NaN dot product (comiss unordered -> jbe taken -> kept)
        def_flags = 0x00u;
        p.norm_len_bits = fbits(1.0f);
        p.proj_type = 0x0001u;
        p.basis_forward = {fbits(1.0f), fbits(0.0f), fbits(0.0f)};
        p.norm_dir = {0x7fc00001u, fbits(0.2f), fbits(0.3f)};
        break;
    case 13u: // negative zero length + equal radii + placement flag bit 2 set
        def_flags = 0x00u;
        m.put(placement + 0x3eu, 0x04u, 1);
        p.norm_len_bits = 0x80000000u;
        p.proj_type = 0u;
        p.radius_x_bits = fbits(4.5f);
        p.radius_y_bits = fbits(4.5f);
        break;
    case 14u: // unmapped fault refusal coverage
        if ((n / 16u) % 2u == 0u) {
            const std::uint32_t drops[]{0x4f0414u, light_def, placement + 0x40u, 0x4ecbdcu};
            m.drop(drops[pick(4u)]);
        } else {
            def_flags = 0x00u;
            m.put(placement + 0x3eu, 0x04u, 1);
            p.norm_len_bits = fbits(0.5f);
            p.proj_type = 0u;
            p.radius_x_bits = fbits(8.0f);
            p.radius_y_bits = fbits(1.0f);
        }
        break;
    default: // general randomized creation with varied constants
        def_flags = std::uint8_t((rng() & 3u) == 0u ? 0x08u : 0x00u);
        lightmap_type = std::uint16_t(rng() & 7u);
        override_flag = std::uint8_t(rng() & 1u);
        shader_tag = (rng() & 1u) ? 0x42u : 0xffffffffu;
        if (shader_tag == 0xffffffffu && lightmap_type == 3u) override_flag = 1u;
        m.put(0x46a0ccu, fbits(pick_f(-0.5f, 0.8f)));
        m.put(0x46a0d0u, fbits(pick_f(0.25f, 2.0f)));
        m.put(0x46a180u, fbits(pick_f(-0.5f, 0.5f)));
        p.proj_type = (rng() & 1u) ? 0x0001u : 0x0000u;
        p.basis_forward = {fbits(pick_f(-1.0f, 1.0f)), fbits(pick_f(-1.0f, 1.0f)), fbits(pick_f(-1.0f, 1.0f))};
        p.norm_dir = {fbits(pick_f(-1.0f, 1.0f)), fbits(pick_f(-1.0f, 1.0f)), fbits(pick_f(-1.0f, 1.0f))};
        break;
    }

    m.put(light_def + 0x00u, def_flags, 1);
    m.put(light_def + 0x94u, shader_tag);
    m.put(placement + 0x40u, lightmap_type, 2);
    m.put(stack + 0x00u, 0xc2a5fu);
    m.put(stack + 0x04u, std::uint32_t(rng()));
    m.put(stack + 0x08u, (std::uint32_t(rng()) & 0xffffff00u) | override_flag);
    m.put(stack + 0x0cu, placement);

    random_abi(rng, c, stack);
    c.abi.gp[0] = tag_datum;
    return out;
}

bool native(WorldState &s) {
    return owner::bridge(
        s,
        [](auto &v) { original::native_frame_misc_reference_c2550(v); },
        [](auto &v, std::uint32_t target, std::uint32_t site, bool tail) {
            child_dispatch(v, target, site, tail);
        });
}
void reference(WorldState &s) { original::run_c2550(s); }
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_SCENARIO_LIGHT_CREATE");
    std::mt19937 rng(0xc2550u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
    Totals t;
    for (unsigned n = 0; n < cases; ++n) {
        auto authored = author_with_policy(rng, n);
        active_policy = authored.p;
        if (!compare(n, authored.c, native, reference, t)) return 1;
    }
    if (!census_mode) {
        auto authored = author_with_policy(rng, 5u);
        active_policy = authored.p;
        check_refusals(authored.c, native);
    }
    report(cases, t, owner::coverage().load(), unsigned(owner::branch_count), mode);
    return 0;
} catch (const std::exception &e) {
    std::fprintf(stderr, "%s\n", e.what());
    return 1;
}
