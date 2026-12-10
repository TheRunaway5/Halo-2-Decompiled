// Validate native TU1.5 Havok body point impulse (324F80) against its source
// body in source_body_impulse_tu15_generated.cpp (and variant copies).
#include "physics/native_tu15_body_point_impulse.hpp"
#include "native_tu15_frame_misc_harness.hpp"

using namespace frame_misc_harness;
namespace owner = halo2::native_body_point_impulse_detail;

namespace original {
using namespace halo2::physics_world_runtime_detail;
static std::uint32_t selected(std::uint32_t p, SourcePhysicsContactImage) { return p; }
#include "body.inc"
#include "reference.inc"
} // namespace original

namespace {
constexpr std::uint32_t motion_base = 0x10000000u;
constexpr std::uint32_t impulse_base = 0x10010000u;
constexpr std::uint32_t point_base = 0x10020000u;

Case author(std::mt19937 &rng, unsigned n) {
    Case c;
    auto &m = c.memory;
    const auto pick = [&](std::uint32_t k) { return std::uint32_t(rng() % k); };
    const unsigned shape = n % 8u;
    const auto stack = 0x20010080u + pick(32u) * 4u;
    std::mt19937_64 fp_rng(rng());

    const auto rand_f = [&](bool special) {
        return special ? special_float(fp_rng)
                       : std::bit_cast<std::uint32_t>(float(int(pick(200u)) - 100) * 0.25f);
    };

    for (std::uint32_t at = stack - 0x60u; at < stack + 0x40u; at += 4u) m.put(at, std::uint32_t(rng()));
    m.put(motion_base + 0x2cu, rand_f(shape == 1u));
    const std::uint32_t vec_offs[]{0x40u, 0x50u, 0x70u, 0x80u, 0x90u, 0xa0u, 0xe0u};
    for (std::uint32_t off : vec_offs) {
        for (unsigned lane = 0u; lane < 4u; ++lane) {
            m.put(motion_base + off + lane * 4u, rand_f(shape == 1u || (shape == 2u && off == 0x40u)));
        }
    }
    for (unsigned lane = 0u; lane < 4u; ++lane) {
        m.put(impulse_base + lane * 4u, rand_f(shape == 1u || shape == 3u));
        m.put(point_base + lane * 4u, rand_f(shape == 1u || shape == 4u));
    }

    if (shape == 7u) {
        const std::uint32_t targets[]{motion_base + 0x2cu, impulse_base, point_base, motion_base + 0x40u,
                                      motion_base + 0x80u, motion_base + 0xe0u};
        m.drop(targets[pick(6u)]);
    }

    m.put(stack + 0x0u, 0x324f00u + pick(0x100u));
    m.put(stack + 0x4u, impulse_base);
    m.put(stack + 0x8u, point_base);
    random_abi(rng, c, stack);
    c.abi.gp[1] = motion_base; // ECX
    return c;
}

bool native(WorldState &s) {
    return owner::bridge(s, [](auto &v) { original::native_frame_misc_reference_324f80(v); });
}
void reference(WorldState &s) { original::run_324f80(s); }
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_BODY_POINT_IMPULSE");
    std::mt19937 rng(0x324f80u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
    Totals t;
    for (unsigned n = 0; n < cases; ++n) {
        if (!compare(n, author(rng, n), native, reference, t)) return 1;
    }
    if (!census_mode) check_refusals(author(rng, 0u), native);
    report(cases, t, owner::coverage().load(), unsigned(owner::branch_count), mode);
    return 0;
} catch (const std::exception &e) {
    std::fprintf(stderr, "%s\n", e.what());
    return 1;
}
