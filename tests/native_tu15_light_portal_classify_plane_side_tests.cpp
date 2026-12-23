// Validate native TU1.5 portal plane side classification (176720).
#include "native_tu15_frame_misc_harness.hpp"
#include "pstencil/native_tu15_light_portal_classify_plane_side.hpp"
#include <array>
#include <bit>

using namespace frame_misc_harness;
namespace owner = halo2::native_light_portal_classify_plane_side_detail;

namespace {
constexpr std::uint32_t kScratch = 0x10050000u;
constexpr std::uint32_t kNearCheckTarget = 0x1767a0u;

std::uint32_t native_single_spill(long double x, std::uint16_t &status) {
    return owner::single_spill(x, status);
}
std::uint64_t native_read64(const halo2::SourcePhysicsContactMemory &memory, std::uint32_t address) {
    std::array<std::byte, 8> bytes;
    memory.read(address, bytes);
    std::uint64_t result = 0;
    for (unsigned i = 0; i < 8; ++i)
        result |= std::uint64_t(std::to_integer<unsigned>(bytes[i])) << (i * 8u);
    return result;
}

void put_f32(Memory &m, std::uint32_t addr, float v) {
    m.put(addr, std::bit_cast<std::uint32_t>(v));
}
void put_f64(Memory &m, std::uint32_t addr, double v) {
    const std::uint64_t bits = std::bit_cast<std::uint64_t>(v);
    m.put(addr, std::uint32_t(bits));
    m.put(addr + 4u, std::uint32_t(bits >> 32u));
}

void near_check_stub(WorldState &s) {
    const auto hash = entry_hash(s, kNearCheckTarget);
    log_call(hash);
    std::mt19937_64 random(hash);
    const std::uint32_t acc = r(s.memory, kScratch, 4);
    w(s.memory, s.observe, kNearCheckTarget, kScratch, 4, acc ^ kNearCheckTarget ^ std::uint32_t(hash));
    // 1767a0 consumes 1 stack arg (4 bytes) + return address = 8 bytes
    s.gp[0] = (policy == 1u) ? 1u : 0u;
    s.gp[1] = std::uint32_t(random());
    s.gp[2] = std::uint32_t(random());
    s.flags.load(std::uint32_t(random()) & 0x8d5u);
    s.gp[4] += 8u;
}
} // namespace

namespace original {
using namespace halo2::physics_world_runtime_detail;
static void run_1767a0(WorldState &s) { near_check_stub(s); }
#include "body.inc"
#include "reference.inc"
} // namespace original

namespace {
Case author(std::mt19937 &rng, unsigned n) {
    Case c;
    auto &m = c.memory;
    const auto pick = [&](std::uint32_t k) { return std::uint32_t(rng() % k); };

    const std::uint32_t stack = 0x20010800u + pick(16u) * 4u;
    for (std::uint32_t at = stack - 0x60u; at < stack + 0x40u; at += 4u) m.put(at, std::uint32_t(rng()));
    m.put(stack, 0x176900u);

    const std::uint32_t ctx = 0x10010000u;
    const std::uint32_t geom = 0x10010100u;
    const std::uint32_t planes = 0x10010200u;
    const std::uint32_t pstate = 0x10010300u;
    const std::uint32_t prec = 0x10010400u;
    const std::uint32_t out_hit = 0x10010500u;
    for (std::uint32_t at = 0x10010000u; at < 0x10010600u; at += 4u) m.put(at, 0u);
    m.put(kScratch, std::uint32_t(rng()));

    put_f64(m, 0x46a598u, 0.01);

    const std::uint32_t plane_idx = pick(4u);
    m.put(ctx + 4u, geom);
    m.put(ctx + 8u, pstate);
    m.put(geom + 0xcu, planes);
    m.put(prec + 4u, plane_idx);

    const std::uint32_t plane_addr = planes + plane_idx * 16u;
    put_f32(m, plane_addr + 0u, 1.0f);
    put_f32(m, plane_addr + 4u, 0.0f);
    put_f32(m, plane_addr + 8u, 0.0f);
    put_f32(m, plane_addr + 0xcu, 0.0f);

    const unsigned scenario = n % 7u;
    float px = 0.0f;
    std::int32_t mode = 3;
    c.policy = 0u;
    if (scenario == 0u) { // far_nonpositive_mode
        px = (n & 8u) ? 2.0f : -2.0f;
        mode = (n & 16u) ? 0 : -1;
    } else if (scenario == 1u) { // far_low_mode
        px = 1.5f;
        mode = (n & 8u) ? 1 : 2;
    } else if (scenario == 2u) { // far_negative_side
        px = -1.25f - float(pick(5u)) * 0.25f;
        mode = 3 + int(pick(3u));
    } else if (scenario == 3u) { // far_nonnegative_side
        px = 1.25f + float(pick(5u)) * 0.25f;
        mode = 3 + int(pick(3u));
    } else if (scenario == 4u) { // near_hit
        px = 0.002f;
        mode = int(pick(5u)) - 1;
        c.policy = 1u;
    } else if (scenario == 5u) { // near_miss_nonpositive_mode
        px = -0.001f;
        mode = (n & 8u) ? 0 : -2;
        c.policy = 0u;
    } else { // near_miss_positive_mode
        px = 0.003f;
        mode = 1 + int(pick(4u));
        c.policy = 0u;
    }

    put_f32(m, pstate + 0x60u, px);
    put_f32(m, pstate + 0x64u, float(int(pick(9u)) - 4) * 0.5f);
    put_f32(m, pstate + 0x68u, float(int(pick(9u)) - 4) * 0.5f);

    random_abi(rng, c, stack);
    c.abi.gp[0] = ctx;
    c.abi.gp[3] = std::uint32_t(mode);
    c.abi.gp[6] = prec;
    c.abi.gp[7] = out_hit;
    if (c.abi.x87_depth > 4u) c.abi.x87_depth = 4u;
    return c;
}

bool native(WorldState &s) {
    return owner::bridge(
        s,
        [](auto &v) { original::native_frame_misc_reference_176720(v); },
        [](auto &v) { near_check_stub(v); });
}
void reference(WorldState &s) { original::run_176720(s); }
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_LIGHT_PORTAL_CLASSIFY_PLANE_SIDE");
    std::mt19937 rng(0x176720u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
    Totals t;
    for (unsigned n = 0; n < cases; ++n) {
        if (!compare(n, author(rng, n), native, reference, t)) return 1;
    }
    auto fc = author(rng, 2u);
    fc.memory.drop(0x10010000u);
    if (!compare(cases, fc, native, reference, t)) return 1;
    if (!census_mode) check_refusals(author(rng, 4u), native);
    report(cases, t, owner::coverage().load(), unsigned(owner::branch_count), mode);
    return 0;
} catch (const std::exception &e) {
    std::fprintf(stderr, "%s\n", e.what());
    return 1;
}
