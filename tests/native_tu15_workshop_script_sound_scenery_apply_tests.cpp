// Validate native TU1.5 workshop script sound preload trigger (128A20).
#include "native_tu15_frame_misc_harness.hpp"
#include "campaign/scripting/native_tu15_workshop_script_sound_scenery_apply.hpp"

using namespace frame_misc_harness;
namespace owner = halo2::native_workshop_script_sound_scenery_apply_detail;

namespace original {
using namespace halo2::physics_world_runtime_detail;
using frame_misc_harness::sign_extend;
static void dispatch(WorldState &s, std::uint32_t target, std::uint32_t site, bool) {
    log_call(mix(entry_hash(s, target), site));
    if (policy == 3u) throw std::runtime_error("Child rejected");
    s.pop();
    s.gp[4] += 12u;
}
#include "body.inc"
#include "reference.inc"
} // namespace original

namespace {
Case author(std::mt19937 &rng, unsigned n) {
    Case c;
    auto &m = c.memory;
    const auto pick = [&](std::uint32_t k) { return std::uint32_t(rng() % k); };
    const unsigned shape = n % 7u;
    const auto stack = 0x20010800u + pick(32u) * 4u;
    constexpr std::uint32_t tags = 0x20020000u, snd = 0x20021000u, gest = 0x20022000u;
    constexpr std::uint32_t prs = 0x20023000u, perms = 0x20024000u, chunks = 0x20025000u;
    for (std::uint32_t at = stack - 0x40u; at < stack + 0x20u; at += 4u) m.put(at, std::uint32_t(rng()));
    m.put(stack, 0x128b00u);
    m.put(0x4f0414u, tags);
    m.put(tags + 4u * 16u + 8u, snd);
    m.put(snd + 8u, 2u, 2);
    m.put(snd + 0xau, shape == 1u ? 0u : 1u, 1);
    m.put(0x52d664u, gest);
    m.put(gest + 0x24u, prs);
    m.put(gest + 0x2cu, perms);
    m.put(gest + 0x44u, chunks);
    m.put(prs + 2u * 12u + 8u, 3u, 2);
    m.put(prs + 2u * 12u + 0xau, shape == 2u ? 0u : 4u, 2);
    m.put(perms + 3u * 16u + 0xcu, 5u, 2);
    if (shape == 5u) m.drop(prs + 2u * 12u + 0xau);
    if (shape == 6u) m.drop(perms + 3u * 16u + 0xcu);
    random_abi(rng, c, stack);
    c.abi.gp[2] = (shape == 0u) ? 0xffffffffu : 0x00010004u;
    c.policy = (shape == 4u) ? 3u : pick(3u);
    return c;
}

bool native(WorldState &s) {
    return owner::bridge(s, [](auto &v) { original::native_frame_misc_reference_128a20(v); },
        [](auto &v, std::uint32_t target, std::uint32_t site) { original::dispatch(v, target, site, false); });
}
void reference(WorldState &s) { original::run_128a20(s); }
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_WORKSHOP_SCRIPT_SOUND_SCENERY_APPLY");
    std::mt19937 rng(0x128a20u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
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
