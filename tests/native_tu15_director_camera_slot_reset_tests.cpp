// Validate native TU1.5 director camera slot reset (158240).
#include "native_tu15_frame_misc_harness.hpp"
#include "platform/native_tu15_director_camera_slot_reset.hpp"

using namespace frame_misc_harness;
namespace owner = halo2::native_director_camera_slot_reset_detail;

namespace original {
using namespace halo2::physics_world_runtime_detail;
using frame_misc_harness::sign_extend;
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
    const auto stack = 0x20010400u + pick(32u) * 4u;
    const auto slot_index = pick(4u);
    const auto slot_base = 0x4f5520u + slot_index * 0x140u;

    for (std::uint32_t at = stack - 0x20u; at < stack + 0x20u; at += 4u)
        m.put(at, std::uint32_t(rng()));
    m.put(stack, 0x99887766u);

    const std::uint32_t gate = (shape < 3u) ? (1u + pick(10u)) : 0u;
    m.put(0x4f550cu, gate);
    m.put(0x46a0d0u, shape == 4u ? 0x3f800000u : (shape == 5u ? 0x7fc12345u : std::uint32_t(rng())));
    for (std::uint32_t off = 0; off < 0x140u; off += 4u)
        m.put(slot_base + off, std::uint32_t(rng()));

    if (shape == 6u) m.drop(0x4f550cu);
    else if (shape == 7u) m.drop(slot_base + 0x4cu);
    else if (shape == 8u) m.drop(0x46a0d0u);

    random_abi(rng, c, stack);
    c.abi.gp[0] = slot_index;
    return c;
}

bool native(WorldState &s) {
    return owner::bridge(s, [](auto &v) { original::native_frame_misc_reference_158240(v); });
}
void reference(WorldState &s) { original::run_158240(s); }
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_DIRECTOR_CAMERA_SLOT_RESET");
    std::mt19937 rng(0x158240u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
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
