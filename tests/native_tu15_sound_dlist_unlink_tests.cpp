// Validate native TU1.5 sound intrusive doubly-linked list node unlink (383D40).
#include "native_tu15_frame_misc_harness.hpp"
#include "audio/native_tu15_sound_dlist_unlink.hpp"

using namespace frame_misc_harness;
namespace owner = halo2::native_sound_dlist_unlink_detail;

namespace original {
using namespace halo2::physics_world_runtime_detail;
using frame_misc_harness::sign_extend;
static std::uint32_t selected(std::uint32_t p, halo2::SourcePhysicsContactImage) { return p; }
#include "body.inc"
#include "reference.inc"
} // namespace original

namespace {
Case author(std::mt19937 &rng, unsigned n) {
    Case c;
    auto &m = c.memory;
    const auto pick = [&](std::uint32_t k) { return std::uint32_t(rng() % k); };
    const unsigned shape = n % 6u;
    const auto stack = 0x20010400u + pick(32u) * 4u;
    constexpr std::uint32_t node = 0x20020000u;
    constexpr std::uint32_t next = 0x20020100u;
    constexpr std::uint32_t prev = 0x20020200u;

    m.put(stack, 0x383d60u);
    m.put(stack + 4u, node);
    if (shape == 0u) {
        m.put(node + 0u, node);
        m.put(node + 4u, node);
    } else {
        m.put(node + 0u, next);
        m.put(node + 4u, prev);
        m.put(next + 0u, prev);
        m.put(next + 4u, node);
        m.put(prev + 0u, node);
        m.put(prev + 4u, next);
    }
    if (shape == 4u) m.drop(node);
    else if (shape == 5u) m.drop(prev);

    random_abi(rng, c, stack);
    return c;
}

bool native(WorldState &s) {
    return owner::bridge(s, [](auto &v) { original::native_frame_misc_reference_383d40(v); });
}
void reference(WorldState &s) { original::run_383d40(s); }
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_SOUND_DLIST_UNLINK");
    std::mt19937 rng(0x383d40u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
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
