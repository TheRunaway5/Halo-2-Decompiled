// Validate native TU1.5 sound AC97 channel reset helper (38F05C).
#include "native_tu15_frame_misc_harness.hpp"
#include "audio/native_tu15_sound_ac97_channel_reset.hpp"

using namespace frame_misc_harness;
namespace owner = halo2::native_sound_ac97_channel_reset_detail;

namespace {
constexpr std::uint32_t kScratch = 0x10050000u;

void dma_stop_child(WorldState &s) {
    const auto hash = entry_hash(s, 0x38edc5u);
    log_call(hash);
    w(s.memory, s.observe, 0x38edc5u, kScratch, 4, s.gp[1] ^ std::uint32_t(hash));
    std::mt19937_64 random(hash);
    s.gp[0] = std::uint32_t(random());
    s.gp[1] = std::uint32_t(random());
    s.gp[2] = std::uint32_t(random());
    s.flags.load(std::uint32_t(random()) & 0x8d5u);
    s.gp[4] += 4u;
}

void dispatch_stub(WorldState &s, std::uint32_t target, std::uint32_t, bool) {
    const auto hash = entry_hash(s, target);
    log_call(hash);
    std::mt19937_64 random(hash);
    if (target == 0x383d70u || target == 0x38efeau || target == 0x383d92u) {
        w(s.memory, s.observe, target, kScratch + 4u, 4, s.gp[1] ^ std::uint32_t(hash));
        s.gp[0] = std::uint32_t(random());
        s.gp[1] = std::uint32_t(random());
        s.gp[2] = std::uint32_t(random());
        s.flags.load(std::uint32_t(random()) & 0x8d5u);
        s.gp[4] += 4u;
        return;
    }
    if (target == 0x38edf4u) {
        const std::uint32_t a0 = r(s.memory, s.gp[4] + 4u, 4);
        const std::uint32_t a1 = r(s.memory, s.gp[4] + 8u, 4);
        const std::uint32_t a2 = r(s.memory, s.gp[4] + 12u, 4);
        const std::uint32_t a3 = r(s.memory, s.gp[4] + 16u, 4);
        w(s.memory, s.observe, target, kScratch + 8u, 4, a0 ^ a1 ^ a2 ^ a3 ^ s.gp[1] ^ std::uint32_t(hash));
        s.gp[0] = std::uint32_t(random());
        s.gp[1] = std::uint32_t(random());
        s.gp[2] = std::uint32_t(random());
        s.flags.load(std::uint32_t(random()) & 0x8d5u);
        s.gp[4] += 20u; // stdcall RET 16
        return;
    }
    throw std::runtime_error("unexpected dispatch target");
}
} // namespace

namespace original {
using namespace halo2::physics_world_runtime_detail;
static std::uint32_t selected(std::uint32_t p, SourcePhysicsContactImage) { return p; }
static void run_38edc5(WorldState &s) { dma_stop_child(s); }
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
    for (std::uint32_t at = stack - 0x60u; at < stack + 0x20u; at += 4u)
        m.put(at, std::uint32_t(rng()));
    m.put(stack, 0x38f0a7u);
    m.put(stack + 4u, (n & 1u) ? (1u + pick(3u)) : 0u);

    constexpr std::uint32_t ch = 0x10020000u;
    m.put(ch + 0x04u, 1u | std::uint32_t(rng()));
    m.put(ch + 0x0cu, 2u | std::uint32_t(rng()));
    m.put(ch + 0x2cu, 1u | std::uint32_t(rng()));
    m.put(kScratch, 0u);
    m.put(kScratch + 4u, 0u);
    m.put(kScratch + 8u, 0u);
    if (n % 5u == 4u) m.drop(ch);

    random_abi(rng, c, stack);
    c.abi.gp[1] = ch;
    return c;
}

bool native(WorldState &s) {
    auto route = [](auto &v, std::uint32_t t, std::uint32_t p) { dispatch_stub(v, t, p, false); };
    return owner::bridge(s, [](auto &v) { original::native_frame_misc_reference_38f05c(v); },
        route, dma_stop_child);
}
void reference(WorldState &s) { original::run_38f05c(s); }
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_SOUND_AC97_CHANNEL_RESET");
    std::mt19937 rng(0x38f05cu + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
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
