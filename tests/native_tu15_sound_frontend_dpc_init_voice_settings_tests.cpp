// Validate native TU1.5 sound frontend DPC init_voice_settings (386EAA).
#include "native_tu15_frame_misc_harness.hpp"
#include "audio/native_tu15_sound_frontend_dpc_init_voice_settings.hpp"
#include <cstdio>
#include <cstdlib>
#include <random>
#include <string>

using namespace frame_misc_harness;
namespace owner = halo2::native_sound_frontend_dpc_init_voice_settings_detail;

namespace original {
using namespace halo2::physics_world_runtime_detail;
static constexpr std::uint32_t selected(std::uint32_t v, halo2::SourcePhysicsContactImage) { return v; }
static void run_386905(WorldState &s) {
    log_call(mix(entry_hash(s, 0x386905u), 0x386f89u));
    s.pop();
    const std::uint32_t auto_flag = r(s.memory, s.gp[4] + 4u, 4);
    s.gp[4] += 8u;
    s.gp[0] = (auto_flag & 1u) ^ (policy & 1u);
}
static void run_385d69(WorldState &s) {
    log_call(mix(entry_hash(s, 0x385d69u), 0x386f98u));
    s.pop();
    s.gp[4] += 4u;
    s.gp[0] = 0u;
}
static void dispatch(WorldState &s, std::uint32_t target, std::uint32_t site, bool) {
    if (target == 0x386905u) { run_386905(s); return; }
    if (target == 0x385d69u) { run_385d69(s); return; }
    log_call(mix(entry_hash(s, target), site));
    s.pop();
    const std::uint32_t size = r(s.memory, s.gp[4] + 4u, 4);
    s.gp[4] += 12u;
    if (size == 0xa4u) s.gp[0] = (policy == 1u) ? 0u : 0x30004100u;
    else s.gp[0] = (policy == 2u) ? 0u : 0x30004400u;
}
#include "body.inc"
#include "reference.inc"
} // namespace original

namespace {
void fill_words(Memory &m, std::uint32_t base, std::uint32_t count, std::mt19937 &rng) {
    for (std::uint32_t k = 0; k < count; ++k) m.put(base + k * 4u, std::uint32_t(rng()));
}

Case author(std::mt19937 &rng, unsigned n) {
    Case c;
    auto &m = c.memory;
    const std::uint32_t stack = 0x20010800u + (std::uint32_t(rng() % 32u) * 4u);
    fill_words(m, stack - 0x60u, 0x30u, rng);
    m.put(stack, 0x00123456u);
    random_abi(rng, c, stack);
    const std::uint32_t voice = 0x30001000u;
    fill_words(m, voice, 0x40u, rng);
    fill_words(m, 0x38f880u, 0x80u, rng);
    fill_words(m, 0x30004000u, 0x180u, rng);
    c.abi.gp[1] = voice;
    static constexpr std::uint32_t flag_table[]{0u, 0x10u, 0x182000u, 0x200000u, 0x400000u, 0x400010u};
    const std::uint32_t flags = flag_table[n % 6u];
    m.put(stack + 4u, flags);
    m.put(stack + 8u, 0x30002000u);
    m.put(stack + 12u, (n % 2u == 0u) ? 0u : 0x30002100u);
    if ((n % 31u) == 30u) m.denied_write = voice + 0x1cu;
    return c;
}

bool native(WorldState &s) {
    return owner::bridge(s, [](auto &v) { original::native_frame_misc_reference_386eaa(v); },
        [](auto &v, std::uint32_t t, std::uint32_t site) { original::dispatch(v, t, site, false); });
}
void reference(WorldState &s) { original::run_386eaa(s); }
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_SOUND_FRONTEND_DPC_INIT_VOICE_SETTINGS");
    std::mt19937 rng(0x386eaau + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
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
