// Validate native TU1.5 unit speech mouth & lipsync updater (18F510).
#include "native_tu15_frame_misc_harness.hpp"
#include "campaign/ai/native_tu15_unit_speech_update_mouth_and_lipsync.hpp"

using namespace frame_misc_harness;
namespace owner = halo2::native_unit_speech_update_mouth_and_lipsync_detail;

namespace {
constexpr std::uint32_t kScratch = 0x10050000u;
constexpr std::uint32_t kClassEntry = 0x20028000u;

void read_mouth_stub(WorldState &s) {
    const auto hash = entry_hash(s, 0x21f860u);
    log_call(hash);
    if (policy == 4u) throw std::runtime_error("read mouth fault");
    const std::uint32_t sample = r(s.memory, s.gp[4] + 4u, 4);
    const std::uint32_t acc = r(s.memory, kScratch, 4);
    w(s.memory, s.observe, 0x21f860u, kScratch, 4, acc ^ s.gp[0] ^ s.gp[1] ^ s.gp[2] ^ sample ^ std::uint32_t(hash));
    std::mt19937_64 random(hash);
    s.xmm[0] = _mm_set_ss(0.42f);
    s.gp[0] = std::uint32_t(random());
    s.gp[1] = std::uint32_t(random());
    s.gp[2] = std::uint32_t(random());
    s.flags.load(std::uint32_t(random()) & 0x8d5u);
    s.gp[4] += 8u; // ret 4
}

void step_aperture_stub(WorldState &s) {
    const auto hash = entry_hash(s, 0x18f7a0u);
    log_call(hash);
    const std::uint32_t acc = r(s.memory, kScratch, 4);
    w(s.memory, s.observe, 0x18f7a0u, kScratch, 4, acc ^ s.gp[0] ^ std::uint32_t(hash));
    std::mt19937_64 random(hash);
    s.gp[0] = std::uint32_t(random());
    s.gp[1] = std::uint32_t(random());
    s.gp[2] = std::uint32_t(random());
    s.flags.load(std::uint32_t(random()) & 0x8d5u);
    s.gp[4] += 4u;
}

void dispatch_lipsync_stub(WorldState &s) {
    const auto hash = entry_hash(s, 0x18f810u);
    log_call(hash);
    const std::uint32_t a0 = r(s.memory, s.gp[4] + 4u, 4);
    const std::uint32_t a1 = r(s.memory, s.gp[4] + 8u, 4);
    const std::uint32_t a2 = r(s.memory, s.gp[4] + 12u, 4);
    const std::uint32_t a3 = r(s.memory, s.gp[4] + 16u, 4);
    const std::uint32_t acc = r(s.memory, kScratch, 4);
    w(s.memory, s.observe, 0x18f810u, kScratch, 4, acc ^ a0 ^ a1 ^ a2 ^ a3 ^ std::uint32_t(hash));
    std::mt19937_64 random(hash);
    s.gp[0] = std::uint32_t(random());
    s.gp[1] = std::uint32_t(random());
    s.gp[2] = std::uint32_t(random());
    s.flags.load(std::uint32_t(random()) & 0x8d5u);
    s.gp[4] += 20u; // ret 16
}

void dispatch_stub(WorldState &s, std::uint32_t target, std::uint32_t site, bool tail) {
    if (tail) throw std::runtime_error("unexpected tail");
    if (target == 0x21f860u && site == 0x18f5c6u) { read_mouth_stub(s); return; }
    if (target == 0x18f7a0u && site == 0x18f5cfu) { step_aperture_stub(s); return; }
    if (target == 0x18f810u && site == 0x18f5eeu) { dispatch_lipsync_stub(s); return; }
    const auto hash = entry_hash(s, target);
    log_call(hash);
    const std::uint32_t acc = r(s.memory, kScratch, 4);
    std::mt19937_64 random(hash);
    if (target == 0x228220u && site == 0x18f53au) {
        if (policy == 2u) throw std::runtime_error("sound class fault");
        const std::uint32_t cls = r(s.memory, s.gp[4] + 4u, 4);
        w(s.memory, s.observe, target, kScratch, 4, acc ^ cls ^ std::uint32_t(hash));
        s.gp[0] = kClassEntry;
        s.gp[1] = std::uint32_t(random());
        s.gp[2] = std::uint32_t(random());
        s.flags.load(std::uint32_t(random()) & 0x8d5u);
        s.gp[4] += 8u; // ret 4
        return;
    }
    if (target == 0x130980u && site == 0x18f57au) {
        if (policy == 3u) throw std::runtime_error("resource check fault");
        w(s.memory, s.observe, target, kScratch, 4, acc ^ s.gp[0] ^ s.gp[1] ^ std::uint32_t(hash));
        s.gp[0] = (std::uint32_t(random()) & ~0xffu) | ((policy == 1u) ? 1u : 0u);
        s.gp[1] = std::uint32_t(random());
        s.gp[2] = std::uint32_t(random());
        s.flags.load(std::uint32_t(random()) & 0x8d5u);
        s.gp[4] += 4u;
        return;
    }
    throw std::runtime_error("unexpected dispatch");
}
} // namespace

namespace original {
using namespace halo2::physics_world_runtime_detail;
using frame_misc_harness::sign_extend;
static void dispatch(WorldState &s, std::uint32_t t, std::uint32_t p, bool tail) { dispatch_stub(s, t, p, tail); }
static void run_21f860(WorldState &s) { read_mouth_stub(s); }
static void run_18f7a0(WorldState &s) { step_aperture_stub(s); }
static void run_18f810(WorldState &s) { dispatch_lipsync_stub(s); }
#include "body.inc"
#include "reference.inc"
} // namespace original

namespace {
Case author(std::mt19937 &rng, unsigned n) {
    Case c;
    auto &m = c.memory;
    const auto pick = [&](std::uint32_t k) { return std::uint32_t(rng() % k); };
    const unsigned shape = n % 14u;
    const auto stack = 0x20010400u + pick(32u) * 4u;
    constexpr std::uint32_t tags = 0x20020000u;
    constexpr std::uint32_t sdef = 0x20021000u;
    constexpr std::uint32_t gestalt = 0x20022000u;
    constexpr std::uint32_t extras = 0x20023000u;
    constexpr std::uint32_t pranges = 0x20024000u;
    constexpr std::uint32_t perms = 0x20025000u;

    const auto tag_slot = pick(7u) | 1u;
    const auto sound_datum = (pick(0xffffu) << 16u) | tag_slot;
    const std::int16_t first_pr = 1;
    const std::uint32_t pr_idx = pick(3u);
    const std::uint32_t perm_idx = pick(4u);

    for (std::uint32_t at = stack - 0x40u; at < stack + 0x20u; at += 4u)
        m.put(at, std::uint32_t(rng()));
    m.put(stack, 0x18f5ffu);
    m.put(stack + 4u, 0xb0000000u | (pick(15u) | 1u));
    m.put(stack + 8u, pr_idx);
    m.put(stack + 12u, perm_idx);
    m.put(stack + 16u, std::bit_cast<std::uint32_t>(1.25f));

    m.put(0x4f0414u, tags);
    m.put(tags + (tag_slot << 4u) + 8u, sdef);
    m.put(sdef + 1u, (shape == 0u) ? 0x2u : 0x0u, 1);
    m.put(sdef + 2u, static_cast<std::uint8_t>(pick(8u)), 1);
    m.put(sdef + 8u, static_cast<std::uint16_t>(first_pr), 2);
    const std::uint16_t extra_idx = (shape == 2u) ? 0xffffu : ((shape == 3u) ? 0u : 2u);
    m.put(sdef + 0xeu, extra_idx, 2);

    m.put(kClassEntry + 8u, (shape == 1u) ? 0x0u : 0x2u, 1);
    m.put(0x52d664u, gestalt);
    m.put(gestalt + 0x24u, pranges);
    m.put(gestalt + 0x2cu, perms);
    m.put(gestalt + 0x54u, (shape == 3u) ? 0u : extras);
    m.put(extras + 2u * 0x2cu + 0u, (shape == 4u) ? 0u : 3u);
    m.put(pranges + (std::uint32_t(first_pr) + pr_idx) * 12u + 8u, static_cast<std::uint16_t>(2u), 2);
    m.put(0x46a20cu, std::bit_cast<std::uint32_t>(30.0f));
    m.put(kScratch, std::uint32_t(rng()));

    if (shape == 11u) m.drop(0x4f0414u);
    else if (shape == 12u) m.drop(0x52d664u);
    else if (shape == 13u) m.drop(0x46a20cu);

    random_abi(rng, c, stack);
    c.abi.gp[7] = sound_datum;
    if (shape == 4u) c.policy = 0u;      // resource check returns 0 -> checks cached_count == 0 -> unavailable
    else if (shape == 5u) c.policy = 1u; // resource check returns 1 -> ready immediately -> proceeds
    else if (shape == 6u) c.policy = 0u; // resource check returns 0 -> checks cached_count == 3 -> proceeds
    else if (shape == 8u) c.policy = 2u;
    else if (shape == 9u) c.policy = 3u;
    else if (shape == 10u) c.policy = 4u;
    else c.policy = 0u;
    return c;
}

bool native(WorldState &s) {
    auto route = [](auto &v, std::uint32_t t, std::uint32_t p) { dispatch_stub(v, t, p, false); };
    return owner::bridge(s,
        [](auto &v) { original::native_frame_misc_reference_18f510(v); },
        route,
        [](auto &v) { read_mouth_stub(v); },
        [](auto &v) { step_aperture_stub(v); },
        [](auto &v) { dispatch_lipsync_stub(v); });
}
void reference(WorldState &s) { original::run_18f510(s); }
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_UNIT_SPEECH_UPDATE_MOUTH_AND_LIPSYNC");
    std::mt19937 rng(0x18f510u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
    Totals t;
    for (unsigned n = 0; n < cases; ++n) {
        if (!compare(n, author(rng, n), native, reference, t)) return 1;
    }
    if (!census_mode) check_refusals(author(rng, 6u), native);
    report(cases, t, owner::coverage().load(), unsigned(owner::branch_count), mode);
    return 0;
} catch (const std::exception &e) {
    std::fprintf(stderr, "%s\n", e.what());
    return 1;
}
