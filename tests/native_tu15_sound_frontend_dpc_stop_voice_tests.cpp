// Validate native TU1.5 sound frontend DPC stop_voice (38BFD8).
#include "native_tu15_frame_misc_harness.hpp"
#include "audio/native_tu15_sound_frontend_dpc_stop_voice.hpp"
#include <cstdio>
#include <cstdlib>
#include <random>
#include <string>

using namespace frame_misc_harness;
namespace owner = halo2::native_sound_frontend_dpc_stop_voice_detail;

namespace original {
using namespace halo2::physics_world_runtime_detail;
static constexpr std::uint32_t selected(std::uint32_t v, halo2::SourcePhysicsContactImage) { return v; }
static void run_38b2da(WorldState &s) { log_call(mix(entry_hash(s, 0x38b2dau), 0x38bff1u)); s.pop(); s.gp[4] += 4u; s.gp[0] = 0u; }
static void run_383d70(WorldState &s) { log_call(mix(entry_hash(s, 0x383d70u), 0x38c005u)); s.pop(); }
static void run_383d92(WorldState &s) { log_call(mix(entry_hash(s, 0x383d92u), 0x38c0e9u)); s.pop(); }
static void run_38a99e(WorldState &s) {
    log_call(mix(entry_hash(s, 0x38a99eu), 0x38c02fu));
    s.pop();
    w(s.memory, s.observe, 0x38a99eu, s.gp[1], 2, r(s.memory, s.gp[1], 2) | (s.gp[2] & 0xffffu));
}
static void dispatch(WorldState &s, std::uint32_t target, std::uint32_t site, bool) {
    if (target == 0x38b2dau) { run_38b2da(s); return; }
    if (target == 0x383d70u) { run_383d70(s); return; }
    if (target == 0x383d92u) { run_383d92(s); return; }
    if (target == 0x38a99eu) { run_38a99e(s); return; }
    log_call(mix(entry_hash(s, target), site));
    s.pop();
    if (target == 0x38c5cau) {
        w(s.memory, s.observe, 0x38c5cau, s.gp[1], 2, r(s.memory, s.gp[1], 2) & (s.gp[2] & 0xffffu));
    } else if (target == 0x8001001cu) {
        s.gp[4] += 16u;
    } else if (target == 0x80010020u || target == 0x80020000u || target == 0x38ceb2u) {
        s.gp[4] += 4u;
    }
    s.gp[0] = target ^ policy;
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
    fill_words(m, stack - 0x40u, 0x20u, rng);
    m.put(stack, 0x00123456u);
    random_abi(rng, c, stack);
    const std::uint32_t voice = 0x30001000u;
    const std::uint32_t apu = 0x30002000u;
    const std::uint32_t vtbl = 0x30002800u;
    const std::uint32_t settings = 0x30003000u;
    const std::uint32_t submix = 0x30003400u;
    const std::uint32_t sub_voice = 0x30003800u;
    const std::uint32_t sub_set = 0x30003c00u;
    const std::uint32_t peer_voice = 0x30004000u;
    fill_words(m, voice, 0x28u, rng);
    fill_words(m, apu, 0x30u, rng);
    fill_words(m, settings, 0x34u, rng);
    fill_words(m, submix, 0x10u, rng);
    fill_words(m, sub_voice, 0x24u, rng);
    fill_words(m, sub_set, 0x10u, rng);
    fill_words(m, peer_voice, 0x24u, rng);
    c.abi.gp[1] = voice;

    m.put(voice, vtbl);
    m.put(vtbl + 0x1cu, 0x8001001cu);
    m.put(vtbl + 0x20u, 0x80010020u);
    m.put(voice + 8u, apu);
    m.put(voice + 0x70u, settings);
    m.put(0x41b668u, 0x80020000u);
    m.put(0xfe820010u, 0x40u);
    m.put(0xfe8202f8u, 0u);
    m.put(0xfe820304u, 0u);
    m.put(0xfe820128u, 0u);

    const unsigned shape = n % 9u;
    m.put(stack + 4u, (shape % 2u == 0u) ? 0u : 1u);
    if (shape < 5u) {
        m.put(voice + 0x12u, 0x0003u, 2);
        m.put(voice + 0x65u, (shape == 0u) ? 4u : (shape % 3u), 1);
        m.put(voice + 0x64u, (shape == 1u) ? 0u : (1u + (std::uint32_t(rng()) % 3u)), 1);
        m.put(settings + 0xb0u, (shape >= 2u) ? submix : 0u);
        m.put(submix + 0x20u, (shape >= 3u) ? sub_voice : 0u);
        m.put(sub_voice + 0x80u, sub_set);
        m.put(sub_set + 8u, 0x80000u);
        const std::uint32_t head = sub_voice + 0x44u;
        const std::uint32_t node = peer_voice + 0x5cu;
        if (shape == 3u) {
            m.put(head, node);
            m.put(node, head);
            m.put(peer_voice + 0x12u, 0x0003u, 1); // active peer -> break early
        } else if (shape == 4u) {
            m.put(head, node);
            m.put(node, head);
            m.put(peer_voice + 0x12u, 0x0000u, 1); // inactive peer -> reaches head -> call 38ceb2
        } else {
            m.put(head, head);
        }
    } else if (shape < 7u) {
        m.put(voice + 0x12u, 0x0000u, 2); // inactive, bit 0x8000 clear -> calls vtable+0x20
    } else {
        m.put(voice + 0x12u, 0x8000u, 2); // inactive, bit 0x8000 set -> skips vtable+0x20
    }
    if ((n % 31u) == 30u && shape < 5u) m.denied_write = voice + 0x16u;
    return c;
}

bool native(WorldState &s) {
    return owner::bridge(s, [](auto &v) { original::native_frame_misc_reference_38bfd8(v); },
        [](auto &v, std::uint32_t t, std::uint32_t site) { original::dispatch(v, t, site, false); });
}
void reference(WorldState &s) { original::run_38bfd8(s); }
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_SOUND_FRONTEND_DPC_STOP_VOICE");
    std::mt19937 rng(0x38bfd8u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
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
