// Validate native TU1.5 unit speech lipsync applier (110B60).
#include "native_tu15_frame_misc_harness.hpp"
#include "campaign/ai/native_tu15_unit_speech_lipsync_apply.hpp"

using namespace frame_misc_harness;
namespace owner = halo2::native_unit_speech_lipsync_apply_detail;

namespace {
constexpr std::uint32_t kScratch = 0x10050000u;

void eval_lipsync_stub(WorldState &s) {
    const auto hash = entry_hash(s, 0x110520u);
    log_call(hash);
    if (policy == 3u) throw std::runtime_error("eval lipsync fault");
    const std::uint32_t a0 = r(s.memory, s.gp[4] + 4u, 4);
    const std::uint32_t a1 = r(s.memory, s.gp[4] + 8u, 4);
    const std::uint32_t a2 = r(s.memory, s.gp[4] + 12u, 4);
    const std::uint32_t acc = r(s.memory, kScratch, 4);
    w(s.memory, s.observe, 0x110520u, kScratch, 4, acc ^ s.gp[0] ^ s.gp[2] ^ a0 ^ a1 ^ a2 ^ std::uint32_t(hash));
    std::mt19937_64 random(hash);
    s.gp[0] = std::uint32_t(random());
    s.gp[1] = std::uint32_t(random());
    s.gp[2] = std::uint32_t(random());
    s.flags.load(std::uint32_t(random()) & 0x8d5u);
    s.gp[4] += 16u; // ret 12
}

void dispatch_stub(WorldState &s, std::uint32_t target, std::uint32_t site, bool tail) {
    if (tail || target != 0x11e010u || site != 0x110bdeu)
        throw std::runtime_error("unexpected dispatch");
    const auto hash = entry_hash(s, target);
    log_call(hash);
    if (policy == 2u) throw std::runtime_error("cinematic check fault");
    const std::uint32_t acc = r(s.memory, kScratch, 4);
    w(s.memory, s.observe, target, kScratch, 4, acc ^ std::uint32_t(hash));
    std::mt19937_64 random(hash);
    s.gp[0] = (std::uint32_t(random()) & ~0xffu) | ((policy == 1u) ? 1u : 0u);
    s.gp[1] = std::uint32_t(random());
    s.gp[2] = std::uint32_t(random());
    s.flags.load(std::uint32_t(random()) & 0x8d5u);
    s.gp[4] += 4u;
}
} // namespace

namespace original {
using namespace halo2::physics_world_runtime_detail;
using frame_misc_harness::sign_extend;
static void dispatch(WorldState &s, std::uint32_t t, std::uint32_t p, bool tail) { dispatch_stub(s, t, p, tail); }
static void run_110520(WorldState &s) { eval_lipsync_stub(s); }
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
    constexpr std::uint32_t obj_tbl = 0x20020000u;
    constexpr std::uint32_t obj_data = 0x20021000u;
    constexpr std::uint32_t tags = 0x20022000u;
    constexpr std::uint32_t unit_def = 0x20023000u;
    constexpr std::uint32_t cin_g = 0x20024000u;
    constexpr std::uint32_t unit = 0x20030000u;
    const auto unit_slot = pick(7u) | 1u;
    const auto tag_slot = pick(7u) | 1u;
    const std::int16_t anim_off = 0x400;
    const std::uint32_t anim = unit + std::uint32_t(anim_off);

    for (std::uint32_t at = stack - 0x40u; at < stack + 0x20u; at += 4u)
        m.put(at, std::uint32_t(rng()));
    m.put(stack, 0x110c99u);
    m.put(stack + 4u, std::uint32_t(rng()));
    m.put(stack + 8u, 0x20040000u + pick(16u) * 4u);
    m.put(stack + 12u, std::bit_cast<std::uint32_t>(0.75f));

    m.put(0x4ecbd0u, obj_tbl);
    m.put(obj_tbl + 0x44u, obj_data);
    m.put(obj_data + unit_slot * 12u + 8u, unit);
    m.put(0x4f0414u, tags);
    m.put(tags + (tag_slot << 4u) + 8u, unit_def);
    m.put(0x46a2bcu, std::bit_cast<std::uint32_t>(1.0f));
    m.put(0x46a0e8u, std::bit_cast<std::uint32_t>(0.0f));
    m.put(0x4eabc4u, cin_g);
    m.put(kScratch, std::uint32_t(rng()));

    m.put(unit + 0x0u, (pick(0xffffu) << 16u) | tag_slot);
    m.put(unit + 0x33eu, static_cast<std::uint16_t>(anim_off), 2);
    m.put(unit_def + 0x1e4u, std::bit_cast<std::uint32_t>((n & 1u) ? 2.5f : -1.0f));
    m.put(anim + 0x36u, (shape == 0u) ? 0xffffu : static_cast<std::uint16_t>(pick(8u)), 2);
    m.put(anim + 0x38u, std::uint32_t(rng()));
    m.put(cin_g + 0x81u, (shape == 1u) ? 0u : 1u, 1);

    if (shape == 9u) m.drop(0x4ecbd0u);
    else if (shape == 10u) m.drop(0x4f0414u);
    else if (shape == 11u) m.drop(unit_def + 0x1e4u);

    random_abi(rng, c, stack);
    c.abi.gp[1] = (pick(0xffffu) << 16u) | unit_slot;
    if (shape == 2u) c.policy = 0u;
    else if (shape == 3u) c.policy = 1u;
    else if (shape == 7u) c.policy = 2u;
    else if (shape == 8u) c.policy = 3u;
    else c.policy = (n & 2u) ? 1u : 0u;
    return c;
}

bool native(WorldState &s) {
    auto route = [](auto &v, std::uint32_t t, std::uint32_t p) { dispatch_stub(v, t, p, false); };
    return owner::bridge(s,
        [](auto &v) { original::native_frame_misc_reference_110b60(v); },
        route,
        [](auto &v) { eval_lipsync_stub(v); });
}
void reference(WorldState &s) { original::run_110b60(s); }
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_UNIT_SPEECH_LIPSYNC_APPLY");
    std::mt19937 rng(0x110b60u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
    Totals t;
    for (unsigned n = 0; n < cases; ++n) {
        if (!compare(n, author(rng, n), native, reference, t)) return 1;
    }
    if (!census_mode) check_refusals(author(rng, 2u), native);
    report(cases, t, owner::coverage().load(), unsigned(owner::branch_count), mode);
    return 0;
} catch (const std::exception &e) {
    std::fprintf(stderr, "%s\n", e.what());
    return 1;
}
