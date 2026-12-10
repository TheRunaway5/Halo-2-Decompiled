// Validate native TU1.5 game options mode range check (13B320).
#include "native_tu15_frame_misc_harness.hpp"
#include "rendering/native_tu15_game_options_difficulty_in_range.hpp"

using namespace frame_misc_harness;
namespace owner = halo2::native_game_options_difficulty_in_range_detail;

namespace original {
using namespace halo2::physics_world_runtime_detail;
using frame_misc_harness::sign_extend;
#include "body.inc"
#include "reference.inc"
} // namespace original

namespace {
Case author(std::mt19937 &rng, unsigned n) {
    Case c;
    auto &m = c.memory;
    const auto pick = [&](std::uint32_t k) { return std::uint32_t(rng() % k); };
    const unsigned shape = n % 5u;
    const auto stack = 0x20010400u + pick(32u) * 4u;
    constexpr std::uint32_t opts = 0x20020000u;

    m.put(stack, 0x13b340u);
    m.put(0x4f3218u, opts);
    std::int8_t mode = 0;
    if (shape == 0u) mode = std::int8_t(pick(2u) == 0u ? -3 : 1);
    else if (shape == 1u) mode = std::int8_t(6 + pick(10u));
    else mode = std::int8_t(2 + pick(4u));
    m.put(opts + 0xcu, std::uint8_t(mode), 1);

    if (shape == 3u) m.drop(0x4f3218u);
    else if (shape == 4u) m.drop(opts);

    random_abi(rng, c, stack);
    return c;
}

bool native(WorldState &s) {
    return owner::bridge(s, [](auto &v) { original::native_frame_misc_reference_13b320(v); });
}
void reference(WorldState &s) { original::run_13b320(s); }
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_GAME_OPTIONS_DIFFICULTY_IN_RANGE");
    std::mt19937 rng(0x13b320u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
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
