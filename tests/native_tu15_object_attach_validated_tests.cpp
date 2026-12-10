// Validate native TU1.5 validated object attachment wrapper (10FFD0).
#include "native_tu15_frame_misc_harness.hpp"
#include "campaign/native_tu15_object_attach_validated.hpp"

using namespace frame_misc_harness;
namespace owner = halo2::native_object_attach_validated_detail;

namespace {
constexpr std::uint32_t kScratch = 0x10050000u;

void dispatch_stub(WorldState &s, std::uint32_t target, std::uint32_t, bool) {
    const auto hash = entry_hash(s, target);
    log_call(hash);
    if (target == 0xbaf10u) {
        const std::uint32_t p = r(s.memory, s.gp[4] + 4u, 4);
        const std::uint32_t cm = r(s.memory, s.gp[4] + 8u, 4);
        const std::uint32_t ch = r(s.memory, s.gp[4] + 0xcu, 4);
        w(s.memory, s.observe, 0xbaf10u, kScratch, 4, p ^ cm ^ ch ^ s.gp[0] ^ std::uint32_t(hash));
        std::mt19937_64 random(hash);
        s.gp[0] = std::uint32_t(random());
        s.gp[1] = std::uint32_t(random());
        s.gp[2] = std::uint32_t(random());
        s.flags.load(std::uint32_t(random()) & 0x8d5u);
        s.gp[4] += 16u;
        return;
    }
    throw std::runtime_error("unexpected dispatch target");
}
} // namespace

namespace original {
using namespace halo2::physics_world_runtime_detail;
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
    const unsigned shape = n % 9u;
    const auto stack = 0x20010400u + pick(32u) * 4u;
    for (std::uint32_t at = stack - 0x40u; at < stack + 0x20u; at += 4u)
        m.put(at, std::uint32_t(rng()));
    m.put(stack, 0x110022u);
    m.put(stack + 4u, std::uint32_t(rng()));
    m.put(stack + 8u, std::uint32_t(rng()));

    constexpr std::uint32_t table = 0x10010000u;
    constexpr std::uint32_t entries = 0x10020000u;
    constexpr std::uint32_t child_obj = 0x10030000u;
    const std::uint16_t slot = std::uint16_t(1u + pick(63u));
    const std::uint32_t child_handle = (std::uint32_t(rng()) << 16u) | slot;
    const std::uint32_t parent_handle = (std::uint32_t(rng()) & 0x7fffffffu) | 1u;

    m.put(0x4ecbd0u, table);
    m.put(table + 0x44u, entries);
    m.put(entries + std::uint32_t(slot) * 12u + 8u, child_obj);
    m.put(child_obj + 0x14u, (shape == 2u) ? (std::uint32_t(rng()) & 0x7fffffffu) : 0xffffffffu);

    static constexpr std::uint8_t kItemTypes[]{2u, 3u, 4u};
    static constexpr std::uint8_t kNonItemTypes[]{0u, 1u, 5u, 6u, 7u, 12u};
    const std::uint8_t obj_type = (shape == 3u || shape == 5u)
        ? kItemTypes[pick(3u)] : kNonItemTypes[pick(6u)];
    m.put(child_obj + 0xaau, obj_type, 1);
    const std::uint8_t item_flags = (shape == 3u) ? std::uint8_t((rng() & 0xfeu) | 1u) : std::uint8_t(rng() & 0xfeu);
    m.put(child_obj + 0x12cu, item_flags, 1);
    m.put(kScratch, 0u);

    if (shape >= 6u) {
        const std::uint32_t drops[]{0x4ecbd0u, entries, child_obj};
        m.drop(drops[shape - 6u]);
    }

    random_abi(rng, c, stack);
    c.abi.gp[7] = (shape == 0u) ? 0xffffffffu : parent_handle;
    c.abi.gp[6] = (shape == 1u) ? 0xffffffffu : child_handle;
    return c;
}

bool native(WorldState &s) {
    auto route = [](auto &v, std::uint32_t t, std::uint32_t p) { dispatch_stub(v, t, p, false); };
    return owner::bridge(s, [](auto &v) { original::native_frame_misc_reference_10ffd0(v); }, route);
}
void reference(WorldState &s) { original::run_10ffd0(s); }
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_OBJECT_ATTACH_VALIDATED");
    std::mt19937 rng(0x10ffd0u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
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
