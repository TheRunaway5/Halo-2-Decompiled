// Validate native TU1.5 sound hardware shutdown pass (2254F0).
#include "native_tu15_frame_misc_harness.hpp"
#include "audio/native_tu15_sound_startup_shutdown_hardware.hpp"

using namespace frame_misc_harness;
namespace owner = halo2::native_sound_startup_shutdown_hardware_detail;

namespace {
constexpr std::uint32_t kScratch = 0x10050000u;
constexpr std::uint32_t kComReleaseFn = 0x389999u;

void dispatch_stub(WorldState &s, std::uint32_t target, std::uint32_t site, bool tail) {
    if (tail) throw std::runtime_error("unexpected tail");
    const auto hash = entry_hash(s, target);
    log_call(hash);
    std::mt19937_64 random(hash);
    const auto clobber = [&](std::uint32_t pop_bytes) {
        s.gp[0] = std::uint32_t(random());
        s.gp[1] = std::uint32_t(random());
        s.gp[2] = std::uint32_t(random());
        s.flags.load(std::uint32_t(random()) & 0x8d5u);
        s.gp[4] += pop_bytes;
    };
    if (target == 0x225ca0u && site == 0x2254f4u) {
        clobber(4u);
        return;
    }
    if (target == kComReleaseFn && site == 0x225520u) {
        if (policy == 2u) throw std::runtime_error("voice release fault");
        const std::uint32_t acc = r(s.memory, kScratch, 4);
        w(s.memory, s.observe, target, kScratch, 4, acc ^ std::uint32_t(hash));
        clobber(8u); // stdcall ret 4 + ret addr
        return;
    }
    if (target == 0x384025u && (site == 0x225563u || site == 0x225578u)) {
        if (policy == 3u && site == 0x225578u) throw std::runtime_error("mixbin release fault");
        const std::uint32_t acc = r(s.memory, kScratch + 4u, 4);
        w(s.memory, s.observe, target, kScratch + 4u, 4, acc ^ site ^ std::uint32_t(hash));
        clobber(8u);
        return;
    }
    if (target == 0x38400au && site == 0x22559cu) {
        const std::uint32_t acc = r(s.memory, kScratch + 8u, 4);
        w(s.memory, s.observe, target, kScratch + 8u, 4, acc ^ std::uint32_t(hash));
        clobber(8u);
        return;
    }
    if (target == 0x2b7e80u && site == 0x2255b2u) {
        const std::uint32_t acc = r(s.memory, kScratch + 12u, 4);
        w(s.memory, s.observe, target, kScratch + 12u, 4, acc ^ s.gp[7] ^ std::uint32_t(hash));
        clobber(4u);
        return;
    }
    throw std::runtime_error("unexpected dispatch");
}
} // namespace

namespace original {
using namespace halo2::physics_world_runtime_detail;
using frame_misc_harness::sign_extend;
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
    const unsigned shape = n % 8u;
    const auto stack = 0x20010800u + pick(32u) * 4u;
    constexpr std::uint32_t hw = 0x20020000u;
    constexpr std::uint32_t vobj = 0x20030000u;
    constexpr std::uint32_t vtbl = 0x20031000u;

    for (std::uint32_t at = stack - 0x40u; at < stack + 0x10u; at += 4u) m.put(at, std::uint32_t(rng()));
    m.put(stack, 0x2255d0u);

    m.put(0x52d674u, hw);
    m.put(0x51df3cu, 0x12345678u);
    m.put(hw + 0x0u, 1u, 1);

    const std::uint16_t vc = (shape == 0u) ? 0u : ((shape == 1u || shape == 4u) ? 3u : 2u);
    const std::uint16_t mc = (shape == 0u || shape == 1u) ? 0u : 2u;
    m.put(hw + 0x4u, vc, 2);
    m.put(hw + 0x6u, mc, 2);

    m.put(vobj, vtbl);
    m.put(vtbl + 4u, kComReleaseFn);
    for (std::uint32_t i = 0u; i < vc; ++i) {
        m.put(hw + 0x30u + i * 0x34u, (i == 1u) ? 0u : vobj);
    }
    for (std::uint32_t i = 0u; i < mc; ++i) {
        const std::uint32_t base = hw + 0x1a18u + i * 0x3cu;
        m.put(base + 0x34u, (i == 0u) ? 0x40010000u : 0u);
        m.put(base + 0x38u, 0x40020000u + i * 0x10u);
    }
    m.put(hw + 0x2ab0u, (shape == 0u || shape == 1u) ? 0u : 0x40030000u);

    for (std::uint32_t i = 0u; i < 4u; ++i) m.put(kScratch + i * 4u, std::uint32_t(rng()));

    if (shape == 6u) m.drop(vobj);
    else if (shape == 7u) m.drop(hw + 0x2ab0u);

    random_abi(rng, c, stack);
    if (shape == 4u) c.policy = 2u;      // fault in voice release
    else if (shape == 5u) c.policy = 3u; // fault in mixbin release
    else c.policy = 0u;
    return c;
}

bool native(WorldState &s) {
    auto route = [](auto &v, std::uint32_t t, std::uint32_t p) { dispatch_stub(v, t, p, false); };
    return owner::bridge(s, [](auto &v) { original::native_frame_misc_reference_2254f0(v); }, route);
}
void reference(WorldState &s) { original::run_2254f0(s); }
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_SOUND_STARTUP_SHUTDOWN_HARDWARE");
    std::mt19937 rng(0x2254f0u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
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
