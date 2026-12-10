// Validate native TU1.5 unit speech lipsync dispatcher (18F810).
#include "native_tu15_frame_misc_harness.hpp"
#include "campaign/ai/native_tu15_unit_speech_lipsync_dispatch.hpp"

using namespace frame_misc_harness;
namespace owner = halo2::native_unit_speech_lipsync_dispatch_detail;

namespace {
constexpr std::uint32_t kScratch = 0x10050000u;

void apply_lipsync_stub(WorldState &s) {
    const auto hash = entry_hash(s, 0x110b60u);
    log_call(hash);
    if (policy == 3u) throw std::runtime_error("apply lipsync fault");
    const std::uint32_t snd = r(s.memory, s.gp[4] + 4u, 4);
    const std::uint32_t desc = r(s.memory, s.gp[4] + 8u, 4);
    const std::uint32_t ptime = r(s.memory, s.gp[4] + 12u, 4);
    const std::uint32_t d_size = r(s.memory, desc, 4);
    const std::uint32_t d_ptr = r(s.memory, desc + 4u, 4);
    const std::uint32_t acc = r(s.memory, kScratch, 4);
    w(s.memory, s.observe, 0x110b60u, kScratch, 4, acc ^ s.gp[1] ^ snd ^ d_size ^ d_ptr ^ ptime ^ std::uint32_t(hash));
    std::mt19937_64 random(hash);
    s.gp[0] = std::uint32_t(random());
    s.gp[1] = std::uint32_t(random());
    s.gp[2] = std::uint32_t(random());
    s.flags.load(std::uint32_t(random()) & 0x8d5u);
    s.gp[4] += 16u; // ret 12
}

void dispatch_stub(WorldState &s, std::uint32_t target, std::uint32_t site, bool tail) {
    if (tail || target != 0xbcdf0u || site != 0x18f86eu)
        throw std::runtime_error("unexpected dispatch");
    const auto hash = entry_hash(s, target);
    log_call(hash);
    if (policy == 2u) throw std::runtime_error("type check fault");
    const std::uint32_t mask = r(s.memory, s.gp[4] + 4u, 4);
    const std::uint32_t acc = r(s.memory, kScratch, 4);
    w(s.memory, s.observe, target, kScratch, 4, acc ^ mask ^ s.gp[0] ^ std::uint32_t(hash));
    std::mt19937_64 random(hash);
    s.gp[0] = (policy == 1u) ? 0u : (1u + std::uint32_t(random() % 4u));
    s.gp[1] = std::uint32_t(random());
    s.gp[2] = std::uint32_t(random());
    s.flags.load(std::uint32_t(random()) & 0x8d5u);
    s.gp[4] += 8u; // ret 4
}
} // namespace

namespace original {
using namespace halo2::physics_world_runtime_detail;
using frame_misc_harness::sign_extend;
static void dispatch(WorldState &s, std::uint32_t t, std::uint32_t p, bool tail) { dispatch_stub(s, t, p, tail); }
static void run_110b60(WorldState &s) { apply_lipsync_stub(s); }
#include "body.inc"
#include "reference.inc"
} // namespace original

namespace {
Case author(std::mt19937 &rng, unsigned n) {
    Case c;
    auto &m = c.memory;
    const auto pick = [&](std::uint32_t k) { return std::uint32_t(rng() % k); };
    const unsigned shape = n % 12u;
    const auto stack = 0x20010400u + pick(32u) * 4u;
    constexpr std::uint32_t tags = 0x20020000u;
    constexpr std::uint32_t sdef = 0x20021000u;
    constexpr std::uint32_t gestalt = 0x20022000u;
    constexpr std::uint32_t extras = 0x20023000u;
    constexpr std::uint32_t eblock = 0x20024000u;
    constexpr std::uint32_t perm = 0x20025000u;
    constexpr std::uint32_t chunks = 0x20026000u;
    constexpr std::uint32_t lg = 0x20027000u;

    const auto tag_slot = pick(7u) | 1u;
    const auto sound_datum = (pick(0xffffu) << 16u) | tag_slot;
    const std::int16_t extra_idx = static_cast<std::int16_t>(1u + pick(4u));
    const std::int8_t chunk_idx = static_cast<std::int8_t>(1u + pick(3u));

    for (std::uint32_t at = stack - 0x40u; at < stack + 0x20u; at += 4u)
        m.put(at, std::uint32_t(rng()));
    m.put(stack, 0x18f8ffu);
    m.put(stack + 4u, 0xa0000000u | (pick(15u) | 1u));
    m.put(stack + 8u, sound_datum);
    m.put(stack + 12u, perm);
    m.put(stack + 16u, std::bit_cast<std::uint32_t>(0.5f));

    m.put(0x4f0414u, tags);
    m.put(tags + (tag_slot << 4u) + 8u, sdef);
    m.put(sdef + 0xeu, static_cast<std::uint16_t>(extra_idx), 2);
    m.put(0x52d664u, gestalt);
    m.put(gestalt + 0x54u, extras);
    m.put(extras + std::uint32_t(extra_idx) * 0x2cu + 4u, eblock);
    m.put(eblock + 4u, 0x20080000u);
    m.put(eblock + 0xcu, chunks);
    m.put(perm + 5u, static_cast<std::uint8_t>(chunk_idx), 1);

    const std::uint32_t chunk_ptr = chunks + (std::uint32_t(chunk_idx) << 4u);
    m.put(chunk_ptr + 8u, 0x100u + pick(64u) * 4u);
    m.put(chunk_ptr + 0xcu, (shape == 0u) ? 0u : ((shape == 1u) ? 0xffffffffu : (16u + pick(64u))));

    m.put(0x4f9b5cu, lg);
    m.put(lg + 0x29u, (shape == 2u) ? 0u : 1u, 1);
    m.put(kScratch, std::uint32_t(rng()));

    if (shape == 9u) m.drop(0x4f0414u);
    else if (shape == 10u) m.drop(0x52d664u);
    else if (shape == 11u) m.drop(chunk_ptr + 0xcu);

    random_abi(rng, c, stack);
    if (shape == 3u) c.policy = 1u;
    else if (shape == 7u) c.policy = 2u;
    else if (shape == 8u) c.policy = 3u;
    else c.policy = 0u;
    return c;
}

bool native(WorldState &s) {
    auto route = [](auto &v, std::uint32_t t, std::uint32_t p) { dispatch_stub(v, t, p, false); };
    return owner::bridge(s,
        [](auto &v) { original::native_frame_misc_reference_18f810(v); },
        route,
        [](auto &v) { apply_lipsync_stub(v); });
}
void reference(WorldState &s) { original::run_18f810(s); }
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_UNIT_SPEECH_LIPSYNC_DISPATCH");
    std::mt19937 rng(0x18f810u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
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
