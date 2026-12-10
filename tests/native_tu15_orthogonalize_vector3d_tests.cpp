// Validate native TU1.5 vector orthogonalization (31B30) against its source
// body in source_first_person_light_pose_tu15_generated.cpp. Covers normalized
// and unnormalized right vectors, exact epsilon boundary, NaN / special floats,
// tail dispatch to 30BD0, and memory faults.
#include "native_tu15_frame_misc_harness.hpp"
#include "rendering/effects/native_tu15_orthogonalize_vector3d.hpp"
#include <bit>

using namespace frame_misc_harness;
namespace owner = halo2::native_orthogonalize_vector3d_detail;

namespace {
constexpr std::uint32_t up_base = 0x10000000u;
constexpr std::uint32_t fwd_base = 0x10010000u;
constexpr std::uint32_t scratch = 0x10020000u;

void dispatch_child(WorldState &s, std::uint32_t target, std::uint32_t site, bool tail) {
    if (target != 0x30bd0u || site != 0x31c0bu || !tail) {
        throw std::runtime_error("Unexpected orthogonalize_vector3d dispatch");
    }
    auto hash = mix(entry_hash(s, target), site);
    const std::uint32_t ret_addr = r(s.memory, s.gp[4], 4);
    hash = mix(hash, ret_addr);
    hash = mix(hash, r(s.memory, s.gp[0] + 0u, 4));
    hash = mix(hash, r(s.memory, s.gp[0] + 4u, 4));
    hash = mix(hash, r(s.memory, s.gp[0] + 8u, 4));
    log_call(hash);
    w(s.memory, s.observe, site, scratch, 4, std::uint32_t(hash));

    std::mt19937_64 random(hash);
    s.gp[0] = std::uint32_t(random());
    s.gp[1] = std::uint32_t(random());
    s.gp[2] = std::uint32_t(random());
    s.flags.load(std::uint32_t(random()) & 0x8d5u);
    s.gp[4] += 4u;
}
} // namespace

namespace original {
using namespace halo2::physics_world_runtime_detail;
static std::uint32_t selected(std::uint32_t p, SourcePhysicsContactImage) { return p; }
static std::uint32_t native_single_spill(long double x, std::uint16_t &status) {
    return owner::x87_single_spill(x, status);
}
static void dispatch(WorldState &s, std::uint32_t target, std::uint32_t site, bool tail) {
    dispatch_child(s, target, site, tail);
}
#include "body.inc"
#include "reference.inc"
} // namespace original

namespace {
Case author(std::mt19937 &rng, unsigned n) {
    Case c;
    auto &m = c.memory;
    const auto pick = [&](std::uint32_t k) { return std::uint32_t(rng() % k); };
    const unsigned shape = n % 12u;
    const auto stack = 0x20010020u + pick(32u) * 4u;

    for (std::uint32_t at = up_base; at < up_base + 0x40u; at += 4u) m.put(at, std::uint32_t(rng()));
    for (std::uint32_t at = fwd_base; at < fwd_base + 0x40u; at += 4u) m.put(at, std::uint32_t(rng()));
    for (std::uint32_t at = stack - 0x40u; at < stack + 0x40u; at += 4u) m.put(at, std::uint32_t(rng()));
    m.put(scratch, 0u);

    const std::uint32_t up = up_base + 4u * pick(4u);
    const std::uint32_t fwd = fwd_base + 4u * pick(4u);

    m.put(0x46a0d0u, std::bit_cast<std::uint32_t>(1.0f));
    m.put(0x46a0ecu, std::bit_cast<std::uint32_t>(1.0e-4f));

    auto put_vec = [&](std::uint32_t base, std::uint32_t x, std::uint32_t y, std::uint32_t z) {
        m.put(base + 0u, x);
        m.put(base + 4u, y);
        m.put(base + 8u, z);
    };

    std::mt19937_64 wide(rng());
    switch (shape) {
    case 0u:
        put_vec(up, std::bit_cast<std::uint32_t>(0.0f), std::bit_cast<std::uint32_t>(0.0f), std::bit_cast<std::uint32_t>(1.0f));
        put_vec(fwd, std::bit_cast<std::uint32_t>(1.0f), std::bit_cast<std::uint32_t>(0.0f), std::bit_cast<std::uint32_t>(0.0f));
        break;
    case 1u: // nearly collinear -> unnormalized
        put_vec(up, std::bit_cast<std::uint32_t>(1.0f), std::bit_cast<std::uint32_t>(1.0e-6f), std::bit_cast<std::uint32_t>(0.0f));
        put_vec(fwd, std::bit_cast<std::uint32_t>(1.0f), std::bit_cast<std::uint32_t>(0.0f), std::bit_cast<std::uint32_t>(0.0f));
        break;
    case 2u: // exact zero cross -> unnormalized
        put_vec(up, std::bit_cast<std::uint32_t>(0.0f), std::bit_cast<std::uint32_t>(2.0f), std::bit_cast<std::uint32_t>(0.0f));
        put_vec(fwd, std::bit_cast<std::uint32_t>(0.0f), std::bit_cast<std::uint32_t>(2.0f), std::bit_cast<std::uint32_t>(0.0f));
        break;
    case 3u: // exact boundary |right| == eps -> normalized (ZF=1)
        put_vec(up, std::bit_cast<std::uint32_t>(0.0f), std::bit_cast<std::uint32_t>(0.0f), std::bit_cast<std::uint32_t>(1.0e-4f));
        put_vec(fwd, std::bit_cast<std::uint32_t>(1.0f), std::bit_cast<std::uint32_t>(0.0f), std::bit_cast<std::uint32_t>(0.0f));
        break;
    case 4u: // NaN inputs -> unordered compare & ordered_mul_ss payload preservation
        put_vec(up, 0x7fc00001u, std::bit_cast<std::uint32_t>(0.5f), std::bit_cast<std::uint32_t>(-0.3f));
        put_vec(fwd, std::bit_cast<std::uint32_t>(0.7f), 0x7fc00002u, std::bit_cast<std::uint32_t>(0.2f));
        break;
    case 5u: // special floats
        put_vec(up, special_float(wide), special_float(wide), special_float(wide));
        put_vec(fwd, special_float(wide), special_float(wide), special_float(wide));
        break;
    case 11u: { // fault injection
        put_vec(up, std::bit_cast<std::uint32_t>(0.2f), std::bit_cast<std::uint32_t>(0.8f), std::bit_cast<std::uint32_t>(0.5f));
        put_vec(fwd, std::bit_cast<std::uint32_t>(0.9f), std::bit_cast<std::uint32_t>(-0.1f), std::bit_cast<std::uint32_t>(0.4f));
        const std::uint32_t targets[]{up, fwd, 0x46a0ecu, 0x46a0d0u};
        m.drop(targets[pick(4u)]);
        break;
    }
    default: {
        auto rf = [&]() {
            const float x = static_cast<float>(static_cast<std::int32_t>(rng() & 0xffffu) - 32768) / 4096.0f;
            return std::bit_cast<std::uint32_t>(x);
        };
        put_vec(up, rf(), rf(), rf());
        put_vec(fwd, rf(), rf(), rf());
        break;
    }
    }

    m.put(stack, 0x310000u + pick(0x100u));
    random_abi(rng, c, stack);
    c.abi.gp[0] = up;
    c.abi.gp[1] = fwd;
    return c;
}

bool native(WorldState &s) {
    return owner::bridge(s, [](auto &v) { original::native_frame_misc_reference_31b30(v); }, dispatch_child);
}
void reference(WorldState &s) { original::run_31b30(s); }
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_ORTHOGONALIZE_VECTOR3D");
    std::mt19937 rng(0x31b30u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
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
