// Validate native TU1.5 model permutation index lookup (170080).
#include "native_tu15_frame_misc_harness.hpp"
#include "gameplay/objects/native_tu15_model_find_permutation_index.hpp"

using namespace frame_misc_harness;
namespace owner = halo2::native_model_find_permutation_index_detail;

namespace original {
using namespace halo2::physics_world_runtime_detail;
#include "body.inc"
#include "reference.inc"
} // namespace original

namespace {
Case author(std::mt19937 &rng, unsigned n) {
    Case c;
    auto &m = c.memory;
    const auto pick = [&](std::uint32_t k) { return std::uint32_t(rng() % k); };
    const unsigned shape = n % 9u;
    const auto stack = 0x20010400u + pick(32u) * 4u;
    for (std::uint32_t at = stack - 0x20u; at < stack + 0x20u; at += 4u)
        m.put(at, std::uint32_t(rng()));
    m.put(stack, 0x1700d1u);

    constexpr std::uint32_t tags = 0x10010000u;
    constexpr std::uint32_t model_def = 0x10020000u;
    constexpr std::uint32_t regions = 0x10030000u;
    constexpr std::uint32_t perms = 0x10040000u;
    const std::uint16_t slot = std::uint16_t(1u + pick(63u));
    const std::uint32_t model_datum = (std::uint32_t(rng()) << 16u) | slot;
    const std::uint32_t region_idx = pick(4u);
    const std::uint32_t target_name = 0x60000000u | (1u + pick(2047u));

    m.put(0x4f0414u, tags);
    m.put(tags + (std::uint32_t(slot) << 4u) + 8u, model_def);
    m.put(model_def + 0x74u, regions);

    const std::uint32_t reg_ptr = regions + (region_idx << 4u);
    const std::uint32_t count = (shape == 3u) ? ((n & 1u) ? 0u : 0xffffffffu) : (1u + pick(8u));
    m.put(reg_ptr + 0x8u, count);
    m.put(reg_ptr + 0xcu, perms);
    const std::uint32_t match_idx = (count > 0u && count <= 8u) ? pick(count) : 0u;
    for (std::uint32_t i = 0; i < 8u; ++i) {
        const std::uint32_t val = (shape == 4u && i == match_idx) ? target_name : (target_name ^ (0x200u + i));
        m.put(perms + i * 0x8u, val);
    }

    if (shape >= 6u) {
        const std::uint32_t drops[]{0x4f0414u, regions, perms};
        m.drop(drops[shape - 6u]);
    }

    random_abi(rng, c, stack);
    c.abi.gp[2] = (shape == 0u) ? 0xffffffffu : model_datum;
    c.abi.gp[1] = (shape == 1u) ? 0xffffffffu : region_idx;
    c.abi.gp[7] = (shape == 2u) ? 0u : target_name;
    return c;
}

bool native(WorldState &s) {
    return owner::bridge(s, [](auto &v) { original::native_frame_misc_reference_170080(v); });
}
void reference(WorldState &s) { original::run_170080(s); }
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_MODEL_FIND_PERMUTATION_INDEX");
    std::mt19937 rng(0x170080u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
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
