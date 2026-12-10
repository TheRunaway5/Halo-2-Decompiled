// Validate native TU1.5 sound hardware startup initializer (224EC0).
#include "native_tu15_frame_misc_harness.hpp"
#include "audio/native_tu15_sound_startup_initialize_hardware.hpp"
#include <bit>

using namespace frame_misc_harness;
namespace owner = halo2::native_sound_startup_initialize_hardware_detail;

namespace {
constexpr std::uint32_t kScratch = 0x10050000u;
constexpr std::uint32_t kOldRelFn = 0x389100u;
constexpr std::uint32_t kHookFn0 = 0x389200u;
constexpr std::uint32_t kHookFn8 = 0x389300u;

void clobber_stdcall(WorldState &s, std::uint64_t hash, std::uint32_t pop_bytes, std::uint32_t ret_eax) {
    std::mt19937_64 random(hash);
    s.gp[0] = ret_eax;
    s.gp[1] = std::uint32_t(random());
    s.gp[2] = std::uint32_t(random());
    s.flags.load(std::uint32_t(random()) & 0x8d5u);
    s.gp[4] += pop_bytes;
}

void stub_1972c0(WorldState &s) {
    const auto hash = entry_hash(s, 0x1972c0u);
    log_call(hash);
    clobber_stdcall(s, hash, 8u, (policy == 3u) ? 0u : 1u);
}

void stub_12eb50(WorldState &s) {
    const auto hash = entry_hash(s, 0x12eb50u);
    log_call(hash);
    clobber_stdcall(s, hash, 4u, 0u);
}

void stub_1973e0(WorldState &s) {
    const auto hash = entry_hash(s, 0x1973e0u);
    log_call(hash);
    clobber_stdcall(s, hash, 4u, 0u);
}

void stub_227ea0(WorldState &s) {
    const auto hash = entry_hash(s, 0x227ea0u);
    log_call(hash);
    const std::uint32_t out_ptr = r(s.memory, s.gp[4] + 4u, 4);
    w(s.memory, s.observe, 0x227ea0u, out_ptr, 4, 0x45000000u | (std::uint32_t(hash) & 0xffffu));
    clobber_stdcall(s, hash, 8u, 0u);
}

void stub_2254f0(WorldState &s) {
    const auto hash = entry_hash(s, 0x2254f0u);
    log_call(hash);
    const std::uint32_t acc = r(s.memory, kScratch, 4);
    w(s.memory, s.observe, 0x2254f0u, kScratch, 4, acc ^ std::uint32_t(hash));
    clobber_stdcall(s, hash, 4u, 0u);
}

void dispatch_stub(WorldState &s, std::uint32_t target, std::uint32_t site, bool tail) {
    if (tail) throw std::runtime_error("unexpected tail");
    const auto hash = entry_hash(s, target);
    log_call(hash);
    if (target == 0x166a80u && site == 0x224f03u) {
        if (policy == 7u) throw std::runtime_error("alloc log fault");
        clobber_stdcall(s, hash, 8u, 0u);
        return;
    }
    if (target == 0x387877u && site == 0x224f26u) {
        const std::uint32_t out_ptr = r(s.memory, s.gp[4] + 8u, 4);
        w(s.memory, s.observe, target, out_ptr, 4, 0x40001000u);
        clobber_stdcall(s, hash, 16u, (policy == 2u) ? 0x80004005u : 0u);
        return;
    }
    if (target == 0x38568eu && site == 0x224f46u) {
        clobber_stdcall(s, hash, 12u, 0u);
        return;
    }
    if ((target == 0x3875e6u && site == 0x224f66u) || (target == 0x3876adu && site == 0x224f82u)) {
        clobber_stdcall(s, hash, 16u, 0u);
        return;
    }
    if (target == 0x3856aau && site == 0x224fa0u) {
        const std::uint32_t out_ptr = r(s.memory, s.gp[4] + 8u, 4);
        w(s.memory, s.observe, target, out_ptr, 4, (policy == 6u) ? 0x00010002u : 0x00000001u);
        clobber_stdcall(s, hash, 12u, 0u);
        return;
    }
    if ((target == 0x385717u && site == 0x224fefu) || (target == 0x38760au && site == 0x22500au)) {
        clobber_stdcall(s, hash, 16u, 0u);
        return;
    }
    if (target == 0x38403bu && site == 0x22500fu) {
        clobber_stdcall(s, hash, 4u, 0u);
        return;
    }
    if (target == 0x2271a0u && site == 0x225072u) {
        clobber_stdcall(s, hash, 8u, 0u);
        return;
    }
    if (target == 0x225ef0u && site == 0x2250f5u) {
        if (policy == 8u) throw std::runtime_error("voice init fault");
        clobber_stdcall(s, hash, 8u, (policy == 4u) ? 0u : 1u);
        return;
    }
    if (target == 0x227480u && site == 0x225165u) {
        clobber_stdcall(s, hash, 4u, (policy == 5u) ? 0u : 1u);
        return;
    }
    if (target == 0x38759eu) {
        const std::uint32_t out_ptr = r(s.memory, s.gp[4] + 12u, 4);
        w(s.memory, s.observe, target, out_ptr, 4, 0x44000000u | (std::uint32_t(hash) & 0xffffu));
        clobber_stdcall(s, hash, 20u, (policy == 6u && site == 0x22523bu) ? 0x80004005u : 0u);
        return;
    }
    if (target == 0x3857bfu) {
        clobber_stdcall(s, hash, 20u, 0u);
        return;
    }
    if (target == 0x386700u || target == 0x386724u) {
        clobber_stdcall(s, hash, 16u, 0u);
        return;
    }
    if (target == 0x38574fu || target == 0x3866c4u) {
        clobber_stdcall(s, hash, 12u, 0u);
        return;
    }
    if (target == kOldRelFn && site == 0x2252ecu) {
        clobber_stdcall(s, hash, 4u, 0u);
        return;
    }
    if (target == kHookFn0 && site == 0x225317u) {
        // Also optionally populate hw->mixer_hook_ptr or verify old_hook path
        clobber_stdcall(s, hash, 16u, 0u);
        return;
    }
    if (target == kHookFn8 && site == 0x225330u) {
        clobber_stdcall(s, hash, 12u, 0u);
        return;
    }
    throw std::runtime_error("unexpected dispatch");
}
} // namespace

namespace original {
using namespace halo2::physics_world_runtime_detail;
using frame_misc_harness::sign_extend;
static constexpr std::uint32_t selected(std::uint32_t v, halo2::SourcePhysicsContactImage) { return v; }
static void run_1972c0(WorldState &s) { stub_1972c0(s); }
static void run_12eb50(WorldState &s) { stub_12eb50(s); }
static void run_1973e0(WorldState &s) { stub_1973e0(s); }
static void run_227ea0(WorldState &s) { stub_227ea0(s); }
static void run_2254f0(WorldState &s) { stub_2254f0(s); }
static void dispatch(WorldState &s, std::uint32_t t, std::uint32_t p, bool tail) { dispatch_stub(s, t, p, tail); }
#include "body.inc"
#include "reference.inc"
} // namespace original

namespace {
Case author(std::mt19937 &rng, unsigned n) {
    Case c;
    auto &m = c.memory;
    const auto pick = [&](std::uint32_t k) { return std::uint32_t(rng() % k); };
    const unsigned shape = n % 10u;
    const auto stack = 0x20010800u + pick(16u) * 4u;
    constexpr std::uint32_t arena_base = 0x30024000u;
    constexpr std::uint32_t cfg_addr = 0x20020000u;
    constexpr std::uint32_t lpos_addr = 0x20021000u;
    constexpr std::uint32_t lfwd_addr = 0x20021100u;
    constexpr std::uint32_t hook_vtbl = 0x20022000u;

    for (std::uint32_t at = stack - 0x100u; at < stack + 0x20u; at += 4u) m.put(at, std::uint32_t(rng()));
    m.put(stack, 0x225500u);
    m.put(stack + 4u, cfg_addr);

    // Map 0x3000 bytes below and 0x3000 bytes above arena_base so both DF=0 and DF=1 REP STOSD stay mapped.
    for (std::uint32_t at = arena_base - 0x3000u; at < arena_base + 0x3000u; at += 4u) {
        m.put(at, std::uint32_t(rng()));
    }
    m.put(0x51db00u, arena_base);
    m.put(0x51db04u, pick(16u));
    m.put(0x52d674u, 0u);

    m.put(0x474d08u, lpos_addr);
    m.put(0x474d10u, lfwd_addr);
    for (std::uint32_t i = 0u; i < 3u; ++i) {
        m.put(lpos_addr + i * 4u, std::uint32_t(rng()));
        m.put(lfwd_addr + i * 4u, std::uint32_t(rng()));
    }
    m.put(0x48b8ecu, 0u);
    m.put(0x48b8f8u, 0u);
    m.put(0x48b8fcu, 0u);
    m.put(0x48b8a0u, hook_vtbl);
    m.put(hook_vtbl + 0u, kHookFn0);
    m.put(hook_vtbl + 4u, kOldRelFn);
    m.put(hook_vtbl + 8u, kHookFn8);
    m.put(0x46a0d0u, std::bit_cast<std::uint32_t>(1.0f));

    m.put(cfg_addr + 0u, 1u, 2);
    m.put(cfg_addr + 2u, 1u, 2);
    m.put(cfg_addr + 4u, 0u, 2);
    m.put(cfg_addr + 0xcu, 2u, 2);
    m.put(kScratch, std::uint32_t(rng()));

    if (shape == 9u) m.drop(0x51db00u);

    random_abi(rng, c, stack);
    if (shape == 6u) c.abi.eflags |= 0x400u; // DF=1
    else c.abi.eflags &= ~0x400u;

    if (shape == 0u) c.policy = 2u;      // early_dsound_failed
    else if (shape == 1u) c.policy = 3u; // dsp_load_failed
    else if (shape == 2u) c.policy = 4u; // voice init failed -> substep_failed_shutdown
    else if (shape == 3u) c.policy = 5u; // mixbin init failed -> substep_failed_shutdown
    else if (shape == 6u) c.policy = 6u; // surround=1 + DF=1 + rpri fail -> initialized_ok
    else if (shape == 7u) c.policy = 7u; // fault in 166a80
    else if (shape == 8u) c.policy = 8u; // fault in 225ef0
    else c.policy = 0u;                  // initialized_ok
    return c;
}

bool native(WorldState &s) {
    auto route = [](auto &v, std::uint32_t t, std::uint32_t p) { dispatch_stub(v, t, p, false); };
    return owner::bridge(s, [](auto &v) { original::native_frame_misc_reference_224ec0(v); }, route,
        [](auto &v) { stub_1972c0(v); },
        [](auto &v) { stub_12eb50(v); },
        [](auto &v) { stub_1973e0(v); },
        [](auto &v) { stub_227ea0(v); },
        [](auto &v) { stub_2254f0(v); });
}
void reference(WorldState &s) { original::run_224ec0(s); }
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_SOUND_STARTUP_INITIALIZE_HARDWARE");
    std::mt19937 rng(0x224ec0u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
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
