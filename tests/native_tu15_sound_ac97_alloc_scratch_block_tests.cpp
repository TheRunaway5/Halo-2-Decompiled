// Validate native TU1.5 AC97 scratch pool allocator (38A687).
#include "native_tu15_frame_misc_harness.hpp"
#include "audio/native_tu15_sound_ac97_alloc_scratch_block.hpp"

using namespace frame_misc_harness;
namespace owner = halo2::native_sound_ac97_alloc_scratch_block_detail;

namespace original {
using namespace halo2::physics_world_runtime_detail;
static constexpr std::uint32_t selected(std::uint32_t v, halo2::SourcePhysicsContactImage) { return v; }
static void dispatch(WorldState &s, std::uint32_t target, std::uint32_t site, bool) {
    log_call(mix(entry_hash(s, target), site));
    if (policy == 3u && target == 0x38a313u) throw std::runtime_error("Child rejected");
    s.pop();
    if (target == 0x38a313u) s.gp[4] += 12u;
    else if (target == 0x389900u) s.gp[4] += 4u;
}
#include "body.inc"
#include "reference.inc"
} // namespace original

namespace {
Case author(std::mt19937 &rng, unsigned n) {
    Case c;
    auto &m = c.memory;
    const auto pick = [&](std::uint32_t k) { return std::uint32_t(rng() % k); };
    const unsigned shape = n % 10u;
    const auto stack = 0x20010800u + pick(32u) * 4u;
    constexpr std::uint32_t pool = 0x20020000u, vtbl = 0x20020100u, ctr = 0x20020200u;
    constexpr std::uint32_t n0 = 0x20021000u, n1 = 0x20021100u, n2 = 0x20021200u;
    for (std::uint32_t at = stack - 0x40u; at < stack + 0x20u; at += 4u) m.put(at, std::uint32_t(rng()));
    m.put(stack, 0x38a800u);
    m.put(stack + 4u, shape == 1u ? 0x400u : (shape == 5u ? 0x20u : 0x60u));
    m.put(pool + 0u, vtbl);
    m.put(vtbl + 4u, 0x389900u);
    m.put(0x39134cu, ctr);
    m.put(ctr, std::uint32_t(rng()));
    // Circular list: head (pool+0x10) -> n0 -> n1 -> n2 -> head
    const std::uint32_t head = pool + 0x10u;
    if (shape == 2u) {
        m.put(head, head);
        m.put(pool + 0x18u, n0);
        m.put(n0 + 8u, 0x300u);
    } else {
        m.put(head, n0);
        m.put(n0 + 0u, n1); m.put(n0 + 8u, 0x120u); m.put(n0 + 0xcu, shape == 3u ? 0x706f6c73u : 0u);
        m.put(n1 + 0u, n2); m.put(n1 + 8u, shape == 5u ? 0x200u : 0x80u); m.put(n1 + 0xcu, shape == 3u ? 0x706f6c73u : 0u);
        m.put(n2 + 0u, head); m.put(n2 + 8u, 0x180u); m.put(n2 + 0xcu, (shape == 3u || shape == 6u) ? 0x706f6c73u : 0u);
        if (shape == 0u) m.put(pool + 0x18u, 0u);
        else if (shape == 1u) m.put(pool + 0x18u, n2);
        else if (shape == 4u) m.put(pool + 0x18u, n2); // n1 (0x80) chosen, no split, != n2
        else if (shape == 5u) { m.put(n0 + 8u, 0x100u); m.put(pool + 0x18u, n2); } // n0 (0x100) chosen, split (0x30+0x50<0x100), != n2
        else if (shape == 6u) { m.put(n0 + 0xcu, 0u); m.put(n1 + 0xcu, 0u); m.put(pool + 0x18u, n1); } // n1 chosen == largest -> recompute
        else m.put(pool + 0x18u, n2);
    }
    if (shape == 7u) m.drop(n0 + 0xcu);
    if (shape == 8u) m.denied_write = ctr;
    random_abi(rng, c, stack);
    c.abi.gp[1] = pool;
    c.policy = (shape == 9u) ? 3u : pick(3u);
    return c;
}
bool native(WorldState &s) {
    return owner::bridge(s, [](auto &v) { original::native_frame_misc_reference_38a687(v); },
        [](auto &v, std::uint32_t target, std::uint32_t site) { original::dispatch(v, target, site, false); });
}
void reference(WorldState &s) { original::run_38a687(s); }
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_SOUND_AC97_ALLOC_SCRATCH_BLOCK");
    std::mt19937 rng(0x38a687u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
    Totals t;
    for (unsigned n = 0; n < cases; ++n) if (!compare(n, author(rng, n), native, reference, t)) return 1;
    if (!census_mode) check_refusals(author(rng, 4u), native);
    report(cases, t, owner::coverage().load(), unsigned(owner::branch_count), mode);
    return 0;
} catch (const std::exception &e) { std::fprintf(stderr, "%s\n", e.what()); return 1; }
