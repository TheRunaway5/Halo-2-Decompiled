// Validate native TU1.5 sound hardware configuration reset (388A1D) against
// its source body in source_sound_configuration_tu15_generated.cpp.
#include "audio/native_tu15_sound_config_reset.hpp"
#include "native_tu15_frame_misc_harness.hpp"

using namespace frame_misc_harness;
namespace owner = halo2::native_sound_config_reset_detail;

namespace {
constexpr std::uint32_t dev_base = 0x10010000u;
constexpr std::uint32_t scratch = 0x10020000u;

void dispatch_child(WorldState &s, std::uint32_t target, std::uint32_t site, bool tail) {
    auto hash = entry_hash(s, target ^ (site << 1u) ^ (tail ? 1u : 0u));
    std::uint32_t pop_bytes = 4u;
    if (target == 0x38e606u || target == 0x38f0aau) {
        hash = mix(hash, r(s.memory, s.gp[4] + 4u, 4));
        pop_bytes = 8u;
    } else if (target != 0x38efeau && target != 0x38e2e0u) {
        s.required(site, target, tail);
        return;
    }
    log_call(hash);
    w(s.memory, s.observe, site, scratch, 4, std::uint32_t(hash));
    std::mt19937_64 random(hash);
    s.gp[0] = std::uint32_t(random());
    s.gp[1] = std::uint32_t(random());
    s.gp[2] = std::uint32_t(random());
    s.flags.load(std::uint32_t(random()) & 0x8d5u);
    s.gp[4] += pop_bytes;
}

void fifo_child(WorldState &s) {
    const auto hash = entry_hash(s, 0x38e75bu);
    log_call(hash);
    w(s.memory, s.observe, 0x38e75bu, scratch + 4u, 4, std::uint32_t(hash));
    std::mt19937_64 random(hash);
    s.gp[0] = std::uint32_t(random());
    s.gp[1] = std::uint32_t(random());
    s.gp[2] = std::uint32_t(random());
    s.flags.load(std::uint32_t(random()) & 0x8d5u);
    s.gp[4] += 4u;
}
} // namespace

namespace original {
using namespace halo2::physics_world_runtime_detail;
static std::uint32_t selected(std::uint32_t p, SourcePhysicsContactImage) { return p; }
static void run_38e75b(WorldState &s) { fifo_child(s); }
static void dispatch(WorldState &s, std::uint32_t target, std::uint32_t site, bool tail) {
    dispatch_child(s, target, site, tail);
}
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

    const std::uint32_t self = dev_base + pick(8u) * 0x40u;
    std::uint32_t gp_dsp = (shape == 1u || shape == 3u || shape >= 4u) ? (0x20000000u | (rng() & 0xffffu)) : 0u;
    std::uint32_t ep_dsp = (shape == 2u || shape == 3u || shape >= 5u) ? (0x20010000u | (rng() & 0xffffu)) : 0u;
    m.put(0x390bdcu, std::uint32_t(rng()));
    m.put(0xfe85fffcu, 0u);
    m.put(self + 0x1cu, gp_dsp);
    m.put(self + 0x20u, ep_dsp);
    m.put(scratch, 0u);
    m.put(scratch + 4u, 0u);
    m.put(stack, 0x380000u);

    if (shape == 7u) {
        const std::uint32_t drops[]{0x390bdcu, self + 0x1cu, 0xfe85fffcu};
        m.drop(drops[pick(3u)]);
    }

    random_abi(rng, c, stack);
    c.abi.gp[1] = self;
    return c;
}

bool native(WorldState &s) {
    return owner::bridge(s, [](auto &v) { original::native_frame_misc_reference_388a1d(v); },
                         dispatch_child, fifo_child);
}
void reference(WorldState &s) { original::run_388a1d(s); }
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_SOUND_CONFIG_RESET");
    std::mt19937 rng(0x388a1du + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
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
