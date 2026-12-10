// Validate native TU1.5 multiplayer player result ranking comparator (19DA10)
// against its source body in source_result_recording_support_tu15_generated.cpp.
#include "gameplay/multiplayer/native_tu15_player_result_compare.hpp"
#include "native_tu15_frame_misc_harness.hpp"

using namespace frame_misc_harness;
namespace owner = halo2::native_player_result_compare_detail;

namespace original {
using namespace halo2::physics_world_runtime_detail;
static std::uint32_t selected(std::uint32_t p, SourcePhysicsContactImage) { return p; }
#include "body.inc"
#include "reference.inc"
} // namespace original

namespace {
Case author(std::mt19937 &rng, unsigned n) {
    Case c;
    auto &m = c.memory;
    const auto pick = [&](std::uint32_t k) { return std::uint32_t(rng() % k); };
    const unsigned shape = n % 8u;
    const auto stack = 0x20010040u + pick(32u) * 4u;

    for (std::uint32_t at = stack - 0x20u; at < stack + 0x20u; at += 4u) m.put(at, std::uint32_t(rng()));
    const std::uint32_t lhs = pick(8u);
    const std::uint32_t rhs = pick(8u);
    for (std::uint32_t i = 0u; i < 8u; ++i) {
        const std::uint32_t base = 0x51e3d4u + i * 0xa4u;
        m.put(base + 0u, std::uint32_t(rng()) & 0xffu, 1);
        m.put(base + 2u, std::uint32_t(rng()) & 0xffffu, 2);
    }
    if (shape < 3u) {
        const std::uint8_t shared = static_cast<std::uint8_t>(int(pick(256u)) - 128);
        m.put(0x51e3d4u + lhs * 0xa4u, shared, 1);
        m.put(0x51e3d4u + rhs * 0xa4u, shared, 1);
    } else if (shape == 3u) {
        m.put(0x51e3d4u + lhs * 0xa4u, 0xfeu, 1); // negative signed rank
        m.put(0x51e3d4u + rhs * 0xa4u, 0x02u, 1);
    } else if (shape == 4u) {
        m.put(0x51e3d4u + lhs * 0xa4u, 0x05u, 1);
        m.put(0x51e3d4u + rhs * 0xa4u, 0x05u, 1);
        m.put(0x51e3d6u + lhs * 0xa4u, 0xfffeu, 2); // negative signed score
        m.put(0x51e3d6u + rhs * 0xa4u, 0x0002u, 2);
    } else if (shape == 7u) {
        m.drop(0x51e3d4u + lhs * 0xa4u);
    }

    m.put(stack + 0x0u, 0x19da00u + pick(0x100u));
    m.put(stack + 0x4u, lhs);
    m.put(stack + 0x8u, rhs);
    m.put(stack + 0xcu, std::uint32_t(rng()));
    random_abi(rng, c, stack);
    return c;
}

bool native(WorldState &s) {
    return owner::bridge(s, [](auto &v) { original::native_frame_misc_reference_19da10(v); });
}
void reference(WorldState &s) { original::run_19da10(s); }
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_PLAYER_RESULT_COMPARE");
    std::mt19937 rng(0x19da10u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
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
