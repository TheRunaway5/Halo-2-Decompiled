// Validate native TU1.5 recorded animations map-reset helper (2035F0).
#include "native_tu15_frame_misc_harness.hpp"
#include "campaign/scripting/native_tu15_recorded_animations_reset_for_map.hpp"

using namespace frame_misc_harness;
namespace owner = halo2::native_recorded_animations_reset_for_map_detail;

namespace {
void clear_child(WorldState &s) {
    const auto hash = entry_hash(s, 0x16e600u);
    log_call(hash);
    w(s.memory, s.observe, 0x16e600u, s.gp[6] + 0x38u, 4, std::uint32_t(hash));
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
static void run_16e600(WorldState &s) { clear_child(s); }
#include "body.inc"
#include "reference.inc"
} // namespace original

namespace {
Case author(std::mt19937 &rng, unsigned n) {
    Case c;
    auto &m = c.memory;
    const auto pick = [&](std::uint32_t k) { return std::uint32_t(rng() % k); };
    const auto stack = 0x20010400u + pick(32u) * 4u;
    for (std::uint32_t at = stack - 0x20u; at < stack + 0x20u; at += 4u)
        m.put(at, std::uint32_t(rng()));
    m.put(stack, 0x203601u);

    constexpr std::uint32_t hdr = 0x10050000u;
    m.put(0x5021fcu, hdr);
    m.put(hdr + 0x29u, std::uint32_t(rng()) & 0xffu, 1);
    m.put(hdr + 0x38u, std::uint32_t(rng()));
    if (n % 5u == 4u) {
        m.drop((n & 1u) ? 0x5021fcu : hdr);
    }

    random_abi(rng, c, stack);
    return c;
}

bool native(WorldState &s) {
    return owner::bridge(s, [](auto &v) { original::native_frame_misc_reference_2035f0(v); }, clear_child);
}
void reference(WorldState &s) { original::run_2035f0(s); }
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_RECORDED_ANIMATIONS_RESET_FOR_MAP");
    std::mt19937 rng(0x2035f0u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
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
