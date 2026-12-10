// Validate native TU1.5 cinematic shadow control table update (30E10) against
// its source body in source_cinematic_shadow_control_tu15_generated.cpp.
// Covers invalid object, empty/negative/full table, add/update/remove-last/
// remove-swap, and memory faults.
#include "campaign/native_tu15_cinematic_shadow_control.hpp"
#include "native_tu15_frame_misc_harness.hpp"

using namespace frame_misc_harness;
namespace owner = halo2::native_cinematic_shadow_control_detail;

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
    const unsigned shape = n % 12u;
    const auto stack = 0x20010000u + pick(64u) * 4u;

    for (std::uint32_t at = stack - 0x20u; at < stack + 0x20u; at += 4u) m.put(at, std::uint32_t(rng()));
    for (std::uint32_t i = 0u; i < 16u; ++i) {
        const std::uint32_t base = 0x4c6894u + i * 0xcu;
        m.put(base + 0u, 0x1000u + i);
        m.put(base + 4u, std::uint32_t(rng()));
        m.put(base + 8u, std::uint32_t(rng()));
    }
    m.put(0x4c6954u, 4u);

    std::uint32_t handle = 0x9999u;
    std::uint8_t enable = 1u;
    switch (shape) {
    case 0u: handle = 0xffffffffu; break;                    // invalid_object
    case 1u: enable = 0u; break;                             // not_found_disable
    case 2u: m.put(0x4c6954u, (n & 16u) ? 0x11u : 0x10u); break; // not_found_table_full (>= 16)
    case 3u: m.put(0x4c6954u, 0u); break;                    // empty table -> not_found_added
    case 4u: m.put(0x4c6954u, 0xffffffffu); enable = 1u; break; // negative count -> cmp -1, 16 (CF=0!) -> full!
    case 5u: m.put(0x4c6954u, 0xfu); break;                  // count == 15 -> not_found_added (boundary!)
    case 6u: handle = 0x1002u; enable = 1u; break;           // found_updated
    case 7u: handle = 0x1003u; enable = 0u; break;           // found_removed_last (idx 3 == new_count 3)
    case 8u: handle = 0x1001u; enable = 0u; break;           // found_removed_swapped (idx 1 < new_count 3)
    case 11u: {                                              // fault injection
        if (pick(2u)) m.drop(0x4c6954u);
        else m.drop(0x4c6894u);
        break;
    }
    default:
        m.put(0x4c6954u, 1u + pick(10u));
        handle = pick(2u) ? (0x1000u + pick(5u)) : 0x8888u;
        enable = static_cast<std::uint8_t>(pick(2u));
        break;
    }

    m.put(stack + 0u, 0x300000u + pick(0x100u));
    m.put(stack + 4u, std::uint32_t(rng()));
    random_abi(rng, c, stack);
    c.abi.gp[6] = handle;
    c.abi.gp[7] = std::uint32_t(rng());
    c.abi.gp[3] = (c.abi.gp[3] & 0xffffff00u) | enable;
    return c;
}

bool native(WorldState &s) {
    return owner::bridge(s, [](auto &v) { original::native_frame_misc_reference_30e10(v); });
}
void reference(WorldState &s) { original::run_30e10(s); }
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_CINEMATIC_SHADOW_CONTROL");
    std::mt19937 rng(0x30e10u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
    Totals t;
    for (unsigned n = 0; n < cases; ++n) {
        if (!compare(n, author(rng, n), native, reference, t)) return 1;
    }
    if (!census_mode) check_refusals(author(rng, 8u), native);
    report(cases, t, owner::coverage().load(), unsigned(owner::branch_count), mode);
    return 0;
} catch (const std::exception &e) {
    std::fprintf(stderr, "%s\n", e.what());
    return 1;
}
