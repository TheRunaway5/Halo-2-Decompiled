// Validate native TU1.5 renderer exposure/bloom state allocation and init (1FB90)
// against its source body in source_renderer_tail_storage_tu15_generated.cpp.
#include "native_tu15_frame_misc_harness.hpp"
#include "rendering/renderer/native_tu15_renderer_bloom_state_init.hpp"

using namespace frame_misc_harness;
namespace owner = halo2::native_renderer_bloom_state_init_detail;

namespace {
constexpr std::uint32_t pool_base = 0x10010000u;
constexpr std::uint32_t scratch = 0x10020000u;

void crc_child(WorldState &s) {
    auto hash = entry_hash(s, 0x166a80u);
    hash = mix(hash, r(s.memory, s.gp[4] + 4u, 4));
    hash = mix(hash, r(s.memory, s.gp[0], 4));
    log_call(hash);
    w(s.memory, s.observe, 0x166a80u, scratch, 4, std::uint32_t(hash));
    std::mt19937_64 random(hash);
    s.gp[0] = std::uint32_t(random());
    s.gp[1] = std::uint32_t(random());
    s.gp[2] = std::uint32_t(random());
    s.flags.load(std::uint32_t(random()) & 0x8d5u);
    s.gp[4] += 8u; // ret 4
}
} // namespace

namespace original {
using namespace halo2::physics_world_runtime_detail;
static std::uint32_t selected(std::uint32_t p, SourcePhysicsContactImage) { return p; }
static void run_166a80(WorldState &s) { crc_child(s); }
#include "body.inc"
#include "reference.inc"
} // namespace original

namespace {
Case author(std::mt19937 &rng, unsigned n) {
    Case c;
    auto &m = c.memory;
    const auto pick = [&](std::uint32_t k) { return std::uint32_t(rng() % k); };
    const unsigned shape = n % 8u;
    const auto stack = 0x20010200u + pick(32u) * 4u;
    for (std::uint32_t at = stack - 0x40u; at < stack + 0x40u; at += 4u)
        m.put(at, std::uint32_t(rng()));
    m.put(stack, 0x12000u);

    const bool null_blk = (shape == 0u || shape == 1u);
    const std::uint32_t base = null_blk ? 0u : pool_base;
    const std::uint32_t off = null_blk ? 0u : (0x400u + pick(8u) * 0x40u);
    const std::uint32_t blk = base + off;
    const bool backward = (shape == 4u || shape == 5u);

    if (!null_blk) {
        const std::uint32_t lo = backward ? (blk - 0x400u) : blk;
        const std::uint32_t hi = blk + 0x400u;
        for (std::uint32_t at = lo; at < hi; at += 4u) m.put(at, std::uint32_t(rng()));
    }

    m.put(0x4f2950u, base);
    m.put(0x4f2954u, off);
    m.put(0x46a0d0u, 0x3f800000u);
    m.put(0x515ec0u, std::uint32_t(rng()));
    m.put(scratch, 0u);

    if (shape == 7u) {
        const std::uint32_t drops[]{0x4f2954u, 0x4f2950u, 0x46a0d0u};
        m.drop(drops[pick(3u)]);
    }

    random_abi(rng, c, stack);
    if (backward) c.abi.eflags |= 0x400u;
    else c.abi.eflags &= ~0x400u;
    return c;
}

bool native(WorldState &s) {
    return owner::bridge(s, [](auto &v) { original::native_frame_misc_reference_1fb90(v); }, crc_child);
}
void reference(WorldState &s) { original::run_1fb90(s); }
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_RENDERER_BLOOM_STATE_INIT");
    std::mt19937 rng(0x1fb90u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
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
