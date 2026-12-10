// Validate native TU1.5 departure machine slot allocator (19DBF0).
#include "native_tu15_frame_misc_harness.hpp"
#include "gameplay/units/native_tu15_departure_machine_slot_allocate.hpp"

using namespace frame_misc_harness;
namespace owner = halo2::native_departure_machine_slot_allocate_detail;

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
    const unsigned shape = n % 6u;
    const auto stack = 0x20010400u + pick(32u) * 4u;
    constexpr std::uint32_t table = 0x20020000u;
    constexpr std::uint32_t src_id = 0x20030000u;

    for (std::uint32_t at = stack - 0x40u; at < stack + 0x10u; at += 4u) m.put(at, std::uint32_t(rng()));
    m.put(stack, 0x19dc60u);

    const std::uint32_t free_slot = (shape == 0u) ? 16u : ((shape == 1u) ? 0u : ((shape == 2u) ? 15u : pick(16u)));
    for (std::uint32_t i = 0u; i < 16u; ++i) {
        const std::uint32_t base = table + 0xdc24u + i * 0xbu;
        for (std::uint32_t k = 0u; k < 0xbu; ++k) m.put(base + k, std::uint32_t(rng() & 0xffu), 1);
        m.put(base + 6u, (i == free_slot) ? 0u : 1u, 1);
    }
    m.put(src_id, std::uint32_t(rng()));
    m.put(src_id + 4u, std::uint32_t(rng() & 0xffffu), 2);

    if (shape == 5u) m.drop(src_id);

    random_abi(rng, c, stack);
    c.abi.gp[2] = table;
    c.abi.gp[7] = src_id;
    return c;
}

bool native(WorldState &s) {
    return owner::bridge(s, [](auto &v) { original::native_frame_misc_reference_19dbf0(v); });
}
void reference(WorldState &s) { original::run_19dbf0(s); }
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_DEPARTURE_MACHINE_SLOT_ALLOCATE");
    std::mt19937 rng(0x19dbf0u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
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
