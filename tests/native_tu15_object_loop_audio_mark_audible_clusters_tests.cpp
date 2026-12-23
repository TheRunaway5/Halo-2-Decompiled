// Validate native TU1.5 object loop audio mark-audible-clusters (18F900).
#include "native_tu15_frame_misc_harness.hpp"
#include "audio/native_tu15_object_loop_audio_mark_audible_clusters.hpp"
#include <bit>

using namespace frame_misc_harness;
namespace owner = halo2::native_object_loop_audio_mark_audible_clusters_detail;

namespace {
constexpr std::uint32_t kScratch = 0x10050000u;
thread_local float g_dist_ret = 100.0f;

void stub_253070(WorldState &s) {
    const auto h = entry_hash(s, 0x253070u);
    log_call(h);
    std::mt19937_64 random(h);
    const std::uint32_t acc = r(s.memory, kScratch, 4);
    w(s.memory, s.observe, 0x253070u, kScratch, 4, acc ^ 0x253070u ^ std::uint32_t(h));
    s.xmm[0] = _mm_set_ss(g_dist_ret);
    s.gp[0] = std::uint32_t(random());
    s.gp[1] = std::uint32_t(random());
    s.gp[2] = std::uint32_t(random());
    s.flags.load(std::uint32_t(random()) & 0x8d5u);
    s.gp[4] += 4u;
}
} // namespace

namespace original {
using namespace halo2::physics_world_runtime_detail;
static std::uint32_t audio_view_read(WorldState &s, std::uint32_t, std::uint32_t addr, unsigned sz) {
    return r(s.memory, addr, sz);
}
static void run_253070(WorldState &s) { stub_253070(s); }
#include "body.inc"
#include "reference.inc"
} // namespace original

namespace {
Case author(std::mt19937 &rng, unsigned n) {
    Case c;
    auto &m = c.memory;
    const std::uint32_t stack = 0x20010800u + (rng() % 8u) * 4u;
    const std::uint32_t bsp = 0x10010000u;
    const std::uint32_t state = 0x10010400u;
    for (std::uint32_t a = stack - 0x40u; a < stack + 0x40u; a += 4u) m.put(a, std::uint32_t(rng()));
    for (std::uint32_t a = state; a < state + 0x300u; a += 4u) m.put(a, 0u);
    // Map both below and above 0x55d730 so DF=0 and DF=1 rep stosd both work safely!
    for (std::uint32_t a = 0x55d600u; a < 0x55d860u; a += 4u) m.put(a, std::uint32_t(rng()));
    m.put(kScratch, std::uint32_t(rng()));
    m.put(0x46a26cu, std::bit_cast<std::uint32_t>(50.0f));
    m.put(0x4ecc18u, bsp);
    m.put(0x4f2c50u, state);
    m.put(bsp + 0x9cu, 4u + (n % 5u));

    const unsigned sc = n % 3u;
    g_dist_ret = (sc == 2u) ? 10.0f : 100.0f;
    if (sc != 0u) {
        const std::uint32_t lis = state + 0x8cu + (n % 4u) * 0x48u;
        m.put(lis + 0u, 2u, 2);
        m.put(lis + 2u, 1u, 1);
    }
    m.put(stack, 0x18f9b0u);
    random_abi(rng, c, stack);
    return c;
}
bool native(WorldState &s) {
    return owner::bridge(s, [](auto &v) { original::native_frame_misc_reference_18f900(v); },
                         [](auto &v) { stub_253070(v); });
}
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_OBJECT_LOOP_AUDIO_MARK_AUDIBLE_CLUSTERS");
    std::mt19937 rng(0x18f900u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
    Totals t;
    for (unsigned n = 0; n < cases; ++n) {
        if (!compare(n, author(rng, n), native, original::run_18f900, t)) return 1;
    }
    auto fc = author(rng, 2u);
    fc.memory.drop(0x10010400u);
    if (!compare(cases, fc, native, original::run_18f900, t)) return 1;
    if (!census_mode) check_refusals(author(rng, 2u), native);
    report(cases, t, owner::coverage().load(), unsigned(owner::branch_count), mode);
    return 0;
} catch (const std::exception &e) {
    std::fprintf(stderr, "%s\n", e.what());
    return 1;
}
