// Validate native TU1.5 sound slab block coalescer (38A768).
#include "native_tu15_frame_misc_harness.hpp"
#include "audio/native_tu15_sound_slab_block_coalesce.hpp"

using namespace frame_misc_harness;
namespace owner = halo2::native_sound_slab_block_coalesce_detail;

namespace {
constexpr std::uint32_t kScratch = 0x10050000u;

void dispatch_stub(WorldState &s, std::uint32_t target, std::uint32_t, bool) {
    const auto hash = entry_hash(s, target);
    log_call(hash);
    if (target != 0x383d40u) throw std::runtime_error("unexpected dispatch target");
    const std::uint32_t blk = r(s.memory, s.gp[4] + 4u, 4);
    w(s.memory, s.observe, 0x383d40u, kScratch, 4, blk ^ std::uint32_t(hash));
    std::mt19937_64 random(hash);
    s.gp[0] = std::uint32_t(random());
    s.gp[1] = std::uint32_t(random());
    s.gp[2] = std::uint32_t(random());
    s.flags.load(std::uint32_t(random()) & 0x8d5u);
    s.gp[4] += 8u;
}
} // namespace

namespace original {
using namespace halo2::physics_world_runtime_detail;
static std::uint32_t selected(std::uint32_t p, SourcePhysicsContactImage) { return p; }
static void dispatch(WorldState &s, std::uint32_t t, std::uint32_t p, bool tail) { dispatch_stub(s, t, p, tail); }
#include "body.inc"
#include "reference.inc"
} // namespace original

namespace {
Case author(std::mt19937 &rng, unsigned n) {
    Case c;
    auto &m = c.memory;
    const auto pick = [&](std::uint32_t k) { return std::uint32_t(rng() % k); };
    const auto stack = 0x20010400u + pick(32u) * 4u;
    for (std::uint32_t at = stack - 0x20u; at < stack + 0x20u; at += 4u)
        m.put(at, std::uint32_t(rng()));

    constexpr std::uint32_t blk_a = 0x10020000u;
    constexpr std::uint32_t blk_b = 0x10021000u;
    m.put(stack, 0x38a780u);
    m.put(stack + 4u, blk_a);
    m.put(stack + 8u, blk_b);
    m.put(blk_a + 8u, 0x20u + (std::uint32_t(rng()) & 0xfffu));
    m.put(blk_b + 8u, 0x20u + (std::uint32_t(rng()) & 0xfffu));
    m.put(kScratch, 0u);
    if (n % 5u == 4u) m.drop((n & 1u) ? blk_a : blk_b);

    random_abi(rng, c, stack);
    return c;
}

bool native(WorldState &s) {
    auto route = [](auto &v, std::uint32_t t, std::uint32_t p) { dispatch_stub(v, t, p, false); };
    return owner::bridge(s, [](auto &v) { original::native_frame_misc_reference_38a768(v); }, route);
}
void reference(WorldState &s) { original::run_38a768(s); }
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_SOUND_SLAB_BLOCK_COALESCE");
    std::mt19937 rng(0x38a768u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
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
