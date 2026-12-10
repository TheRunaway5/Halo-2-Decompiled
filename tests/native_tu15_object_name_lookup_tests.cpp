// Validate native TU1.5 object name lookup (BD790) against its source body in
// source_object_name_lookup_tu15_generated.cpp. Covers negative indices,
// out-of-range (>= 0x280), boundary 0x27F/0x280, valid lookups, and faults.
#include "gameplay/objects/native_tu15_object_name_lookup.hpp"
#include "native_tu15_frame_misc_harness.hpp"

using namespace frame_misc_harness;
namespace owner = halo2::native_object_name_lookup_detail;

namespace original {
using namespace halo2::physics_world_runtime_detail;
static std::uint32_t selected(std::uint32_t p, SourcePhysicsContactImage) { return p; }
#include "body.inc"
#include "reference.inc"
} // namespace original

namespace {
constexpr std::uint32_t table_base = 0x10000000u;

Case author(std::mt19937 &rng, unsigned n) {
    Case c;
    auto &m = c.memory;
    const auto pick = [&](std::uint32_t k) { return std::uint32_t(rng() % k); };
    const unsigned shape = n % 8u;
    const auto stack = 0x20010000u + pick(64u) * 4u;

    for (std::uint32_t at = stack - 0x20u; at < stack + 0x20u; at += 4u) m.put(at, std::uint32_t(rng()));
    m.put(0x4eaba0u, table_base);

    std::uint16_t idx = static_cast<std::uint16_t>(pick(0x280u));
    switch (shape) {
    case 0u: idx = 0xffffu; break;                    // -1 -> negative_index
    case 1u: idx = 0x8000u + pick(0x100u); break;     // negative -> negative_index
    case 2u: idx = 0x280u; break;                     // exact boundary -> out_of_range
    case 3u: idx = 0x281u + pick(0x100u); break;      // > 0x280 -> out_of_range
    case 4u: idx = 0x27fu; break;                     // max valid -> found
    case 5u: idx = 0x0u; break;                       // min valid -> found
    case 7u: {                                        // fault injection
        idx = static_cast<std::uint16_t>(pick(0x280u));
        if (pick(2u)) m.drop(0x4eaba0u);
        else m.drop(table_base + std::uint32_t(idx) * 4u);
        break;
    }
    default: break;
    }
    if (shape != 7u && idx < 0x280u) {
        m.put(table_base + std::uint32_t(idx) * 4u, std::uint32_t(rng()));
    }

    m.put(stack, 0xbd0000u + pick(0x100u));
    random_abi(rng, c, stack);
    c.abi.gp[0] = (std::uint32_t(rng()) & 0xffff0000u) | idx;
    return c;
}

bool native(WorldState &s) {
    return owner::bridge(s, [](auto &v) { original::native_frame_misc_reference_bd790(v); });
}
void reference(WorldState &s) { original::run_bd790(s); }
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_OBJECT_NAME_LOOKUP");
    std::mt19937 rng(0xbd790u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
    Totals t;
    for (unsigned n = 0; n < cases; ++n) {
        if (!compare(n, author(rng, n), native, reference, t)) return 1;
    }
    if (!census_mode) check_refusals(author(rng, 4u), native);
    report(cases, t, owner::coverage().load(), unsigned(owner::branch_count), mode);
    return 0;
} catch (const std::exception &e) {
    std::fprintf(stderr, "%s\n", e.what());
    return 1;
}
