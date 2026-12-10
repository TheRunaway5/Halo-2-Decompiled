// Validate native TU1.5 shadow caster hierarchy extent walk (31F40) against
// its source body in source_shadow_frame. Covers null entry handles, single &
// multi-sibling chains, recursive children, max-radius and max-depth updates &
// ties (cf/zf), dual-NaN scalar SSE payloads, x87 sqrt/FSTP32 C1 tracking, and
// memory faults.
#include "native_tu15_frame_misc_harness.hpp"
#include "rendering/shadows/native_tu15_shadow_caster_extents.hpp"

using namespace frame_misc_harness;
namespace owner = halo2::native_shadow_caster_extents_detail;

namespace original {
using namespace halo2::physics_world_runtime_detail;
using halo2::physics_solver_detail::root;
static std::uint32_t selected(std::uint32_t p, SourcePhysicsContactImage) { return p; }
static std::uint32_t native_single_spill(long double x, std::uint16_t &status) {
#if (defined(__i386__) || defined(__x86_64__)) && !defined(_MSC_VER)
    float result;
    std::uint16_t actual;
    asm volatile("fldt %2\n\tfstps %0\n\tfnstsw %1"
                 : "=m"(result), "=m"(actual) : "m"(x) : "st");
    status = static_cast<std::uint16_t>((status & ~0x200u) | (actual & 0x200u));
    return std::bit_cast<std::uint32_t>(result);
#else
    (void)x;
    (void)status;
    throw std::runtime_error("Required TU1.5 FSTP32 backend unavailable");
#endif
}
#include "body.inc"
#include "reference.inc"
} // namespace original

namespace {
constexpr std::uint32_t headers_array_mem = 0x10200000u;
constexpr std::uint32_t headers_data_mem = 0x10210000u;
constexpr std::uint32_t objects_mem = 0x10220000u;
constexpr std::uint32_t params_mem = 0x10240000u; // origin +0, axis +0x10, max_r +0x20, max_d +0x24

Case author(std::mt19937 &rng, unsigned index) {
    Case c;
    auto &m = c.memory;
    const auto shape = index % 14u;
    const auto stack = 0x20030000u + std::uint32_t(rng() % 16u) * 4u;

    for (auto at = stack - 0x200u; at < stack + 0x40u; at += 4u) m.put(at, std::uint32_t(rng()));
    for (auto at = headers_array_mem; at < headers_array_mem + 0x50u; at += 4u) m.put(at, std::uint32_t(rng()));
    for (auto at = headers_data_mem; at < headers_data_mem + 0x0cu * 8u; at += 4u) m.put(at, std::uint32_t(rng()));
    for (auto at = objects_mem; at < objects_mem + 0x60u * 8u; at += 4u) m.put(at, std::uint32_t(rng()));
    for (auto at = params_mem; at < params_mem + 0x40u; at += 4u) m.put(at, std::uint32_t(rng()));

    m.put(0x4ecbd0u, headers_array_mem);
    m.put(headers_array_mem + 0x44u, headers_data_mem);

    const std::uint32_t origin = params_mem + 0x00u;
    const std::uint32_t axis = params_mem + 0x10u;
    const std::uint32_t max_r = params_mem + 0x20u;
    const std::uint32_t max_d = params_mem + 0x24u;

    m.put(origin + 0u, u(1.0f));
    m.put(origin + 4u, u(-2.0f));
    m.put(origin + 8u, u(0.5f));
    m.put(axis + 0u, u(0.57735026f));
    m.put(axis + 4u, u(0.57735026f));
    m.put(axis + 8u, u(0.57735026f));
    m.put(max_r, u(0.1f));
    m.put(max_d, u(0.1f));

    for (std::uint32_t k = 0; k < 6u; ++k) {
        const std::uint32_t obj = objects_mem + k * 0x60u;
        m.put(headers_data_mem + k * 0x0cu + 8u, obj);
        m.put(obj + 0x0cu, 0xffffffffu); // first_child
        m.put(obj + 0x10u, 0xffffffffu); // next_sibling
        m.put(obj + 0x30u, u(float(k) * 1.25f - 1.5f));
        m.put(obj + 0x34u, u(float(k) * -0.75f + 2.0f));
        m.put(obj + 0x38u, u(float(k) * 0.5f + 0.25f));
        m.put(obj + 0x3cu, u(0.5f + float(k) * 0.3f));
    }

    std::uint32_t root_handle = 0x12340000u; // slot 0
    if (shape == 0u) {
        root_handle = 0xffffffffu; // immediate null_entry_handle
    } else if (shape == 1u) {
        // Large initial bounds -> keep both max_radius and max_depth
        m.put(max_r, u(1000.0f));
        m.put(max_d, u(1000.0f));
    } else if (shape == 2u) {
        // Hierarchy: 0 -> child 1 -> sibling 2 -> child 3; 0 -> sibling 4 -> sibling 5
        m.put(objects_mem + 0u * 0x60u + 0x0cu, 0xaaaa0001u);
        m.put(objects_mem + 1u * 0x60u + 0x10u, 0xbbbb0002u);
        m.put(objects_mem + 2u * 0x60u + 0x0cu, 0xcccc0003u);
        m.put(objects_mem + 0u * 0x60u + 0x10u, 0xdddd0004u);
        m.put(objects_mem + 4u * 0x60u + 0x10u, 0xeeee0005u);
    } else if (shape == 3u) {
        // Exact tie on both max_radius and max_depth (zf=1, cf=0 -> keep both!)
        m.put(origin + 0u, u(0.0f));
        m.put(origin + 4u, u(0.0f));
        m.put(origin + 8u, u(0.0f));
        m.put(axis + 0u, u(1.0f));
        m.put(axis + 4u, u(0.0f));
        m.put(axis + 8u, u(0.0f));
        m.put(objects_mem + 0x30u, u(3.0f)); // axial = 3.0
        m.put(objects_mem + 0x34u, u(4.0f)); // perp = 4.0
        m.put(objects_mem + 0x38u, u(0.0f));
        m.put(objects_mem + 0x3cu, u(1.0f)); // radius = 1.0 -> total_r=5.0, total_d=4.0
        m.put(max_r, u(5.0f));
        m.put(max_d, u(4.0f));
    } else if (shape == 4u || shape == 5u) {
        // Dual-NaN payloads across axis, origin, center, and radius!
        if (shape == 4u) {
            // Distinct NaNs in dy vs dz with finite axis so dot_yz order propagates to proj!
            m.put(axis + 0u, u(1.0f));
            m.put(axis + 4u, u(1.0f));
            m.put(axis + 8u, u(1.0f));
            m.put(origin + 0u, u(0.0f));
            m.put(origin + 4u, 0x7fc00202u);
            m.put(origin + 8u, 0x7fc00203u);
            m.put(objects_mem + 0x30u, u(1.0f));
            m.put(objects_mem + 0x34u, 0x7fc00302u);
            m.put(objects_mem + 0x38u, 0x7fc00303u);
            m.put(objects_mem + 0x3cu, 0x7fc00401u);
            m.put(max_r, 0x7fc00501u);
            m.put(max_d, 0x7fc00502u);
        } else {
            // Distinct NaN in axis.z (0x7fc00103) vs dot (0x7fc00302 from dy) so proj_z order differs!
            m.put(axis + 0u, u(1.0f));
            m.put(axis + 4u, u(1.0f));
            m.put(axis + 8u, 0x7fc00103u);
            m.put(origin + 0u, u(0.0f));
            m.put(origin + 4u, u(0.0f));
            m.put(origin + 8u, u(0.0f));
            m.put(objects_mem + 0x30u, u(1.0f));
            m.put(objects_mem + 0x34u, 0x7fc00302u);
            m.put(objects_mem + 0x38u, u(0.0f));
            m.put(objects_mem + 0x3cu, u(1.0f));
            m.put(max_r, 0x7fc00501u);
            m.put(max_d, 0x7fc00502u);
        }
    } else {
        // Random finite floats and tree links (acyclic: child/sibling always > k)
        auto rf = [&]() { return u(float(int(rng() % 2001u) - 1000) * 0.05f); };
        for (unsigned i = 0; i < 3u; ++i) {
            m.put(origin + i * 4u, rf());
            m.put(axis + i * 4u, rf());
        }
        m.put(max_r, rf());
        m.put(max_d, rf());
        for (std::uint32_t k = 0; k < 5u; ++k) {
            const std::uint32_t obj = objects_mem + k * 0x60u;
            m.put(obj + 0x30u, rf());
            m.put(obj + 0x34u, rf());
            m.put(obj + 0x38u, rf());
            m.put(obj + 0x3cu, rf());
        }
        if (rng() % 2u) m.put(objects_mem + 0u * 0x60u + 0x0cu, 0x11110001u);
        if (rng() % 2u) m.put(objects_mem + 1u * 0x60u + 0x10u, 0x22220002u);
        if (rng() % 2u) m.put(objects_mem + 0u * 0x60u + 0x10u, 0x33330003u);
    }

    // Caller frame: [ret_addr, handle, origin, axis, max_r, max_d]
    m.put(stack + 0u, 0x22223333u);
    m.put(stack + 4u, root_handle);
    m.put(stack + 8u, origin);
    m.put(stack + 12u, axis);
    m.put(stack + 16u, max_r);
    m.put(stack + 20u, max_d);

    if (index % 19u == 0u) {
        const unsigned drop = (index / 19u) % 4u;
        if (drop == 0u) m.drop(0x4ecbd0u);
        else if (drop == 1u) m.drop(axis);
        else if (drop == 2u) m.drop(objects_mem + 0x30u);
        else m.drop(max_d);
    }

    random_abi(rng, c, stack);
    // Keep x87 stack depth <= 4 so nested recursion has headroom (just like live calls)
    if (c.abi.x87_depth > 4u) c.abi.x87_depth = 4u;
    return c;
}

bool native(WorldState &s);
void chain(WorldState &s) {
    if (!native(s)) original::run_31f40(s);
}
bool native(WorldState &s) {
    return owner::bridge(s,
        [](auto &v) { original::native_frame_misc_reference_31f40(v); },
        [](auto &v) { chain(v); });
}
void reference(WorldState &s) { original::run_31f40(s); }
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_SHADOW_CASTER_EXTENTS");
    std::mt19937 rng(0x31f40u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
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
