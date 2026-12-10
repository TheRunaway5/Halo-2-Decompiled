// Validate native TU1.5 cache table age rebase on clock wrap (13FD10).
#include "native_tu15_frame_misc_harness.hpp"
#include "rendering/native_tu15_cache_table_rebase_ages.hpp"

using namespace frame_misc_harness;
namespace owner = halo2::native_cache_table_rebase_ages_detail;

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
    const unsigned shape = n % 7u;
    const auto stack = 0x20010400u + pick(32u) * 4u;
    constexpr std::uint32_t ctx = 0x20020000u;
    constexpr std::uint32_t tbl = 0x20021000u;
    constexpr std::uint32_t data = 0x20022000u;
    constexpr std::uint32_t bits = 0x20023000u;

    for (std::uint32_t at = stack - 0x20u; at < stack + 0x10u; at += 4u) m.put(at, std::uint32_t(rng()));
    m.put(stack, 0x13fd90u);

    m.put(ctx + 0x38u, 0x7fffffffu);
    m.put(ctx + 0x64u, tbl);
    m.put(tbl + 0x24u, 0x20u);
    m.put(tbl + 0x38u, (shape == 0u) ? 0u : 6u);
    m.put(tbl + 0x44u, data);
    m.put(tbl + 0x48u, bits);
    m.put(bits, (shape == 1u) ? 0u : 0x25u); // entries 0, 2, 5 active
    for (std::uint32_t i = 0; i < 6u; ++i) {
        const std::uint32_t age = (shape == 2u) ? 0x100u : ((i == 2u) ? (0x7fffffffu - 0x50u) : 0x1000u);
        m.put(data + i * 0x20u + 0x14u, age);
    }

    if (shape == 5u) m.drop(ctx);
    else if (shape == 6u) m.drop(data);

    random_abi(rng, c, stack);
    c.abi.gp[0] = ctx;
    return c;
}

bool native(WorldState &s) {
    return owner::bridge(s, [](auto &v) { original::native_frame_misc_reference_13fd10(v); });
}
void reference(WorldState &s) { original::run_13fd10(s); }
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_CACHE_TABLE_REBASE_AGES");
    std::mt19937 rng(0x13fd10u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
    Totals t;
    for (unsigned n = 0; n < cases; ++n) {
        if (!compare(n, author(rng, n), native, reference, t)) return 1;
    }
    if (!census_mode) check_refusals(author(rng, 3u), native);
    report(cases, t, owner::coverage().load(), unsigned(owner::branch_count), mode);
    return 0;
} catch (const std::exception &e) {
    std::fprintf(stderr, "%s\n", e.what());
    return 1;
}
