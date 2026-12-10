// Validate native TU1.5 rasterizer occlusion query slot allocator (20990).
#include "native_tu15_frame_misc_harness.hpp"
#include "rendering/effects/native_tu15_rasterizer_occlusion_query_allocate.hpp"

using namespace frame_misc_harness;
namespace owner = halo2::native_rasterizer_occlusion_query_allocate_detail;

namespace {
void init_slot_stub(WorldState &s) {
    const auto hash = entry_hash(s, 0x20e30u);
    log_call(hash);
    const std::uint32_t slot = s.gp[0];
    const std::uint32_t ptr = 0x52dfdcu + (slot << 5u);
    w(s.memory, s.observe, 0x20e30u, ptr + 0x0u, 4, 0u);
    w(s.memory, s.observe, 0x20e30u, ptr + 0x4u, 4, 0u);
    std::mt19937_64 random(hash);
    s.gp[0] = std::uint32_t(random());
    s.gp[1] = std::uint32_t(random());
    s.gp[2] = std::uint32_t(random());
    s.flags.load(std::uint32_t(random()) & 0x8d5u);
    s.gp[4] += 4u;
}
} // namespace

namespace original {
using namespace halo2::physics_world_runtime_detail;
static std::uint32_t selected(std::uint32_t p, SourcePhysicsContactImage) { return p; }
static void run_20e30(WorldState &s) { init_slot_stub(s); }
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
    for (std::uint32_t at = stack - 0x40u; at < stack + 0x20u; at += 4u)
        m.put(at, std::uint32_t(rng()));

    constexpr std::uint32_t key = 0x10010000u;
    constexpr std::uint32_t payload = 0x10012040u;

    const std::uint8_t k0 = std::uint8_t(n & 1u);
    const std::uint32_t k1 = pick(4u);
    const std::uint32_t k2 = pick(8u);
    const std::uint32_t k3 = pick(4096u);
    const std::uint32_t k4 = pick(64u);
    const std::uint32_t packed = std::uint32_t(k0) | (k1 << 1u) | (k2 << 3u) | (k3 << 6u) | (k4 << 18u);

    m.put(key + 0x0u, k0, 1);
    m.put(key + 0x4u, k1);
    m.put(key + 0x8u, k2);
    m.put(key + 0xcu, k3);
    m.put(key + 0x10u, k4);
    for (std::uint32_t off = 0; off < 0x80u; off += 4u)
        m.put(payload - 0x20u + off, std::uint32_t(rng()));

    const std::uint32_t pay_len = (shape == 6u) ? 0u : (1u + pick(12u));
    m.put(stack, 0x20b14u);
    m.put(stack + 4u, payload);
    m.put(stack + 8u, pay_len);

    m.put(0x52dfd8u, (shape == 0u) ? std::uint8_t(0u) : std::uint8_t(1u), 1);
    m.put(0x532094u, (shape == 1u) ? 0xffffffffu : 2u);
    m.put(0x491e27u, (shape == 2u) ? std::uint8_t(1u) : std::uint8_t(0u), 1);
    m.put(0x4918e8u, (shape == 3u) ? 1u : 0u);

    // Populate occlusion table slots (511 entries from 0x52DFDC to 0x531FBC).
    const std::uint32_t count = (shape == 4u) ? 511u : 4u;
    m.put(0x531fbcu, count);
    const std::uint32_t total_init = (shape == 4u) ? 511u : 8u;
    for (std::uint32_t i = 0; i < total_init; ++i) {
        const std::uint32_t p = 0x52dfdcu + i * 0x20u;
        const bool active = (shape == 4u) || (i < 3u);
        const bool match = (shape == 5u && i == 2u);
        m.put(p + 0x0u, match ? packed : (packed ^ 0x10u));
        m.put(p + 0x4u, active ? (match ? ((n & 2u) ? 3u : 1u) : 1u) : 0u);
        for (std::uint32_t o = 8u; o < 0x20u; o += 4u) m.put(p + o, 0u);
    }

    if (shape >= 8u) {
        const std::uint32_t drops[]{0x52dfd8u, key, payload};
        m.drop(drops[shape - 8u]);
    }

    random_abi(rng, c, stack);
    c.abi.gp[0] = key;
    if (shape < 8u && pay_len > 4u) c.abi.eflags &= ~1024u;
    return c;
}

bool native(WorldState &s) {
    return owner::bridge(s,
        [](auto &v) { original::native_frame_misc_reference_20990(v); },
        [](auto &v) { init_slot_stub(v); });
}
void reference(WorldState &s) { original::run_20990(s); }
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_RASTERIZER_OCCLUSION_QUERY_ALLOCATE");
    std::mt19937 rng(0x20990u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
    Totals t;
    for (unsigned n = 0; n < cases; ++n) {
        if (!compare(n, author(rng, n), native, reference, t)) return 1;
    }
    if (!census_mode) check_refusals(author(rng, 7u), native);
    report(cases, t, owner::coverage().load(), unsigned(owner::branch_count), mode);
    return 0;
} catch (const std::exception &e) {
    std::fprintf(stderr, "%s\n", e.what());
    return 1;
}
