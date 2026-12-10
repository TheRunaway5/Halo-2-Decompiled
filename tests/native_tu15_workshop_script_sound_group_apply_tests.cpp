// Validate native TU1.5 workshop script sound group preloader (18D1D0).
#include "native_tu15_frame_misc_harness.hpp"
#include "campaign/scripting/native_tu15_workshop_script_sound_group_apply.hpp"

using namespace frame_misc_harness;
namespace owner = halo2::native_workshop_script_sound_group_apply_detail;

namespace original {
using namespace halo2::physics_world_runtime_detail;
using frame_misc_harness::sign_extend;
static void run_128a20(WorldState &s) {
    log_call(entry_hash(s, 0x128a20u));
    if (policy == 3u) throw std::runtime_error("Child rejected");
    s.pop();
}
#include "body.inc"
#include "reference.inc"
} // namespace original

namespace {
Case author(std::mt19937 &rng, unsigned n) {
    Case c;
    auto &m = c.memory;
    const auto pick = [&](std::uint32_t k) { return std::uint32_t(rng() % k); };
    const unsigned shape = n % 6u;
    const auto stack = 0x20010800u + pick(32u) * 4u;
    constexpr std::uint32_t tags = 0x20020000u, grp = 0x20021000u, arr = 0x20022000u;
    for (std::uint32_t at = stack - 0x40u; at < stack + 0x20u; at += 4u) m.put(at, std::uint32_t(rng()));
    m.put(stack, 0x18d300u);
    m.put(0x4f0414u, tags);
    m.put(tags + 2u * 16u + 8u, grp);
    const std::uint32_t cnt = (shape == 1u) ? 0u : (1u + pick(4u));
    m.put(grp + 0x1cu, cnt);
    m.put(grp + 0x20u, arr);
    for (std::uint32_t i = 0u; i < 4u; ++i) m.put(arr + i * 0x58u + 0x20u, 0x100u + i);
    if (shape == 5u) m.drop(arr);
    random_abi(rng, c, stack);
    c.abi.gp[0] = (shape == 0u) ? 0xffffffffu : 0x00010002u;
    c.policy = (shape == 4u) ? 3u : pick(3u);
    return c;
}

bool native(WorldState &s) {
    return owner::bridge(s, [](auto &v) { original::native_frame_misc_reference_18d1d0(v); },
        [](auto &v) { original::run_128a20(v); });
}
void reference(WorldState &s) { original::run_18d1d0(s); }
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_WORKSHOP_SCRIPT_SOUND_GROUP_APPLY");
    std::mt19937 rng(0x18d1d0u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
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
