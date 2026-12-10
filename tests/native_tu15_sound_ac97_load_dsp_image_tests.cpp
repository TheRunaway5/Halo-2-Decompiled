// Validate native TU1.5 AC97 GP DSP image loader (38F6F4).
#include "native_tu15_frame_misc_harness.hpp"
#include "audio/native_tu15_sound_ac97_load_dsp_image.hpp"

using namespace frame_misc_harness;
namespace owner = halo2::native_sound_ac97_load_dsp_image_detail;

namespace original {
using namespace halo2::physics_world_runtime_detail;
static constexpr std::uint32_t selected(std::uint32_t v, halo2::SourcePhysicsContactImage) { return v; }
static void dispatch(WorldState &s, std::uint32_t target, std::uint32_t site, bool) {
    log_call(mix(entry_hash(s, target), site));
    if (policy == 3u && target == 0x38de59u) throw std::runtime_error("Child rejected");
    s.pop();
    if (target == 0x387a32u) {
        s.gp[4] += 12u;
        s.gp[0] = (policy == 0u) ? 0u : 0x20021000u;
    } else if (target == 0x38dd0cu) {
        s.gp[4] += 4u;
        s.gp[0] = s.gp[1];
    } else if (target == 0x38dd54u) {
        s.gp[4] += 4u;
    } else if (target == 0x38de59u) {
        s.gp[4] += 12u;
    } else if (target == 0x38f544u) {
        const std::uint32_t idx = r(s.memory, s.gp[4], 4);
        const std::uint32_t ptr_out = r(s.memory, s.gp[4] + 4u, 4);
        const std::uint32_t len_out = r(s.memory, s.gp[4] + 8u, 4);
        s.gp[4] += 12u;
        w(s.memory, s.observe, 0x38f544u, ptr_out, 4, 0x580000u + idx * 0x100u);
        w(s.memory, s.observe, 0x38f544u, len_out, 4, 0x20u + idx * 4u);
    } else if (target == 0x38f5f3u) {
        s.gp[4] += 4u;
    }
}
#include "body.inc"
#include "reference.inc"
} // namespace original

namespace {
Case author(std::mt19937 &rng, unsigned n) {
    Case c;
    auto &m = c.memory;
    const auto pick = [&](std::uint32_t k) { return std::uint32_t(rng() % k); };
    const unsigned shape = n % 5u;
    const auto stack = 0x20010800u + pick(32u) * 4u;
    constexpr std::uint32_t mgr = 0x20020000u, img = 0x20021000u, ring = 0x20022000u;
    for (std::uint32_t at = stack - 0x140u; at < stack + 0x20u; at += 4u) m.put(at, std::uint32_t(rng()));
    m.put(stack, 0x38f900u);
    m.put(stack + 4u, 0x20023000u);
    for (std::uint32_t off = 0u; off < 0x10u; off += 4u) m.put(mgr + off, 0u);
    // Both non-null img and null-alloc img (if 0, map page 0+0x10 for the state read)
    m.put(img + 0x10u, ring);
    m.put(0x10u, ring);
    m.put(ring, 0x20024000u);
    m.put(0x391448u, 0x8000u + pick(0x10000u));
    if (shape == 2u) m.drop(0x391448u);
    if (shape == 3u) m.denied_write = mgr + 8u;
    random_abi(rng, c, stack);
    c.abi.gp[1] = mgr;
    c.policy = (shape == 0u) ? 0u : (shape == 4u ? 3u : 1u);
    return c;
}
bool native(WorldState &s) {
    return owner::bridge(s, [](auto &v) { original::native_frame_misc_reference_38f6f4(v); },
        [](auto &v, std::uint32_t target, std::uint32_t site) { original::dispatch(v, target, site, false); });
}
void reference(WorldState &s) { original::run_38f6f4(s); }
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_SOUND_AC97_LOAD_DSP_IMAGE");
    std::mt19937 rng(0x38f6f4u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
    Totals t;
    for (unsigned n = 0; n < cases; ++n) if (!compare(n, author(rng, n), native, reference, t)) return 1;
    if (!census_mode) check_refusals(author(rng, 1u), native);
    report(cases, t, owner::coverage().load(), unsigned(owner::branch_count), mode);
    return 0;
} catch (const std::exception &e) { std::fprintf(stderr, "%s\n", e.what()); return 1; }
