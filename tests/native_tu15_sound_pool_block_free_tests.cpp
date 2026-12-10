// Validate native TU1.5 sound pool/slop tagged block free router (387A9A).
#include "native_tu15_frame_misc_harness.hpp"
#include "audio/native_tu15_sound_pool_block_free.hpp"

using namespace frame_misc_harness;
namespace owner = halo2::native_sound_pool_block_free_detail;

namespace {
constexpr std::uint32_t kScratch = 0x10050000u;

void dispatch_stub(WorldState &s, std::uint32_t target, std::uint32_t, bool) {
    const auto hash = entry_hash(s, target);
    log_call(hash);
    if (target != 0x3879b3u) throw std::runtime_error("unexpected dispatch target");
    const std::uint32_t hdr = r(s.memory, s.gp[4] + 4u, 4);
    w(s.memory, s.observe, 0x3879b3u, kScratch, 4, hdr ^ std::uint32_t(hash));
    std::mt19937_64 random(hash);
    s.gp[0] = std::uint32_t(random());
    s.gp[1] = std::uint32_t(random());
    s.gp[2] = std::uint32_t(random());
    s.flags.load(std::uint32_t(random()) & 0x8d5u);
    s.gp[4] += 8u;
}

void slab_child(WorldState &s) {
    const auto hash = entry_hash(s, 0x38a8a4u);
    log_call(hash);
    const std::uint32_t ptr = r(s.memory, s.gp[4] + 4u, 4);
    w(s.memory, s.observe, 0x38a8a4u, kScratch + 4u, 4, ptr ^ s.gp[1] ^ std::uint32_t(hash));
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
static void run_38a8a4(WorldState &s) { slab_child(s); }
#include "body.inc"
#include "reference.inc"
} // namespace original

namespace {
Case author(std::mt19937 &rng, unsigned n) {
    Case c;
    auto &m = c.memory;
    const auto pick = [&](std::uint32_t k) { return std::uint32_t(rng() % k); };
    const unsigned shape = n % 5u;
    const auto stack = 0x20010400u + pick(32u) * 4u;
    for (std::uint32_t at = stack - 0x20u; at < stack + 0x20u; at += 4u)
        m.put(at, std::uint32_t(rng()));

    constexpr std::uint32_t blk = 0x10020010u;
    m.put(stack, 0x387acbu);
    m.put(stack + 4u, blk);
    m.put(kScratch, 0u);
    m.put(kScratch + 4u, 0u);
    m.put(0x3911ecu, (shape == 2u) ? 0u : 0x10060000u);

    const std::uint32_t tags[]{0x6c6f6f70u, 0x706f6c73u, 0x706f6c73u, 0x12345678u, 0x706f6c73u};
    m.put(blk - 4u, tags[shape]);
    if (shape == 4u) m.drop((n & 1u) ? blk : 0x3911ecu);

    random_abi(rng, c, stack);
    return c;
}

bool native(WorldState &s) {
    auto route = [](auto &v, std::uint32_t t, std::uint32_t p) { dispatch_stub(v, t, p, false); };
    return owner::bridge(s, [](auto &v) { original::native_frame_misc_reference_387a9a(v); }, route, slab_child);
}
void reference(WorldState &s) { original::run_387a9a(s); }
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_SOUND_POOL_BLOCK_FREE");
    std::mt19937 rng(0x387a9au + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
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
