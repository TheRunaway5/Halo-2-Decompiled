// Validate native TU1.5 looping sound combined-routing mix-bin builder (2B9450)
// against its source body in source_loop_combined_routing_tu15_generated.cpp.
#include "audio/native_tu15_loop_combined_routing.hpp"
#include "native_tu15_frame_misc_harness.hpp"
#include <bit>

using namespace frame_misc_harness;
namespace owner = halo2::native_loop_combined_routing_detail;

namespace {
constexpr std::uint32_t in_base = 0x10010000u;
constexpr std::uint32_t sec_base = 0x10020000u;
constexpr std::uint32_t out_base = 0x10030000u;
constexpr std::uint32_t scratch = 0x10040000u;

std::uint32_t fbits(float v) { return std::bit_cast<std::uint32_t>(v); }

void norm_child(WorldState &s) {
    const auto hash = entry_hash(s, 0x12db00u);
    log_call(hash);
    w(s.memory, s.observe, 0x12db00u, scratch, 4, std::uint32_t(hash));
    std::mt19937_64 random(hash);
    const float t = float(random() % 1001u) / 1000.0f;
    s.xmm[0] = _mm_set_ss(t);
    s.gp[0] = std::uint32_t(random());
    s.gp[1] = std::uint32_t(random());
    s.gp[2] = std::uint32_t(random());
    s.flags.load(std::uint32_t(random()) & 0x8d5u);
    s.gp[4] += 16u; // ret 12
}
} // namespace

namespace original {
using namespace halo2::physics_world_runtime_detail;
static std::uint32_t selected(std::uint32_t p, SourcePhysicsContactImage) { return p; }
static void run_12db00(WorldState &s) { norm_child(s); }
#include "body.inc"
#include "reference.inc"
} // namespace original

namespace {
Case author(std::mt19937 &rng, unsigned n) {
    Case c;
    auto &m = c.memory;
    const auto pick = [&](std::uint32_t k) { return std::uint32_t(rng() % k); };
    const unsigned shape = n % 8u;
    const auto stack = 0x20010400u + pick(32u) * 4u;
    for (std::uint32_t at = stack - 0x80u; at < stack + 0x40u; at += 4u)
        m.put(at, std::uint32_t(rng()));
    m.put(stack + 0u, 0x2b9700u);
    m.put(scratch, 0u);
    m.put(0x46a53cu, fbits(10000.0f));

    for (std::uint32_t off = 0u; off < 0x50u; off += 4u) {
        m.put(out_base + off, 0u);
    }
    m.put(out_base + 0x40u, pick(2u));
    m.put(in_base + 0x00u, (n & 8u) ? 0x08u : 0x00u);
    m.put(in_base + 0x04u, fbits(-6.0f));
    m.put(in_base + 0x08u, fbits(-3.0f));
    m.put(in_base + 0x18u, fbits(-12.0f));
    m.put(in_base + 0x1cu, fbits(-18.0f));
    m.put(in_base + 0x20u, fbits(-24.0f));
    m.put(in_base + 0x24u, fbits(-30.0f));
    m.put(sec_base + 0x18u, fbits(-4.5f));

    std::uint32_t mode = 0u;
    switch (shape) {
    case 0:
    case 1: // mode_zero_single_extra_bin
        mode = 0u;
        break;
    case 2:
    case 3:
    case 4: // mode_one_dual_extra_bins
        mode = 1u;
        break;
    case 5:
    case 6: // mode_other_base_four_bins
        mode = 2u + pick(4u);
        break;
    default: // fault injection
        mode = 1u;
        {
            const std::uint32_t drops[]{in_base, out_base + 0x40u, 0x46a53cu, sec_base + 0x18u};
            m.drop(drops[pick(4u)]);
        }
        break;
    }

    m.put(stack + 4u, in_base);
    m.put(stack + 8u, 0u);
    m.put(stack + 12u, mode);
    m.put(stack + 16u, out_base);

    random_abi(rng, c, stack);
    c.abi.gp[1] = sec_base;
    return c;
}

bool native(WorldState &s) {
    return owner::bridge(s, [](auto &v) { original::native_frame_misc_reference_2b9450(v); }, norm_child);
}
void reference(WorldState &s) { original::run_2b9450(s); }
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_LOOP_COMBINED_ROUTING");
    std::mt19937 rng(0x2b9450u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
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
