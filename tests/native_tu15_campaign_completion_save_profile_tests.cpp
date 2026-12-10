// Validate native TU1.5 campaign completion profile saver (192AC1).
#include "native_tu15_frame_misc_harness.hpp"
#include "campaign/native_tu15_campaign_completion_save_profile.hpp"

using namespace frame_misc_harness;
namespace owner = halo2::native_campaign_completion_save_profile_detail;

namespace original {
using namespace halo2::physics_world_runtime_detail;
static void dispatch(WorldState &s, std::uint32_t target, std::uint32_t site, bool tail) {
    log_call(mix(mix(entry_hash(s, target), site), tail ? 1u : 0u));
    if (policy == 3u && target == 0x192931u) throw std::runtime_error("Child rejected");
    s.pop();
    if (target == 0x13b2e0u) {
        s.gp[0] = (s.gp[0] & ~0xffu) | ((policy == 0u) ? 0u : 1u);
    } else if (target == 0x192931u || target == 0x192b1du) {
        s.gp[4] += 12u;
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
    const unsigned shape = n % 9u;
    const auto stack = 0x20010800u + pick(32u) * 4u;
    constexpr std::uint32_t globals = 0x20020000u;
    constexpr std::uint32_t buf = 0x20022000u;
    const std::uint32_t slot = pick(2u);
    const std::uint32_t slot_addr = 0x55d770u + slot * 0xc74u;
    for (std::uint32_t at = stack - 0x40u; at < stack + 0x40u; at += 4u) m.put(at, std::uint32_t(rng()));
    m.put(stack, 0x192c00u);
    m.put(stack + 4u, slot);
    m.put(stack + 8u, buf);
    m.put(stack + 0xcu, 0x777u);
    m.put(0x4f3218u, globals);
    m.put(globals + 8u, shape == 1u ? 3u : 1u);
    for (std::uint32_t i = 0u; i < 0x100u; ++i) {
        const std::uint32_t v = std::uint32_t(rng());
        m.put(buf - 0x200u + i * 4u, v);
        m.put(buf + i * 4u, v);
        m.put(slot_addr + 0x18u - 0x200u + i * 4u, v);
        m.put(slot_addr + 0x18u + i * 4u, v);
    }
    m.put(slot_addr, shape == 2u ? 0x00u : 0x10u);
    if (shape == 4u || shape == 5u || shape == 6u) {
        m.put(buf + (shape == 5u ? 0u : 0x10u), m.get(slot_addr + 0x18u + (shape == 5u ? 0u : 0x10u)) ^ 0x12345678u);
    }
    if (shape == 7u) m.drop(slot_addr);
    if (shape == 8u) m.denied_write = slot_addr;
    random_abi(rng, c, stack);
    c.policy = (shape == 0u) ? 0u : (shape == 6u ? 3u : 1u);
    if (shape == 5u) c.abi.eflags |= 0x400u;
    else c.abi.eflags &= ~0x400u;
    return c;
}

bool native(WorldState &s) {
    return owner::bridge(s, [](auto &v) { original::native_frame_misc_reference_192ac1(v); },
        [](auto &v, std::uint32_t target, std::uint32_t site, bool tail) { original::dispatch(v, target, site, tail); });
}
void reference(WorldState &s) { original::run_192ac1(s); }
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_CAMPAIGN_COMPLETION_SAVE_PROFILE");
    std::mt19937 rng(0x192ac1u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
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
