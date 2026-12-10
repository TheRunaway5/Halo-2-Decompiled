// Validate native TU1.5 convex plane-slab raycast (307B50) against its source
// body in physics_live_support. Covers empty shapes, axis-aligned unit boxes
// (hits, outside misses, slab-empty misses, interior misses, multiple enter/exit
// updates), special floats/NaNs, stack/output aliasing, x87 depth limits, and
// memory faults.
#include "native_tu15_frame_misc_harness.hpp"
#include "physics/runtime/native_tu15_plane_slab_raycast.hpp"

using namespace frame_misc_harness;
namespace owner = halo2::native_plane_slab_raycast_detail;

namespace original {
using namespace halo2::physics_world_runtime_detail;
#include "body.inc"
#include "reference.inc"
} // namespace original

namespace {
constexpr std::uint32_t shape_base = 0x10001000u;
constexpr std::uint32_t planes_base = 0x10002000u;
constexpr std::uint32_t ray_base = 0x10003000u;
constexpr std::uint32_t result_base = 0x10004000u;
constexpr std::uint32_t hit_out_base = 0x10005000u;

void put_vec4(Memory &m, std::uint32_t addr, float x, float y, float z, float w) {
    m.put(addr + 0u, u(x));
    m.put(addr + 4u, u(y));
    m.put(addr + 8u, u(z));
    m.put(addr + 12u, u(w));
}

void put_unit_box(Memory &m, std::uint32_t addr) {
    // 6 planes of [-1, 1]^3: n . p + d <= 0 is inside
    put_vec4(m, addr + 0x00u,  1.0f,  0.0f,  0.0f, -1.0f);
    put_vec4(m, addr + 0x10u, -1.0f,  0.0f,  0.0f, -1.0f);
    put_vec4(m, addr + 0x20u,  0.0f,  1.0f,  0.0f, -1.0f);
    put_vec4(m, addr + 0x30u,  0.0f, -1.0f,  0.0f, -1.0f);
    put_vec4(m, addr + 0x40u,  0.0f,  0.0f,  1.0f, -1.0f);
    put_vec4(m, addr + 0x50u,  0.0f,  0.0f, -1.0f, -1.0f);
}

Case author(std::mt19937 &rng, unsigned index) {
    Case c;
    auto &m = c.memory;
    const auto shape = index % 20u;
    const auto stack = 0x20020000u + std::uint32_t(rng() % 16u) * 4u;

    for (auto at = stack - 0x60u; at < stack + 0x30u; at += 4u) m.put(at, std::uint32_t(rng()));
    for (auto at = shape_base; at < shape_base + 0xf0u; at += 4u) m.put(at, std::uint32_t(rng()));
    for (auto at = result_base; at < result_base + 0x30u; at += 4u) m.put(at, std::uint32_t(rng()));
    m.put(hit_out_base, std::uint32_t(rng()));

    std::uint32_t planes = planes_base;
    std::uint32_t ray = ray_base;
    std::uint32_t result = result_base;
    std::uint32_t hit_out = hit_out_base;
    std::uint32_t count = 6u;
    float init_frac = 1.0f;

    put_unit_box(m, planes);
    const auto rf = [&]() { return float(int(rng() % 401u) - 200) * 0.02f; };
    put_vec4(m, ray + 0x00u, -3.0f, 0.25f, -0.1f, 0.0f);
    put_vec4(m, ray + 0x10u,  3.0f, 0.25f, -0.1f, 0.0f);

    if (shape == 0u) {
        count = 0u;
    } else if (shape == 1u) {
        count = 0xffffffffu;
    } else if (shape == 2u) {
        // Direct hit through multiple entering & exiting planes (corner-to-corner)
        put_vec4(m, ray + 0x00u, -3.0f, -2.0f, -1.5f, 0.0f);
        put_vec4(m, ray + 0x10u,  3.0f,  2.0f,  1.5f, 0.0f);
    } else if (shape == 3u) {
        // Simultaneous equal-t entry on x=-1 and y=-1 (differentiates 0x41 vs 0x05 mask!)
        // plus later entry on z=-1 (enter_keep + enter_update)
        put_vec4(m, ray + 0x00u, -2.0f, -2.0f, -1.5f, 0.0f);
        put_vec4(m, ray + 0x10u,  2.0f,  2.0f,  3.5f, 0.0f);
    } else if (shape == 4u) {
        // Ray starts inside box and exits (both_inside + exit_update + exit_keep + miss_nonpos)
        put_vec4(m, ray + 0x00u, 0.0f, 0.0f, 0.0f, 0.0f);
        put_vec4(m, ray + 0x10u, 4.0f, 2.5f, 1.5f, 0.0f);
    } else if (shape == 5u) {
        // Ray completely inside box (all both_inside -> miss_nonpos)
        put_vec4(m, ray + 0x00u, -0.5f, -0.25f, 0.1f, 0.0f);
        put_vec4(m, ray + 0x10u,  0.5f,  0.25f, -0.1f, 0.0f);
    } else if (shape == 6u) {
        // Ray clips past corner so t_min > t_max (slab_empty!)
        put_vec4(m, ray + 0x00u, -3.0f, 0.0f, 0.0f, 0.0f);
        put_vec4(m, ray + 0x10u,  0.0f, 3.0f, 0.0f, 0.0f);
    } else if (shape == 7u) {
        // Ray completely outside one face (both_outside)
        put_vec4(m, ray + 0x00u, 2.0f, -2.0f, 0.0f, 0.0f);
        put_vec4(m, ray + 0x10u, 3.0f,  2.0f, 0.0f, 0.0f);
    } else if (shape == 8u) {
        // Small initial hit fraction causes slab_empty on valid entry
        init_frac = 0.1f;
        put_vec4(m, ray + 0x00u, -3.0f, 0.0f, 0.0f, 0.0f);
        put_vec4(m, ray + 0x10u,  3.0f, 0.0f, 0.0f, 0.0f);
    } else if (shape == 9u || shape == 10u) {
        // Random multi-plane geometry
        count = 1u + std::uint32_t(rng() % 8u);
        for (std::uint32_t k = 0; k < count; ++k)
            put_vec4(m, planes + 16u * k, rf(), rf(), rf(), rf());
        put_vec4(m, ray + 0x00u, rf(), rf(), rf(), rf());
        put_vec4(m, ray + 0x10u, rf(), rf(), rf(), rf());
        init_frac = 0.25f + float(rng() % 8u) * 0.25f;
    } else if (shape == 11u || shape == 12u) {
        // Special floats, NaNs, infinities, denormals
        std::mt19937_64 fp_rng(rng());
        count = 1u + std::uint32_t(rng() % 4u);
        for (std::uint32_t k = 0; k < count * 4u; ++k)
            m.put(planes + 4u * k, special_float(fp_rng));
        for (std::uint32_t k = 0; k < 8u; ++k)
            m.put(ray + 4u * k, special_float(fp_rng));
        init_frac = std::bit_cast<float>(special_float(fp_rng));
    } else if (shape == 13u) {
        // Alias result onto hit_out
        hit_out = result + 0x14u;
    } else if (shape == 14u) {
        // Alias result onto stack area
        result = stack - 0x40u;
    } else if (shape == 15u) {
        // Alias ray and planes
        ray = planes;
        count = 2u;
    } else {
        // Random hit/miss box queries
        put_vec4(m, ray + 0x00u, rf(), rf(), rf(), rf());
        put_vec4(m, ray + 0x10u, rf(), rf(), rf(), rf());
    }

    m.put(shape_base + 0xd4u, planes);
    m.put(shape_base + 0xd8u, count);
    m.put(result + 0x14u, u(init_frac));
    m.put(0x46a0e8u, 0u);

    m.put(stack + 0x00u, 0x307000u + std::uint32_t(rng() % 0x100u));
    m.put(stack + 0x04u, hit_out);
    m.put(stack + 0x08u, ray);
    m.put(stack + 0x0cu, result);

    random_abi(rng, c, stack);
    c.abi.gp[1] = shape_base;

    if (shape == 16u) m.drop(planes);
    else if (shape == 17u) m.drop(ray);
    else if (shape == 18u) m.drop(hit_out);
    else if (shape == 19u) {
        if (rng() % 2u) c.abi.x87_depth = (rng() % 2u) ? 7u : 8u;
        else m.drop(0x46a0e8u);
    }
    return c;
}

bool native(WorldState &s) {
    return owner::bridge(s, [](auto &v) { original::native_frame_misc_reference_307b50(v); });
}

void reference(WorldState &s) { original::run_307b50(s); }
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_PLANE_SLAB_RAYCAST");
    std::mt19937 rng(0x307b50u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
    Totals t;
    for (unsigned n = 0; n < cases; ++n) {
        const auto c = author(rng, n);
        if (!compare(n, c, native, reference, t)) return 1;
    }
    if (!census_mode) check_refusals(author(rng, 2u), native);
    report(cases, t, owner::coverage().load(), unsigned(owner::branch_count), mode);
    return 0;
} catch (const std::exception &e) {
    std::fprintf(stderr, "%s\n", e.what());
    return 1;
}
