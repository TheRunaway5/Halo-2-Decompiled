// Validate native TU1.5 object loop audio tick-impulse-slots (18ED80).
#include "native_tu15_frame_misc_harness.hpp"
#include "audio/native_tu15_object_loop_audio_tick_impulse_slots.hpp"
#include <bit>

using namespace frame_misc_harness;
namespace owner = halo2::native_object_loop_audio_tick_impulse_slots_detail;

namespace {
constexpr std::uint32_t kScratch = 0x10050000u;
thread_local bool g_obj_found = true;
thread_local float g_eval_ret = 1.0f;

void dispatch_stub(WorldState &s, std::uint32_t target, std::uint32_t, bool) {
    const auto h = entry_hash(s, target);
    log_call(h);
    std::mt19937_64 random(h);
    const std::uint32_t acc = r(s.memory, kScratch, 4);
    w(s.memory, s.observe, target, kScratch, 4, acc ^ target ^ std::uint32_t(h));
    if (target == 0xbcdf0u) {
        s.gp[0] = g_obj_found ? 0x10020000u : 0u;
        s.gp[1] = std::uint32_t(random());
        s.gp[2] = std::uint32_t(random());
        s.flags.load(std::uint32_t(random()) & 0x8d5u);
        s.gp[4] += 8u; // ret 4
    } else if (target == 0x213690u) {
        s.xmm[0] = _mm_set_ss(g_eval_ret);
        s.gp[0] = std::uint32_t(random());
        s.gp[1] = std::uint32_t(random());
        s.gp[2] = std::uint32_t(random());
        s.flags.load(std::uint32_t(random()) & 0x8d5u);
        s.gp[4] += 4u;
    } else if (target == 0x18f510u) {
        s.gp[0] = std::uint32_t(random());
        s.gp[1] = std::uint32_t(random());
        s.gp[2] = std::uint32_t(random());
        s.flags.load(std::uint32_t(random()) & 0x8d5u);
        s.gp[4] += 20u; // ret 16
    } else {
        throw std::runtime_error("unexpected dispatch target");
    }
}
} // namespace

namespace original {
using namespace halo2::physics_world_runtime_detail;
static void dispatch(WorldState &s, std::uint32_t t, std::uint32_t p, bool tail) { dispatch_stub(s, t, p, tail); }
static void run_18f510(WorldState &s) { dispatch_stub(s, 0x18f510u, 0x18edf2u, false); }
#include "body.inc"
#include "reference.inc"
} // namespace original

namespace {
Case author(std::mt19937 &rng, unsigned n) {
    Case c;
    auto &m = c.memory;
    const std::uint32_t stack = 0x20010800u + (rng() % 8u) * 4u;
    const std::uint32_t gtime = 0x10010000u;
    const std::uint32_t lglob = 0x10010400u;
    for (std::uint32_t a = stack - 0x80u; a < stack + 0x40u; a += 4u) m.put(a, std::uint32_t(rng()));
    for (std::uint32_t a = lglob; a < lglob + 0x300u; a += 4u) m.put(a, 0u);
    m.put(kScratch, std::uint32_t(rng()));
    m.put(0x51df54u, gtime);
    m.put(0x4f9b58u, lglob);
    m.put(0x46a110u, std::bit_cast<std::uint32_t>(0.5f));
    m.put(gtime + 4u, std::bit_cast<std::uint32_t>(1.0f / 30.0f));
    m.put(gtime + 8u, 100u);

    const unsigned sc = n % 4u;
    g_obj_found = (sc != 1u);
    g_eval_ret = (sc == 3u) ? 0.1f : 5.0f;
    if (sc != 0u) {
        const std::uint32_t slot = lglob + 0x128u + (n % 16u) * 0x10u;
        m.put(slot + 0u, 0x12340001u);
        m.put(slot + 4u, 70u); // elapsed 30 ticks = 1.0s
        m.put(slot + 8u, 0x22220002u);
        m.put(slot + 0xcu, 0x02u, 1);
        m.put(slot + 0xdu, 0x01u, 1);
        m.put(slot + 0xeu, 1u, 1);
    }
    m.put(stack, 0x18ee50u);
    random_abi(rng, c, stack);
    return c;
}
bool native(WorldState &s) {
    auto route = [](auto &v, std::uint32_t t, std::uint32_t p) { dispatch_stub(v, t, p, false); };
    return owner::bridge(s, [](auto &v) { original::native_frame_misc_reference_18ed80(v); }, route);
}
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_OBJECT_LOOP_AUDIO_TICK_IMPULSE_SLOTS");
    std::mt19937 rng(0x18ed80u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
    Totals t;
    for (unsigned n = 0; n < cases; ++n) {
        if (!compare(n, author(rng, n), native, original::run_18ed80, t)) return 1;
    }
    auto fc = author(rng, 2u);
    fc.memory.drop(0x10010400u);
    if (!compare(cases, fc, native, original::run_18ed80, t)) return 1;
    if (!census_mode) check_refusals(author(rng, 2u), native);
    report(cases, t, owner::coverage().load(), unsigned(owner::branch_count), mode);
    return 0;
} catch (const std::exception &e) {
    std::fprintf(stderr, "%s\n", e.what());
    return 1;
}
