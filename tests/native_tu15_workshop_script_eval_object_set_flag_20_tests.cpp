// Validate native TU1.5 HS script builtin (2ABEA0).
#include "native_tu15_frame_misc_harness.hpp"
#include "campaign/scripting/native_tu15_workshop_script_eval_object_set_flag_20.hpp"

using namespace frame_misc_harness;
namespace owner = halo2::native_workshop_script_eval_object_set_flag_20_detail;

namespace original {
using namespace halo2::physics_world_runtime_detail;
using frame_misc_harness::sign_extend;
static void dispatch(WorldState &s, std::uint32_t target, std::uint32_t site, bool) {
    log_call(mix(entry_hash(s, target), site));
    if (policy == 3u && target == 0x211da0u) throw std::runtime_error("Child rejected");
    s.pop();
    if (target == 0x212010u) {
        s.gp[4] += 16u;
        s.gp[0] = (policy == 0u) ? 0u : 0x20025000u;
    }
}
static void run_be130(WorldState &s) {
    log_call(entry_hash(s, 0xbe130u));
    s.pop();
    s.gp[4] += 4u;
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
    constexpr std::uint32_t def = 0x20020000u, ev = 0x20025000u;
    for (std::uint32_t at = stack - 0x40u; at < stack + 0x20u; at += 4u) m.put(at, std::uint32_t(rng()));
    m.put(stack, 0x2abfa0u);
    m.put(stack + 4u, 3u);
    m.put(stack + 8u, 0x11u);
    m.put(stack + 0xcu, 0x22u);
    m.put(0x480c00u + 3u * 4u, def);
    m.put(def + 0xcu, 2u, 2);
    m.put(ev + 0u, std::uint32_t(rng()));
    m.put(ev + 4u, pick(2u), 1);
    if (shape == 4u) m.drop(ev);
    random_abi(rng, c, stack);
    c.policy = (shape == 0u) ? 0u : (shape == 3u ? 3u : 1u);
    return c;
}

bool native(WorldState &s) {
    return owner::bridge(s,
        [](auto &v) { original::native_frame_misc_reference_2abea0(v); },
        [](auto &v, std::uint32_t target, std::uint32_t site) { original::dispatch(v, target, site, false); },
        [](auto &v) { original::run_be130(v); });
}
void reference(WorldState &s) { original::run_2abea0(s); }
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_WORKSHOP_SCRIPT_EVAL_OBJECT_SET_FLAG_20");
    std::mt19937 rng(0x2abea0u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
    Totals t;
    for (unsigned n = 0; n < cases; ++n) {
        if (!compare(n, author(rng, n), native, reference, t)) return 1;
    }
    if (!census_mode) check_refusals(author(rng, 1u), native);
    report(cases, t, owner::coverage().load(), unsigned(owner::branch_count), mode);
    return 0;
} catch (const std::exception &e) {
    std::fprintf(stderr, "%s\n", e.what());
    return 1;
}
