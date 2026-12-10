// Validate native TU1.5 sound startup DSP mixbin binder (1973E0).
#include "native_tu15_frame_misc_harness.hpp"
#include "audio/native_tu15_sound_startup_bind_dsp_mixbins.hpp"

using namespace frame_misc_harness;
namespace owner = halo2::native_sound_startup_bind_dsp_mixbins_detail;

namespace {
constexpr std::uint32_t kScratch = 0x10050000u;

void stub_2275a0(WorldState &s) {
    const auto hash = entry_hash(s, 0x2275a0u);
    log_call(hash);
    if (policy == 3u) throw std::runtime_error("bind stream fault");
    const std::uint32_t mixbin = r(s.memory, s.gp[4] + 4u, 4);
    const std::uint32_t acc = r(s.memory, kScratch, 4);
    w(s.memory, s.observe, 0x2275a0u, kScratch, 4, acc ^ mixbin ^ std::uint32_t(hash));
    std::mt19937_64 random(hash);
    s.gp[0] = std::uint32_t(random());
    s.gp[1] = std::uint32_t(random());
    s.gp[2] = std::uint32_t(random());
    s.flags.load(std::uint32_t(random()) & 0x8d5u);
    s.gp[4] += 8u; // stdcall ret 4 + ret addr
}

void dispatch_stub(WorldState &s, std::uint32_t target, std::uint32_t site, bool tail) {
    if (tail || target != 0x3856c6u || site != 0x197411u) throw std::runtime_error("unexpected dispatch");
    const auto hash = entry_hash(s, target);
    log_call(hash);
    if (policy == 2u) throw std::runtime_error("effect query fault");
    const std::uint32_t eff_idx = r(s.memory, s.gp[4] + 8u, 4);
    const std::uint32_t out_ptr = r(s.memory, s.gp[4] + 16u, 4);
    // Populate info words at out_ptr + 0x14 + field*4 (which corresponds to esp+0x18+field*4 after ret 20)
    static constexpr std::uint32_t kVals[5]{0x00000010u, 0x00000c40u, 0x00001000u, 0x00001460u, 0x00002000u};
    const std::uint32_t base_val = (policy == 4u) ? 0x00002000u : kVals[eff_idx % 5u];
    for (std::uint32_t i = 0u; i < 4u; ++i) {
        w(s.memory, s.observe, target, out_ptr + 0x14u + i * 4u, 4, base_val);
    }
    std::mt19937_64 random(hash);
    s.gp[0] = std::uint32_t(random());
    s.gp[1] = std::uint32_t(random());
    s.gp[2] = std::uint32_t(random());
    s.flags.load(std::uint32_t(random()) & 0x8d5u);
    s.gp[4] += 24u; // stdcall ret 20 + ret addr
}
} // namespace

namespace original {
using namespace halo2::physics_world_runtime_detail;
static constexpr std::uint32_t selected(std::uint32_t v, halo2::SourcePhysicsContactImage) { return v; }
static void run_2275a0(WorldState &s) { stub_2275a0(s); }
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
    constexpr std::uint32_t dsp_state = 0x20020000u;
    constexpr std::uint32_t dsp_desc = 0x20021000u;

    for (std::uint32_t at = stack - 0x80u; at < stack + 0x10u; at += 4u) m.put(at, std::uint32_t(rng()));
    m.put(stack, 0x1974b0u);

    m.put(0x51df90u, dsp_state);
    m.put(dsp_state, dsp_desc);
    m.put(dsp_desc, (shape == 0u) ? 0xeu : 0xfu);

    for (std::uint32_t i = 0u; i < 5u; ++i) {
        // eff_idx=1 sets bit 1 (1<<1 & 2 != 0); others test both masked and unmasked
        const std::uint32_t eff = (shape == 1u) ? 0u : ((i == 1u || i == 3u) ? 1u : i);
        m.put(0x44ed54u + i * 8u, eff);
        m.put(0x44ed58u + i * 8u, i % 4u);
    }
    m.put(kScratch, std::uint32_t(rng()));

    if (shape == 6u) m.drop(dsp_desc);
    else if (shape == 7u) m.drop(0x44ed54u);

    random_abi(rng, c, stack);
    c.abi.gp[7] = 0x40001000u;
    if (shape == 4u) c.policy = 2u;      // fault in 3856c6
    else if (shape == 5u) c.policy = 3u; // fault in 2275a0
    else if (shape == 2u) c.policy = 4u; // all out-of-range -> scanned_no_bind
    else c.policy = 0u;
    return c;
}

bool native(WorldState &s) {
    auto route = [](auto &v, std::uint32_t t, std::uint32_t p) { dispatch_stub(v, t, p, false); };
    return owner::bridge(s, [](auto &v) { original::native_frame_misc_reference_1973e0(v); }, route,
        [](auto &v) { stub_2275a0(v); });
}
void reference(WorldState &s) { original::run_1973e0(s); }
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_SOUND_STARTUP_BIND_DSP_MIXBINS");
    std::mt19937 rng(0x1973e0u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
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
