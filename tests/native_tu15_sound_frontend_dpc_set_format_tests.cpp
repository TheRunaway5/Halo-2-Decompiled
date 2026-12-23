// Validate native TU1.5 sound frontend DPC set_format (386905).
#include "native_tu15_frame_misc_harness.hpp"
#include "audio/native_tu15_sound_frontend_dpc_set_format.hpp"
#include <bit>
#include <cstdio>
#include <cstdlib>
#include <random>
#include <string>

using namespace frame_misc_harness;
namespace owner = halo2::native_sound_frontend_dpc_set_format_detail;

namespace original {
using namespace halo2::physics_world_runtime_detail;
static constexpr std::uint32_t selected(std::uint32_t v, halo2::SourcePhysicsContactImage) { return v; }
static void run_387b67(WorldState &s) {
    log_call(mix(entry_hash(s, 0x387b67u), 0x386919u));
    if (policy == 3u) throw std::runtime_error("Unpack fault");
    s.pop();
    const std::uint32_t fmt = r(s.memory, s.gp[4] + 4u, 4);
    s.gp[4] += 8u;
    s.gp[0] = r(s.memory, fmt, 4);
}
static void run_385d69(WorldState &s) {
    log_call(mix(entry_hash(s, 0x385d69u), 0x38696fu));
    s.pop();
    s.gp[4] += 4u;
    s.gp[0] = 0u;
}
static void run_38405a(WorldState &s) {
    log_call(mix(entry_hash(s, 0x38405au), 0x38697au));
    s.pop();
    const std::uint32_t hz = r(s.memory, s.gp[4], 4);
    s.gp[4] += 4u;
    s.gp[0] = hz ^ 0x1234u;
}
static void dispatch(WorldState &s, std::uint32_t target, std::uint32_t site, bool) {
    if (target == 0x387b67u) { run_387b67(s); return; }
    if (target == 0x385d69u) { run_385d69(s); return; }
    if (target == 0x38405au) { run_38405a(s); return; }
    log_call(mix(entry_hash(s, target), site));
    s.pop();
    s.gp[0] = std::uint32_t(std::countr_zero(s.gp[1] ? s.gp[1] : 1u));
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
    fill_words(m, stack - 0x80u, 0x30u, rng);
    m.put(stack, 0x00123456u);
    random_abi(rng, c, stack);
    const std::uint32_t voice = 0x30001000u;
    const std::uint32_t fmt = 0x30002000u;
    fill_words(m, voice, 0x10u, rng);
    c.abi.gp[1] = voice;
    m.put(stack + 4u, fmt);
    const unsigned shape = n % 8u;
    std::uint32_t mask = 0u;
    if (shape >= 2u && shape < 6u) mask = 0x1fu & (std::uint32_t(rng()) | 1u);
    else if (shape >= 6u) mask = 0x3ffu; // > 8 bits to hit count == 8 exit!
    m.put(fmt, mask);
    m.put(voice + 0x8u, (shape == 2u) ? 0x10u : 0u);
    m.put(stack + 8u, (shape == 3u) ? 0u : 1u);
    if ((n % 29u) == 28u) m.denied_write = voice + 0x18u;
    return c;
}

bool native(WorldState &s) {
    return owner::bridge(s, [](auto &v) { original::native_frame_misc_reference_386905(v); },
        [](auto &v, std::uint32_t t, std::uint32_t site) { original::dispatch(v, t, site, false); });
}
void reference(WorldState &s) { original::run_386905(s); }
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_SOUND_FRONTEND_DPC_SET_FORMAT");
    std::mt19937 rng(0x386905u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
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
