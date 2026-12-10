// Validate native TU1.5 looping sound marked-chain pruner (2180F0).
#include "native_tu15_frame_misc_harness.hpp"
#include "gameplay/objects/native_tu15_looping_sound_prune_chain.hpp"

using namespace frame_misc_harness;
namespace owner = halo2::native_looping_sound_prune_chain_detail;

namespace {
constexpr std::uint32_t kScratch = 0x10050000u;

void dispatch_stub(WorldState &s, std::uint32_t target, std::uint32_t, bool) {
    const auto hash = entry_hash(s, target);
    log_call(hash);
    if (target == 0x16e8a0u) {
        // datum_delete(edx=table, eax=datum): preserves edx, ebx, ebp, edi; ret 0.
        const std::uint32_t acc = r(s.memory, kScratch, 4);
        w(s.memory, s.observe, 0x16e8a0u, kScratch, 4, acc ^ s.gp[0] ^ s.gp[2] ^ std::uint32_t(hash));
        std::mt19937_64 random(hash);
        s.gp[0] = std::uint32_t(random());
        s.gp[1] = std::uint32_t(random());
        s.flags.load(std::uint32_t(random()) & 0x8d5u);
        s.gp[4] += 4u;
        return;
    }
    throw std::runtime_error("unexpected dispatch target");
}
} // namespace

namespace original {
using namespace halo2::physics_world_runtime_detail;
using frame_misc_harness::sign_extend;
static std::uint32_t selected(std::uint32_t p, SourcePhysicsContactImage) { return p; }
static void dispatch(WorldState &s, std::uint32_t t, std::uint32_t p, bool tail) { dispatch_stub(s, t, p, tail); }
static void run_16e8a0(WorldState &s) { dispatch_stub(s, 0x16e8a0u, 0u, false); }
#include "body.inc"
#include "reference.inc"
} // namespace original

namespace {
Case author(std::mt19937 &rng, unsigned n) {
    Case c;
    auto &m = c.memory;
    const auto pick = [&](std::uint32_t k) { return std::uint32_t(rng() % k); };
    const unsigned shape = n % 7u;
    const auto stack = 0x20010400u + pick(32u) * 4u;
    for (std::uint32_t at = stack - 0x40u; at < stack + 0x20u; at += 4u)
        m.put(at, std::uint32_t(rng()));

    constexpr std::uint32_t cluster = 0x10010000u;
    constexpr std::uint32_t snd_table = 0x10012000u;
    constexpr std::uint32_t snd_entries = 0x10014000u;
    constexpr std::uint32_t obj_table = 0x10016000u;
    constexpr std::uint32_t obj_headers = 0x10018000u;
    constexpr std::uint32_t obj0 = 0x1001a100u;
    constexpr std::uint32_t obj1 = 0x1001b100u;
    constexpr std::uint32_t stride = 0x54u;

    m.put(stack, 0x21818cu);
    m.put(stack + 4u, cluster);
    m.put(0x505e70u, snd_table);
    m.put(snd_table + 0x44u, snd_entries);
    m.put(0x4ecbd0u, obj_table);
    m.put(obj_table + 0x44u, obj_headers);
    m.put(kScratch, 0u);

    // Map two objects at slots 3 and 5
    m.put(obj_headers + 3u * 12u + 8u, obj0);
    m.put(obj_headers + 5u * 12u + 8u, obj1);
    const std::int16_t off0 = (n & 1u) ? std::int16_t(0x100) : std::int16_t(-0x60);
    const std::int16_t off1 = std::int16_t(0x80);
    m.put(obj0 + 0x342u, std::uint16_t(off0), 2);
    m.put(obj1 + 0x342u, std::uint16_t(off1), 2);

    const std::uint32_t d0 = 0x11000000u | 0u;
    const std::uint32_t d1 = 0x22000000u | 1u;
    const std::uint32_t d2 = 0x33000000u | 2u;
    const std::uint32_t d3 = 0x44000000u | 3u;

    m.put(obj0 + std::uint32_t(std::int32_t(off0)) + 0x1cu, d2); // matches d2
    m.put(obj1 + std::uint32_t(std::int32_t(off1)) + 0x1cu, 0x99990001u); // mismatches d3

    m.put(cluster + 0x7d4u, 4u, 2);

    if (shape == 0u) {
        m.put(cluster + 0x7d0u, 0xffffffffu);
    } else {
        // Mixed chain covering kept_unmarked (d0), pruned_no_object (d1), pruned_cleared_object (d2), pruned_object_mismatch (d3)
        m.put(cluster + 0x7d0u, d0);
        // d0: unmarked
        m.put(snd_entries + 0 * stride + 0x4u, 0xffffffffu);
        m.put(snd_entries + 0 * stride + 0x48u, 0u, 1);
        m.put(snd_entries + 0 * stride + 0x50u, d1);
        // d1: marked, no owner object
        m.put(snd_entries + 1 * stride + 0x4u, 0xffffffffu);
        m.put(snd_entries + 1 * stride + 0x48u, 1u, 1);
        m.put(snd_entries + 1 * stride + 0x50u, d2);
        // d2: marked, owner obj0 matching datum
        m.put(snd_entries + 2 * stride + 0x4u, 0xaa000003u);
        m.put(snd_entries + 2 * stride + 0x48u, 1u, 1);
        m.put(snd_entries + 2 * stride + 0x50u, d3);
        // d3: marked, owner obj1 mismatching datum
        m.put(snd_entries + 3 * stride + 0x4u, 0xbb000005u);
        m.put(snd_entries + 3 * stride + 0x48u, 1u, 1);
        m.put(snd_entries + 3 * stride + 0x50u, 0xffffffffu);

        if (shape == 1u) {
            // Head itself is pruned
            m.put(snd_entries + 0 * stride + 0x48u, 1u, 1);
        } else if (shape == 2u) {
            // All unmarked
            m.put(snd_entries + 1 * stride + 0x48u, 0u, 1);
            m.put(snd_entries + 2 * stride + 0x48u, 0u, 1);
            m.put(snd_entries + 3 * stride + 0x48u, 0u, 1);
        } else if (shape == 6u) {
            const std::uint32_t drops[]{0x505e70u, snd_entries, obj_headers, obj0};
            m.drop(drops[pick(4u)]);
        }
    }

    random_abi(rng, c, stack);
    return c;
}

bool native(WorldState &s) {
    auto route = [](auto &v, std::uint32_t t, std::uint32_t p) { dispatch_stub(v, t, p, false); };
    return owner::bridge(s, [](auto &v) { original::native_frame_misc_reference_2180f0(v); }, route);
}
void reference(WorldState &s) { original::run_2180f0(s); }
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_LOOPING_SOUND_PRUNE_CHAIN");
    std::mt19937 rng(0x2180f0u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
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
