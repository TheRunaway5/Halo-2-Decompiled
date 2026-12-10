// Validate native TU1.5 level-handles co-op flag scanner (1A5960).
#include "native_tu15_frame_misc_harness.hpp"
#include "campaign/native_tu15_level_handles_scan_coop_flags.hpp"

using namespace frame_misc_harness;
namespace owner = halo2::native_level_handles_scan_coop_flags_detail;

namespace {
constexpr std::uint32_t kScratch = 0x10050000u;

void dispatch_stub(WorldState &s, std::uint32_t target, std::uint32_t site, bool tail) {
    if (tail) throw std::runtime_error("unexpected tail");
    const auto hash = entry_hash(s, target);
    log_call(hash);
    std::mt19937_64 random(hash);
    const auto clobber = [&](std::uint32_t pop_bytes, std::uint32_t ret_al) {
        s.gp[0] = (std::uint32_t(random()) & ~0xffu) | ret_al;
        s.gp[1] = std::uint32_t(random());
        s.gp[2] = std::uint32_t(random());
        s.flags.load(std::uint32_t(random()) & 0x8d5u);
        s.gp[4] += pop_bytes;
    };
    if (target == 0x90f50u && site == 0x1a5990u) {
        const std::uint32_t iter_h_ptr = s.gp[3];
        w(s.memory, s.observe, target, iter_h_ptr, 4, 2u); // 2 remaining entries
        clobber(8u, (policy == 2u) ? 0u : 1u);
        return;
    }
    if (target == 0x1a5770u && site == 0x1a59a6u) {
        if (policy == 4u) throw std::runtime_error("check entry fault");
        const std::uint32_t rem = r(s.memory, kScratch, 4);
        const std::uint32_t ret_al = (policy == 3u) ? 1u : ((rem == 1u) ? 0u : 1u);
        clobber(8u, ret_al);
        return;
    }
    if (target == 0x90fd0u && site == 0x1a59bau) {
        const std::uint32_t rem = r(s.memory, kScratch, 4);
        const std::uint32_t next_rem = (rem > 0u) ? (rem - 1u) : 0u;
        w(s.memory, s.observe, target, kScratch, 4, next_rem);
        clobber(8u, (next_rem > 0u) ? 1u : 0u);
        return;
    }
    throw std::runtime_error("unexpected dispatch");
}
} // namespace

namespace original {
using namespace halo2::physics_world_runtime_detail;
static constexpr std::uint32_t selected(std::uint32_t v, halo2::SourcePhysicsContactImage) { return v; }
static void dispatch(WorldState &s, std::uint32_t t, std::uint32_t p, bool tail) { dispatch_stub(s, t, p, tail); }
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
    constexpr std::uint32_t hdr = 0x20020000u;

    for (std::uint32_t at = stack - 0x240u; at < stack + 0x10u; at += 4u) m.put(at, std::uint32_t(rng()));
    m.put(stack, 0x1a59d0u);

    m.put(0x4ecc20u, hdr);
    m.put(hdr + 0x10u, (shape == 0u) ? 1u : 2u, 2);
    m.put(0x55d688u, 1u, 1);
    m.put(kScratch, 3u);

    if (shape == 5u) m.drop(hdr);
    else if (shape == 6u) m.drop(0x55d688u);

    random_abi(rng, c, stack);
    if (shape == 1u) c.policy = 2u;      // iter_empty
    else if (shape == 2u) c.policy = 3u; // scanned_none_flagged
    else if (shape == 4u) c.policy = 4u; // fault in 1a5770
    else c.policy = 0u;                  // scanned_flagged
    return c;
}

bool native(WorldState &s) {
    auto route = [](auto &v, std::uint32_t t, std::uint32_t p) { dispatch_stub(v, t, p, false); };
    return owner::bridge(s, [](auto &v) { original::native_frame_misc_reference_1a5960(v); }, route);
}
void reference(WorldState &s) { original::run_1a5960(s); }
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_LEVEL_HANDLES_SCAN_COOP_FLAGS");
    std::mt19937 rng(0x1a5960u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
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
