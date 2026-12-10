// Validate native TU1.5 observer first matching unit finder (247020).
#include "native_tu15_frame_misc_harness.hpp"
#include "gameplay/vehicles/native_tu15_observer_find_first_unit.hpp"

using namespace frame_misc_harness;
namespace owner = halo2::native_observer_find_first_unit_detail;

namespace {
constexpr std::uint32_t kMockTable = 0x10030000u;
constexpr std::uint32_t kObjPool = 0x10040000u;

void next_child(WorldState &s) {
    const auto hash = entry_hash(s, 0xbcee0u);
    log_call(hash);
    const std::uint32_t iter = r(s.memory, s.gp[4] + 4u, 4);
    const std::uint32_t idx = r(s.memory, iter + 6u, 2);
    const std::uint32_t count = r(s.memory, kMockTable, 4);
    std::mt19937_64 random(hash);
    if (idx < count) {
        const std::uint32_t obj = r(s.memory, kMockTable + 8u + idx * 8u, 4);
        const std::uint32_t datum = r(s.memory, kMockTable + 12u + idx * 8u, 4);
        w(s.memory, s.observe, 0xbcee0u, iter + 6u, 2, idx + 1u);
        w(s.memory, s.observe, 0xbcee1u, iter + 8u, 4, datum);
        s.gp[0] = obj;
    } else {
        s.gp[0] = 0u;
    }
    s.gp[1] = std::uint32_t(random());
    s.gp[2] = std::uint32_t(random());
    s.flags.load(std::uint32_t(random()) & 0x8d5u);
    s.gp[4] += 8u; // stdcall RET 4
}
} // namespace

namespace original {
using namespace halo2::physics_world_runtime_detail;
static void run_bcee0(WorldState &s) { next_child(s); }
#include "body.inc"
#include "reference.inc"
} // namespace original

namespace {
Case author(std::mt19937 &rng, unsigned n) {
    Case c;
    auto &m = c.memory;
    const auto pick = [&](std::uint32_t k) { return std::uint32_t(rng() % k); };
    const unsigned shape = n % 6u;
    const auto stack = 0x20010400u + pick(32u) * 4u;
    for (std::uint32_t at = stack - 0x40u; at < stack + 0x20u; at += 4u)
        m.put(at, std::uint32_t(rng()));
    m.put(stack, 0x247088u);

    const std::uint32_t count = (shape == 0u) ? 0u : (1u + pick(5u));
    m.put(kMockTable, count);
    for (std::uint32_t i = 0u; i < count; ++i) {
        const std::uint32_t obj = kObjPool + i * 0x40u;
        const std::uint32_t datum = 0xe1000000u | (i + 1u) | ((std::uint32_t(rng()) & 0xffu) << 16u);
        m.put(kMockTable + 8u + i * 8u, obj);
        m.put(kMockTable + 12u + i * 8u, datum);
        if (shape == 1u) {
            m.put(obj + 0x14u, (i & 1u) ? 0x12345678u : 0xffffffffu);
            m.put(obj + 0x2cu, 0xffffu, 2);
        } else if (shape == 2u) {
            m.put(obj + 0x14u, 0xffffffffu);
            m.put(obj + 0x2cu, static_cast<std::uint16_t>(i + 1u), 2);
        } else {
            m.put(obj + 0x14u, (rng() & 1u) ? 0xffffffffu : std::uint32_t(rng()));
            m.put(obj + 0x2cu, (rng() & 1u) ? 0xffffu : static_cast<std::uint16_t>(rng() & 0xfffeu), 2);
        }
    }
    if (shape == 5u) {
        m.drop(kObjPool);
    }

    random_abi(rng, c, stack);
    return c;
}

bool native(WorldState &s) {
    return owner::bridge(s, [](auto &v) { original::native_frame_misc_reference_247020(v); }, next_child);
}
void reference(WorldState &s) { original::run_247020(s); }
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_OBSERVER_FIND_FIRST_UNIT");
    std::mt19937 rng(0x247020u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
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
