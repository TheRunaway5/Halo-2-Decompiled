// Validate native TU1.5 sound AC97 channel release/teardown helper (38F1A6).
#include "native_tu15_frame_misc_harness.hpp"
#include "audio/native_tu15_sound_ac97_channel_release.hpp"

using namespace frame_misc_harness;
namespace owner = halo2::native_sound_ac97_channel_release_detail;

namespace {
constexpr std::uint32_t kScratch = 0x10050000u;

void reset_child(WorldState &s) {
    const auto hash = entry_hash(s, 0x38f05cu);
    log_call(hash);
    const std::uint32_t flg = r(s.memory, s.gp[4] + 4u, 4);
    w(s.memory, s.observe, 0x38f05cu, kScratch, 4, flg ^ s.gp[1] ^ std::uint32_t(hash));
    std::mt19937_64 random(hash);
    s.gp[0] = std::uint32_t(random());
    s.gp[1] = std::uint32_t(random());
    s.gp[2] = std::uint32_t(random());
    s.flags.load(std::uint32_t(random()) & 0x8d5u);
    s.gp[4] += 8u; // stdcall RET 4
}

void dispatch_stub(WorldState &s, std::uint32_t target, std::uint32_t, bool) {
    const auto hash = entry_hash(s, target);
    log_call(hash);
    std::mt19937_64 random(hash);
    if (target == 0x383d70u || target == 0x383d92u) {
        w(s.memory, s.observe, target, kScratch + 4u, 4, s.gp[1] ^ std::uint32_t(hash));
        s.gp[0] = std::uint32_t(random());
        s.gp[1] = std::uint32_t(random());
        s.gp[2] = std::uint32_t(random());
        s.flags.load(std::uint32_t(random()) & 0x8d5u);
        s.gp[4] += 4u;
        return;
    }
    if (target == 0x387a1au) {
        const std::uint32_t ptr = r(s.memory, s.gp[4] + 4u, 4);
        w(s.memory, s.observe, target, kScratch + 8u, 4, ptr ^ std::uint32_t(hash));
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
static void run_38f05c(WorldState &s) { reset_child(s); }
static void dispatch(WorldState &s, std::uint32_t t, std::uint32_t p, bool tail) { dispatch_stub(s, t, p, tail); }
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
    for (std::uint32_t at = stack - 0x40u; at < stack + 0x20u; at += 4u)
        m.put(at, std::uint32_t(rng()));
    m.put(stack, 0x38f1f3u);

    constexpr std::uint32_t ch = 0x10020000u;
    m.put(ch + 0x18u, (shape & 1u) ? (0x30000000u | std::uint32_t(rng())) : 0u);
    m.put(ch + 0x1cu, 1u | std::uint32_t(rng()));
    m.put(ch + 0x20u, (shape & 2u) ? (0x31000000u | std::uint32_t(rng())) : 0u);
    m.put(kScratch, 0u);
    m.put(kScratch + 4u, 0u);
    m.put(kScratch + 8u, 0u);
    if (shape == 4u) m.drop(ch);

    random_abi(rng, c, stack);
    c.abi.gp[1] = ch;
    return c;
}

bool native(WorldState &s) {
    auto route = [](auto &v, std::uint32_t t, std::uint32_t p) { dispatch_stub(v, t, p, false); };
    return owner::bridge(s, [](auto &v) { original::native_frame_misc_reference_38f1a6(v); },
        route, reset_child);
}
void reference(WorldState &s) { original::run_38f1a6(s); }
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_SOUND_AC97_CHANNEL_RELEASE");
    std::mt19937 rng(0x38f1a6u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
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
