// Validate native TU1.5 departure machine slot lookup (19DC50).
#include "native_tu15_frame_misc_harness.hpp"
#include "gameplay/units/native_tu15_departure_machine_slot_find.hpp"

using namespace frame_misc_harness;
namespace owner = halo2::native_departure_machine_slot_find_detail;

namespace original {
using namespace halo2::physics_world_runtime_detail;
static constexpr std::uint32_t selected(std::uint32_t v, halo2::SourcePhysicsContactImage) { return v; }
#include "body.inc"
#include "reference.inc"
} // namespace original

namespace {
Case author(std::mt19937 &rng, unsigned n) {
    Case c;
    auto &m = c.memory;
    const auto pick = [&](std::uint32_t k) { return std::uint32_t(rng() % k); };
    const unsigned shape = n % 7u;
    const auto stack = 0x20010400u + pick(32u) * 4u;
    constexpr std::uint32_t table = 0x20020000u;
    constexpr std::uint32_t arg_id = 0x20030020u;

    for (std::uint32_t at = stack - 0x40u; at < stack + 0x20u; at += 4u) m.put(at, std::uint32_t(rng()));
    m.put(stack, 0x19dca0u);
    m.put(stack + 4u, arg_id);

    // Populate surrounding bytes in both directions so DF=0 and DF=1 are valid.
    for (std::uint32_t a = table + 0xdc00u; a < table + 0xdd20u; a += 2u) {
        m.put(a, std::uint32_t(rng() & 0xffffu), 2);
    }
    for (std::uint32_t a = arg_id - 0x10u; a < arg_id + 0x10u; a += 2u) {
        m.put(a, std::uint32_t(rng() & 0xffffu), 2);
    }

    const std::uint16_t w0 = std::uint16_t(rng());
    const std::uint16_t w1 = std::uint16_t(rng());
    const std::uint16_t w2 = std::uint16_t(rng());
    m.put(arg_id + 0u, w0, 2);
    m.put(arg_id + 2u, w1, 2);
    m.put(arg_id + 4u, w2, 2);

    const std::uint32_t match_slot = (shape == 0u) ? 16u : ((shape == 1u) ? 15u : pick(15u));
    for (std::uint32_t i = 0u; i < 16u; ++i) {
        const std::uint32_t base = table + 0xdc24u + i * 0xbu;
        const bool used = (i == match_slot) || ((rng() & 1u) != 0u);
        m.put(base + 6u, used ? 1u : 0u, 1);
        if (i == match_slot) {
            m.put(base + 0u, w0, 2);
            m.put(base + 2u, w1, 2);
            m.put(base + 4u, w2, 2);
        } else {
            m.put(base + 0u, std::uint32_t(w0 ^ 1u), 2);
        }
    }

    if (shape == 6u) m.drop(arg_id);

    random_abi(rng, c, stack);
    c.abi.gp[2] = table;
    if (shape == 4u) c.abi.eflags |= 0x400u; // DF=1
    else c.abi.eflags &= ~0x400u;
    return c;
}

bool native(WorldState &s) {
    return owner::bridge(s, [](auto &v) { original::native_frame_misc_reference_19dc50(v); });
}
void reference(WorldState &s) { original::run_19dc50(s); }
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_DEPARTURE_MACHINE_SLOT_FIND");
    std::mt19937 rng(0x19dc50u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
    Totals t;
    for (unsigned n = 0; n < cases; ++n) {
        if (!compare(n, author(rng, n), native, reference, t)) return 1;
    }
    if (!census_mode) check_refusals(author(rng, 2u), native);
    report(cases, t, owner::coverage().load(), unsigned(owner::branch_count), mode);
    return 0;
} catch (const std::exception &e) {
    std::fprintf(stderr, "%s\n", e.what());
    return 1;
}
