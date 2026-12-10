// Validate native TU1.5 shader conveyor UV velocity evaluator (355D0).
#include "native_tu15_frame_misc_harness.hpp"
#include "rendering/world/native_tu15_shader_conveyor_uv_velocity.hpp"

using namespace frame_misc_harness;
namespace owner = halo2::native_shader_conveyor_uv_velocity_detail;

namespace {
constexpr std::uint32_t kScratch = 0x10050000u;

void dispatch_stub(WorldState &s, std::uint32_t target, std::uint32_t, bool) {
    const auto hash = entry_hash(s, target);
    log_call(hash);
    if (target != 0x13de70u) throw std::runtime_error("unexpected dispatch target");
    const std::uint32_t acc = r(s.memory, kScratch, 4);
    const std::uint32_t t_bits = r(s.memory, s.gp[4] + 4u, 4);
    const std::uint32_t a1 = r(s.memory, s.gp[4] + 8u, 4);
    std::mt19937_64 random(hash);
    w(s.memory, s.observe, target, kScratch, 4, acc ^ t_bits ^ a1 ^ s.gp[7] ^ std::uint32_t(hash));
    // Produce diverse floats including <0, in [0,1], and >1 to test all clamp paths!
    const float t_val = std::bit_cast<float>(t_bits);
    const float choices[] = {-0.25f, 0.35f, 1.4f, 0.75f};
    const float out_v = choices[(unsigned(hash) + (t_val > 0.5f ? 1u : 0u)) & 3u];
    s.xmm[0] = _mm_set_ss(out_v);
    s.gp[0] = std::uint32_t(random());
    s.gp[1] = std::uint32_t(random());
    s.gp[2] = std::uint32_t(random());
    s.flags.load(std::uint32_t(random()) & 0x8d5u);
    s.gp[4] += 12u; // ret 8
}
} // namespace

namespace original {
using namespace halo2::physics_world_runtime_detail;
using frame_misc_harness::sign_extend;
static std::uint32_t selected(std::uint32_t p, SourcePhysicsContactImage) { return p; }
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
    const auto stack = 0x20010400u + pick(32u) * 4u;
    for (std::uint32_t at = stack - 0x60u; at < stack + 0x20u; at += 4u)
        m.put(at, std::uint32_t(rng()));

    constexpr std::uint32_t tag_tbl = 0x10010000u;
    constexpr std::uint32_t shader_def = 0x10020000u;
    constexpr std::uint32_t pp = 0x10021000u;
    constexpr std::uint32_t prop_map = 0x10022000u;
    constexpr std::uint32_t packed = 0x10023000u;
    constexpr std::uint32_t entries = 0x10024000u;
    constexpr std::uint32_t funcs = 0x10025000u;
    constexpr std::uint32_t mdata0 = 0x10026000u;
    constexpr std::uint32_t mdata1 = 0x10026100u;
    constexpr std::uint32_t out_u = 0x10030000u;
    constexpr std::uint32_t out_v = 0x10030004u;

    const std::uint16_t tag_slot = std::uint16_t(pick(16u));
    const std::uint32_t prop_idx = pick(4u);
    m.put(stack, 0x35780u);
    m.put(stack + 4u, prop_idx);
    m.put(stack + 8u, out_u);
    m.put(stack + 12u, out_v);

    m.put(0x4f0414u, tag_tbl);
    m.put(0x46a0d0u, std::bit_cast<std::uint32_t>(1.0f));
    m.put(tag_tbl + std::uint32_t(tag_slot) * 0x10u + 0x8u, shader_def);
    m.put(shader_def + 0x24u, pp);
    m.put(pp + 0x40u, funcs);
    m.put(pp + 0x48u, entries);
    m.put(pp + 0x50u, packed);
    m.put(pp + 0x60u, prop_map);
    m.put(out_u, std::uint32_t(rng()));
    m.put(out_v, std::uint32_t(rng()));
    m.put(kScratch, std::uint32_t(rng()));

    // Setup 2 mapping data blocks (one ranged flags=0, one direct flags=0x10)
    m.put(mdata0 + 0x0u, std::uint32_t(0x00000000u));
    m.put(mdata0 + 0x4u, std::bit_cast<std::uint32_t>(0.2f));
    m.put(mdata0 + 0x8u, std::bit_cast<std::uint32_t>(2.5f));
    m.put(mdata1 + 0x0u, std::uint32_t(0x00001000u)); // byte +1 has 0x10 -> direct
    m.put(mdata1 + 0x4u, std::bit_cast<std::uint32_t>(0.1f));
    m.put(mdata1 + 0x8u, std::bit_cast<std::uint32_t>(1.0f));

    // Setup 2 animation functions
    m.put(funcs + 0x8u, std::bit_cast<std::uint32_t>((n & 1u) ? 2.0f : 0.0f));
    m.put(funcs + 0x10u, mdata0);
    m.put(funcs + 0x14u + 0x8u, std::bit_cast<std::uint32_t>(0.5f));
    m.put(funcs + 0x14u + 0x10u, mdata1);

    std::int16_t blk = 1;
    std::uint16_t pw = std::uint16_t((2u << 9u) | 0u);
    if (shape == 0u) { blk = -1; }
    else if (shape == 1u) { pw = 0u; } // count = 0
    else if (shape == 2u) {
        pw = std::uint16_t((2u << 9u) | 0u);
        m.put(entries + 0u, std::uint32_t(0u | (2u << 16u)));
        m.put(entries + 4u, std::uint32_t(0u | (7u << 16u)));
    } else if (shape == 3u) {
        pw = std::uint16_t((1u << 9u) | 0u);
        m.put(entries + 0u, std::uint32_t(0u | (4u << 16u))); // U ranged
    } else if (shape == 4u) {
        pw = std::uint16_t((1u << 9u) | 0u);
        m.put(entries + 0u, std::uint32_t(1u | (5u << 16u))); // V direct
    } else {
        pw = std::uint16_t((3u << 9u) | 1u);
        m.put(entries + 4u, std::uint32_t(0u | (4u << 16u))); // U ranged
        m.put(entries + 8u, std::uint32_t(0u | (3u << 16u))); // skip
        m.put(entries + 12u, std::uint32_t(1u | (5u << 16u))); // V direct
    }

    m.put(prop_map + prop_idx * 4u + 2u, std::uint16_t(blk), 2);
    if (blk >= 0) m.put(packed + std::uint32_t(blk) * 2u, pw, 2);

    random_abi(rng, c, stack);
    c.abi.gp[0] = (0xb000u << 16u) | tag_slot;
    return c;
}

bool native(WorldState &s) {
    auto route = [](auto &v, std::uint32_t t, std::uint32_t p) { dispatch_stub(v, t, p, false); };
    return owner::bridge(s, [](auto &v) { original::native_frame_misc_reference_355d0(v); }, route);
}
void reference(WorldState &s) { original::run_355d0(s); }
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_SHADER_CONVEYOR_UV_VELOCITY");
    std::mt19937 rng(0x355d0u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
    Totals t;
    for (unsigned n = 0; n < cases; ++n) {
        if (!compare(n, author(rng, n), native, reference, t)) return 1;
    }
    static constexpr std::uint32_t fault_addrs[]{0x4f0414u, 0x10020024u};
    for (unsigned f = 0; f < sizeof(fault_addrs) / sizeof(fault_addrs[0]); ++f) {
        auto fc = author(rng, cases + f);
        fc.memory.drop(fault_addrs[f]);
        if (!compare(cases + f, fc, native, reference, t)) return 1;
    }
    if (!census_mode) check_refusals(author(rng, 2u), native);
    report(cases, t, owner::coverage().load(), unsigned(owner::branch_count), mode);
    return 0;
} catch (const std::exception &e) {
    std::fprintf(stderr, "%s\n", e.what());
    return 1;
}
