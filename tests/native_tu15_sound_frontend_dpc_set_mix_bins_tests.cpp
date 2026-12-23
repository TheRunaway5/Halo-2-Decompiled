// Validate native TU1.5 sound frontend DPC set_mix_bins (385D69).
#include "native_tu15_frame_misc_harness.hpp"
#include "audio/native_tu15_sound_frontend_dpc_set_mix_bins.hpp"
#include <cstdio>
#include <cstdlib>
#include <random>
#include <string>

using namespace frame_misc_harness;
namespace owner = halo2::native_sound_frontend_dpc_set_mix_bins_detail;

namespace original {
using namespace halo2::physics_world_runtime_detail;
static constexpr std::uint32_t selected(std::uint32_t v, halo2::SourcePhysicsContactImage) { return v; }
static void dispatch(WorldState &s, std::uint32_t target, std::uint32_t site, bool) {
    log_call(mix(entry_hash(s, target), site));
    if (policy == 3u) throw std::runtime_error("Headroom fault");
    s.pop();
    s.gp[4] += 4u;
    s.gp[0] = target ^ 0x777u;
}
#include "body.inc"
#include "reference.inc"
} // namespace original

namespace {
void fill_words(Memory &m, std::uint32_t base, std::uint32_t count, std::mt19937 &rng) {
    for (std::uint32_t k = 0; k < count; ++k) m.put(base + k * 4u, std::uint32_t(rng()));
}

void setup_desc(Memory &m, std::uint32_t desc, std::uint32_t entries, std::uint32_t count, std::mt19937 &rng, bool force_bin2_at4) {
    m.put(desc + 0u, count);
    m.put(desc + 4u, entries);
    for (std::uint32_t i = 0; i < count; ++i) {
        std::uint32_t bid = (force_bin2_at4 && i == 4u) ? 2u : (std::uint32_t(rng()) % 8u);
        m.put(entries + i * 8u, bid);
        m.put(entries + i * 8u + 4u, std::uint32_t(rng()));
    }
}

Case author(std::mt19937 &rng, unsigned n) {
    Case c;
    auto &m = c.memory;
    const std::uint32_t stack = 0x20010800u + (std::uint32_t(rng() % 32u) * 4u);
    fill_words(m, stack - 0x40u, 0x20u, rng);
    m.put(stack, 0x00123456u);
    random_abi(rng, c, stack);
    const std::uint32_t voice = 0x30001000u;
    fill_words(m, voice, 0x40u, rng);
    c.abi.gp[1] = voice;

    const unsigned shape = n % 12u;
    const std::uint32_t explicit_desc = 0x30002000u;
    const std::uint32_t submix = 0x30003000u;
    const std::uint32_t sub_settings = 0x30003400u;
    const std::uint32_t p3d = 0x30004000u;
    fill_words(m, p3d, 0x20u, rng);
    m.put(voice + 0xb4u, p3d);
    m.put(p3d + 0x58u, (n % 2u == 0u) ? (std::uint32_t(rng()) | 2u) : (std::uint32_t(rng()) & ~2u));

    const bool has_3d = (shape % 2u == 0u);
    const bool has_submix = (shape % 3u == 0u);
    std::uint32_t flags = has_3d ? 0x10u : 0u;
    if (shape == 3u) flags |= 0x200000u;
    m.put(voice + 0x8u, flags);
    m.put(voice + 0xeu, (std::uint32_t(rng()) % 4u) * 2u, 1);
    m.put(voice + 0xb0u, has_submix ? submix : 0u);
    m.put(submix + 0x1cu, sub_settings);
    m.put(sub_settings + 0x8u, (n % 4u == 0u) ? 0x80000u : 0u);
    m.put(sub_settings + 0xd4u, std::uint32_t(rng()));

    const std::uint32_t count = (shape == 0u) ? 0u : ((shape % 4u == 1u) ? 6u : (1u + std::uint32_t(rng()) % 6u));
    const bool force_bin2 = (n % 5u == 0u);
    setup_desc(m, explicit_desc, 0x30002100u, count, rng, force_bin2);
    setup_desc(m, 0x38f97cu, 0x30002200u, count, rng, force_bin2);
    setup_desc(m, 0x38f85cu, 0x30002300u, count, rng, force_bin2);
    for (std::uint32_t ch = 0; ch < 4u; ++ch) {
        const std::uint32_t ch_desc = 0x30002400u + ch * 0x20u;
        m.put(0x38f84cu + ch * 4u, ch_desc);
        setup_desc(m, ch_desc, 0x30002600u + ch * 0x80u, count, rng, force_bin2);
    }

    std::uint32_t arg_desc = 0u;
    if (shape < 3u) arg_desc = explicit_desc;
    else if (shape < 6u) { arg_desc = 0u; m.put(voice + 0x8u, 0x200010u); }
    else if (shape < 9u) { arg_desc = 0u; m.put(voice + 0x8u, 0u); m.put(voice + 0xb0u, submix); }
    else { arg_desc = 0u; m.put(voice + 0x8u, 0u); m.put(voice + 0xb0u, 0u); }
    m.put(stack + 4u, arg_desc);
    if ((n % 31u) == 30u) m.denied_write = voice + 0x24u;
    return c;
}

bool native(WorldState &s) {
    return owner::bridge(s, [](auto &v) { original::native_frame_misc_reference_385d69(v); },
        [](auto &v, std::uint32_t t, std::uint32_t site) { original::dispatch(v, t, site, false); });
}
void reference(WorldState &s) { original::run_385d69(s); }
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_SOUND_FRONTEND_DPC_SET_MIX_BINS");
    std::mt19937 rng(0x385d69u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
    Totals t;
    for (unsigned n = 0; n < cases; ++n) {
        if (!compare(n, author(rng, n), native, reference, t)) return 1;
    }
    if (!census_mode) check_refusals(author(rng, 0u), native);
    report(cases, t, owner::coverage().load(), unsigned(owner::branch_count), mode);
    return 0;
} catch (const std::exception &e) {
    std::fprintf(stderr, "%s\n", e.what());
    return 1;
}
