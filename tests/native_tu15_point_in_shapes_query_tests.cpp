// Validate native TU1.5 point-vs-physics-shapes deepest containment query (24F200).
#include "native_tu15_frame_misc_harness.hpp"
#include "gameplay/world/native_tu15_point_in_shapes_query.hpp"

using namespace frame_misc_harness;
namespace owner = halo2::native_point_in_shapes_query_detail;

namespace {
void capsule_stub(WorldState &s) {
    const auto hash = entry_hash(s, 0x24eee0u);
    log_call(hash);
    if (policy == 5u) throw std::runtime_error("capsule fault");
    const std::uint32_t out_plane = s.gp[7];
    const std::uint32_t out_depth = r(s.memory, s.gp[4] + 4u, 4);
    const bool hit = (policy == 2u || policy == 4u);
    if (hit) {
        w(s.memory, s.observe, 0x24eee0u, out_plane + 0u, 4, std::bit_cast<std::uint32_t>(1.0f));
        w(s.memory, s.observe, 0x24eee0u, out_plane + 4u, 4, std::bit_cast<std::uint32_t>(0.0f));
        w(s.memory, s.observe, 0x24eee0u, out_plane + 8u, 4, std::bit_cast<std::uint32_t>(0.0f));
        w(s.memory, s.observe, 0x24eee0u, out_plane + 12u, 4, std::bit_cast<std::uint32_t>(3.5f));
        w(s.memory, s.observe, 0x24eee0u, out_depth, 4, std::bit_cast<std::uint32_t>(policy == 2u ? 4.5f : 0.25f));
    }
    std::mt19937_64 random(hash);
    s.gp[0] = (std::uint32_t(random()) & ~0xffu) | (hit ? 1u : 0u);
    s.gp[1] = std::uint32_t(random());
    s.gp[2] = std::uint32_t(random());
    s.flags.load(std::uint32_t(random()) & 0x8d5u);
    s.gp[4] += 8u; // ret 4
}

void prism_stub(WorldState &s) {
    const auto hash = entry_hash(s, 0x24f090u);
    log_call(hash);
    if (policy == 6u) throw std::runtime_error("prism fault");
    const std::uint32_t out_depth = r(s.memory, s.gp[4] + 4u, 4);
    const std::uint32_t out_plane = r(s.memory, s.gp[4] + 8u, 4);
    const bool hit = (policy == 3u || policy == 4u);
    if (hit) {
        w(s.memory, s.observe, 0x24f090u, out_plane + 0u, 4, std::bit_cast<std::uint32_t>(0.0f));
        w(s.memory, s.observe, 0x24f090u, out_plane + 4u, 4, std::bit_cast<std::uint32_t>(1.0f));
        w(s.memory, s.observe, 0x24f090u, out_plane + 8u, 4, std::bit_cast<std::uint32_t>(0.0f));
        w(s.memory, s.observe, 0x24f090u, out_plane + 12u, 4, std::bit_cast<std::uint32_t>(5.0f));
        w(s.memory, s.observe, 0x24f090u, out_depth, 4, std::bit_cast<std::uint32_t>(6.0f));
    }
    std::mt19937_64 random(hash);
    s.gp[0] = (std::uint32_t(random()) & ~0xffu) | (hit ? 1u : 0u);
    s.gp[1] = std::uint32_t(random());
    s.gp[2] = std::uint32_t(random());
    s.flags.load(std::uint32_t(random()) & 0x8d5u);
    s.gp[4] += 12u; // ret 8
}
} // namespace

namespace original {
using namespace halo2::physics_world_runtime_detail;
using frame_misc_harness::sign_extend;
static std::uint32_t native_single_spill(long double x, std::uint16_t &status) {
    return halo2::native_tu15_x87::single_spill(x, status);
}
static void run_24eee0(WorldState &s) { capsule_stub(s); }
static void run_24f090(WorldState &s) { prism_stub(s); }
#include "body.inc"
#include "reference.inc"
} // namespace original

namespace {
Case author(std::mt19937 &rng, unsigned n) {
    Case c;
    auto &m = c.memory;
    const auto pick = [&](std::uint32_t k) { return std::uint32_t(rng() % k); };
    const unsigned shape = n % 12u;
    const auto stack = 0x20010400u + pick(32u) * 4u;
    constexpr std::uint32_t shapes = 0x20020000u;
    constexpr std::uint32_t pt = 0x20030000u;
    constexpr std::uint32_t out_hit = 0x20031000u;

    for (std::uint32_t at = stack - 0x80u; at < stack + 0x20u; at += 4u)
        m.put(at, std::uint32_t(rng()));
    m.put(stack, 0x1a67aau);
    m.put(stack + 4u, shapes);
    m.put(stack + 8u, pt);
    m.put(stack + 12u, out_hit);

    m.put(0x44aac8u, std::bit_cast<std::uint32_t>(0.0f));
    m.put(0x46a0e8u, std::bit_cast<std::uint32_t>(0.0f));
    m.put(0x46a0d0u, std::bit_cast<std::uint32_t>(1.0f));

    m.put(shapes + 0u, (shape == 0u) ? 0u : 2u, 2); // spheres
    m.put(shapes + 2u, (shape == 0u) ? 0u : 2u, 2); // capsules
    m.put(shapes + 4u, (shape == 0u) ? 0u : 2u, 2); // prisms

    // Populate 2 spheres, 2 capsules, 2 prisms headers
    for (unsigned i = 0; i < 2u; ++i) {
        const std::uint32_t s_at = shapes + 0x8u + i * 0x20u;
        m.put(s_at + 0u, std::uint32_t(rng()));
        m.put(s_at + 4u, std::uint32_t(rng()));
        m.put(s_at + 8u, std::uint32_t(rng()));
        m.put(s_at + 12u, std::uint32_t(rng()));
        m.put(s_at + 0x10u, std::bit_cast<std::uint32_t>(float(i) * 10.0f));
        m.put(s_at + 0x14u, std::bit_cast<std::uint32_t>(0.0f));
        m.put(s_at + 0x18u, std::bit_cast<std::uint32_t>(0.0f));
        m.put(s_at + 0x1cu, std::bit_cast<std::uint32_t>(2.0f));

        const std::uint32_t c_at = shapes + 0x2008u + i * 0x2cu;
        for (std::uint32_t k = 0; k < 0x10u; k += 4u) m.put(c_at + k, std::uint32_t(rng()));
        const std::uint32_t p_at = shapes + 0x4c08u + i * 0x6cu;
        for (std::uint32_t k = 0; k < 0x10u; k += 4u) m.put(p_at + k, std::uint32_t(rng()));
    }

    float px = 100.0f, py = 0.0f, pz = 0.0f;
    if (shape == 1u) { px = 0.5f; py = 0.25f; pz = -0.25f; } // hit_sphere_nonzero_dist
    else if (shape == 2u) { px = 0.0f; py = 0.0f; pz = 0.0f; } // hit_sphere_zero_dist
    else if (shape == 3u) { px = 100.0f; } // hit_capsule
    else if (shape == 4u) { px = 100.0f; } // hit_prism
    else if (shape == 5u) { px = 0.5f; } // all hit -> prism deepest!

    m.put(pt + 0u, std::bit_cast<std::uint32_t>(px));
    m.put(pt + 4u, std::bit_cast<std::uint32_t>(py));
    m.put(pt + 8u, std::bit_cast<std::uint32_t>(pz));
    for (std::uint32_t at = out_hit; at < out_hit + 0x34u; at += 4u) m.put(at, 0u);

    if (shape == 9u) m.drop(shapes);
    else if (shape == 10u) m.drop(pt);
    else if (shape == 11u) m.drop(out_hit);

    random_abi(rng, c, stack);
    if (shape == 3u) c.policy = 2u; // capsule wins
    else if (shape == 4u) c.policy = 3u; // prism wins
    else if (shape == 5u) c.policy = 4u; // all hit, prism wins
    else if (shape == 7u) c.policy = 5u; // capsule fault
    else if (shape == 8u) c.policy = 6u; // prism fault
    else c.policy = 0u;
    return c;
}

bool native(WorldState &s) {
    return owner::bridge(s,
        [](auto &v) { original::native_frame_misc_reference_24f200(v); },
        [](auto &v) { capsule_stub(v); },
        [](auto &v) { prism_stub(v); });
}
void reference(WorldState &s) { original::run_24f200(s); }
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_POINT_IN_SHAPES_QUERY");
    std::mt19937 rng(0x24f200u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
    Totals t;
    for (unsigned n = 0; n < cases; ++n) {
        if (!compare(n, author(rng, n), native, reference, t)) return 1;
    }
    if (!census_mode) check_refusals(author(rng, 1u), native);
    report(cases, t, owner::coverage().load(), unsigned(owner::branch_count), mode);
    return 0;
} catch (const std::exception &e) {
    std::fprintf(stderr, "%s\n", e.what());
    return 1;
}
