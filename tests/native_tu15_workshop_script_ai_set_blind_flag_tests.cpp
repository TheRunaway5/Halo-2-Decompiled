// Validate native TU1.5 workshop script AI blind flag toggle (27F760).
#include "native_tu15_frame_misc_harness.hpp"
#include "campaign/scripting/native_tu15_workshop_script_ai_set_blind_flag.hpp"

using namespace frame_misc_harness;
namespace owner = halo2::native_workshop_script_ai_set_blind_flag_detail;

namespace original {
using namespace halo2::physics_world_runtime_detail;
static void run_27ca60(WorldState &s) {
    log_call(entry_hash(s, 0x27ca60u));
    if (policy == 3u) throw std::runtime_error("Child rejected");
    s.pop();
    const auto iter = s.gp[1];
    if (policy == 0u) {
        w(s.memory, s.observe, 0x27ca80u, iter + 0x14u, 4, 0xffffffffu);
        w(s.memory, s.observe, 0x27ca87u, iter + 0x1cu, 4, 1u);
    } else {
        w(s.memory, s.observe, 0x27ca6fu, iter + 0x14u, 4, 0u);
        w(s.memory, s.observe, 0x27ca87u, iter + 0x1cu, 4, 0xffffffffu);
        w(s.memory, s.observe, 0x20d08eu, iter + 8u, 4, 2u);
    }
}
static void run_20d0d0(WorldState &s) {
    log_call(entry_hash(s, 0x20d0d0u));
    s.pop();
    const auto iter = s.gp[1];
    const auto rem = r(s.memory, iter + 8u, 4);
    if (rem == 0u) {
        s.gp[0] = 0u;
    } else {
        w(s.memory, s.observe, 0x20d164u, iter + 8u, 4, rem - 1u);
        s.gp[0] = 0x20023000u + (rem - 1u) * 0x98u;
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
    const unsigned shape = n % 7u;
    const auto stack = 0x20010800u + pick(32u) * 4u;
    constexpr std::uint32_t ag = 0x20020000u, stbl = 0x20022000u, sdata = 0x20023000u;
    for (std::uint32_t at = stack - 0x60u; at < stack + 0x20u; at += 4u) m.put(at, std::uint32_t(rng()));
    m.put(stack, 0x27f800u);
    m.put(stack + 4u, (shape & 1u) ? 1u : 0u);
    m.put(0x5020a8u, ag);
    m.put(ag + 1u, shape == 0u ? 0u : 1u, 1);
    m.put(0x52be7cu, stbl);
    m.put(stbl + 0x44u, sdata);
    for (std::uint32_t i = 0u; i < 3u; ++i) m.put(sdata + i * 0x98u + 3u, std::uint32_t(rng()) & 0xffu, 1);
    if (shape == 6u) m.denied_write = sdata + 0x98u + 3u;
    random_abi(rng, c, stack);
    c.abi.gp[0] = (shape == 1u) ? 0xffffffffu : 0x00010001u;
    c.policy = (shape == 2u) ? 0u : (shape == 5u ? 3u : 1u);
    return c;
}

bool native(WorldState &s) {
    return owner::bridge(s,
        [](auto &v) { original::native_frame_misc_reference_27f760(v); },
        [](auto &v) { original::run_27ca60(v); },
        [](auto &v) { original::run_20d0d0(v); });
}
void reference(WorldState &s) { original::run_27f760(s); }
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_WORKSHOP_SCRIPT_AI_SET_BLIND_FLAG");
    std::mt19937 rng(0x27f760u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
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
