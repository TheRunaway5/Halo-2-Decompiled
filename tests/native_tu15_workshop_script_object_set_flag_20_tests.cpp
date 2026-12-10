// Validate native TU1.5 workshop script object flag toggle (BE130).
#include "native_tu15_frame_misc_harness.hpp"
#include "campaign/scripting/native_tu15_workshop_script_object_set_flag_20.hpp"

using namespace frame_misc_harness;
namespace owner = halo2::native_workshop_script_object_set_flag_20_detail;

namespace original {
using namespace halo2::physics_world_runtime_detail;
static void dispatch(WorldState &s, std::uint32_t target, std::uint32_t site, bool) {
    log_call(mix(entry_hash(s, target), site));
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
    constexpr std::uint32_t tbl = 0x20020000u, data = 0x20021000u, obj = 0x20022000u;
    for (std::uint32_t at = stack - 0x40u; at < stack + 0x20u; at += 4u) m.put(at, std::uint32_t(rng()));
    m.put(stack, 0xbe200u);
    m.put(stack + 4u, shape == 1u ? 0u : 1u);
    m.put(0x4ecbd0u, tbl);
    m.put(tbl + 0x44u, data);
    m.put(data + 3u * 12u + 8u, obj);
    m.put(obj + 4u, std::uint32_t(rng()));
    if (shape == 4u) m.drop(obj + 4u);
    if (shape == 5u) m.denied_write = obj + 4u;
    random_abi(rng, c, stack);
    c.abi.gp[0] = (shape == 0u) ? 0xffffffffu : 0x00010003u;
    c.policy = (shape == 3u) ? 3u : pick(3u);
    return c;
}

bool native(WorldState &s) {
    return owner::bridge(s, [](auto &v) { original::native_frame_misc_reference_be130(v); },
        [](auto &v, std::uint32_t target, std::uint32_t site) { original::dispatch(v, target, site, false); });
}
void reference(WorldState &s) { original::run_be130(s); }
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_WORKSHOP_SCRIPT_OBJECT_SET_FLAG_20");
    std::mt19937 rng(0xbe130u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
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
