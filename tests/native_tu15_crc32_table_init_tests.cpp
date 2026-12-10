// Validate native TU1.5 CRC32 lookup table generator (166AE0) against
// its source bodies across 8 units.
#include "native_tu15_frame_misc_harness.hpp"
#include "rendering/renderer/native_tu15_crc32_table_init.hpp"

using namespace frame_misc_harness;
namespace owner = halo2::native_crc32_table_init_detail;

namespace original {
using namespace halo2::physics_world_runtime_detail;
static std::uint32_t selected(std::uint32_t p, SourcePhysicsContactImage) { return p; }
#include "body.inc"
#include "reference.inc"
} // namespace original

namespace {
constexpr std::uint32_t table_base = 0x10010000u;

Case author(std::mt19937 &rng, unsigned n) {
    Case c;
    auto &m = c.memory;
    const auto pick = [&](std::uint32_t k) { return std::uint32_t(rng() % k); };
    const unsigned shape = n % 8u;
    const auto stack = 0x20010200u + pick(32u) * 4u;
    for (std::uint32_t at = stack - 0x40u; at < stack + 0x40u; at += 4u)
        m.put(at, std::uint32_t(rng()));
    m.put(stack, 0x166a9bu);

    const std::uint32_t dst = table_base + pick(8u) * 0x400u;
    for (std::uint32_t i = 0u; i < 256u; ++i) m.put(dst + i * 4u, std::uint32_t(rng()));
    if (shape == 7u) {
        m.denied_write = dst + pick(256u) * 4u;
    }

    random_abi(rng, c, stack);
    c.abi.gp[2] = dst;
    return c;
}

bool native(WorldState &s) {
    return owner::bridge(s, [](auto &v) { original::native_frame_misc_reference_166ae0(v); });
}
void reference(WorldState &s) { original::run_166ae0(s); }
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_CRC32_TABLE_INIT");
    std::mt19937 rng(0x166ae0u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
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
