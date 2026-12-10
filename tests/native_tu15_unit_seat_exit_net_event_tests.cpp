// Validate native TU1.5 unit seat exit network event emitter (B2DC0).
#include "native_tu15_frame_misc_harness.hpp"
#include "gameplay/vehicles/native_tu15_unit_seat_exit_net_event.hpp"

using namespace frame_misc_harness;
namespace owner = halo2::native_unit_seat_exit_net_event_detail;

namespace {
constexpr std::uint32_t kScratch = 0x10050000u;

void dispatch_stub(WorldState &s, std::uint32_t target, std::uint32_t, bool) {
    const auto hash = entry_hash(s, target);
    log_call(hash);
    if (target == 0xb8050u) {
        // stdcall 6 stack args -> pops 24 + 4 = 28 bytes
        const std::uint32_t a0 = r(s.memory, s.gp[4] + 4u, 4);
        const std::uint32_t a2 = r(s.memory, s.gp[4] + 0xcu, 4);
        const std::uint32_t p0 = r(s.memory, a2 + 0u, 4);
        const std::uint32_t p1 = r(s.memory, a2 + 4u, 4);
        const std::uint32_t p2 = r(s.memory, a2 + 8u, 4);
        w(s.memory, s.observe, 0xb8050u, kScratch, 4, a0 ^ p0 ^ p1 ^ p2 ^ std::uint32_t(hash));
        std::mt19937_64 random(hash);
        s.gp[0] = std::uint32_t(random());
        s.gp[1] = std::uint32_t(random());
        s.gp[2] = std::uint32_t(random());
        s.flags.load(std::uint32_t(random()) & 0x8d5u);
        s.gp[4] += 28u;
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
    for (std::uint32_t at = stack - 0x40u; at < stack + 0x20u; at += 4u)
        m.put(at, std::uint32_t(rng()));
    m.put(stack, 0xb2e3cu);

    constexpr std::uint32_t opts = 0x10010000u;
    constexpr std::uint32_t obj_table = 0x10012000u;
    constexpr std::uint32_t obj_headers = 0x10014000u;
    constexpr std::uint32_t unit = 0x10016000u;

    const std::uint16_t slot = std::uint16_t(1u + pick(31u));
    const std::uint32_t unit_handle = (std::uint32_t(rng()) << 16u) | slot;

    std::int8_t mode = 5;
    if (shape == 0u) mode = std::int8_t(int(pick(4u)) - 1); // < 4 (including negative)
    else if (shape == 1u) mode = std::int8_t(6 + int(pick(5u))); // > 5
    else if (shape == 2u) mode = 4;

    m.put(0x4f3218u, opts);
    m.put(opts + 0xcu, std::uint8_t(mode), 1);
    m.put(0x4ecbd0u, obj_table);
    m.put(obj_table + 0x44u, obj_headers);
    m.put(obj_headers + std::uint32_t(slot) * 12u + 8u, unit);
    m.put(unit + 0x14u, (shape == 3u) ? 0xffffffffu : (std::uint32_t(rng()) & 0x7fffffffu));
    m.put(unit + 0x1fcu, (shape == 4u) ? 0xffffu : std::uint16_t(pick(8u)), 2);
    m.put(0x4db69cu, std::uint32_t(rng()));
    m.put(kScratch, 0u);

    if (shape == 7u) {
        const std::uint32_t drops[]{0x4f3218u, opts, obj_headers, unit};
        m.drop(drops[pick(4u)]);
    }

    random_abi(rng, c, stack);
    c.abi.gp[2] = unit_handle;
    return c;
}

bool native(WorldState &s) {
    auto route = [](auto &v, std::uint32_t t, std::uint32_t p) { dispatch_stub(v, t, p, false); };
    return owner::bridge(s, [](auto &v) { original::native_frame_misc_reference_b2dc0(v); }, route);
}
void reference(WorldState &s) { original::run_b2dc0(s); }
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_UNIT_SEAT_EXIT_NET_EVENT");
    std::mt19937 rng(0xb2dc0u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
    Totals t;
    for (unsigned n = 0; n < cases; ++n) {
        if (!compare(n, author(rng, n), native, reference, t)) return 1;
    }
    if (!census_mode) check_refusals(author(rng, 5u), native);
    report(cases, t, owner::coverage().load(), unsigned(owner::branch_count), mode);
    return 0;
} catch (const std::exception &e) {
    std::fprintf(stderr, "%s\n", e.what());
    return 1;
}
