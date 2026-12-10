// Validate native TU1.5 MCPX APU DSP idle/pause synchronization (38EB16)
// against its source body in source_sound_reset_tu15_generated.cpp.
#include "native_tu15_frame_misc_harness.hpp"
#include "audio/native_tu15_sound_apu_dsp_idle_wait.hpp"

using namespace frame_misc_harness;
namespace owner = halo2::native_sound_apu_dsp_idle_wait_detail;

namespace {
constexpr std::uint32_t scratch = 0x10030000u;
constexpr std::uint32_t sleep_target = 0x410000u;

void stub_irql(WorldState &s, std::uint32_t target) {
    const auto hash = entry_hash(s, target);
    log_call(hash);
    w(s.memory, s.observe, target, scratch, 4, std::uint32_t(hash));
    std::mt19937_64 random(hash);
    s.gp[0] = std::uint32_t(random());
    s.gp[1] = std::uint32_t(random());
    s.gp[2] = std::uint32_t(random());
    s.flags.load(std::uint32_t(random()) & 0x8d5u);
    s.gp[4] += 4u;
}
void raise_child(WorldState &s) { stub_irql(s, 0x383d70u); }
void lower_child(WorldState &s) { stub_irql(s, 0x383d92u); }

void dispatch_stub(WorldState &s, std::uint32_t target, std::uint32_t, bool) {
    const auto hash = entry_hash(s, target);
    log_call(hash);
    w(s.memory, s.observe, target, scratch, 4, std::uint32_t(hash));
    std::mt19937_64 random(hash);
    if (target == 0x3894e7u) {
        // Return 0 on timeout sentinel (isr_event == 0xdead0001) or low iterations, else 1.
        const std::uint32_t ev = r(s.memory, s.gp[1], 4);
        if (ev == 0xdead0001u) s.gp[0] = 0u;
        else s.gp[0] = (s.gp[3] == 0x29bu) ? 0u : 1u;
        s.gp[4] += 8u; // stdcall RET 4
    } else if (target == sleep_target) {
        s.gp[0] = std::uint32_t(random());
        s.gp[4] += 8u; // stdcall RET 4
    } else {
        s.gp[0] = std::uint32_t(random());
        s.gp[4] += 4u; // thiscall RET 0
    }
    s.gp[1] = std::uint32_t(random());
    s.gp[2] = std::uint32_t(random());
    s.flags.load(std::uint32_t(random()) & 0x8d5u);
}
} // namespace

namespace original {
using namespace halo2::physics_world_runtime_detail;
static std::uint32_t selected(std::uint32_t p, SourcePhysicsContactImage) { return p; }
static void run_383d70(WorldState &s) { raise_child(s); }
static void run_383d92(WorldState &s) { lower_child(s); }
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
    for (std::uint32_t at = stack - 0x40u; at < stack + 0x20u; at += 4u)
        m.put(at, std::uint32_t(rng()));
    m.put(stack + 0u, 0x38ec00u);
    m.put(scratch, 0u);

    m.put(0xfe801100u, 0x00u);
    const std::uint32_t gp_running[]{0x18u, 0x10u, 0x08u};
    m.put(0xfe802000u, gp_running[pick(3u)]);
    m.put(0xfe820010u, 4u + pick(32u) * 4u);
    m.put(0xfe82010cu, std::uint32_t(rng()));
    m.put(0xfe820104u, std::uint32_t(rng()));
    m.put(0x3913a0u, 0x10020000u);
    m.put(0x41b7b8u, sleep_target);

    std::uint32_t pause = 1u;
    switch (shape) {
    case 0: // resumed
        pause = 0u;
        break;
    case 1: // vp_busy_abort
        m.put(0xfe801100u, 0x20u << pick(3u));
        break;
    case 2: // gp_inactive_abort
        m.put(0xfe802000u, std::uint32_t(rng()) & ~0x18u);
        break;
    case 3: // paused_no_isr_event
        m.put(0x3913a0u, 0u);
        break;
    case 4: // paused_event_signaled (1 sleep + signaled)
        m.put(0x3913a0u, 0x10020000u + pick(16u) * 4u);
        break;
    case 5: // paused_event_timeout (sparingly to keep ASan fast, guaranteed coverage)
        if ((n / 7u) % 25u == 0u) {
            m.put(0x3913a0u, 0xdead0001u);
        } else {
            m.put(0x3913a0u, 0x10020100u + pick(16u) * 4u);
        }
        break;
    default: // fault injection
        {
            const std::uint32_t drops[]{0xfe801100u, 0xfe802000u, 0xfe820010u, 0x3913a0u, 0x41b7b8u};
            m.drop(drops[pick(5u)]);
        }
        break;
    }
    m.put(stack + 4u, pause);

    random_abi(rng, c, stack);
    return c;
}

bool native(WorldState &s) {
    return owner::bridge(s, [](auto &v) { original::native_frame_misc_reference_38eb16(v); },
        raise_child, lower_child, dispatch_stub);
}
void reference(WorldState &s) { original::run_38eb16(s); }
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_SOUND_APU_DSP_IDLE_WAIT");
    std::mt19937 rng(0x38eb16u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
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
