// Validate native TU1.5 sound definition extra-info lookup (21FEB0) against
// its source body in source_sound_properties_tu15_generated.cpp.
#include "audio/native_tu15_sound_def_extra_info.hpp"
#include "native_tu15_frame_misc_harness.hpp"

using namespace frame_misc_harness;
namespace owner = halo2::native_sound_def_extra_info_detail;

namespace original {
using namespace halo2::physics_world_runtime_detail;
static std::uint32_t sign_extend(std::uint32_t x, unsigned n) {
    if (n == 1) return std::uint32_t(std::int32_t(std::bit_cast<std::int8_t>(std::uint8_t(x))));
    if (n == 2) return std::uint32_t(std::int32_t(std::bit_cast<std::int16_t>(std::uint16_t(x))));
    throw std::runtime_error("Unverified sign-extension width");
}
#include "body.inc"
#include "reference.inc"
} // namespace original

namespace {
constexpr std::uint32_t def_base = 0x10010000u;
constexpr std::uint32_t gestalt_base = 0x10020000u;
constexpr std::uint32_t extras_data = 0x10040000u;

Case author(std::mt19937 &rng, unsigned n) {
    Case c;
    auto &m = c.memory;
    const auto pick = [&](std::uint32_t k) { return std::uint32_t(rng() % k); };
    const unsigned shape = n % 8u;
    const auto stack = 0x20010200u + pick(32u) * 4u;
    for (std::uint32_t at = stack - 0x20u; at < stack + 0x20u; at += 4u)
        m.put(at, std::uint32_t(rng()));
    m.put(stack, 0x18ff5cu);

    const std::uint32_t def = def_base + pick(16u) * 0x40u;
    std::uint8_t idx = (shape < 3u) ? 0xffu : static_cast<std::uint8_t>(pick(0xffu));
    m.put(def + 0xdu, idx, 1);
    m.put(0x52d664u, gestalt_base);
    m.put(gestalt_base + 0x34u, extras_data);

    if (shape == 7u) {
        const std::uint32_t drops[]{def + 0xdu, 0x52d664u, gestalt_base + 0x34u};
        m.drop(drops[pick(3u)]);
    }

    random_abi(rng, c, stack);
    c.abi.gp[0] = def;
    return c;
}

bool native(WorldState &s) {
    return owner::bridge(s, [](auto &v) { original::native_frame_misc_reference_21feb0(v); });
}
void reference(WorldState &s) { original::run_21feb0(s); }
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_SOUND_DEF_EXTRA_INFO");
    std::mt19937 rng(0x21feb0u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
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
