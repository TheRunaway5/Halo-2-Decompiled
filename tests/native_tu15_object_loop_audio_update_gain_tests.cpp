// Validate native TU1.5 object loop audio update-gain (18D390).
#include "native_tu15_frame_misc_harness.hpp"
#include "audio/native_tu15_object_loop_audio_update_gain.hpp"

using namespace frame_misc_harness;
namespace owner = halo2::native_object_loop_audio_update_gain_detail;

namespace {
constexpr std::uint32_t kScratch = 0x10050000u;
thread_local std::uint32_t g_found_handle = 0xffffffffu;

void dispatch_stub(WorldState &s, std::uint32_t target, std::uint32_t, bool) {
    const auto h = entry_hash(s, target);
    log_call(h);
    std::mt19937_64 random(h);
    const std::uint32_t acc = r(s.memory, kScratch, 4);
    w(s.memory, s.observe, target, kScratch, 4, acc ^ target ^ std::uint32_t(h));
    if (target == 0x18bd80u) {
        s.gp[0] = g_found_handle;
        s.gp[1] = std::uint32_t(random());
        s.gp[2] = std::uint32_t(random());
        s.flags.load(std::uint32_t(random()) & 0x8d5u);
        s.gp[4] += 12u; // ret 8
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
    const std::uint32_t pool = 0x10010000u;
    const std::uint32_t data = 0x10011000u;
    for (std::uint32_t a = stack - 0x40u; a < stack + 0x40u; a += 4u) m.put(a, std::uint32_t(rng()));
    m.put(kScratch, std::uint32_t(rng()));
    m.put(0x4f9b5cu, pool);
    m.put(pool + 0x44u, data);
    for (std::uint32_t a = data; a < data + 32u * 24u; a += 4u) m.put(a, std::uint32_t(rng()));
    m.put(stack, 0x18d3e0u);
    random_abi(rng, c, stack);
    const unsigned sc = n % 3u;
    if (sc == 0u) {
        c.abi.gp[0] = 0xffffffffu;
        g_found_handle = 0xffffffffu;
    } else if (sc == 1u) {
        c.abi.gp[0] = 0x12340005u;
        g_found_handle = 0xffffffffu;
    } else {
        c.abi.gp[0] = 0x12340005u;
        g_found_handle = 0x56780000u | (n % 32u);
    }
    return c;
}
bool native(WorldState &s) {
    auto route = [](auto &v, std::uint32_t t, std::uint32_t p) { dispatch_stub(v, t, p, false); };
    return owner::bridge(s, [](auto &v) { original::native_frame_misc_reference_18d390(v); }, route);
}
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_OBJECT_LOOP_AUDIO_UPDATE_GAIN");
    std::mt19937 rng(0x18d390u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
    Totals t;
    for (unsigned n = 0; n < cases; ++n) {
        if (!compare(n, author(rng, n), native, original::run_18d390, t)) return 1;
    }
    auto fc = author(rng, 2u);
    fc.memory.drop(0x10011000u);
    if (!compare(cases, fc, native, original::run_18d390, t)) return 1;
    if (!census_mode) check_refusals(author(rng, 2u), native);
    report(cases, t, owner::coverage().load(), unsigned(owner::branch_count), mode);
    return 0;
} catch (const std::exception &e) {
    std::fprintf(stderr, "%s\n", e.what());
    return 1;
}
