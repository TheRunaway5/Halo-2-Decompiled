// Validate native TU1.5 Havok MOPP oriented AABB query setup (30A020) against
// its source body in physics_live_support. Covers identity/rotated/random
// oriented boxes, special floats/NaNs (including dual-NaN payloads), x87
// integer-spill overflow status bits, stack alignment variants, cache/buffer
// aliasing, x87 depth limits, genuine 309940 dispatch, and memory faults.
#include "native_tu15_frame_misc_harness.hpp"
#include "physics/runtime/native_tu15_mopp_oriented_aabb_query.hpp"

using namespace frame_misc_harness;
namespace owner = halo2::native_mopp_oriented_aabb_query_detail;

namespace original {
using namespace halo2::physics_world_runtime_detail;
static void dispatch(WorldState &s, std::uint32_t target, std::uint32_t, bool) {
    if (target != 0x309940u)
        throw std::logic_error("unexpected dispatched target in 30A020 test");
    // 309940 is __thiscall with 2 stack args (vars_ptr, code_data): RET 8.
    const auto vars_ptr = r(s.memory, s.gp[4] + 4u, 4);
    const auto code_data = r(s.memory, s.gp[4] + 8u, 4);
    const auto cache = s.gp[1];
    // Read all staged traversal intervals and property words so any mutant
    // corrupting them is observable through memory/register state!
    std::uint32_t hash = cache ^ code_data ^ 0x9e3779b9u;
    for (std::uint32_t off = 0u; off < 0x38u; off += 4u)
        hash = (hash * 16777619u) ^ r(s.memory, vars_ptr + off, 4);
    for (std::uint32_t off = 0u; off < 0x34u; off += 4u)
        hash = (hash * 16777619u) ^ r(s.memory, cache + off, 4);
    w(s.memory, s.observe, 0x309940u, cache + 0x2cu, 4, hash);
    s.gp[0] = hash;
    s.gp[2] = hash ^ 0x55aa55aau;
    s.flags.logic(hash, 4);
    s.pop();
    s.gp[4] += 8u;
}
#include "body.inc"
#include "reference.inc"
} // namespace original

namespace {
constexpr std::uint32_t cache_base = 0x10100000u;
constexpr std::uint32_t code_base = 0x10110000u;
constexpr std::uint32_t transform_base = 0x10120000u;
constexpr std::uint32_t extents_base = 0x10130000u;
constexpr std::uint32_t key_array_base = 0x10140000u;

void put_vec4(Memory &m, std::uint32_t addr, std::uint32_t x, std::uint32_t y, std::uint32_t z, std::uint32_t w) {
    m.put(addr + 0x0u, x);
    m.put(addr + 0x4u, y);
    m.put(addr + 0x8u, z);
    m.put(addr + 0xcu, w);
}

void put_vec4f(Memory &m, std::uint32_t addr, float x, float y, float z, float w) {
    put_vec4(m, addr, u(x), u(y), u(z), u(w));
}

Case author(std::mt19937 &rng, unsigned index) {
    Case c;
    auto &m = c.memory;
    const auto shape = index % 16u;
    const auto stack = 0x20020000u + std::uint32_t(rng() % 16u) * 4u;

    for (auto at = stack - 0x100u; at < stack + 0x40u; at += 4u) m.put(at, std::uint32_t(rng()));
    for (auto at = cache_base; at < cache_base + 0x40u; at += 4u) m.put(at, std::uint32_t(rng()));
    for (auto at = code_base; at < code_base + 0x40u; at += 4u) m.put(at, std::uint32_t(rng()));

    // Global SIMD masks at 0x461950 (abs mask) and 0x461960 (sign-bit mask)
    put_vec4(m, 0x461950u, 0x7fffffffu, 0x7fffffffu, 0x7fffffffu, 0x7fffffffu);
    put_vec4(m, 0x461960u, 0x80000000u, 0x80000000u, 0x80000000u, 0x80000000u);

    std::uint32_t cache = cache_base;
    std::uint32_t code = code_base;
    std::uint32_t transform = transform_base;
    std::uint32_t extents = extents_base;
    std::uint32_t key_array = key_array_base;
    std::uint32_t tolerance = u(0.05f);

    // Default MOPP code origin & scale
    put_vec4f(m, code, -10.0f, -20.0f, -5.0f, 1024.0f);

    // Default rotated transform & half-extents
    const auto rf = [&]() { return float(int(rng() % 401u) - 200) * 0.025f; };
    put_vec4f(m, transform + 0x00u,  0.8660254f,  0.5f,        0.0f, 0.0f);
    put_vec4f(m, transform + 0x10u, -0.5f,        0.8660254f,  0.0f, 0.0f);
    put_vec4f(m, transform + 0x20u,  0.0f,        0.0f,        1.0f, 0.0f);
    put_vec4f(m, transform + 0x30u,  1.25f,      -3.5f,        2.75f, 1.0f);
    put_vec4f(m, extents, 0.75f, 1.5f, 2.25f, 0.0f);

    if (shape == 0u || shape == 1u) {
        // Random finite transforms and scales
        for (std::uint32_t k = 0; k < 4u; ++k)
            put_vec4f(m, transform + 16u * k, rf(), rf(), rf(), rf());
        put_vec4f(m, extents, rf(), rf(), rf(), rf());
        put_vec4f(m, code, rf() * 10.0f, rf() * 10.0f, rf() * 10.0f, 64.0f + float(rng() % 4096u));
        tolerance = u(rf() * 0.5f);
    } else if (shape == 2u || shape == 3u) {
        // Large coordinates that produce distinct upper 16-bit signed high halves (positive & negative)
        put_vec4f(m, code, 0.0f, 0.0f, 0.0f, 65536.0f);
        put_vec4f(m, transform + 0x30u, -12.3f, 45.7f, -89.1f, 0.0f);
        put_vec4f(m, extents, 3.5f, 6.25f, 9.75f, 0.0f);
        tolerance = u(0.25f);
    } else if (shape == 4u || shape == 5u) {
        // Special floats, NaNs, infinities, denormals (also exercises dual-NaN mulps/addps and x87 invalid op!)
        std::mt19937_64 fp_rng(rng());
        for (std::uint32_t k = 0; k < 16u; ++k)
            m.put(transform + 4u * k, special_float(fp_rng));
        for (std::uint32_t k = 0; k < 4u; ++k)
            m.put(extents + 4u * k, special_float(fp_rng));
        for (std::uint32_t k = 0; k < 4u; ++k)
            m.put(code + 4u * k, special_float(fp_rng));
        tolerance = special_float(fp_rng);
    } else if (shape == 6u) {
        // Distinct custom qNaN payloads on every input to test operand order in mulps/addps!
        put_vec4(m, extents, 0x7fc00101u, 0x7fc00102u, 0x7fc00103u, 0x7fc00104u);
        put_vec4(m, transform + 0x00u, 0x7fc00201u, 0x7fc00202u, 0x7fc00203u, 0x7fc00204u);
        put_vec4(m, transform + 0x10u, 0x7fc00301u, 0x7fc00302u, 0x7fc00303u, 0x7fc00304u);
        put_vec4(m, transform + 0x20u, 0x7fc00401u, 0x7fc00402u, 0x7fc00403u, 0x7fc00404u);
        put_vec4(m, transform + 0x30u, 0x7fc00501u, 0x7fc00502u, 0x7fc00503u, 0x7fc00504u);
        tolerance = 0x7fc00601u;
    } else if (shape == 7u) {
        // Non-standard abs/sign mask bits to ensure mask addresses aren't hardcoded or swapped
        put_vec4(m, 0x461950u, 0x7ffffeffu, 0x7fffdffeu, 0x7fffeffdu, 0x7fffffffu);
        put_vec4(m, 0x461960u, 0x80000001u, 0x80000002u, 0x80000004u, 0x80000008u);
    } else if (shape == 8u) {
        // Alias cache onto transform
        cache = transform;
    } else if (shape == 9u) {
        // Alias cache onto code (tests reloading [ecx+30] vs original edx!)
        cache = code;
    } else if (shape == 10u) {
        // Alias cache onto stack local frame
        const auto aligned = ((stack - 4u) & 0xfffffff0u) - 0x70u;
        cache = aligned + 0x10u;
    } else if (shape == 11u) {
        // Negative half-extents and negative tolerance with negative basis columns
        put_vec4f(m, transform + 0x00u, -1.0f, -0.5f,  0.25f, 0.0f);
        put_vec4f(m, transform + 0x10u,  0.5f, -1.0f, -0.25f, 0.0f);
        put_vec4f(m, transform + 0x20u, -0.25f, 0.25f, -1.0f, 0.0f);
        put_vec4f(m, extents, -2.0f, -3.0f, -4.0f, -1.0f);
        tolerance = u(-0.125f);
    } else if (shape == 12u) {
        // Non-empty initial x87 stack (depths 1..7, including depth 7 overflow fault!)
        c.abi.x87_depth = 1u + (rng() % 7u);
        for (unsigned k = 0; k < c.abi.x87_depth; ++k)
            c.abi.x87[k] = static_cast<long double>(k + 1u) * 0.25L;
    } else if (shape == 13u) {
        // Memory faults at arbitrary read/write points
        const auto pick = rng() % 5u;
        if (pick == 0u) m.drop(transform + 0x20u);
        else if (pick == 1u) m.drop(0x461950u);
        else if (pick == 2u) m.drop(code + 0x0cu);
        else if (pick == 3u) m.drop(cache + 0x20u);
        else m.drop(extents);
    } else if (shape == 14u) {
        // Very large scale -> integer_spill overflow (0x80000000) sets x87 IE flag in status!
        put_vec4f(m, code, -1e9f, 1e9f, -1e9f, 1e20f);
        put_vec4f(m, transform + 0x30u, 1e6f, -1e6f, 1e6f, 0.0f);
    } else {
        // Zero extents, zero tolerance, identity matrix, distinct per-axis origins
        put_vec4f(m, transform + 0x00u, 1.0f, 0.0f, 0.0f, 0.0f);
        put_vec4f(m, transform + 0x10u, 0.0f, 1.0f, 0.0f, 0.0f);
        put_vec4f(m, transform + 0x20u, 0.0f, 0.0f, 1.0f, 0.0f);
        put_vec4f(m, transform + 0x30u, 0.1f, 0.2f, 0.3f, 1.0f);
        put_vec4f(m, extents, 0.0f, 0.0f, 0.0f, 0.0f);
        put_vec4f(m, code, -1.0f, -2.0f, -3.0f, 256.0f);
        tolerance = 0u;
    }

    const auto saved_depth = c.abi.x87_depth;
    const auto saved_x87 = c.abi.x87;
    random_abi(rng, c, stack);
    if (saved_depth != 0u) {
        c.abi.x87_depth = saved_depth;
        c.abi.x87 = saved_x87;
    }
    c.abi.gp[1] = cache;
    m.put(stack + 0x00u, 0xdeadbeefu);
    m.put(stack + 0x04u, code);
    m.put(stack + 0x08u, transform);
    m.put(stack + 0x0cu, extents);
    m.put(stack + 0x10u, tolerance);
    m.put(stack + 0x14u, key_array);
    return c;
}

void reference(WorldState &s) { original::run_30a020(s); }
bool native(WorldState &s) {
    return owner::bridge(s,
                         [](auto &v) { original::native_frame_misc_reference_30a020(v); },
                         [](auto &v, std::uint32_t target, std::uint32_t site) {
                             original::dispatch(v, target, site, false);
                         });
}
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_MOPP_ORIENTED_AABB_QUERY");
    std::mt19937 rng(0x30a020u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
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
