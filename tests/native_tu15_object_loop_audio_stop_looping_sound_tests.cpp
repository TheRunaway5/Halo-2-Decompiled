// Validate native TU1.5 object loop audio stop-looping-sound (220640).
#include "native_tu15_frame_misc_harness.hpp"
#include "audio/native_tu15_object_loop_audio_stop_looping_sound.hpp"

using namespace frame_misc_harness;
namespace owner = halo2::native_object_loop_audio_stop_looping_sound_detail;

namespace {
constexpr std::uint32_t kScratch = 0x10050000u;
thread_local std::uint32_t g_channel = 0xffffffffu;
thread_local std::uint32_t g_voice = 0u;

void dispatch_stub(WorldState &s, std::uint32_t target, std::uint32_t, bool) {
    const auto h = entry_hash(s, target);
    log_call(h);
    std::mt19937_64 random(h);
    const std::uint32_t acc = r(s.memory, kScratch, 4);
    w(s.memory, s.observe, target, kScratch, 4, acc ^ target ^ std::uint32_t(h));
    if (target == 0x220370u) {
        s.gp[0] = g_channel;
        s.gp[1] = std::uint32_t(random());
        s.gp[2] = std::uint32_t(random());
        s.flags.load(std::uint32_t(random()) & 0x8d5u);
        s.gp[4] += 4u;
    } else if (target == 0x220320u) {
        s.gp[0] = g_voice;
        s.gp[1] = std::uint32_t(random());
        s.gp[2] = std::uint32_t(random());
        s.flags.load(std::uint32_t(random()) & 0x8d5u);
        s.gp[4] += 4u;
    } else if (target == 0x2208e0u) {
        s.gp[0] = std::uint32_t(random());
        s.gp[1] = std::uint32_t(random());
        s.gp[2] = std::uint32_t(random());
        s.flags.load(std::uint32_t(random()) & 0x8d5u);
        s.gp[4] += 8u; // ret 4
    } else {
        throw std::runtime_error("unexpected dispatch target");
    }
}
} // namespace

namespace original {
using namespace halo2::physics_world_runtime_detail;
static void dispatch(WorldState &s, std::uint32_t t, std::uint32_t p, bool tail) { dispatch_stub(s, t, p, tail); }
#include "body.inc"
#include "reference.inc"
} // namespace original

namespace {
Case author(std::mt19937 &rng, unsigned n) {
    Case c;
    auto &m = c.memory;
    const std::uint32_t stack = 0x20010800u + (rng() % 8u) * 4u;
    const std::uint32_t state = 0x10010000u;
    for (std::uint32_t a = stack - 0x40u; a < stack + 0x40u; a += 4u) m.put(a, std::uint32_t(rng()));
    m.put(kScratch, std::uint32_t(rng()));
    m.put(0x4f2c50u, state);
    m.put(state + 0x78u, 1u, 1);
    m.put(state + 0x79u, 1u, 1);
    m.put(state + 0x7au, 1u, 1);
    m.put(state + 0x7fu, std::uint32_t(rng() & 0xffu), 1);
    m.put(stack, 0x2206a0u);
    m.put(stack + 4u, std::uint32_t(rng()));
    random_abi(rng, c, stack);
    c.abi.gp[0] = 0x10000001u;
    const unsigned sc = n % 7u;
    if (sc == 0u) m.put(state + 0x78u, 0u, 1);
    else if (sc == 1u) m.put(state + 0x79u, 0u, 1);
    else if (sc == 2u) m.put(state + 0x7au, 0u, 1);
    else if (sc == 3u) c.abi.gp[0] = 0xffffffffu;
    else if (sc == 4u) { g_channel = 0xffffffffu; g_voice = 0u; }
    else if (sc == 5u) { g_channel = 3u; g_voice = 0u; }
    else { g_channel = 3u; g_voice = 0x10020000u; }
    return c;
}
bool native(WorldState &s) {
    auto route = [](auto &v, std::uint32_t t, std::uint32_t p) { dispatch_stub(v, t, p, false); };
    return owner::bridge(s, [](auto &v) { original::native_frame_misc_reference_220640(v); }, route);
}
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_OBJECT_LOOP_AUDIO_STOP_LOOPING_SOUND");
    std::mt19937 rng(0x220640u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
    Totals t;
    for (unsigned n = 0; n < cases; ++n) {
        if (!compare(n, author(rng, n), native, original::run_220640, t)) return 1;
    }
    auto fc = author(rng, 6u);
    fc.memory.drop(0x10010000u);
    if (!compare(cases, fc, native, original::run_220640, t)) return 1;
    if (!census_mode) check_refusals(author(rng, 6u), native);
    report(cases, t, owner::coverage().load(), unsigned(owner::branch_count), mode);
    return 0;
} catch (const std::exception &e) {
    std::fprintf(stderr, "%s\n", e.what());
    return 1;
}
