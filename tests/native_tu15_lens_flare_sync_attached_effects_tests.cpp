// Validate native TU1.5 lens flare attached-effects synchronizer (179B40).
#include "native_tu15_frame_misc_harness.hpp"
#include "rendering/effects/native_tu15_lens_flare_sync_attached_effects.hpp"

using namespace frame_misc_harness;
namespace owner = halo2::native_lens_flare_sync_attached_effects_detail;

namespace {
constexpr std::uint32_t kScratch = 0x10050000u;
constexpr std::uint32_t kMaxEffects = 0x10050004u;

void direct_stub(WorldState &s, std::uint32_t target, std::uint32_t pop_bytes) {
    const auto hash = entry_hash(s, target);
    log_call(hash);
    const std::uint32_t acc = r(s.memory, kScratch, 4);
    const std::uint32_t a0 = r(s.memory, s.gp[4] + 4u, 4);
    w(s.memory, s.observe, target, kScratch, 4, acc ^ a0 ^ std::uint32_t(hash));
    std::mt19937_64 random(hash);
    s.gp[0] = std::uint32_t(random());
    s.gp[1] = std::uint32_t(random());
    s.gp[2] = std::uint32_t(random());
    s.flags.load(std::uint32_t(random()) & 0x8d5u);
    s.gp[4] += 4u + pop_bytes;
}

void dispatch_stub(WorldState &s, std::uint32_t target, std::uint32_t, bool) {
    const auto hash = entry_hash(s, target);
    log_call(hash);
    const std::uint32_t acc = r(s.memory, kScratch, 4);
    std::mt19937_64 random(hash);
    if (target == 0x16ea60u) {
        const std::uint32_t start = s.gp[2];
        const std::uint32_t lim = r(s.memory, kMaxEffects, 4);
        s.gp[0] = (start < lim) ? start : 0xffffffffu;
        s.gp[1] = std::uint32_t(random());
        s.gp[2] = std::uint32_t(random());
        s.flags.load(std::uint32_t(random()) & 0x8d5u);
        s.gp[4] += 4u;
        return;
    }
    if (target == 0x1772c0u) {
        std::uint32_t x = acc ^ std::uint32_t(hash);
        for (std::uint32_t off = 4u; off <= 16u; off += 4u) x ^= r(s.memory, s.gp[4] + off, 4);
        w(s.memory, s.observe, target, kScratch, 4, x);
        s.gp[0] = std::uint32_t(random());
        s.gp[1] = std::uint32_t(random());
        s.gp[2] = std::uint32_t(random());
        s.flags.load(std::uint32_t(random()) & 0x8d5u);
        s.gp[4] += 20u;
        return;
    }
    throw std::runtime_error("unexpected dispatch target");
}
} // namespace

namespace original {
using namespace halo2::physics_world_runtime_detail;
using frame_misc_harness::sign_extend;
static std::uint32_t selected(std::uint32_t p, SourcePhysicsContactImage) { return p; }
static void dispatch(WorldState &s, std::uint32_t t, std::uint32_t p, bool tail) { dispatch_stub(s, t, p, tail); }
static void run_17c710(WorldState &s) { direct_stub(s, 0x17c710u, 8u); }
static void run_17cd10(WorldState &s) { direct_stub(s, 0x17cd10u, 4u); }
#include "body.inc"
#include "reference.inc"
} // namespace original

namespace {
Case author(std::mt19937 &rng, unsigned n) {
    Case c;
    auto &m = c.memory;
    const auto pick = [&](std::uint32_t k) { return std::uint32_t(rng() % k); };
    const unsigned shape = n % 11u;
    const auto stack = 0x20010400u + pick(32u) * 4u;
    for (std::uint32_t at = stack - 0x60u; at < stack + 0x20u; at += 4u)
        m.put(at, std::uint32_t(rng()));
    m.put(stack, 0x179cc0u);

    constexpr std::uint32_t game_g = 0x10010000u;
    constexpr std::uint32_t ui_root = 0x10012000u;
    constexpr std::uint32_t ui_child = 0x10012200u;
    constexpr std::uint32_t eff_tbl = 0x10014000u;
    constexpr std::uint32_t eff_data = 0x10016000u;
    constexpr std::uint32_t loc_tbl = 0x10018000u;
    constexpr std::uint32_t loc_data = 0x1001a000u;

    m.put(0x4f3218u, (shape == 0u) ? 0u : game_g);
    m.put(game_g + 0x1120u, (shape == 1u) ? std::uint8_t(0u) : std::uint8_t(1u), 1);
    m.put(game_g + 0x8u, (shape == 2u) ? 1u : 3u);

    m.put(0x55c5f0u, (shape == 3u && (n & 1u)) ? 0u : ui_root);
    const bool use_child = (shape != 3u) && ((n & 1u) != 0u);
    m.put(ui_root + 0x4u, (shape == 3u) ? 1u : 0u);
    m.put(ui_root + 0x10u, use_child ? ui_child : 0u);
    m.put(ui_root + 0x70u, (shape == 4u) ? 2u : 6u);
    m.put(ui_child + 0x10u, 0u);
    m.put(ui_child + 0x70u, (shape == 4u) ? 4u : 9u);

    m.put(0x4f720cu, eff_tbl);
    m.put(eff_tbl + 0x24u, 0x190u);
    m.put(eff_tbl + 0x44u, eff_data);
    m.put(0x51df74u, loc_tbl);
    m.put(loc_tbl + 0x44u, loc_data);
    m.put(kScratch, std::uint32_t(rng()));
    m.put(kMaxEffects, (shape == 5u) ? 0u : 2u);

    for (std::uint32_t i = 0; i < 2u; ++i) {
        const std::uint32_t e = eff_data + i * 0x190u;
        m.put(e + 0x0u, std::uint16_t(0x1001u + i), 2);
        const std::uint16_t flg = (shape == 6u && i == 0u) ? 0x0001u : ((i == 0u) ? 0x0005u : 0x0000u);
        m.put(e + 0x2u, flg, 2);
        m.put(e + 0xfcu, (i == 0u) ? 0x20000000u : 0xffffffffu);
    }
    m.put(loc_data + 0u * 0x54u + 0x38u, 0x20000001u);
    m.put(loc_data + 1u * 0x54u + 0x38u, 0xffffffffu);

    if (shape >= 8u) {
        const std::uint32_t drops[]{0x4f3218u, 0x4f720cu, eff_data};
        m.drop(drops[shape - 8u]);
    }

    random_abi(rng, c, stack);
    return c;
}

bool native(WorldState &s) {
    auto route = [](auto &v, std::uint32_t t, std::uint32_t p) { dispatch_stub(v, t, p, false); };
    return owner::bridge(s,
        [](auto &v) { original::native_frame_misc_reference_179b40(v); },
        route,
        [](auto &v) { direct_stub(v, 0x17c710u, 8u); },
        [](auto &v) { direct_stub(v, 0x17cd10u, 4u); });
}
void reference(WorldState &s) { original::run_179b40(s); }
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_LENS_FLARE_SYNC_ATTACHED_EFFECTS");
    std::mt19937 rng(0x179b40u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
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
