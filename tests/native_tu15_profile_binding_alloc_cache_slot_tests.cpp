// Validate native TU1.5 profile cache slot allocator (65690).
#include "native_tu15_frame_misc_harness.hpp"
#include "input/native_tu15_profile_binding_alloc_cache_slot.hpp"

using namespace frame_misc_harness;
namespace owner = halo2::native_profile_binding_alloc_cache_slot_detail;

namespace {
void stub_14df40(WorldState &s) {
    const auto hash = entry_hash(s, 0x14df40u);
    log_call(hash);
    if (policy == 2u) throw std::runtime_error("xuid fault");
    const std::uint32_t out = s.gp[1];
    std::mt19937_64 random(hash);
    w(s.memory, s.observe, 0x14df40u, out, 4, std::uint32_t(random()));
    w(s.memory, s.observe, 0x14df40u, out + 4u, 4, std::uint32_t(random()));
    w(s.memory, s.observe, 0x14df40u, out + 8u, 4, 0xbad00000u);
    s.gp[0] = std::uint32_t(random());
    s.gp[1] = std::uint32_t(random());
    s.gp[2] = std::uint32_t(random());
    s.flags.load(std::uint32_t(random()) & 0x8d5u);
    s.gp[4] += 8u; // stdcall ret 4
}
} // namespace

namespace original {
using namespace halo2::physics_world_runtime_detail;
static constexpr std::uint32_t selected(std::uint32_t v, halo2::SourcePhysicsContactImage) { return v; }
static void run_14df40(WorldState &s) { stub_14df40(s); }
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
    constexpr std::uint32_t key = 0x20020000u;

    for (std::uint32_t at = stack - 0x40u; at < stack + 0x20u; at += 4u) m.put(at, std::uint32_t(rng()));
    m.put(stack, 0x192978u);
    m.put(stack + 4u, (shape == 1u || shape == 4u) ? 0u : key);

    for (std::uint32_t at = 0x4d9f00u; at < 0x4da560u; at += 4u) m.put(at, 0x11111111u);
    for (std::uint32_t i = 0u; i < 4u; ++i) {
        const std::uint32_t slot_addr = 0x4da128u + i * 0xd0u;
        m.put(slot_addr, (shape == 2u) ? 1u : ((i < 2u) ? 1u : 0u));
    }
    for (std::uint32_t i = 0u; i < 3u; ++i) m.put(key + i * 4u, std::uint32_t(rng()));
    if (shape == 6u) m.drop(0x4da128u);

    random_abi(rng, c, stack);
    c.policy = (shape == 4u) ? 2u : 0u;
    if (shape == 3u) c.abi.eflags |= 0x400u;
    else c.abi.eflags &= ~0x400u;
    return c;
}

bool native(WorldState &s) {
    return owner::bridge(s, [](auto &v) { original::native_frame_misc_reference_65690(v); },
        [](auto &v) { stub_14df40(v); });
}
void reference(WorldState &s) { original::run_65690(s); }
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_PROFILE_BINDING_ALLOC_CACHE_SLOT");
    std::mt19937 rng(0x65690u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
    Totals t;
    for (unsigned n = 0; n < cases; ++n) {
        if (!compare(n, author(rng, n), native, reference, t)) return 1;
    }
    if (!census_mode) check_refusals(author(rng, 0u), native);
    report(cases, t, owner::coverage().load(), unsigned(owner::branch_count), mode);
    return 0;
} catch (const std::exception &e) {
    std::fprintf(stderr, "%s\n", e.what());
    return 1;
}
