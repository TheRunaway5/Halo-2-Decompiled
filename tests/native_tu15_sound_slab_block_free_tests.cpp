// Validate native TU1.5 sound slab allocator block free & coalesce (38A8A4).
#include "native_tu15_frame_misc_harness.hpp"
#include "audio/native_tu15_sound_slab_block_free.hpp"

using namespace frame_misc_harness;
namespace owner = halo2::native_sound_slab_block_free_detail;

namespace {
constexpr std::uint32_t kReleaseFn = 0x390450u;
constexpr std::uint32_t kScratch = 0x10050000u;

void coalesce_child(WorldState &s) {
    const auto hash = entry_hash(s, 0x38a768u);
    log_call(hash);
    const std::uint32_t first = r(s.memory, s.gp[4] + 4u, 4);
    const std::uint32_t second = r(s.memory, s.gp[4] + 8u, 4);
    const std::uint32_t sz1 = r(s.memory, first + 8u, 4);
    const std::uint32_t sz2 = r(s.memory, second + 8u, 4);
    const std::uint32_t next2 = r(s.memory, second + 0u, 4);
    w(s.memory, s.observe, 0x38a768u, first + 8u, 4, sz1 + sz2);
    w(s.memory, s.observe, 0x38a769u, first + 0u, 4, next2);
    w(s.memory, s.observe, 0x38a76au, next2 + 4u, 4, first);
    std::mt19937_64 random(hash);
    s.gp[0] = first;
    s.gp[1] = std::uint32_t(random());
    s.gp[2] = std::uint32_t(random());
    s.flags.load(std::uint32_t(random()) & 0x8d5u);
    s.gp[4] += 12u; // stdcall RET 8
}

void dispatch_stub(WorldState &s, std::uint32_t target, std::uint32_t, bool) {
    const auto hash = entry_hash(s, target);
    log_call(hash);
    std::mt19937_64 random(hash);
    if (target == 0x383d70u || target == 0x383d92u) {
        w(s.memory, s.observe, target, kScratch, 4, s.gp[1] ^ std::uint32_t(hash));
        s.gp[0] = std::uint32_t(random());
        s.gp[1] = std::uint32_t(random());
        s.gp[2] = std::uint32_t(random());
        s.flags.load(std::uint32_t(random()) & 0x8d5u);
        s.gp[4] += 4u;
        return;
    }
    if (target == kReleaseFn) {
        const std::uint32_t alloc = r(s.memory, s.gp[4] + 4u, 4);
        w(s.memory, s.observe, target, kScratch + 4u, 4, alloc ^ std::uint32_t(hash));
        s.gp[0] = std::uint32_t(random());
        s.gp[1] = std::uint32_t(random());
        s.gp[2] = std::uint32_t(random());
        s.flags.load(std::uint32_t(random()) & 0x8d5u);
        s.gp[4] += 8u; // stdcall RET 4
        return;
    }
    throw std::runtime_error("unexpected dispatch target");
}
} // namespace

namespace original {
using namespace halo2::physics_world_runtime_detail;
static std::uint32_t selected(std::uint32_t p, SourcePhysicsContactImage) { return p; }
static void run_38a768(WorldState &s) { coalesce_child(s); }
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
    const auto stack = 0x20010400u + pick(32u) * 4u;
    for (std::uint32_t at = stack - 0x60u; at < stack + 0x20u; at += 4u)
        m.put(at, std::uint32_t(rng()));
    m.put(stack, 0x38a93au);

    constexpr std::uint32_t alloc = 0x10020000u;
    constexpr std::uint32_t vtbl = 0x10021000u;
    constexpr std::uint32_t counter = 0x10022000u;
    constexpr std::uint32_t hint_blk = 0x10023000u;
    constexpr std::uint32_t sentinel = alloc + 0x10u;

    // Three contiguous blocks: b0 (0x40 bytes), b1 (0x60 bytes), b2 (0x80 bytes)
    constexpr std::uint32_t b0 = 0x10030000u;
    constexpr std::uint32_t b1 = 0x10030040u;
    constexpr std::uint32_t b2 = 0x100300a0u;

    m.put(0x39134cu, counter);
    m.put(counter, 0x1000u + (std::uint32_t(rng()) & 0xfffu));
    m.put(alloc + 0x00u, vtbl);
    m.put(alloc + 0x10u, b0);
    m.put(alloc + 0x14u, b2);
    m.put(vtbl + 0x08u, kReleaseFn);
    m.put(kScratch, 0u);
    m.put(kScratch + 4u, 0u);

    m.put(b0 + 0x00u, b1); m.put(b0 + 0x04u, sentinel); m.put(b0 + 0x08u, 0x40u); m.put(b0 + 0x0cu, 1u);
    m.put(b1 + 0x00u, b2); m.put(b1 + 0x04u, b0);       m.put(b1 + 0x08u, 0x60u); m.put(b1 + 0x0cu, 1u);
    m.put(b2 + 0x00u, sentinel); m.put(b2 + 0x04u, b1); m.put(b2 + 0x08u, 0x80u); m.put(b2 + 0x0cu, 1u);

    m.put(hint_blk + 0x08u, 0x200u);
    m.put(alloc + 0x18u, hint_blk);
    m.put(stack + 4u, b1 + 0x10u);

    switch (shape) {
    case 0: // no_coalesce_kept_hint (neighbors in_use, hint size 0x200 > 0x60)
        break;
    case 1: // no_coalesce_updated_hint (hint null or smaller)
        if (rng() & 1u) {
            m.put(alloc + 0x18u, 0u);
        } else {
            m.put(hint_blk + 0x08u, 0x20u);
        }
        break;
    case 2: // coalesced_forward (b2 free)
        m.put(b2 + 0x0cu, 0u);
        break;
    case 3: // coalesced_backward (b0 free)
        m.put(b0 + 0x0cu, 0u);
        break;
    case 4: // coalesced_both (b0 and b2 free)
        m.put(b0 + 0x0cu, 0u);
        m.put(b2 + 0x0cu, 0u);
        break;
    case 5: // non-contiguous free neighbors (b0/b2 free, wrong sizes so no coalesce)
        m.put(b0 + 0x0cu, 0u); m.put(b0 + 0x08u, 0x20u);
        m.put(b2 + 0x0cu, 0u); m.put(b1 + 0x08u, 0x20u);
        break;
    default: // fault injection
        m.drop((n & 1u) ? 0x39134cu : b1);
        break;
    }

    random_abi(rng, c, stack);
    c.abi.gp[1] = alloc;
    return c;
}

bool native(WorldState &s) {
    auto route = [](auto &v, std::uint32_t t, std::uint32_t p) { dispatch_stub(v, t, p, false); };
    return owner::bridge(s, [](auto &v) { original::native_frame_misc_reference_38a8a4(v); },
        route, coalesce_child);
}
void reference(WorldState &s) { original::run_38a8a4(s); }
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_SOUND_SLAB_BLOCK_FREE");
    std::mt19937 rng(0x38a8a4u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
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
